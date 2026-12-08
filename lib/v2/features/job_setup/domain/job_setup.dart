import 'dart:math' as math;

import 'package:flutter/foundation.dart';

/// Physical sheet presets available in the M1 press template.
///
/// Dimensions are portrait (short edge × long edge) in millimetres. Shop sizes
/// are named in centimetres because that is how print shops quote them.
enum PaperPreset {
  cm25x35,
  cm35x50,
  a4,
  a3,
  a3Plus,
  sra3,
  cm50x70,
  cm60x90,
  cm70x100,
  cm100x140,
  custom,
}

extension PaperPresetGeometry on PaperPreset {
  /// Preset width in millimetres, or null for [PaperPreset.custom].
  double? get defaultWidthMm => switch (this) {
        PaperPreset.cm25x35 => 250.0,
        PaperPreset.cm35x50 => 350.0,
        PaperPreset.a4 => 210.0,
        PaperPreset.a3 => 297.0,
        PaperPreset.a3Plus => 329.0,
        PaperPreset.sra3 => 320.0,
        PaperPreset.cm50x70 => 500.0,
        PaperPreset.cm60x90 => 600.0,
        PaperPreset.cm70x100 => 700.0,
        PaperPreset.cm100x140 => 1000.0,
        PaperPreset.custom => null,
      };

  /// Preset height in millimetres, or null for [PaperPreset.custom].
  double? get defaultHeightMm => switch (this) {
        PaperPreset.cm25x35 => 350.0,
        PaperPreset.cm35x50 => 500.0,
        PaperPreset.a4 => 297.0,
        PaperPreset.a3 => 420.0,
        PaperPreset.a3Plus => 483.0,
        PaperPreset.sra3 => 450.0,
        PaperPreset.cm50x70 => 700.0,
        PaperPreset.cm60x90 => 900.0,
        PaperPreset.cm70x100 => 1000.0,
        PaperPreset.cm100x140 => 1400.0,
        PaperPreset.custom => null,
      };
}

/// Film output polarity. The canonical mask stays Ink=255; only the PDF writer
/// flips it, so this value never reaches the separation or mask layers.
enum FilmPolarity { positive, negative }

/// Immutable press-template state for the first step of the M1 workflow.
///
/// Physical values are stored in millimetres and converted to whole output
/// pixels exactly once, at the boundary, using the same `mm * dpi / 25.4`
/// rule as PrepressCore.
@immutable
class JobSetup {
  const JobSetup({
    this.jobName = '',
    this.paper = PaperPreset.a3,
    this.customWidthMm = 500.0,
    this.customHeightMm = 700.0,
    this.customAspectLocked = false,
    this.dpi = 300,
    this.marginMm = 10.0,
    this.registrationMarks = true,
    this.polarity = FilmPolarity.positive,
  });

  /// Limits for a typed custom sheet, in millimetres.
  static const double minSheetMm = 100.0;
  static const double maxSheetMm = 2000.0;

  final String jobName;
  final PaperPreset paper;

  /// Used only when [paper] is [PaperPreset.custom].
  final double customWidthMm;
  final double customHeightMm;

  /// Keeps the custom sheet ratio when either dimension is edited, like the
  /// constrain-proportions lock in desktop design tools.
  final bool customAspectLocked;

  final int dpi;
  final double marginMm;
  final bool registrationMarks;
  final FilmPolarity polarity;

  bool get isCustomSize => paper == PaperPreset.custom;

  /// Active sheet width in millimetres, preset or custom.
  double get sheetWidthMm => paper.defaultWidthMm ?? customWidthMm;

  /// Active sheet height in millimetres, preset or custom.
  double get sheetHeightMm => paper.defaultHeightMm ?? customHeightMm;

  int get outputWidthPx => (sheetWidthMm * dpi / 25.4).round();

  int get outputHeightPx => (sheetHeightMm * dpi / 25.4).round();

  double get designWidthMm => math.max(0.0, sheetWidthMm - 2 * marginMm);

  double get designHeightMm => math.max(0.0, sheetHeightMm - 2 * marginMm);

  bool get hasJobName => jobName.trim().isNotEmpty;

  JobSetup copyWith({
    String? jobName,
    PaperPreset? paper,
    double? customWidthMm,
    double? customHeightMm,
    bool? customAspectLocked,
    int? dpi,
    double? marginMm,
    bool? registrationMarks,
    FilmPolarity? polarity,
  }) {
    return JobSetup(
      jobName: jobName ?? this.jobName,
      paper: paper ?? this.paper,
      customWidthMm: customWidthMm ?? this.customWidthMm,
      customHeightMm: customHeightMm ?? this.customHeightMm,
      customAspectLocked: customAspectLocked ?? this.customAspectLocked,
      dpi: dpi ?? this.dpi,
      marginMm: marginMm ?? this.marginMm,
      registrationMarks: registrationMarks ?? this.registrationMarks,
      polarity: polarity ?? this.polarity,
    );
  }

  @override
  bool operator ==(Object other) {
    return identical(this, other) ||
        other is JobSetup &&
            other.jobName == jobName &&
            other.paper == paper &&
            other.customWidthMm == customWidthMm &&
            other.customHeightMm == customHeightMm &&
            other.customAspectLocked == customAspectLocked &&
            other.dpi == dpi &&
            other.marginMm == marginMm &&
            other.registrationMarks == registrationMarks &&
            other.polarity == polarity;
  }

  @override
  int get hashCode => Object.hash(
        jobName,
        paper,
        customWidthMm,
        customHeightMm,
        customAspectLocked,
        dpi,
        marginMm,
        registrationMarks,
        polarity,
      );
}
