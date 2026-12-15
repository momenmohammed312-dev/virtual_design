import 'dart:math' as math;

import 'package:flutter/foundation.dart';
import 'package:path/path.dart' as p;

import '../../job_setup/domain/job_setup.dart';

/// How the artwork is placed on the film page (RESEARCH-003 D-01).
enum ExportPlacement {
  /// Aspect-preserving fit inside the printable area (default).
  fit,

  /// Physical 1:1 size derived from [ExportRequest.sourceDpi].
  actualSize,
}

/// Which axis the C5 target size drives (DELEG-FEAT-001): exactly one.
enum TargetSizeAxis {
  /// Target ink width in millimetres.
  width,

  /// Target ink height in millimetres.
  height,
}

/// Registration mark shape on the film page.
enum ExportMarkStyle {
  cross,
  circle,
  crossedCircle,
}

/// One film-PDF export request, built by the notifier from the press
/// template (step 1) plus the step-3 overrides.
///
/// The page geometry always comes from `JobSetup` (single source of truth);
/// polarity and marks carry the step-3 overrides already resolved against
/// the template, so the data layer never needs to know about either state.
@immutable
final class ExportRequest {
  const ExportRequest({
    required this.outPath,
    required this.pageWidthMm,
    required this.pageHeightMm,
    required this.dpi,
    required this.marginMm,
    required this.registrationMarks,
    required this.markStyle,
    required this.polarity,
    required this.jobId,
    required this.placement,
    this.sourceDpi,
    this.targetWidthMm,
    this.targetHeightMm,
  });

  final String outPath;
  final double pageWidthMm;
  final double pageHeightMm;
  final int dpi;
  final double marginMm;
  final bool registrationMarks;
  final ExportMarkStyle markStyle;
  final FilmPolarity polarity;

  /// Film header label; empty falls back to the source stem in the core.
  final String jobId;

  final ExportPlacement placement;

  /// Source pixels per inch for [ExportPlacement.actualSize];
  /// null falls back to [dpi] in the core.
  final int? sourceDpi;

  /// Target ink width in millimetres (C5); null = placement-driven sizing.
  final double? targetWidthMm;

  /// Target ink height in millimetres (C5); mutually exclusive with
  /// [targetWidthMm]; null = width-driven or placement-driven sizing.
  final double? targetHeightMm;

  @override
  bool operator ==(Object other) {
    return identical(this, other) ||
        other is ExportRequest &&
            other.outPath == outPath &&
            other.pageWidthMm == pageWidthMm &&
            other.pageHeightMm == pageHeightMm &&
            other.dpi == dpi &&
            other.marginMm == marginMm &&
            other.registrationMarks == registrationMarks &&
            other.markStyle == markStyle &&
            other.polarity == polarity &&
            other.jobId == jobId &&
            other.placement == placement &&
            other.sourceDpi == sourceDpi &&
            other.targetWidthMm == targetWidthMm &&
            other.targetHeightMm == targetHeightMm;
  }

  @override
  int get hashCode => Object.hash(
        outPath,
        pageWidthMm,
        pageHeightMm,
        dpi,
        marginMm,
        registrationMarks,
        markStyle,
        polarity,
        jobId,
        placement,
        sourceDpi,
        targetWidthMm,
        targetHeightMm,
      );

  @override
  String toString() => 'ExportRequest($outPath, ${pageWidthMm}x$pageHeightMm mm, '
      'dpi: $dpi, margin: $marginMm, marks: $registrationMarks, '
      'polarity: ${polarity.name}, placement: ${placement.name}, '
      'sourceDpi: $sourceDpi)';
}

/// Progress reported by a running native film export.
@immutable
final class ExportProgress {
  const ExportProgress({
    required this.jobId,
    required this.progress,
    required this.stage,
  });

  final int jobId;

  /// 0..1 fraction.
  final double progress;

  /// Native stage id: 7 prepare, 8 write, 2 done.
  final int stage;

