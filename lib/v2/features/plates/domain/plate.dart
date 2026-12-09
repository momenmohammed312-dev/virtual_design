import 'package:flutter/foundation.dart';

/// How a plate is produced (mirrors PPPlateKind).
enum PlateKind {
  /// A process ink (CMYK); not produced by the M1 separator yet.
  process,

  /// A spot ink separated from the source artwork.
  spot,
}

/// Immutable metadata for one separated plate.
///
/// Mirrors `PrepressPlateInfo` without exposing FFI types to the UI. The mask
/// itself never leaves native memory; only [PlateProxy] pixels do, and those are
/// display-only.
@immutable
final class Plate {
  const Plate({
    required this.id,
    required this.name,
    required this.kind,
    required this.inkRgb,
    required this.enabled,
    required this.lpi,
    required this.angleDeg,
    required this.dotShape,
    required this.coveragePermille,
  });

  /// 0-based index, valid until the next separation.
  final int id;

  /// Display name, `Spot N` until renaming lands.
  final String name;

  final PlateKind kind;

  /// `0x00RRGGBB` display colour.
  final int inkRgb;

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

  /// `#RRGGBB` for swatches.
  String get inkHex =>
      '#${inkRgb.toRadixString(16).padLeft(6, '0').toUpperCase()}';

  Plate copyWith({
    bool? enabled,
    double? lpi,
    double? angleDeg,
    int? dotShape,
  }) {
    return Plate(
      id: id,
      name: name,
      kind: kind,
      inkRgb: inkRgb,
      enabled: enabled ?? this.enabled,
      lpi: lpi ?? this.lpi,
      angleDeg: angleDeg ?? this.angleDeg,
      dotShape: dotShape ?? this.dotShape,
      coveragePermille: coveragePermille,
    );
  }

  @override
  bool operator ==(Object other) {
    return identical(this, other) ||
        other is Plate &&
            other.id == id &&
            other.name == name &&
            other.kind == kind &&
            other.inkRgb == inkRgb &&
            other.enabled == enabled &&
            other.lpi == lpi &&
            other.angleDeg == angleDeg &&
            other.dotShape == dotShape &&
            other.coveragePermille == coveragePermille;
  }

  @override
  int get hashCode => Object.hash(
        id,
        name,
        kind,
        inkRgb,
        enabled,
        lpi,
        angleDeg,
        dotShape,
        coveragePermille,
      );

  @override
  String toString() => 'Plate($id, "$name", ${kind.name}, $inkHex, '
      'lpi: $lpi, angle: $angleDeg, coverage: $coveragePermille‰)';
}

/// Editable per-plate metadata; changing it does not re-run separation.
@immutable
final class PlateSettings {
  const PlateSettings({
    this.enabled = true,
    this.lpi = 0,
    this.angleDeg = 0,
    this.dotShape = 0,
  });

  final bool enabled;

  /// 0 (unset) or 10..300 lines/inch.
  final double lpi;

  /// `0 <= angle < 360`.
  final double angleDeg;

  final int dotShape;

  /// The ABI accepts 0 (unset) or 10..300.
  static bool isValidLpi(double value) =>
      value == 0 || (value >= 10 && value <= 300);

  /// The ABI accepts `[0, 360)`.
  static bool isValidAngle(double value) => value >= 0 && value < 360;

  @override
  bool operator ==(Object other) {
    return identical(this, other) ||
        other is PlateSettings &&
            other.enabled == enabled &&
            other.lpi == lpi &&
            other.angleDeg == angleDeg &&
            other.dotShape == dotShape;
  }

  @override
  int get hashCode => Object.hash(enabled, lpi, angleDeg, dotShape);
}

/// Screen-Count Optimizer strategy (mirrors PPPlateOptimizeMode).
enum PlateOptimizeMode {
  /// Merge at most one pair, and only when it is within the threshold.
  nearest,

  /// Merge the closest pair repeatedly until [PlateOptimizeOptions.targetCount]
  /// plates remain.
  targetCount,

