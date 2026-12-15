import 'dart:convert';
import 'dart:ffi' as ffi;
import 'dart:io';
import 'dart:typed_data';

import 'package:ffi/ffi.dart';
import 'package:path/path.dart' as p;

import 'prepress_core_bindings.dart';

/// PPStatus values from native/prepress_core/include/prepress_c_api.h.
///
/// Keep these in sync with the C header. The header is the source of truth.
abstract final class PrepressStatus {
  static const int ok = 0;
  static const int invalidArgument = 1;
  static const int abiMismatch = 2;
  static const int outOfMemory = 3;
  static const int decodeFailed = 4;
  static const int limitExceeded = 5;
  static const int cancelled = 6;
  static const int notImplemented = 7;
  static const int internal = 99;

  static String name(int status) => switch (status) {
        ok => 'PP_OK',
        invalidArgument => 'PP_ERR_INVALID_ARG',
        abiMismatch => 'PP_ERR_ABI_MISMATCH',
        outOfMemory => 'PP_ERR_OUT_OF_MEMORY',
        decodeFailed => 'PP_ERR_DECODE_FAILED',
        limitExceeded => 'PP_ERR_LIMIT_EXCEEDED',
        cancelled => 'PP_ERR_CANCELLED',
        notImplemented => 'PP_ERR_NOT_IMPLEMENTED',
        internal => 'PP_ERR_INTERNAL',
        _ => 'PP_UNKNOWN($status)',
      };
}

/// The DLL loaded, but a PP_* call returned a non-OK status.
class PrepressCoreException implements Exception {
  PrepressCoreException(this.operation, this.status, this.message);

  final String operation;
  final int status;
  final String message;

  @override
  String toString() =>
      'PrepressCoreException($operation, ${PrepressStatus.name(status)}): $message';
}

/// The native library could not be located or opened.
class PrepressCoreLoadException implements Exception {
  PrepressCoreLoadException(this.message, this.triedPaths);

  final String message;
  final List<String> triedPaths;

  @override
  String toString() {
    final buffer = StringBuffer('PrepressCoreLoadException: $message');
    if (triedPaths.isNotEmpty) {
      buffer.write('\nTried:');
      for (final path in triedPaths) {
        buffer.write('\n  - $path');
      }
    }
    return buffer.toString();
  }
}

/// Native progress callback signature (matches `PPProgressFn`).
typedef PrepressProgressNative = PPProgressFnFunction;

/// Pointer to a native progress callback.
typedef PrepressProgressFn = PPProgressFn;

/// Opaque job handle; the project owns the underlying job.
typedef PrepressJobHandle = PPJobHandle;

/// Byte offset of `PPPlateInfo.ink_name` (after struct_size, abi_version and
/// plate_id). Guarded by `test/native/prepress_core_plate_test.dart`; update it
/// together with the C header.
const int _plateInkNameOffset = 12;

/// Capacity of `PPPlateInfo.ink_name` in bytes.
const int _plateInkNameCapacity = 64;

/// Reads the NUL-terminated UTF-8 name out of a filled `PPPlateInfo`.
String _readPlateInkName(ffi.Pointer<PPPlateInfo> info) {
  final bytes = info
      .cast<ffi.Uint8>()
      .asTypedList(_plateInkNameOffset + _plateInkNameCapacity)
      .sublist(
          _plateInkNameOffset, _plateInkNameOffset + _plateInkNameCapacity);
  final terminator = bytes.indexOf(0);
  final visible = terminator < 0 ? bytes : bytes.sublist(0, terminator);
  return utf8.decode(visible, allowMalformed: true);
}

/// Maps a native PPPlateKind value onto the public Dart enum.
PrepressInkKind _toInkKind(int value) {
  if (value == PPPlateKind.PP_PLATE_KIND_PROCESS.value) {
    return PrepressInkKind.process;
  }
  if (value == PPPlateKind.PP_PLATE_KIND_SPOT.value) {
    return PrepressInkKind.spot;
  }
  throw PrepressCoreException(
    'pp_project_plate_info',
    PrepressStatus.internal,
    'Unknown PPPlateKind value $value.',
  );
}

/// Maps the public optimizer mode onto the native enum.
PPPlateOptimizeMode _toNativeOptimizeMode(PrepressOptimizeMode mode) {
  return switch (mode) {
    PrepressOptimizeMode.nearest =>
      PPPlateOptimizeMode.PP_PLATE_OPTIMIZE_NEAREST,
    PrepressOptimizeMode.targetCount =>
      PPPlateOptimizeMode.PP_PLATE_OPTIMIZE_TARGET_COUNT,
    PrepressOptimizeMode.closePairs =>
      PPPlateOptimizeMode.PP_PLATE_OPTIMIZE_CLOSE_PAIRS,
  };
}

/// In-process bridge to the PrepressCore C ABI (v2).
///
/// Covers the W1 lifecycle, the W2 image import/proxy, and the W9b plate
/// separation ABI. Mask editing and PDF export are added by their work packages;
/// until then the corresponding C stubs return PP_ERR_NOT_IMPLEMENTED.
final class PrepressCore {
  PrepressCore._(this._bindings, this.libraryPath);

  /// ABI version this Dart layer was written against.
  static const int expectedAbiVersion = 2;

  /// Environment variable that overrides DLL discovery.
  static const String libraryPathEnvironmentVariable = 'VD_PREPRESS_CORE_DLL';

  final PrepressCoreBindings _bindings;

  /// Absolute path of the loaded native library.
  final String libraryPath;

