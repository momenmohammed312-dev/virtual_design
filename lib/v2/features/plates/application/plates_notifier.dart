import 'package:flutter/foundation.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';

import '../application/plate_repository.dart';
import '../domain/plate.dart';

/// Sentinel that distinguishes "leave unchanged" from an explicit null.
const Object _unset = Object();

/// Immutable state of the separation step.
@immutable
final class PlatesState {
  const PlatesState({
    this.sourcePath,
    this.plates = const <Plate>[],
    this.colors,
    this.threshold,
    this.selectedPlateId,
    this.proxy,
    this.busy = false,
    this.progress,
    this.progressStage,
    this.cancelling = false,
    this.error,
    this.errorCode,
    this.suggestions = const <PlateSuggestion>[],
    this.optimizerRan = false,
    this.splitPlateId,
  });

  /// Path that produced [plates]; null before the first separation.
  final String? sourcePath;

  final List<Plate> plates;

  /// Palette cap requested for this separation; null = engine default.
  final int? colors;

  /// L* threshold for the single-ink mode (`colors` == 1); null when unset.
  final int? threshold;

  /// 0-based plate id currently shown in the film preview.
  final int? selectedPlateId;

  /// Display proxy of [selectedPlateId]; null while loading.
  final PlateProxy? proxy;

  /// True while separation or a proxy fetch is in flight.
  final bool busy;

  /// Native separation progress, 0..1; null outside separation.
  final double? progress;

  /// Native stage id that produced [progress].
  final int? progressStage;

  /// True after the user asked to cancel the running separation.
  final bool cancelling;

  /// Technical cause of the last failure, shown in a details section.
  final String? error;

  /// Stable classification of [error]; drives the localized headline.
  final PlateFailureCode? errorCode;

  /// Merge plan from the last successful optimizer run.
  final List<PlateSuggestion> suggestions;

  /// True once [PlatesNotifier.optimize] produced a plan for this plate list.
  final bool optimizerRan;

  /// Current id of the plate that kept the last merge, or null when there is
  /// nothing to split. Only one level is exposed in the UI.
  final int? splitPlateId;

  bool get hasPlates => plates.isNotEmpty;

  bool get canSplitMerge => splitPlateId != null;

  Plate? get selectedPlate {
    final id = selectedPlateId;
    if (id == null) {
      return null;
    }
    for (final plate in plates) {
      if (plate.id == id) {
        return plate;
      }
    }
    return null;
  }

  PlatesState copyWith({
    String? sourcePath,
    List<Plate>? plates,
    Object? colors = _unset,
    Object? threshold = _unset,
    Object? selectedPlateId = _unset,
    Object? proxy = _unset,
    bool? busy,
    double? progress,
    int? progressStage,
    bool? cancelling,
    Object? error = _unset,
    Object? errorCode = _unset,
    List<PlateSuggestion>? suggestions,
    bool? optimizerRan,
    Object? splitPlateId = _unset,
  }) {
    return PlatesState(
      sourcePath: sourcePath ?? this.sourcePath,
      plates: plates ?? this.plates,
      colors: identical(colors, _unset) ? this.colors : colors as int?,
      threshold: identical(threshold, _unset)
          ? this.threshold
          : threshold as int?,
      selectedPlateId: identical(selectedPlateId, _unset)
          ? this.selectedPlateId
          : selectedPlateId as int?,
      proxy: identical(proxy, _unset) ? this.proxy : proxy as PlateProxy?,
      busy: busy ?? this.busy,
      progress: progress ?? this.progress,
      progressStage: progressStage ?? this.progressStage,
      cancelling: cancelling ?? this.cancelling,
      error: identical(error, _unset) ? this.error : error as String?,
      errorCode: identical(errorCode, _unset)
          ? this.errorCode
          : errorCode as PlateFailureCode?,
      suggestions: suggestions ?? this.suggestions,
      optimizerRan: optimizerRan ?? this.optimizerRan,
      splitPlateId: identical(splitPlateId, _unset)
          ? this.splitPlateId
          : splitPlateId as int?,
    );
  }
}

/// Owns separation results and the selected plate proxy.
class PlatesNotifier extends Notifier<PlatesState> {
  int _proxyRequest = 0;
  int _separationRequest = 0;
  bool _disposed = false;

  @override
  PlatesState build() {
    _disposed = false;
    ref.onDispose(() => _disposed = true);
    return const PlatesState();
  }

