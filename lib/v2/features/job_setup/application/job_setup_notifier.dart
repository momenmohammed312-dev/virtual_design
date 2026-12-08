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
    if (!value.isFinite ||
        value < JobSetup.minSheetMm ||
        value > JobSetup.maxSheetMm) {
      return;
    }
    state = state.copyWith(
      paper: PaperPreset.custom,
      customWidthMm: value,
    );
  }

  void setCustomHeightMm(double value) {
    if (!value.isFinite ||
        value < JobSetup.minSheetMm ||
        value > JobSetup.maxSheetMm) {
      return;
    }
    state = state.copyWith(
      paper: PaperPreset.custom,
      customHeightMm: value,
    );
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
