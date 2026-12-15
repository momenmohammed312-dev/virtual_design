import 'package:flutter/foundation.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';

import '../../job_setup/application/job_setup_notifier.dart';
import '../../job_setup/domain/job_setup.dart';
import '../../plates/application/plates_notifier.dart';
import '../domain/export_film.dart';
import 'export_repository.dart';

/// Sentinel that distinguishes "leave unchanged" from an explicit null.
const Object _unset = Object();

/// Immutable state of the export step.
///
/// The press template (page, DPI, margin) is never copied here: it stays
/// owned by `JobSetupNotifier` and is read at export time. This state only
/// holds the step-3 overrides (placement, source DPI, polarity, marks)
/// where a null override means "follow the template".
@immutable
final class ExportState {
  const ExportState({
    this.placement = ExportPlacement.fit,
    this.sourceDpi = 300,
    this.targetWidthEnabled = false,
    this.targetWidthMm = 100,
    this.targetAxis = TargetSizeAxis.width,
    this.polarityOverride,
    this.registrationMarksOverride,
    this.busy = false,
    this.progress,
    this.cancelling = false,
    this.resultPath,
    this.resultPages,
    this.error,
    this.errorCode,
  });

  final ExportPlacement placement;

  /// Source pixels per inch for [ExportPlacement.actualSize].
  final int sourceDpi;

  /// Whether [targetWidthMm] drives the placement (C5 dimension contract).
  final bool targetWidthEnabled;

  /// Target ink size in millimetres when [targetWidthEnabled]; applies to
  /// the axis selected by [targetAxis] (width or height, DELEG-FEAT-001).
  final double targetWidthMm;

  /// Which axis [targetWidthMm] drives.
  final TargetSizeAxis targetAxis;

  final FilmPolarity? polarityOverride;
  final bool? registrationMarksOverride;

  /// True while the native export is in flight.
  final bool busy;

  /// Native export progress, 0..1; null outside the export.
  final double? progress;

  /// True after the user asked to cancel the running export.
  final bool cancelling;

  /// Output path of the last successful export.
  final String? resultPath;

  /// Film pages written by the last successful export (enabled plates).
  final int? resultPages;

  /// Technical cause of the last failure, shown in a details section.
  final String? error;

  /// Stable classification of [error]; drives the localized headline.
  final ExportFailureCode? errorCode;

  FilmPolarity effectivePolarity(JobSetup setup) =>
      polarityOverride ?? setup.polarity;

  bool effectiveRegistrationMarks(JobSetup setup) =>
      registrationMarksOverride ?? setup.registrationMarks;

  ExportState copyWith({
    ExportPlacement? placement,
    int? sourceDpi,
    bool? targetWidthEnabled,
    double? targetWidthMm,
    TargetSizeAxis? targetAxis,
    Object? polarityOverride = _unset,
    Object? registrationMarksOverride = _unset,
    bool? busy,
    Object? progress = _unset,
    bool? cancelling,
    Object? resultPath = _unset,
    Object? resultPages = _unset,
    Object? error = _unset,
    Object? errorCode = _unset,
  }) {
    return ExportState(
      placement: placement ?? this.placement,
      sourceDpi: sourceDpi ?? this.sourceDpi,
      targetWidthEnabled: targetWidthEnabled ?? this.targetWidthEnabled,
      targetWidthMm: targetWidthMm ?? this.targetWidthMm,
      targetAxis: targetAxis ?? this.targetAxis,
      polarityOverride: identical(polarityOverride, _unset)
          ? this.polarityOverride
          : polarityOverride as FilmPolarity?,
      registrationMarksOverride: identical(registrationMarksOverride, _unset)
          ? this.registrationMarksOverride
          : registrationMarksOverride as bool?,
      busy: busy ?? this.busy,
      progress:
          identical(progress, _unset) ? this.progress : progress as double?,
      cancelling: cancelling ?? this.cancelling,
      resultPath: identical(resultPath, _unset)
          ? this.resultPath
          : resultPath as String?,
      resultPages: identical(resultPages, _unset)
          ? this.resultPages
          : resultPages as int?,
      error: identical(error, _unset) ? this.error : error as String?,
      errorCode: identical(errorCode, _unset)
          ? this.errorCode
          : errorCode as ExportFailureCode?,
    );
  }
}

/// Owns the film export run: builds the request from the press template,
/// streams progress, and keeps the last result for the success panel.
class ExportNotifier extends Notifier<ExportState> {
  bool _disposed = false;

  /// Source-DPI bounds accepted by the native core.
  static const int minSourceDpi = 72;
  static const int maxSourceDpi = 1200;

  @override
  ExportState build() {
    _disposed = false;
    ref.onDispose(() => _disposed = true);
    return const ExportState();
  }

  void setPlacement(ExportPlacement value) {
    if (_disposed || state.busy) {
      return;
    }
    state = state.copyWith(
      placement: value,
      resultPath: null,
      resultPages: null,
    );
  }

  void setSourceDpi(int value) {
    if (_disposed || state.busy) {
      return;
    }
    if (value < minSourceDpi || value > maxSourceDpi) {
      return;
    }
    state = state.copyWith(
      sourceDpi: value,
      resultPath: null,
      resultPages: null,
    );
  }