  /// Merge every pair within the threshold, closest first.
  closePairs,
}

/// Options for [PlateRepository.optimize].
@immutable
final class PlateOptimizeOptions {
  const PlateOptimizeOptions({
    this.mode = PlateOptimizeMode.closePairs,
    this.targetCount = 0,
    this.maxDeltaE = 6.0,
  });

  final PlateOptimizeMode mode;

  /// Final plate count for [PlateOptimizeMode.targetCount]; ignored otherwise.
  final int targetCount;

  /// CIEDE2000 threshold; must be finite and greater than zero.
  final double maxDeltaE;

  @override
  bool operator ==(Object other) {
    return identical(this, other) ||
        other is PlateOptimizeOptions &&
            other.mode == mode &&
            other.targetCount == targetCount &&
            other.maxDeltaE == maxDeltaE;
  }

  @override
  int get hashCode => Object.hash(mode, targetCount, maxDeltaE);
}

/// One Screen Optimizer suggestion; ids refer to the plate list at the time
/// [PlateRepository.optimize] ran.
@immutable
final class PlateSuggestion {
  const PlateSuggestion({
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
  bool operator ==(Object other) {
    return identical(this, other) ||
        other is PlateSuggestion &&
            other.keepPlateId == keepPlateId &&
            other.mergePlateId == mergePlateId &&
            other.deltaE == deltaE &&
            other.mergedCoveragePermille == mergedCoveragePermille;
  }

  @override
  int get hashCode =>
      Object.hash(keepPlateId, mergePlateId, deltaE, mergedCoveragePermille);

  @override
  String toString() => 'PlateSuggestion($keepPlateId <- $mergePlateId, '
      'dE: ${deltaE.toStringAsFixed(2)}, coverage: $mergedCoveragePermille‰)';
}

/// Display-only RGBA8 preview of one plate, copied out of native memory.
@immutable
final class PlateProxy {
  const PlateProxy({
    required this.width,
    required this.height,
    required this.rgbaBytes,
  });

  final int width;
  final int height;

  /// Tightly packed straight-alpha RGBA8 pixels (`width * height * 4` bytes).
  final Uint8List rgbaBytes;

  @override
  bool operator ==(Object other) {
    return identical(this, other) ||
        other is PlateProxy &&
            other.width == width &&
            other.height == height &&
            identical(other.rgbaBytes, rgbaBytes);
  }

  @override
  int get hashCode => Object.hash(width, height, identityHashCode(rgbaBytes));
}

/// Progress reported by a running native separation.
@immutable
final class PlateProgress {
  const PlateProgress({
    required this.jobId,
    required this.progress,
    required this.stage,
  });

  final int jobId;

  /// 0..1 fraction.
  final double progress;

  /// Native stage id: 0 decode, 1 proxy, 2 done, 3 Lab, 4 cluster, 5 plates.
  final int stage;

  /// 0..100 percentage, clamped.
  double get percent => progress.clamp(0.0, 1.0).toDouble() * 100.0;
}

/// The user cancelled the running separation; no plates were produced.
final class PlateCancelled implements Exception {
  const PlateCancelled();

  @override
  String toString() => 'Separation cancelled.';
}

/// Stable classification of a plate failure; the UI maps it to localized text.
enum PlateFailureCode {
  /// More inks than `PP_MAX_PLATES` (32).
  limitExceeded,

  /// The ABI rejected an argument (reserved params, range, unknown plate).
  invalidArgument,

  /// The native allocator refused a request.
  outOfMemory,

  /// The source image could not be decoded.
  decodeFailed,

  /// The requested operation is not implemented yet (PDF export in M1).
  notImplemented,

  /// Any other native or Dart failure.
  internal,
}

/// A user-facing plate failure. [details] holds the technical cause.
final class PlateFailure implements Exception {
  const PlateFailure(this.details, {this.code = PlateFailureCode.internal});

  final String details;

  /// Stable code; never a localized string, so callers can switch on it.
  final PlateFailureCode code;

  @override
  String toString() => details;
}
