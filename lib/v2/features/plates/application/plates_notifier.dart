import 'package:flutter/foundation.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';

import '../application/plate_repository.dart';
import '../domain/plate.dart';
import '../domain/plate_command.dart';
import 'command_parser.dart';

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
    this.invert,
    this.bgTolerance,
    this.smartBg = false,
    this.selectionActive = false,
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
    this.canUndo = false,
    this.canRedo = false,
  });

  /// Path that produced [plates]; null before the first separation.
  final String? sourcePath;

  final List<Plate> plates;

  /// Palette cap requested for this separation; null = engine default.
  final int? colors;

  /// L* threshold for the single-ink mode (`colors` == 1); null when unset.
  final int? threshold;

  /// True when the dark background counts as substrate (light-on-dark art).
  final bool? invert;

  /// Corner-seeded background isolation tolerance (Lab distance); null off.
  final double? bgTolerance;

  /// Smart edge-barrier background knockout is on (overrides [bgTolerance]).
  final bool smartBg;

  /// A user selection keep-region restricts the current plates.
  final bool selectionActive;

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

  /// Brush-stroke history of the selected plate.
  final bool canUndo;
  final bool canRedo;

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
    Object? invert = _unset,
    Object? bgTolerance = _unset,
    bool? smartBg,
    bool? selectionActive,
    Object? selectedPlateId = _unset,
    Object? proxy = _unset,
    bool? busy,
    double? progress,
    int? progressStage,
    bool? cancelling,
    bool? canUndo,
    bool? canRedo,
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
      invert: identical(invert, _unset) ? this.invert : invert as bool?,
      bgTolerance: identical(bgTolerance, _unset)
          ? this.bgTolerance
          : bgTolerance as double?,
      smartBg: smartBg ?? this.smartBg,
      selectionActive: selectionActive ?? this.selectionActive,
      selectedPlateId: identical(selectedPlateId, _unset)
          ? this.selectedPlateId
          : selectedPlateId as int?,
      proxy: identical(proxy, _unset) ? this.proxy : proxy as PlateProxy?,
      busy: busy ?? this.busy,
      progress: progress ?? this.progress,
      progressStage: progressStage ?? this.progressStage,
      cancelling: cancelling ?? this.cancelling,
      canUndo: canUndo ?? this.canUndo,
      canRedo: canRedo ?? this.canRedo,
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

  /// Recorded selection operations ('click'/'rect' + full-res coords),
  /// replayed after every re-import separation so the keep-region
  /// survives palette changes. Cleared when the source path changes.
  final List<(String, List<double>)> _selOps = <(String, List<double>)>[];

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
    bool? invert,
    double? bgTolerance,
    bool? smartBg,
  }) async {
    if (_disposed || state.busy) {
      return;
    }
    final effectiveColors = colors ?? state.colors;
    // A threshold only applies to the single-ink mode; any other palette
    // choice clears it instead of leaking the previous threshold into JSON.
    final effectiveThreshold =
        effectiveColors == 1 ? (threshold ?? state.threshold) : null;
    final effectiveInvert = invert ?? state.invert;
    final effectiveBg = bgTolerance ?? state.bgTolerance;
    final effectiveSmart = smartBg ?? state.smartBg;
    if (state.sourcePath != sourcePath) {
      _selOps.clear();
    }
    if (!force &&
        state.sourcePath == sourcePath &&
        state.plates.isNotEmpty &&
        effectiveColors == state.colors &&
        effectiveThreshold == state.threshold &&
        effectiveInvert == state.invert &&
        effectiveBg == state.bgTolerance &&
        effectiveSmart == state.smartBg) {
      return;
    }

    final request = ++_separationRequest;
    state = PlatesState(
      sourcePath: sourcePath,
      colors: effectiveColors,
      threshold: effectiveThreshold,
      invert: effectiveInvert,
      bgTolerance: effectiveBg,
      smartBg: effectiveSmart,
      selectionActive: _selOps.isNotEmpty,
      busy: true,
      progress: 0.0,
    );
    final repository = ref.read(plateRepositoryProvider);
    try {
      final plates = await repository.separate(
        sourcePath,
        colors: effectiveColors,
        threshold: effectiveThreshold,
        invert: effectiveInvert,
        bgTolerance: effectiveBg,
        smartBg: effectiveSmart,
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
        state = PlatesState(sourcePath: sourcePath, colors: effectiveColors, threshold: effectiveThreshold, invert: effectiveInvert, bgTolerance: effectiveBg, smartBg: effectiveSmart);
        return;
      }
      final proxy = await repository.readProxy(plates.first.id);
      if (_disposed) {
        return;
      }
      final history = await repository.plateHistory(plates.first.id);
      if (_disposed) {
        return;
      }
      state = PlatesState(
        sourcePath: sourcePath,
        colors: effectiveColors,
        threshold: effectiveThreshold,
        invert: effectiveInvert,
        bgTolerance: effectiveBg,
        smartBg: effectiveSmart,
        selectionActive: _selOps.isNotEmpty,
        plates: plates,
        selectedPlateId: plates.first.id,
        proxy: proxy,
        canUndo: history.canUndo,
        canRedo: history.canRedo,
      );
      if (_selOps.isNotEmpty) {
        await _replaySelection();
        if (_disposed || request != _separationRequest) {
          return;
        }
        state = state.copyWith(busy: false);
      }
    } on PlateCancelled {
      if (_disposed) {
        return;
      }
      state = PlatesState(sourcePath: sourcePath, colors: effectiveColors, threshold: effectiveThreshold, invert: effectiveInvert, bgTolerance: effectiveBg, smartBg: effectiveSmart);
    } on PlateFailure catch (failure) {
      if (_disposed) {
        return;
      }
      state = PlatesState(
        sourcePath: sourcePath,
        colors: effectiveColors,
        threshold: effectiveThreshold,
        invert: effectiveInvert,
        bgTolerance: effectiveBg,
        smartBg: effectiveSmart,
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
        invert: effectiveInvert,
        bgTolerance: effectiveBg,
        smartBg: effectiveSmart,
        error: error.toString(),
      );
    }
  }

  /// Re-separates the current document with a new palette cap.
  ///
  /// [colors] null means the engine default; [threshold] is the
  /// single-ink L* cutoff used when `colors` == 1.
  Future<void> setColorCount(
    int? colors, {
    int? threshold,
    bool? invert,
    double? bgTolerance,
    bool? smartBg,
  }) {
    final sourcePath = state.sourcePath;
    if (_disposed || sourcePath == null) {
      return Future<void>.value();
    }
    return separate(
      sourcePath,
      force: true,
      colors: colors,
      threshold: threshold,
      invert: invert,
      bgTolerance: bgTolerance,
      smartBg: smartBg,
    );
  }

  /// Applies one mask cleanup command (`despeckle` or `morph`) to the
  /// selected plate through the executor and refreshes its preview.
  ///
  /// [minAreaPx] applies to despeckle; [kernelPx] (odd) to morph with
  /// [morphOp] in {erode, dilate, open, close}. Returns false on failure
  /// (details land in [PlatesState.error]).
  Future<bool> applyCleanup({
    required String op,
    int? minAreaPx,
    int? kernelPx,
    String? morphOp,
  }) async {
    final plate = state.selectedPlate;
    if (_disposed || state.busy || plate == null) {
      return false;
    }
    final repository = ref.read(plateRepositoryProvider);
    try {
      state = state.copyWith(busy: true, error: null, errorCode: null);
      await repository.executeCommand(<String, Object?>{
        'name': op,
        'plate_id': plate.id,
        if (op == 'despeckle') 'min_area_px': minAreaPx ?? 1,
        if (op == 'morph') ...<String, Object?>{
          'op': morphOp ?? 'open',
          'kernel_px': kernelPx ?? 3,
        },
      });
      await _refreshAfterCommand();
      if (!_disposed) {
        state = state.copyWith(busy: false);
      }
      return true;
    } on PlateFailure catch (failure) {
      if (!_disposed) {
        state = state.copyWith(
          busy: false,
          error: failure.details,
          errorCode: failure.code,
        );
      }
      return false;
    } on Object catch (error) {
      if (!_disposed) {
        state = state.copyWith(busy: false, error: error.toString());
      }
      return false;
    }
  }

  /// Applies one brush stroke to the selected plate and reloads its
  /// preview. [xyPoints] are flat full-resolution mask coordinates.
  Future<bool> applyStroke(
    List<double> xyPoints,
    double radiusPx, {
    required bool erase,
  }) async {
    final plate = state.selectedPlate;
    if (_disposed || state.busy || plate == null || xyPoints.isEmpty) {
      return false;
    }
    final repository = ref.read(plateRepositoryProvider);
    try {
      state = state.copyWith(busy: true, error: null, errorCode: null);
      await repository.applyStroke(
        plate.id,
        xyPoints,
        radiusPx,
        erase: erase,
      );
      await _reloadSelectedPlate();
      return true;
    } on PlateFailure catch (failure) {
      if (!_disposed) {
        state = state.copyWith(
          busy: false,
          error: failure.details,
          errorCode: failure.code,
        );
      }
      return false;
    } on Object catch (error) {
      if (!_disposed) {
        state = state.copyWith(busy: false, error: error.toString());
      }
      return false;
    }
  }

  /// Undoes the latest brush stroke on the selected plate.
  Future<bool> undoStroke() => _runStrokeHistory(undo: true);

  /// Redoes the latest undone stroke on the selected plate.
  Future<bool> redoStroke() => _runStrokeHistory(undo: false);

  Future<bool> _runStrokeHistory({required bool undo}) async {
    final plate = state.selectedPlate;
    if (_disposed || state.busy || plate == null) {
      return false;
    }
    final repository = ref.read(plateRepositoryProvider);
    try {
      state = state.copyWith(busy: true, error: null, errorCode: null);
      final performed =
          undo ? await repository.undoStroke(plate.id) : await repository.redoStroke(plate.id);
      if (performed) {
        await _reloadSelectedPlate();
      } else if (!_disposed) {
        state = state.copyWith(busy: false);
      }
      return performed;
    } on PlateFailure catch (failure) {
      if (!_disposed) {
        state = state.copyWith(
          busy: false,
          error: failure.details,
          errorCode: failure.code,
        );
      }
      return false;
    } on Object catch (error) {
      if (!_disposed) {
        state = state.copyWith(busy: false, error: error.toString());
      }
      return false;
    }
  }

  /// Reloads the selected plate proxy + brush history after a mask change
  /// (stroke, undo, redo); clears optimizer suggestions like other edits.
  Future<void> _reloadSelectedPlate() async {
    final plate = state.selectedPlate;
    if (plate == null) {
      return;
    }
    final repository = ref.read(plateRepositoryProvider);
    final proxy = await repository.readProxy(plate.id);
    if (_disposed) {
      return;
    }
    final history = await repository.plateHistory(plate.id);
    if (_disposed) {
      return;
    }
    state = state.copyWith(
      proxy: proxy,
      busy: false,
      suggestions: const <PlateSuggestion>[],
      optimizerRan: false,
      canUndo: history.canUndo,
      canRedo: history.canRedo,
    );
  }

  /// Adds the region around full-resolution pixel ([x], [y]) to the user
  /// selection and re-separates with the current parameters.
  Future<bool> applySelectionClick(double x, double y) async {
    final repository = ref.read(plateRepositoryProvider);
    try {
      await repository.selectionClick(x, y);
      _selOps.add(('click', <double>[x, y]));
      await _reseparateWithSelection(active: true);
      return true;
    } on PlateFailure catch (failure) {
      if (!_disposed) {
        state = state.copyWith(
          busy: false,
          error: failure.details,
          errorCode: failure.code,
        );
      }
      return false;
    } on Object catch (error) {
      if (!_disposed) {
        state = state.copyWith(busy: false, error: error.toString());
      }
      return false;
    }
  }

  /// Replaces the user selection with the rectangle ([x0], [y0])..([x1],
  /// [y1]) in full-resolution pixels and re-separates.
  Future<bool> applySelectionRect(
    double x0,
    double y0,
    double x1,
    double y1,
  ) async {
    final repository = ref.read(plateRepositoryProvider);
    try {
      await repository.selectionRect(x0, y0, x1, y1);
      _selOps
        ..clear()
        ..add(('rect', <double>[x0, y0, x1, y1]));
      await _reseparateWithSelection(active: true);
      return true;
    } on PlateFailure catch (failure) {
      if (!_disposed) {
        state = state.copyWith(
          busy: false,
          error: failure.details,
          errorCode: failure.code,
        );
      }
      return false;
    } on Object catch (error) {
      if (!_disposed) {
        state = state.copyWith(busy: false, error: error.toString());
      }
      return false;
    }
  }

  /// Removes the user selection and re-separates the full image.
  Future<bool> clearSelection() async {
    final repository = ref.read(plateRepositoryProvider);
    try {
      await repository.clearSelection();
      _selOps.clear();
      await _reseparateWithSelection(active: false);
      return true;
    } on PlateFailure catch (failure) {
      if (!_disposed) {
        state = state.copyWith(
          busy: false,
          error: failure.details,
          errorCode: failure.code,
        );
      }
      return false;
    } on Object catch (error) {
      if (!_disposed) {
        state = state.copyWith(busy: false, error: error.toString());
      }
      return false;
    }
  }

  /// Re-separates through the typed command executor with the current
  /// parameters, so the native keep-region applies without re-import.
  Future<void> _reseparateWithSelection({required bool active}) async {
    if (_disposed || state.sourcePath == null) {
      return;
    }
    final repository = ref.read(plateRepositoryProvider);
    final colors = state.colors;
    final threshold = state.threshold;
    final invert = state.invert ?? false;
    final bgTolerance = state.bgTolerance;
    state = state.copyWith(busy: true, error: null, errorCode: null);
    if (colors == 1 && threshold != null) {
      await repository.executeCommand(<String, Object?>{
        'name': 'set_threshold',
        'threshold': threshold,
        if (invert) 'invert': true,
        if (bgTolerance != null) 'bg_tolerance': bgTolerance,
        if (state.smartBg) 'smart_bg': true,
      });
    } else {
      await repository.executeCommand(<String, Object?>{
        'name': 'set_color_count',
        'colors': colors ?? 0,
        if (invert) 'invert': true,
        if (bgTolerance != null) 'bg_tolerance': bgTolerance,
        if (state.smartBg) 'smart_bg': true,
      });
    }
    await _refreshAfterCommand(
      colors: colors,
      threshold: threshold,
      invert: state.invert,
      bgTolerance: bgTolerance,
      smartBg: state.smartBg,
      selectionActive: active,
      reselectFirst: true,
    );
    if (!_disposed) {
      state = state.copyWith(busy: false);
    }
  }

  /// Replays the recorded selection operations on the worker session
  /// (after a re-import separation cleared the native keep-region) and
  /// re-separates through the command executor.
  Future<void> _replaySelection() async {
    final repository = ref.read(plateRepositoryProvider);
    for (final (kind, coords) in _selOps) {
      if (kind == 'rect') {
        await repository.selectionRect(coords[0], coords[1], coords[2], coords[3]);
      } else {
        await repository.selectionClick(coords[0], coords[1]);
      }
    }
    await _reseparateWithSelection(active: true);
  }

  /// Parses [text] with the keyword rules and executes the matched command
  /// on the worker session (C2 layer 1). Returns [PlateCommandOutcome.noMatch]
  /// when no rule applies; failures land in [PlatesState.error].
  Future<PlateCommandOutcome> applySentence(String text) async {
    final command = PlateCommandParser.parse(text);
    if (command == null) {
      return PlateCommandOutcome.noMatch;
    }
    if (_disposed || state.busy || state.sourcePath == null) {
      return PlateCommandOutcome.failed;
    }
    final repository = ref.read(plateRepositoryProvider);
    final invert = state.invert ?? false;
    final bgTolerance = state.bgTolerance;
    try {
      state = state.copyWith(busy: true, error: null, errorCode: null);
      switch (command) {
        case SetColorCount(:final colors):
          await repository.executeCommand(<String, Object?>{
            'name': 'set_color_count',
            'colors': colors ?? 0,
            if (invert) 'invert': true,
            if (bgTolerance != null) 'bg_tolerance': bgTolerance,
            if (state.smartBg) 'smart_bg': true,
          });
          await _refreshAfterCommand(colors: colors, invert: invert);
        case SetThreshold(:final threshold):
          await repository.executeCommand(<String, Object?>{
            'name': 'set_threshold',
            'threshold': threshold,
            if (invert) 'invert': true,
            if (bgTolerance != null) 'bg_tolerance': bgTolerance,
            if (state.smartBg) 'smart_bg': true,
          });
          await _refreshAfterCommand(
            colors: 1,
            threshold: threshold,
            invert: invert,
          );
        case SetPlateEnabled(:final plateId, :final enabled):
          await repository.executeCommand(<String, Object?>{
            'name': 'set_plate_enabled',
            'plate_id': plateId,
            'enabled': enabled,
          });
          await _refreshAfterCommand();
        case UndoLastCommand():
          final undone = await repository.commandUndo();
          final restoredColors = (undone['colors'] as num?)?.toInt();
          final restoredThreshold = (undone['threshold'] as num?)?.toInt();
          final restoredBg = (undone['bg_tolerance'] as num?)?.toDouble();
          await _refreshAfterCommand(
            colors: (restoredColors == null || restoredColors == 0)
                ? null
                : restoredColors,
            threshold:
                (restoredThreshold == null || restoredThreshold < 0)
                    ? null
                    : restoredThreshold,
            invert: undone['invert'] as bool?,
            bgTolerance: restoredBg == null
                ? state.bgTolerance
                : (restoredBg == 0 ? null : restoredBg),
            smartBg: undone['smart_bg'] as bool? ?? state.smartBg,
            reselectFirst: undone['name'] != 'set_plate_enabled',
          );
      }
      if (_disposed) {
        return PlateCommandOutcome.applied;
      }
      state = state.copyWith(busy: false);
      return PlateCommandOutcome.applied;
    } on PlateFailure catch (failure) {
      if (!_disposed) {
        state = state.copyWith(
          busy: false,
          error: failure.details,
          errorCode: failure.code,
        );
      }
      return PlateCommandOutcome.failed;
    } on Object catch (error) {
      if (!_disposed) {
        state = state.copyWith(busy: false, error: error.toString());
      }
      return PlateCommandOutcome.failed;
    }
  }

  /// Reloads plate metadata (and the preview when reselected) after a
  /// native command changed the session.
  Future<void> _refreshAfterCommand({
    int? colors,
    int? threshold,
    bool? invert,
    Object? bgTolerance = _unset,
    bool? smartBg,
    bool? selectionActive,
    bool reselectFirst = false,
  }) async {
    final repository = ref.read(plateRepositoryProvider);
    final updated = await repository.readPlates();
    if (_disposed) {
      return;
    }
    final keepSelection = !reselectFirst &&
        updated.any((plate) => plate.id == state.selectedPlateId);
    final selectedId = keepSelection
        ? state.selectedPlateId!
        : (updated.isEmpty ? null : updated.first.id);
    final proxy =
        selectedId == null ? null : await repository.readProxy(selectedId);
    if (_disposed) {
      return;
    }
    state = PlatesState(
      sourcePath: state.sourcePath,
      colors: colors ?? state.colors,
      threshold: threshold ?? state.threshold,
      invert: invert ?? state.invert,
      bgTolerance: identical(bgTolerance, _unset)
          ? state.bgTolerance
          : bgTolerance as double?,
      smartBg: smartBg ?? state.smartBg,
      selectionActive: selectionActive ?? state.selectionActive,
      plates: updated,
      selectedPlateId: selectedId,
      proxy: proxy,
      busy: true,
      suggestions: state.suggestions,
      optimizerRan: state.optimizerRan,
      splitPlateId: state.splitPlateId,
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
      final repository = ref.read(plateRepositoryProvider);
      final proxy = await repository.readProxy(plateId);
      if (_disposed || request != _proxyRequest) {
        return;
      }
      final history = await repository.plateHistory(plateId);
      if (_disposed || request != _proxyRequest) {
        return;
      }
      state = state.copyWith(
        proxy: proxy,
        busy: false,
        canUndo: history.canUndo,
        canRedo: history.canRedo,
      );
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
        invert: state.invert,
        bgTolerance: state.bgTolerance,
        smartBg: state.smartBg,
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
        invert: state.invert,
        bgTolerance: state.bgTolerance,
        smartBg: state.smartBg,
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