  /// 0..100 percentage, clamped.
  double get percent => progress.clamp(0.0, 1.0).toDouble() * 100.0;
}

/// Sanitizes [value] for use as (part of) a file name.
String sanitizeFileComponent(String value) {
  final cleaned =
      value.replaceAll(RegExp(r'[\\/:*?"<>|]'), '_').trim();
  return cleaned;
}

/// Suggested output file name for the film PDF (RESEARCH-003 D-02):
/// `<sanitized job name>_films.pdf`, falling back to the artwork stem.
String suggestedExportFileName({required String jobName, String? sourcePath}) {
  var base = sanitizeFileComponent(jobName);
  if (base.isEmpty && sourcePath != null && sourcePath.isNotEmpty) {
    base = sanitizeFileComponent(p.basenameWithoutExtension(sourcePath));
  }
  if (base.isEmpty) {
    base = 'films';
  }
  return '${base}_films.pdf';
}

/// How serious a low effective resolution is (DELEG-FEAT-001). The
/// thresholds are guidance only: export is never blocked by them.
enum EffectiveDpiSeverity {
  /// >= 150 DPI: comfortable for screen-print film.
  ok,

  /// 100..149 DPI: usable, edges will look soft.
  warning,

  /// < 100 DPI: very soft; fine detail will be lost.
  critical,
}

/// Effective resolution of the placed artwork.
@immutable
final class EffectiveDpiReport {
  const EffectiveDpiReport({required this.dpi, required this.severity});

  /// Effective dots per inch at the placed physical size.
  final double dpi;

  final EffectiveDpiSeverity severity;

  @override
  bool operator ==(Object other) =>
      identical(this, other) ||
      other is EffectiveDpiReport &&
          other.dpi == dpi &&
          other.severity == severity;

  @override
  int get hashCode => Object.hash(dpi, severity);
}

/// Computes the effective DPI of [sourceWidthPx]x[sourceHeightPx] artwork
/// placed at [placedWidthMm]x[placedHeightMm] (unclamped intended size).
///
/// Returns null for non-positive or non-finite inputs. The result is the
/// lower of the per-axis values, so a stretched axis cannot hide behind
/// the other one.
EffectiveDpiReport? computeEffectiveDpi({
  required int sourceWidthPx,
  required int sourceHeightPx,
  required double placedWidthMm,
  required double placedHeightMm,
}) {
  if (sourceWidthPx <= 0 ||
      sourceHeightPx <= 0 ||
      !placedWidthMm.isFinite ||
      !placedHeightMm.isFinite ||
      placedWidthMm <= 0 ||
      placedHeightMm <= 0) {
    return null;
  }
  final dpiX = sourceWidthPx / (placedWidthMm / 25.4);
  final dpiY = sourceHeightPx / (placedHeightMm / 25.4);
  final dpi = math.min(dpiX, dpiY);
  final severity = dpi < 100.0
      ? EffectiveDpiSeverity.critical
      : dpi < 150.0
          ? EffectiveDpiSeverity.warning
          : EffectiveDpiSeverity.ok;
  return EffectiveDpiReport(dpi: dpi, severity: severity);
}

/// The user cancelled the running export; no complete PDF was written.
final class ExportCancelled implements Exception {
  const ExportCancelled();

  @override
  String toString() => 'Export cancelled.';
}

/// Stable classification of an export failure; the UI maps it to localized
/// text. Mirrors the plate failure codes without coupling the two features.
enum ExportFailureCode {
  /// The ABI rejected an argument (bad spec range, empty path, no plates).
  invalidArgument,

  /// A native resource limit was exceeded.
  limitExceeded,

  /// The native allocator refused a request.
  outOfMemory,

  /// Any other native or Dart failure.
  internal,
}

/// A user-facing export failure. [details] holds the technical cause.
final class ExportFailure implements Exception {
  const ExportFailure(this.details, {this.code = ExportFailureCode.internal});

  final String details;

  /// Stable code; never a localized string, so callers can switch on it.
  final ExportFailureCode code;

  @override
  String toString() => details;
}