  /// Separates [sourcePath] unless the same document is already separated
  /// with the same palette settings.
  ///
  /// [force] re-runs the native separation (retry / re-import / color change).
  /// [colors] caps the palette (null = keep the current choice, initially
  /// the engine default); [threshold] is the single-ink L* cutoff.
  Future<void> separate(
    String sourcePath, {
    bool force = false,
    int? colors,
    int? threshold,
  }) async {
    if (_disposed || state.busy) {
      return;
    }
    final effectiveColors = colors ?? state.colors;
    final effectiveThreshold = threshold ?? state.threshold;
    if (!force &&
        state.sourcePath == sourcePath &&
        state.plates.isNotEmpty &&
        effectiveColors == state.colors &&
        effectiveThreshold == state.threshold) {
      return;
    }

    final request = ++_separationRequest;
    state = PlatesState(
      sourcePath: sourcePath,
      colors: effectiveColors,
      threshold: effectiveThreshold,
      busy: true,
      progress: 0.0,
    );
    final repository = ref.read(plateRepositoryProvider);
    try {
      final plates = await repository.separate(
        sourcePath,
        colors: effectiveColors,
        threshold: effectiveThreshold,
        onProgress: (progress) {
          if (_disposed ||
              request != _separationRequest ||
              !state.busy ||
              state.progress == null) {
            return;
          }
          state = state.copyWith(
            progress: progress.progress,
            progressStage: progress.stage,
          );
        },
      );
      if (_disposed) {
        return;
      }
      if (plates.isEmpty) {
        state = PlatesState(sourcePath: sourcePath, colors: effectiveColors, threshold: effectiveThreshold);
        return;
      }
      final proxy = await repository.readProxy(plates.first.id);
      if (_disposed) {
        return;
      }
      state = PlatesState(
        sourcePath: sourcePath,
        colors: effectiveColors,
        threshold: effectiveThreshold,
        plates: plates,
        selectedPlateId: plates.first.id,
        proxy: proxy,
      );
    } on PlateCancelled {
      if (_disposed) {
        return;
      }
      state = PlatesState(sourcePath: sourcePath, colors: effectiveColors, threshold: effectiveThreshold);
    } on PlateFailure catch (failure) {
      if (_disposed) {
        return;
      }
      state = PlatesState(
        sourcePath: sourcePath,
        colors: effectiveColors,
        threshold: effectiveThreshold,
        error: failure.details,
        errorCode: failure.code,
      );
    } on Object catch (error) {
      if (_disposed) {
        return;
      }
      state = PlatesState(
        sourcePath: sourcePath,
        colors: effectiveColors,
        threshold: effectiveThreshold,
        error: error.toString(),
      );
    }
  }

  /// Re-separates the current document with a new palette cap.
  ///
  /// [colors] null means the engine default; [threshold] is the
  /// single-ink L* cutoff used when `colors` == 1.
  Future<void> setColorCount(int? colors, {int? threshold}) {
    final sourcePath = state.sourcePath;
    if (_disposed || sourcePath == null) {
      return Future<void>.value();
    }
    return separate(
      sourcePath,
      force: true,
      colors: colors,
      threshold: threshold,
    );
  }

  /// Requests cooperative cancellation of the running separation.
  void cancel() {
    if (_disposed || !state.busy || state.progress == null) {
      return;
    }
    if (state.cancelling) {
      return;
    }
    state = state.copyWith(cancelling: true);
    ref.read(plateRepositoryProvider).cancelSeparation();
  }

  /// Loads the preview of [plateId]; stale responses are ignored.
  Future<void> select(int plateId) async {
    if (_disposed || state.busy) {
      return;
    }
    if (state.selectedPlateId == plateId && state.proxy != null) {
      return;
    }

    final request = ++_proxyRequest;
    state = state.copyWith(
      selectedPlateId: plateId,
      busy: true,
      error: null,
      errorCode: null,
    );
    try {
      final proxy = await ref.read(plateRepositoryProvider).readProxy(plateId);
      if (_disposed || request != _proxyRequest) {
        return;
      }
      state = state.copyWith(proxy: proxy, busy: false);
    } on Object catch (error) {
      if (_disposed || request != _proxyRequest) {
        return;
      }
      state = state.copyWith(busy: false, error: error.toString());
    }
  }

  /// Applies enable/LPI/angle/dot-shape without re-separating.
  Future<void> updateSettings(int plateId, PlateSettings settings) async {
    if (_disposed || state.busy) {
      return;
    }
    try {
      final updated =
          await ref.read(plateRepositoryProvider).setOptions(plateId, settings);
      if (_disposed) {
        return;
      }
      state = state.copyWith(
        plates: <Plate>[
          for (final plate in state.plates)
            plate.id == plateId ? updated : plate,
        ],
        suggestions: const <PlateSuggestion>[],
        optimizerRan: false,
        error: null,
        errorCode: null,
      );
    } on PlateFailure catch (failure) {
      if (_disposed) {
        return;
      }
      state = state.copyWith(
        error: failure.details,
        errorCode: failure.code,
      );
    } on Object catch (error) {
      if (_disposed) {
        return;
      }
      state = state.copyWith(error: error.toString());
    }
  }

