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
    this.selectedPlateId,
    this.proxy,
    this.busy = false,
    this.progress,
    this.progressStage,
    this.cancelling = false,
    this.error,
    this.errorCode,
  });

  /// Path that produced [plates]; null before the first separation.
  final String? sourcePath;

  final List<Plate> plates;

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

  bool get hasPlates => plates.isNotEmpty;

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
    Object? selectedPlateId = _unset,
    Object? proxy = _unset,
    bool? busy,
    double? progress,
    int? progressStage,
    bool? cancelling,
    Object? error = _unset,
    Object? errorCode = _unset,
  }) {
    return PlatesState(
      sourcePath: sourcePath ?? this.sourcePath,
      plates: plates ?? this.plates,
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

  /// Separates [sourcePath] unless the same document is already separated.
  ///
  /// [force] re-runs the native separation (retry / re-import).
  Future<void> separate(String sourcePath, {bool force = false}) async {
    if (_disposed || state.busy) {
      return;
    }
    if (!force &&
        state.sourcePath == sourcePath &&
        state.plates.isNotEmpty) {
      return;
    }

    final request = ++_separationRequest;
    state = PlatesState(
      sourcePath: sourcePath,
      busy: true,
      progress: 0.0,
    );
    final repository = ref.read(plateRepositoryProvider);
    try {
      final plates = await repository.separate(
        sourcePath,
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
        state = PlatesState(sourcePath: sourcePath);
        return;
      }
      final proxy = await repository.readProxy(plates.first.id);
      if (_disposed) {
        return;
      }
      state = PlatesState(
        sourcePath: sourcePath,
        plates: plates,
        selectedPlateId: plates.first.id,
        proxy: proxy,
      );
    } on PlateCancelled {
      if (_disposed) {
        return;
      }
      state = PlatesState(sourcePath: sourcePath);
    } on PlateFailure catch (failure) {
      if (_disposed) {
        return;
      }
      state = PlatesState(
        sourcePath: sourcePath,
        error: failure.details,
        errorCode: failure.code,
      );
    } on Object catch (error) {
      if (_disposed) {
        return;
      }
      state = PlatesState(sourcePath: sourcePath, error: error.toString());
    }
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
        error: null,
        errorCode: null,
      );
    } on Object catch (error) {
      if (_disposed) {
        return;
      }
      state = state.copyWith(error: error.toString());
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