  void setTargetWidthEnabled(bool value) {
    if (_disposed || state.busy) {
      return;
    }
    state = state.copyWith(
      targetWidthEnabled: value,
      resultPath: null,
      resultPages: null,
    );
  }

  void setTargetWidthMm(double value) {
    if (_disposed || state.busy) {
      return;
    }
    if (!value.isFinite || value <= 0 || value > 2000) {
      return;
    }
    state = state.copyWith(
      targetWidthMm: value,
      resultPath: null,
      resultPages: null,
    );
  }

  void setTargetAxis(TargetSizeAxis value) {
    if (_disposed || state.busy) {
      return;
    }
    state = state.copyWith(
      targetAxis: value,
      resultPath: null,
      resultPages: null,
    );
  }

  void setPolarity(FilmPolarity value) {
    if (_disposed || state.busy) {
      return;
    }
    state = state.copyWith(
      polarityOverride: value,
      resultPath: null,
      resultPages: null,
    );
  }

  void setRegistrationMarks(bool value) {
    if (_disposed || state.busy) {
      return;
    }
    state = state.copyWith(
      registrationMarksOverride: value,
      resultPath: null,
      resultPages: null,
    );
  }

  /// Drops the polarity/marks overrides so the step follows step 1 again.
  void followTemplate() {
    if (_disposed || state.busy) {
      return;
    }
    state = state.copyWith(
      polarityOverride: null,
      registrationMarksOverride: null,
      resultPath: null,
      resultPages: null,
    );
  }

  /// Builds the request for [outPath] from the current template + overrides.
  ExportRequest buildRequest(String outPath) {
    final setup = ref.read(jobSetupProvider);
    return ExportRequest(
      outPath: outPath,
      pageWidthMm: setup.sheetWidthMm,
      pageHeightMm: setup.sheetHeightMm,
      dpi: setup.dpi,
      marginMm: setup.marginMm,
      registrationMarks: state.effectiveRegistrationMarks(setup),
      // M1 has no template field for the mark shape yet (RESEARCH-003 S-4).
      markStyle: ExportMarkStyle.cross,
      polarity: state.effectivePolarity(setup),
      jobId: setup.jobName,
      placement: state.placement,
      sourceDpi:
          state.placement == ExportPlacement.actualSize ? state.sourceDpi : null,
      targetWidthMm: state.targetWidthEnabled &&
              state.targetAxis == TargetSizeAxis.width
          ? state.targetWidthMm
          : null,
      targetHeightMm: state.targetWidthEnabled &&
              state.targetAxis == TargetSizeAxis.height
          ? state.targetWidthMm
          : null,
    );
  }

  /// Writes the film PDF to [outPath] in the worker's live plate session.
  Future<void> exportTo(String outPath) async {
    if (_disposed || state.busy || outPath.isEmpty) {
      return;
    }
    final enabledPages = ref
        .read(platesProvider)
        .plates
        .where((plate) => plate.enabled)
        .length;
    state = state.copyWith(
      busy: true,
      progress: 0.0,
      cancelling: false,
      resultPath: null,
      resultPages: null,
      error: null,
      errorCode: null,
    );
    try {
      await ref.read(exportFilmRepositoryProvider).exportPdf(
        buildRequest(outPath),
        onProgress: (progress) {
          if (_disposed || !state.busy) {
            return;
          }
          state = state.copyWith(progress: progress.progress);
        },
      );
      if (_disposed) {
        return;
      }
      state = state.copyWith(
        busy: false,
        cancelling: false,
        progress: 1.0,
        resultPath: outPath,
        resultPages: enabledPages,
      );
    } on ExportCancelled {
      if (_disposed) {
        return;
      }
      // Keep the chosen settings; only the run is discarded.
      state = state.copyWith(busy: false, progress: null, cancelling: false);
    } on ExportFailure catch (failure) {
      if (_disposed) {
        return;
      }
      // A cancelled export is reported as cancelled by the worker, so a
      // failure here is a real rejection: keep the chosen settings.
      state = state.copyWith(
        busy: false,
        progress: null,
        cancelling: false,
        error: failure.details,
        errorCode: failure.code,
      );
    } on Object catch (error) {
      if (_disposed) {
        return;
      }
      state = state.copyWith(
        busy: false,
        progress: null,
        cancelling: false,
        error: error.toString(),
        errorCode: ExportFailureCode.internal,
      );
    }
  }

  /// Requests cooperative cancellation of the running export.
  void cancel() {
    if (_disposed || !state.busy || state.cancelling) {
      return;
    }
    state = state.copyWith(cancelling: true);
    ref.read(exportFilmRepositoryProvider).cancelExport();
  }

  void clearError() {
    if (_disposed) {
      return;
    }
    state = state.copyWith(error: null, errorCode: null);
  }

  /// Drops the success panel (e.g. after picking a different output path).
  void clearResult() {
    if (_disposed) {
      return;
    }
    state = state.copyWith(resultPath: null, resultPages: null);
  }
}

final exportProvider = NotifierProvider<ExportNotifier, ExportState>(
  ExportNotifier.new,
);