  /// Loads the library and verifies that the ABI version matches.
  ///
  /// Throws [PrepressCoreLoadException] if the DLL is missing or unreadable,
  /// and [PrepressCoreException] on an ABI mismatch.
  static PrepressCore open({String? libraryPath}) {
    final resolved = libraryPath ?? _resolveLibraryPath();
    final ffi.DynamicLibrary library;
    try {
      library = ffi.DynamicLibrary.open(resolved);
    } on Object catch (error) {
      throw PrepressCoreLoadException(
        'Failed to open $resolved ($error).',
        <String>[resolved],
      );
    }

    final bindings = PrepressCoreBindings(library);
    final abiVersion = bindings.pp_abi_version();
    if (abiVersion != expectedAbiVersion) {
      throw PrepressCoreException(
        'pp_abi_version',
        PrepressStatus.abiMismatch,
        'Expected ABI v$expectedAbiVersion but $resolved reports v$abiVersion. '
            'Rebuild the native core with tool/build_native.ps1.',
      );
    }

    return PrepressCore._(bindings, resolved);
  }

  /// Cancels a job whose handle was published by a worker isolate.
  ///
  /// The handle is a raw native address, not a Dart object, so this can be
  /// called from the main isolate while another isolate is blocked inside
  /// `pp_project_separate`. It returns false when [jobAddress] is 0.
  bool cancelJobAtAddress(int jobAddress) {
    if (jobAddress == 0) {
      return false;
    }
    final status =
        _bindings.pp_job_cancel(ffi.Pointer<PPJob_T>.fromAddress(jobAddress));
    if (status != PPStatus.PP_OK) {
      throw _failure('pp_job_cancel', status.value);
    }
    return true;
  }

  /// ABI version reported by the loaded DLL.
  int get abiVersion => _bindings.pp_abi_version();

  /// Human-readable core version, e.g. `0.1.0-dev.0`.
  String get versionString => _readString(_bindings.pp_version_string());

  /// Last error recorded on this thread by the native core.
  String get lastError => _readString(_bindings.pp_last_error());

  /// Creates a native engine.
  ///
  /// [maxThreads] must be >= 1; the M1 baseline uses logical cores - 1 (3 on
  /// the reference i5-6300U). [ramBudgetBytes] must be >= 256 MiB.
  PrepressEngine createEngine({
    required int maxThreads,
    required int ramBudgetBytes,
  }) {
    final out = calloc<PPEngineHandle>();
    try {
      final status =
          _bindings.pp_engine_create(maxThreads, ramBudgetBytes, out);
      if (status != PPStatus.PP_OK) {
        throw _failure('pp_engine_create', status.value);
      }
      final handle = out.value;
      if (handle == ffi.nullptr) {
        throw PrepressCoreException(
          'pp_engine_create',
          PrepressStatus.internal,
          'The native core returned PP_OK with a null engine handle.',
        );
      }
      return PrepressEngine._(this, handle);
    } finally {
      calloc.free(out);
    }
  }

  PrepressCoreException _failure(String operation, int status) =>
      PrepressCoreException(operation, status, lastError);

  static String _readString(ffi.Pointer<ffi.Char> pointer) =>
      pointer == ffi.nullptr ? '' : pointer.cast<Utf8>().toDartString();

  static String _resolveLibraryPath() {
    final override = Platform.environment[libraryPathEnvironmentVariable];
    if (override != null && override.isNotEmpty) {
      if (!File(override).existsSync()) {
        throw PrepressCoreLoadException(
          '$libraryPathEnvironmentVariable points to a missing file.',
          <String>[override],
        );
      }
      return override;
    }

    final fileName = Platform.isWindows
        ? 'prepress_core.dll'
        : Platform.isMacOS
            ? 'libprepress_core.dylib'
            : 'libprepress_core.so';

    final root = Directory.current.path;
    final executableDir = File(Platform.resolvedExecutable).parent.path;
    final candidates = <String>[
      p.join(executableDir, fileName),
      p.join(root, fileName),
      p.join(
          root, 'native', 'prepress_core', 'build', 'bin', 'Release', fileName),
      p.join(
          root, 'native', 'prepress_core', 'build', 'bin', 'Debug', fileName),
      p.join(root, 'native', 'prepress_core', 'build', 'bin', fileName),
      p.join(root, 'build', 'windows', 'x64', 'runner', 'Release', fileName),
      p.join(root, 'build', 'windows', 'x64', 'runner', 'Debug', fileName),
    ];

    for (final candidate in candidates) {
      if (File(candidate).existsSync()) {
        return candidate;
      }
    }

    throw PrepressCoreLoadException(
      'Could not find $fileName. Build the native core first '
      '(tool/build_native.ps1) or set $libraryPathEnvironmentVariable.',
      candidates,
    );
  }
}

/// Metadata for the decoded source image held by a project.
final class PrepressImageInfo {
  const PrepressImageInfo({
    required this.width,
    required this.height,
    required this.sourceChannels,
    required this.bitDepth,
    required this.hasAlpha,
    required this.pixelBytes,
  });

  final int width;
  final int height;

  /// Channels in the source file (1..4).
  final int sourceChannels;

  /// 8 or 16.
  final int bitDepth;

  /// Whether the source carries an alpha channel.
  final bool hasAlpha;

  /// Size of the decoded straight-alpha RGBA buffer in bytes.
  final int pixelBytes;

  @override
  String toString() => 'PrepressImageInfo(${width}x$height, '
      'channels: $sourceChannels, bitDepth: $bitDepth, alpha: $hasAlpha)';
}

/// RGBA8 preview of the imported image, copied into Dart memory.
final class PrepressProxy {
  const PrepressProxy({
    required this.width,
    required this.height,
    required this.rgbaBytes,
  });

