import 'package:flutter_riverpod/flutter_riverpod.dart';

import '../domain/job_setup.dart';

/// Single write path for the press template shown in step 1.
class JobSetupNotifier extends Notifier<JobSetup> {
  static const double maxMarginMm = 30.0;

  @override
  JobSetup build() => const JobSetup();

  void setJobName(String value) {
    state = state.copyWith(jobName: value);
  }

  void setPaper(PaperPreset value) {
    state = state.copyWith(paper: value);
  }

  void setCustomWidthMm(double value) {
    if (!_isSheetSize(value)) {
      return;
    }
    state = state.copyWith(
      paper: PaperPreset.custom,
      customWidthMm: value,
      customHeightMm: state.customAspectLocked
          ? _linkedDimension(value, state.customWidthMm, state.customHeightMm)
          : state.customHeightMm,
    );
  }

  void setCustomHeightMm(double value) {
    if (!_isSheetSize(value)) {
      return;
    }
    state = state.copyWith(
      paper: PaperPreset.custom,
      customHeightMm: value,
      customWidthMm: state.customAspectLocked
          ? _linkedDimension(value, state.customHeightMm, state.customWidthMm)
          : state.customWidthMm,
    );
  }

  void setCustomAspectLocked(bool value) {
    state = state.copyWith(customAspectLocked: value);
  }

  /// Scales [other] from [typed] / [previousTyped], clamped to the sheet range.
  ///
  /// The clamp only guards the dependent side; the typed value was already
  /// validated, so the ratio breaks only when the other side would leave the
  /// supported 100–2000 mm window.
  static double _linkedDimension(
    double typed,
    double previousTyped,
    double other,
  ) {
    if (previousTyped <= 0) {
      return other;
    }
    final linked = typed * other / previousTyped;
    return linked
        .clamp(JobSetup.minSheetMm, JobSetup.maxSheetMm)
        .toDouble();
  }

  static bool _isSheetSize(double value) {
    return value.isFinite &&
        value >= JobSetup.minSheetMm &&
        value <= JobSetup.maxSheetMm;
  }

  void setDpi(int value) {
    if (value <= 0) {
      return;
    }
    state = state.copyWith(dpi: value);
  }

  void setMarginMm(double value) {
    state = state.copyWith(
      marginMm: value.clamp(0.0, maxMarginMm),
    );
  }

  void setRegistrationMarks(bool value) {
    state = state.copyWith(registrationMarks: value);
  }

  void setPolarity(FilmPolarity value) {
    state = state.copyWith(polarity: value);
  }
}

final jobSetupProvider =
    NotifierProvider<JobSetupNotifier, JobSetup>(JobSetupNotifier.new);