  /// Runs the Screen Optimizer and stores its merge plan.
  Future<void> optimize({
    PlateOptimizeOptions options = const PlateOptimizeOptions(),
  }) async {
    if (_disposed || state.busy || state.plates.length < 2) {
      return;
    }

    state = state.copyWith(
      busy: true,
      error: null,
      errorCode: null,
    );
    try {
      final suggestions =
          await ref.read(plateRepositoryProvider).optimize(options);
      if (_disposed) {
        return;
      }
      state = state.copyWith(
        busy: false,
        suggestions: suggestions,
        optimizerRan: true,
      );
    } on PlateFailure catch (failure) {
      if (_disposed) {
        return;
      }
      state = state.copyWith(
        busy: false,
        error: failure.details,
        errorCode: failure.code,
      );
    } on Object catch (error) {
      if (_disposed) {
        return;
      }
      state = state.copyWith(busy: false, error: error.toString());
    }
  }

  /// Merges one suggested pair and selects the kept plate.
  Future<void> mergeSuggestion(PlateSuggestion suggestion) async {
    if (_disposed || state.busy || state.plates.length < 2) {
      return;
    }
    final keep = suggestion.keepPlateId;
    final merge = suggestion.mergePlateId;
    if (keep == merge ||
        keep < 0 ||
        merge < 0 ||
        keep >= state.plates.length ||
        merge >= state.plates.length) {
      return;
    }

    final sourcePath = state.sourcePath;
    final keepAfter = keep - (merge < keep ? 1 : 0);
    ++_proxyRequest; // Invalidate an in-flight proxy select.
    state = state.copyWith(
      busy: true,
      error: null,
      errorCode: null,
    );
    try {
      final repository = ref.read(plateRepositoryProvider);
      final plates = await repository.mergePlates(keep, merge);
      if (_disposed) {
        return;
      }
      final selectedId =
          keepAfter < plates.length ? keepAfter : plates.length - 1;
      final proxy = await repository.readProxy(selectedId);
      if (_disposed) {
        return;
      }
      state = PlatesState(
        sourcePath: sourcePath,
        colors: state.colors,
        threshold: state.threshold,
        plates: plates,
        selectedPlateId: selectedId,
        proxy: proxy,
        splitPlateId: keepAfter,
      );
    } on PlateFailure catch (failure) {
      if (_disposed) {
        return;
      }
      state = state.copyWith(
        busy: false,
        error: failure.details,
        errorCode: failure.code,
      );
    } on Object catch (error) {
      if (_disposed) {
        return;
      }
      state = state.copyWith(busy: false, error: error.toString());
    }
  }

  /// Restores the most recent merge and clears the undo affordance.
  Future<void> splitLastMerge() async {
    final splitId = state.splitPlateId;
    if (_disposed || state.busy || splitId == null) {
      return;
    }

    final sourcePath = state.sourcePath;
    final previousSelected = state.selectedPlateId ?? splitId;
    ++_proxyRequest;
    state = state.copyWith(
      busy: true,
      error: null,
      errorCode: null,
    );
    try {
      final repository = ref.read(plateRepositoryProvider);
      final plates = await repository.splitPlate(splitId);
      if (_disposed) {
        return;
      }
      final selectedId = previousSelected < plates.length
          ? previousSelected
          : plates.length - 1;
      final proxy = await repository.readProxy(selectedId);
      if (_disposed) {
        return;
      }
      state = PlatesState(
        sourcePath: sourcePath,
        colors: state.colors,
        threshold: state.threshold,
        plates: plates,
        selectedPlateId: selectedId,
        proxy: proxy,
      );
    } on PlateFailure catch (failure) {
      if (_disposed) {
        return;
      }
      state = state.copyWith(
        busy: false,
        error: failure.details,
        errorCode: failure.code,
      );
    } on Object catch (error) {
      if (_disposed) {
        return;
      }
      state = state.copyWith(busy: false, error: error.toString());
    }
  }

  void clearError() {
    if (_disposed) {
      return;
    }
    state = state.copyWith(error: null, errorCode: null);
  }
}

final platesProvider =
    NotifierProvider<PlatesNotifier, PlatesState>(PlatesNotifier.new);