  final int width;
  final int height;

  /// Tightly packed straight-alpha RGBA8 pixels (`width * height * 4` bytes).
  final Uint8List rgbaBytes;
}

/// How a plate is produced (mirrors PPPlateKind).
enum PrepressInkKind {
  /// A process ink (CMYK); not produced by the M1 separator yet.
  process,

  /// A spot ink separated from the source artwork.
  spot,
}

/// Metadata for one separated plate.
///
/// The plate keeps the canonical `Ink = 255` mask inside the core; the only
/// flip to film polarity (`Ink = 0`) happens in the PDF writer. [inkRgb] is a
/// display colour for swatches and proxies, never film data.
final class PrepressPlateInfo {
  const PrepressPlateInfo({
    required this.plateId,
    required this.inkName,
    required this.inkKind,
    required this.inkRgb,
    required this.enabled,
    required this.lpi,
    required this.angleDeg,
    required this.dotShape,
    required this.coveragePermille,
  });

  /// 0-based index, valid until the next separation or import.
  final int plateId;

  /// Display name, `Spot N` until renaming lands.
  final String inkName;

  final PrepressInkKind inkKind;

  /// `0x00RRGGBB` display colour.
  final int inkRgb;

  /// 1 = printed, 0 = skipped on export.
  final bool enabled;

  /// Halftone frequency in lines/inch; 0 means unset.
  final double lpi;

  /// Screen angle in degrees, `0 <= angle < 360`.
  final double angleDeg;

  /// Halftone dot shape id; 0 = default (rendering arrives in M2).
  final int dotShape;

  /// Ink coverage, 0..1000 permille.
  final int coveragePermille;

  /// Coverage as a 0..1 fraction.
  double get coverage => coveragePermille / 1000.0;

  /// `#RRGGBB` for UI swatches.
  String get inkHex =>
      '#${inkRgb.toRadixString(16).padLeft(6, '0').toUpperCase()}';

  @override
  String toString() => 'PrepressPlateInfo($plateId, "$inkName", '
      '${inkKind.name}, $inkHex, lpi: $lpi, angle: $angleDeg, '
      'coverage: $coveragePermille‰)';
}

/// Editable per-plate metadata; changing it does not re-run separation.
final class PrepressPlateOptions {
  const PrepressPlateOptions({
    this.enabled = true,
    this.lpi = 0,
    this.angleDeg = 0,
    this.dotShape = 0,
  });

  /// 1 = printed, 0 = skipped on export.
  final bool enabled;

  /// 0 (unset) or 10..300 lines/inch.
  final double lpi;

  /// `0 <= angle < 360`.
  final double angleDeg;

  /// Halftone dot shape id (rendering arrives in M2).
  final int dotShape;
}

/// Screen-Count Optimizer strategy (mirrors PPPlateOptimizeMode).
enum PrepressOptimizeMode {
  /// Merge at most one pair, and only when it is within the threshold.
  nearest,

  /// Merge the closest pair repeatedly until this many plates remain.
  targetCount,

  /// Merge every pair within the threshold, closest first.
  closePairs,
}

/// Options for [PrepressProject.optimize].
final class PrepressOptimizeOptions {
  const PrepressOptimizeOptions({
    this.mode = PrepressOptimizeMode.closePairs,
    this.targetCount = 0,
    this.maxDeltaE = 6.0,
  });

  final PrepressOptimizeMode mode;

  /// Final plate count for [PrepressOptimizeMode.targetCount]; ignored else.
  final int targetCount;

  /// CIEDE2000 threshold; must be finite and greater than zero.
  final double maxDeltaE;
}

/// One suggested Screen Optimizer merge.
///
/// [mergePlateId] is absorbed into [keepPlateId]; the kept plate keeps its
/// name and screen options. Ids refer to the plate list at the time
/// [PrepressProject.optimize] ran.
final class PrepressMergeSuggestion {
  const PrepressMergeSuggestion({
    required this.keepPlateId,
    required this.mergePlateId,
    required this.deltaE,
    required this.mergedCoveragePermille,
  });

  final int keepPlateId;
  final int mergePlateId;

  /// CIEDE2000 distance between the two representative inks.
  final double deltaE;

  /// Estimated union coverage after the merge, 0..1000 permille.
  final int mergedCoveragePermille;

  /// Coverage after the merge as a 0..1 fraction.
  double get mergedCoverage => mergedCoveragePermille / 1000.0;

  @override
  String toString() => 'PrepressMergeSuggestion($keepPlateId <- '
      '$mergePlateId, dE: ${deltaE.toStringAsFixed(2)}, '
      'coverage: $mergedCoveragePermille‰)';
}

/// Film polarity of the exported PDF (mirrors `pp::FilmPolarity`).
///
/// The canonical masks stay `Ink = 255`; only the native PDF writer flips
/// them, so this value never reaches separation or mask editing.
enum PrepressFilmPolarity {
  /// Ink blocks UV: the writer emits `BlackIs1 = false`.
  positive,

  /// Inverted film: the writer emits `BlackIs1 = true`.
  negative,
}

/// Registration mark shape (mirrors `pp::MarkStyle`).
enum PrepressMarkStyle {
  /// Plain crosshair at each corner.
  cross,

  /// Ring at each corner.
  circle,

  /// Ring with crosshair through it.
  crossedCircle,
}

/// How the artwork is placed inside the printable area of the film page.
enum PrepressPlacement {
  /// Aspect-preserving fit centred in the printable area (default).
  fit,

  /// Physical 1:1 size from [PrepressExportSpec.sourceDpi].
  actualSize,
}

