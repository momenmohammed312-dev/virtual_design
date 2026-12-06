import 'dart:ffi' as ffi;
import 'dart:io';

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

/// In-process bridge to the PrepressCore C ABI (v2).
///
/// This class covers the W1 lifecycle only. Import, separation, mask editing,
/// and PDF export are added by their work packages (W2-W8); until then the C
/// stubs return PP_ERR_NOT_IMPLEMENTED.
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
      p.join(root, 'native', 'prepress_core', 'build', 'bin', 'Release',
          fileName),
      p.join(root, 'native', 'prepress_core', 'build', 'bin', 'Debug',
          fileName),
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

  /// Releases the native project. Calling this twice is a programming error.
  void dispose() {
    if (_disposed) {
      throw StateError('PrepressProject.dispose() was called twice.');
    }
    _core._bindings.pp_project_destroy(_handle);
    _handle = ffi.nullptr;
    _disposed = true;
  }
}