/// Flat export spec for [PrepressProject.exportPdf].
///
/// Encoded to JSON with the native `spec_json` keys (RESEARCH-002 D-01).
/// Every field is optional on the native side; this class always sends the
/// page geometry and lets the core apply its defaults for the rest.
final class PrepressExportSpec {
  const PrepressExportSpec({
    required this.pageWidthMm,
    required this.pageHeightMm,
    this.dpi = 300,
    this.marginMm = 10,
    this.registrationMarks = true,
    this.markStyle = PrepressMarkStyle.cross,
    this.polarity = PrepressFilmPolarity.positive,
    this.jobId = '',
    this.placement = PrepressPlacement.fit,
    this.sourceDpi,
    this.targetWidthMm,
    this.targetHeightMm,
  });

  /// Film sheet width in millimetres, must be in (0, 2000].
  final double pageWidthMm;

  /// Film sheet height in millimetres, must be in (0, 2000].
  final double pageHeightMm;

  /// Output resolution, integer in [72, 1200].
  final int dpi;

  /// Uniform safe margin in millimetres; marks live inside it.
  final double marginMm;

  final bool registrationMarks;

  final PrepressMarkStyle markStyle;

  final PrepressFilmPolarity polarity;

  /// Job label printed in the film header; empty falls back to the source
  /// file stem inside the core.
  final String jobId;

  final PrepressPlacement placement;

  /// Pixels per inch of the source masks for [PrepressPlacement.actualSize];
  /// null falls back to [dpi].
  final int? sourceDpi;

  /// Target ink width in millimetres (C5 dimension contract); when set, the
  /// core scales uniformly so the ink bounding box hits it exactly and the
  /// placement modes are overridden. Null = no width target.
  final double? targetWidthMm;

  /// Target ink height in millimetres (C5); mutually exclusive with
  /// [targetWidthMm]. Null = no height target.
  final double? targetHeightMm;

  /// Native `spec_json` payload (flat object, string enums).
  Map<String, Object?> toJson() {
    if (targetWidthMm != null && targetHeightMm != null) {
      throw ArgumentError(
        'Specify only one of targetWidthMm or targetHeightMm.',
      );
    }
    return <String, Object?>{
      'page_width_mm': pageWidthMm,
      'page_height_mm': pageHeightMm,
      'dpi': dpi,
      'margin_mm': marginMm,
      'registration_marks': registrationMarks,
      'mark_style': switch (markStyle) {
        PrepressMarkStyle.cross => 'cross',
        PrepressMarkStyle.circle => 'circle',
        PrepressMarkStyle.crossedCircle => 'crossed_circle',
      },
      'polarity': polarity == PrepressFilmPolarity.negative
          ? 'negative'
          : 'positive',
      if (jobId.isNotEmpty) 'job_id': jobId,
      'placement':
          placement == PrepressPlacement.actualSize ? 'actual_size' : 'fit',
      if (sourceDpi != null) 'source_dpi': sourceDpi,
      if (targetWidthMm != null) 'target_width_mm': targetWidthMm,
      if (targetHeightMm != null) 'target_height_mm': targetHeightMm,
    };
  }

  @override
  String toString() => 'PrepressExportSpec(${pageWidthMm}x$pageHeightMm mm, '
      'dpi: $dpi, margin: $marginMm, marks: $registrationMarks, '
      'polarity: ${polarity.name}, placement: ${placement.name})';
}

/// Owns a `PPEngineHandle`.
///
/// Destroy every project created from this engine before calling [dispose].
final class PrepressEngine {
  PrepressEngine._(this._core, this._handle);

  final PrepressCore _core;
  PPEngineHandle _handle;
  bool _disposed = false;

  bool get isDisposed => _disposed;

  /// Creates an empty project owned by this engine.
  PrepressProject createProject() {
    if (_disposed) {
      throw StateError('Cannot create a project on a disposed engine.');
    }

    final out = calloc<PPProjectHandle>();
    try {
      final status = _core._bindings.pp_project_create(_handle, out);
      if (status != PPStatus.PP_OK) {
        throw _core._failure('pp_project_create', status.value);
      }
      final handle = out.value;
      if (handle == ffi.nullptr) {
        throw PrepressCoreException(
          'pp_project_create',
          PrepressStatus.internal,
          'The native core returned PP_OK with a null project handle.',
        );
      }
      return PrepressProject._(_core, handle);
    } finally {
      calloc.free(out);
    }
  }

  /// Releases the native engine. Calling this twice is a programming error.
  void dispose() {
    if (_disposed) {
      throw StateError('PrepressEngine.dispose() was called twice.');
    }
    _core._bindings.pp_engine_destroy(_handle);
    _handle = ffi.nullptr;
    _disposed = true;
  }
}

/// Owns a `PPProjectHandle`.
final class PrepressProject {
  PrepressProject._(this._core, this._handle);

  final PrepressCore _core;
  PPProjectHandle _handle;
  bool _disposed = false;

  bool get isDisposed => _disposed;

  /// Decodes a PNG/JPEG/TIFF/BMP file into the project and builds the proxy.
  ///
  /// W2 runs synchronously on the calling isolate; cancellation is available
  /// through the native job handle for future asynchronous work packages.
  /// Returns the decoded source metadata.
  ///
  /// [progress] is optional and follows the same threading rules as
  /// [separate].
  PrepressImageInfo importImage(
    String pathUtf8, {
    PrepressProgressFn? progress,
  }) {
    _ensureAlive();

    final pathPointer = pathUtf8.toNativeUtf8();
    final outJob = calloc<PPJobHandle>();
    try {
      final status = _core._bindings.pp_project_import(
        _handle,
        pathPointer.cast<ffi.Char>(),
        progress ?? ffi.nullptr,
        ffi.nullptr,
        outJob,
      );
      if (status != PPStatus.PP_OK) {
        throw _core._failure('pp_project_import', status.value);
      }
    } finally {
      calloc.free(outJob);
      malloc.free(pathPointer);
    }

    return imageInfo;
  }

  /// Reads the decoded source metadata from the native project.
  PrepressImageInfo get imageInfo {
    _ensureAlive();

    final out = calloc<PPImageInfo>();
    try {
      out.ref.struct_size = ffi.sizeOf<PPImageInfo>();
      out.ref.abi_version = PrepressCore.expectedAbiVersion;
      final status = _core._bindings.pp_project_image_info(_handle, out);
      if (status != PPStatus.PP_OK) {
        throw _core._failure('pp_project_image_info', status.value);
      }
      final info = out.ref;
      return PrepressImageInfo(
        width: info.width,
        height: info.height,
        sourceChannels: info.source_channels,
        bitDepth: info.bit_depth,
        hasAlpha: info.has_alpha != 0,
        pixelBytes: info.pixel_bytes,
      );
    } finally {
      calloc.free(out);
    }
  }

  /// Copies the RGBA8 proxy out of native memory.
  PrepressProxy readProxy() {
    _ensureAlive();

    final outBuffer = calloc<PPPixelBufferHandle>();
    try {
      final status = _core._bindings.pp_project_get_proxy(_handle, outBuffer);
      if (status != PPStatus.PP_OK) {
        throw _core._failure('pp_project_get_proxy', status.value);
      }
      return _copyBuffer(outBuffer.value, 'pp_project_get_proxy');
    } finally {
      calloc.free(outBuffer);
    }
  }

  /// Runs deterministic separation and returns the new plate list.
  ///
  /// The old plates are replaced on success. [paramsJson] is reserved in ABI
  /// v2: only `''` or `'{}'` are accepted; anything else throws.
  ///
  /// [progress] may be invoked from a native worker thread, so a
  /// `NativeCallable.listener` is required when the caller needs UI updates.
  /// [outJobSlot] lets another isolate cancel the job: native writes the job
  /// handle into that slot as soon as work starts. The caller owns the slot and
  /// must keep it alive for the whole call.
  List<PrepressPlateInfo> separate({
    String paramsJson = '{}',
    PrepressProgressFn? progress,
    ffi.Pointer<PrepressJobHandle>? outJobSlot,
  }) {
    _ensureAlive();

    final params = paramsJson.toNativeUtf8();
    final ownSlot = outJobSlot == null ? calloc<PrepressJobHandle>() : null;
    final slot = outJobSlot ?? ownSlot!;
    try {
      if (outJobSlot == null) {
        slot.value = ffi.nullptr;
      }
      final status = _core._bindings.pp_project_separate(
        _handle,
        params.cast<ffi.Char>(),
        progress ?? ffi.nullptr,
        ffi.nullptr,
        slot,
      );
      if (status != PPStatus.PP_OK) {
        throw _core._failure('pp_project_separate', status.value);
      }
    } finally {
      if (ownSlot != null) {
        calloc.free(ownSlot);
      }
      malloc.free(params);
    }
    return plates;
  }

  /// Writes one film PDF with one 1-bit DeviceGray page per enabled plate.
  ///
  /// [spec] is encoded as the flat `spec_json` object documented in
  /// `prepress_c_api.h`. Throws [PrepressCoreException] when the project has
  /// no plates, no enabled plate, or the spec is out of range.
  ///
  /// [progress] may be invoked from a native worker thread, so a
  /// `NativeCallable.listener` is required when the caller needs UI updates.
  /// [outJobSlot] lets another isolate cancel the job: native writes the job
  /// handle into that slot as soon as work starts. The caller owns the slot
  /// and must keep it alive for the whole call.
  void exportPdf(
    String outPdfPath, {
    required PrepressExportSpec spec,
    PrepressProgressFn? progress,
    ffi.Pointer<PrepressJobHandle>? outJobSlot,
  }) {
    _ensureAlive();

    final outPath = outPdfPath.toNativeUtf8();
    final specJson = jsonEncode(spec.toJson()).toNativeUtf8();
    final ownSlot = outJobSlot == null ? calloc<PrepressJobHandle>() : null;
    final slot = outJobSlot ?? ownSlot!;
    try {
      if (outJobSlot == null) {
        slot.value = ffi.nullptr;
      }
      final status = _core._bindings.pp_project_export_pdf(
        _handle,
        outPath.cast<ffi.Char>(),
        specJson.cast<ffi.Char>(),
        progress ?? ffi.nullptr,
        ffi.nullptr,
        slot,
      );
      if (status != PPStatus.PP_OK) {
        throw _core._failure('pp_project_export_pdf', status.value);
      }
    } finally {
      if (ownSlot != null) {
        calloc.free(ownSlot);
      }
      malloc.free(outPath);
      malloc.free(specJson);
    }
  }

  /// Lowercase hex FNV-1a hash of [plateId]'s composite mask.
  ///
  /// The before/after witness for command undo: equal hashes mean the mask
  /// is bit-identical. Throws [PrepressCoreException] for an unknown plate.
  String maskHash(int plateId) {
    _ensureAlive();

    final out = calloc<ffi.Char>(256);
    try {
      final status = _core._bindings.pp_project_mask_hash(
        _handle,
        plateId,
        out,
        256,
      );
      if (status != PPStatus.PP_OK) {
        throw _core._failure('pp_project_mask_hash', status.value);
      }
      return out.cast<Utf8>().toDartString();
    } finally {
      calloc.free(out);
    }
  }

  /// Executes one typed command (C1 slice) and returns its result map.
  ///
  /// Currently supported: `set_plate_enabled` with `plate_id` and a boolean
  /// `enabled`. The core records the inverse command for [commandUndo].
  /// Throws [PrepressCoreException] for unknown commands or bad values.
  Map<String, Object?> executeCommand(Map<String, Object?> command) {
    _ensureAlive();

    final commandJson = jsonEncode(command).toNativeUtf8();
    final out = calloc<ffi.Char>(512);
    try {
      final status = _core._bindings.pp_project_execute_command(
        _handle,
        commandJson.cast<ffi.Char>(),
        out,
        512,
      );
      if (status != PPStatus.PP_OK) {
        throw _core._failure('pp_project_execute_command', status.value);
      }
      return _decodeCommandResult(out);
    } finally {
      calloc.free(out);
      malloc.free(commandJson);
    }
  }

  /// Undoes the most recent recorded command and returns its result map.
  ///
  /// Throws [PrepressCoreException] when the undo history is empty.
  Map<String, Object?> commandUndo() {
    _ensureAlive();

    final out = calloc<ffi.Char>(512);
    try {
      final status = _core._bindings.pp_project_command_undo(
        _handle,
        out,
        512,
      );
      if (status != PPStatus.PP_OK) {
        throw _core._failure('pp_project_command_undo', status.value);
      }
      return _decodeCommandResult(out);
    } finally {
      calloc.free(out);
    }
  }

  Map<String, Object?> _decodeCommandResult(ffi.Pointer<ffi.Char> buffer) {
    final text = buffer.cast<Utf8>().toDartString();
    final decoded = jsonDecode(text);
    if (decoded is Map<String, dynamic>) {
      return decoded.cast<String, Object?>();
    }
    throw StateError('Command result is not a JSON object: $text');
  }

  /// Applies one brush stroke to [plateId]'s delta layer.
  ///
  /// [xyPoints] are flat full-resolution mask coordinates (x, y pairs);
  /// [radiusPx] is in mask pixels. Throws [PrepressCoreException] for an
  /// unknown plate or mode.
  void applyStroke(
    int plateId,
    List<double> xyPoints,
    double radiusPx, {
    required bool erase,
  }) {
    _ensureAlive();
    if (xyPoints.isEmpty || xyPoints.length.isOdd) {
      throw ArgumentError.value(
        xyPoints.length,
        'xyPoints',
        'must hold a non-empty even number of coordinates',
      );
    }
    final points = malloc<ffi.Float>(xyPoints.length);
    try {
      for (var i = 0; i < xyPoints.length; i++) {
        points[i] = xyPoints[i];
      }
      final status = _core._bindings.pp_plate_apply_stroke(
        _handle,
        plateId,
        points,
        xyPoints.length ~/ 2,
        radiusPx,
        erase ? 1 : 0,
      );
      if (status != PPStatus.PP_OK) {
        throw _core._failure('pp_plate_apply_stroke', status.value);
      }
    } finally {
      malloc.free(points);
    }
  }

  /// Undoes the latest brush stroke on [plateId]; true when one was undone.
  bool plateUndo(int plateId) {
    _ensureAlive();
    final out = calloc<ffi.Uint32>();
    try {
      final status = _core._bindings.pp_project_plate_undo(
        _handle,
        plateId,
        out,
      );
      if (status != PPStatus.PP_OK) {
        throw _core._failure('pp_project_plate_undo', status.value);
      }
      return out.value != 0;
    } finally {
      calloc.free(out);
    }
  }

  /// Redoes the latest undone stroke on [plateId].
  bool plateRedo(int plateId) {
    _ensureAlive();
    final out = calloc<ffi.Uint32>();
    try {
      final status = _core._bindings.pp_project_plate_redo(
        _handle,
        plateId,
        out,
      );
      if (status != PPStatus.PP_OK) {
        throw _core._failure('pp_project_plate_redo', status.value);
      }
      return out.value != 0;
    } finally {
      calloc.free(out);
    }
  }

  /// Whether [plateId] currently has undo/redo strokes available.
  ({bool canUndo, bool canRedo}) plateHistory(int plateId) {
    _ensureAlive();
    final canUndo = calloc<ffi.Uint32>();
    final canRedo = calloc<ffi.Uint32>();
    try {
      final status = _core._bindings.pp_project_plate_history(
        _handle,
        plateId,
        canUndo,
        canRedo,
      );
      if (status != PPStatus.PP_OK) {
        throw _core._failure('pp_project_plate_history', status.value);
      }
      return (canUndo: canUndo.value != 0, canRedo: canRedo.value != 0);
    } finally {
      calloc.free(canUndo);
      calloc.free(canRedo);
    }
  }

  /// Adds the gradient-connected region around full-resolution pixel
  /// ([x], [y]) to the user selection (keep-region). [edgeThreshold] is
  /// the max adjacent Lab step crossed by the flood (default 9).
  void selectionClick(double x, double y, {double edgeThreshold = 9}) {
    _ensureAlive();
    final status = _core._bindings.pp_project_selection_click(
      _handle,
      x,
      y,
      edgeThreshold,
    );
    if (status != PPStatus.PP_OK) {
      throw _core._failure('pp_project_selection_click', status.value);
    }
  }

  /// Replaces the user selection with the inclusive rectangle
  /// ([x0], [y0])..([x1], [y1]) in full-resolution pixels (clamped).
  void selectionRect(double x0, double y0, double x1, double y1) {
    _ensureAlive();
    final status = _core._bindings.pp_project_selection_rect(
      _handle,
      x0,
      y0,
      x1,
      y1,
    );
    if (status != PPStatus.PP_OK) {
      throw _core._failure('pp_project_selection_rect', status.value);
    }
  }

  /// Removes the user selection; the next separation sees the full image.
  void clearSelection() {
    _ensureAlive();
    final status = _core._bindings.pp_project_selection_clear(_handle);
    if (status != PPStatus.PP_OK) {
      throw _core._failure('pp_project_selection_clear', status.value);
    }
  }

  /// Number of plates produced by the last separation (0 before separating).
  int get plateCount {
    _ensureAlive();

    final out = calloc<ffi.Uint32>();
    try {
      final status = _core._bindings.pp_project_plate_count(_handle, out);
      if (status != PPStatus.PP_OK) {
        throw _core._failure('pp_project_plate_count', status.value);
      }
      return out.value;
    } finally {
      calloc.free(out);
    }
  }

  /// Metadata for every plate, ordered dark to light as separated.
  List<PrepressPlateInfo> get plates {
    _ensureAlive();

    final count = plateCount;
    return List<PrepressPlateInfo>.generate(
      count,
      plateInfo,
      growable: false,
    );
  }

  /// Metadata for a single plate.
  ///
  /// Throws [PrepressCoreException] when [plateId] is out of range.
  PrepressPlateInfo plateInfo(int plateId) {
    _ensureAlive();

    final out = calloc<PPPlateInfo>();
    try {
      out.ref.struct_size = ffi.sizeOf<PPPlateInfo>();
      out.ref.abi_version = PrepressCore.expectedAbiVersion;
      final status = _core._bindings.pp_project_plate_info(
        _handle,
        plateId,
        out,
      );
      if (status != PPStatus.PP_OK) {
        throw _core._failure('pp_project_plate_info', status.value);
      }

      final info = out.ref;
      return PrepressPlateInfo(
        plateId: info.plate_id,
        inkName: _readPlateInkName(out),
        inkKind: _toInkKind(info.ink_kind),
        inkRgb: info.ink_rgb,
        enabled: info.enabled != 0,
        lpi: info.lpi,
        angleDeg: info.angle_deg,
        dotShape: info.dot_shape,
        coveragePermille: info.coverage_permille,
      );
    } finally {
      calloc.free(out);
    }
  }

  /// Updates enable/LPI/angle/dot-shape metadata without re-separating.
  ///
  /// Throws [PrepressCoreException] for an out-of-range [plateId] or an
  /// invalid option value (LPI outside 0/10..300, angle outside `[0, 360)`).
  void setPlateOptions(int plateId, PrepressPlateOptions options) {
    _ensureAlive();

    final out = calloc<PPPlateOptions>();
    try {
      out.ref
        ..struct_size = ffi.sizeOf<PPPlateOptions>()
        ..abi_version = PrepressCore.expectedAbiVersion
        ..enabled = options.enabled ? 1 : 0
        ..lpi = options.lpi
        ..angle_deg = options.angleDeg
        ..dot_shape = options.dotShape;
      final status = _core._bindings.pp_project_plate_set_options(
        _handle,
        plateId,
        out,
      );
      if (status != PPStatus.PP_OK) {
        throw _core._failure('pp_project_plate_set_options', status.value);
      }
    } finally {
      calloc.free(out);
    }
  }

  /// Copies a display-only RGBA8 proxy of one plate (max 1500 px per side).
  ///
  /// Ink is blended with white using the plate's ink colour; the stored
  /// `Ink = 255` mask is not modified.
  PrepressProxy readPlateProxy(int plateId) {
    _ensureAlive();

    final outBuffer = calloc<PPPixelBufferHandle>();
    try {
      final status =
          _core._bindings.pp_project_plate_proxy(_handle, plateId, outBuffer);
      if (status != PPStatus.PP_OK) {
        throw _core._failure('pp_project_plate_proxy', status.value);
      }
      return _copyBuffer(outBuffer.value, 'pp_project_plate_proxy');
    } finally {
      calloc.free(outBuffer);
    }
  }

  /// Runs the Screen Optimizer and returns the suggested merge plan.
  ///
  /// No mask is touched: this only compares representative Lab inks and
  /// coverage. The returned list replaces any previous suggestions and is
  /// cleared by import, separation, merge, split and enable changes. Throws
  /// [PrepressCoreException] when the project has no plates or the options are
  /// invalid.
  ///
  /// [progress] and [outJobSlot] follow the same threading rules as
  /// [separate]; use a `NativeCallable.listener` for UI progress.
  List<PrepressMergeSuggestion> optimize({
    PrepressOptimizeOptions options = const PrepressOptimizeOptions(),
    PrepressProgressFn? progress,
    ffi.Pointer<PrepressJobHandle>? outJobSlot,
  }) {
    _ensureAlive();

    final nativeOptions = calloc<PPPlateOptimizeOptions>();
    final ownSlot = outJobSlot == null ? calloc<PrepressJobHandle>() : null;
    final slot = outJobSlot ?? ownSlot!;
    try {
      if (outJobSlot == null) {
        slot.value = ffi.nullptr;
      }
      nativeOptions.ref
        ..struct_size = ffi.sizeOf<PPPlateOptimizeOptions>()
        ..abi_version = PrepressCore.expectedAbiVersion
        ..mode = _toNativeOptimizeMode(options.mode).value
        ..target_count = options.targetCount
        ..max_delta_e = options.maxDeltaE;
      final status = _core._bindings.pp_project_plate_optimize(
        _handle,
        nativeOptions,
        progress ?? ffi.nullptr,
        ffi.nullptr,
        slot,
      );
      if (status != PPStatus.PP_OK) {
        throw _core._failure('pp_project_plate_optimize', status.value);
      }
    } finally {
      if (ownSlot != null) {
        calloc.free(ownSlot);
      }
      calloc.free(nativeOptions);
    }
    return suggestions;
  }

  /// Number of suggestions from the last successful [optimize] call.
  int get suggestionCount {
    _ensureAlive();

    final out = calloc<ffi.Uint32>();
    try {
      final status =
          _core._bindings.pp_project_plate_suggestion_count(_handle, out);
      if (status != PPStatus.PP_OK) {
        throw _core._failure('pp_project_plate_suggestion_count', status.value);
      }
      return out.value;
    } finally {
      calloc.free(out);
    }
  }

  /// The current Screen Optimizer suggestion list (empty when stale).
  List<PrepressMergeSuggestion> get suggestions {
    final count = suggestionCount;
    return List<PrepressMergeSuggestion>.generate(
      count,
      suggestionAt,
      growable: false,
    );
  }

  /// Reads one suggestion from the last successful [optimize] call.
  ///
  /// Throws [PrepressCoreException] when [index] is out of range.
  PrepressMergeSuggestion suggestionAt(int index) {
    _ensureAlive();

    final out = calloc<PPPlateMergeSuggestion>();
    try {
      out.ref
        ..struct_size = ffi.sizeOf<PPPlateMergeSuggestion>()
        ..abi_version = PrepressCore.expectedAbiVersion;
      final status = _core._bindings.pp_project_plate_suggestion(
        _handle,
        index,
        out,
      );
      if (status != PPStatus.PP_OK) {
        throw _core._failure('pp_project_plate_suggestion', status.value);
      }
      final suggestion = out.ref;
      return PrepressMergeSuggestion(
        keepPlateId: suggestion.keep_plate_id,
        mergePlateId: suggestion.merge_plate_id,
        deltaE: suggestion.delta_e,
        mergedCoveragePermille: suggestion.merged_coverage_permille,
      );
    } finally {
      calloc.free(out);
    }
  }

  /// Merges two plates: masks are OR-ed (`Ink = 255` wins) and the kept plate
  /// keeps its metadata. Later plate ids shift down by one.
  ///
  /// The merge can be undone with [splitPlate]; the last four merges are kept.
  void mergePlates(int keepPlateId, int mergePlateId) {
    _ensureAlive();

    final status = _core._bindings.pp_project_plate_merge(
      _handle,
      keepPlateId,
      mergePlateId,
    );
    if (status != PPStatus.PP_OK) {
      throw _core._failure('pp_project_plate_merge', status.value);
    }
  }

  /// Restores the most recent merge. [plateId] must be the current id of the
  /// plate that kept the merge.
  void splitPlate(int plateId) {
    _ensureAlive();

    final status = _core._bindings.pp_project_plate_split(_handle, plateId);
    if (status != PPStatus.PP_OK) {
      throw _core._failure('pp_project_plate_split', status.value);
    }
  }

  /// Number of merges that [splitPlate] can still undo (0..4).
  int get mergeHistoryCount {
    _ensureAlive();

    final out = calloc<ffi.Uint32>();
    try {
      final status =
          _core._bindings.pp_project_plate_merge_history_count(_handle, out);
      if (status != PPStatus.PP_OK) {
        throw _core._failure(
          'pp_project_plate_merge_history_count',
          status.value,
        );
      }
      return out.value;
    } finally {
      calloc.free(out);
    }
  }

  /// Reads `buffer` as RGBA8, releases it, and copies the pixels into Dart.
  PrepressProxy _copyBuffer(PPPixelBufferHandle buffer, String operation) {
    if (buffer == ffi.nullptr) {
      throw PrepressCoreException(
        operation,
        PrepressStatus.internal,
        'The native core returned PP_OK with a null buffer handle.',
      );
    }

    final view = calloc<PPBufferView>();
    try {
      view.ref.struct_size = ffi.sizeOf<PPBufferView>();
      view.ref.abi_version = PrepressCore.expectedAbiVersion;
      final viewStatus = _core._bindings.pp_buffer_get_view(buffer, view);
      if (viewStatus != PPStatus.PP_OK) {
        throw _core._failure('pp_buffer_get_view', viewStatus.value);
      }

      final bufferView = view.ref;
      if (bufferView.format != PPPixelFormat.PP_PIXEL_FORMAT_RGBA8.value) {
        throw PrepressCoreException(
          'pp_buffer_get_view',
          PrepressStatus.internal,
          'The proxy must be RGBA8 but the core reported '
              '${bufferView.format}.',
        );
      }

      final bytes = bufferView.data.asTypedList(bufferView.data_size);
      return PrepressProxy(
        width: bufferView.width,
        height: bufferView.height,
        rgbaBytes: Uint8List.fromList(bytes),
      );
    } finally {
      calloc.free(view);
      _core._bindings.pp_buffer_release(buffer);
    }
  }

  /// Releases the native project. Calling this twice is a programming error.
  void dispose() {
    if (_disposed) {
      throw StateError('PrepressProject.dispose() was called twice.');
    }
    _core._bindings.pp_project_destroy(_handle);
    _handle = ffi.nullptr;
    _disposed = true;
  }

  void _ensureAlive() {
    if (_disposed) {
      throw StateError('Cannot use a disposed PrepressProject.');
    }
  }
}
