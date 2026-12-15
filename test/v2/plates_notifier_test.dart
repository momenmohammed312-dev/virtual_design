import 'dart:async';
import 'dart:typed_data';

import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:virtual_design/v2/features/plates/application/plate_repository.dart';
import 'package:virtual_design/v2/features/plates/application/plates_notifier.dart';
import 'package:virtual_design/v2/features/plates/domain/plate.dart';
import 'package:virtual_design/v2/features/plates/domain/plate_command.dart';

void main() {
  group('PlatesNotifier', () {
    late ProviderContainer container;
    late _FakePlateRepository repository;

    setUp(() {
      repository = _FakePlateRepository();
      container = ProviderContainer(
        overrides: [
          plateRepositoryProvider.overrideWithValue(repository),
        ],
      );
      addTearDown(container.dispose);
    });

    test('separates, selects the first plate, and loads its proxy', () async {
      final notifier = container.read(platesProvider.notifier);

      await notifier.separate('C:/designs/logo.png');

      final state = container.read(platesProvider);
      expect(state.plates, hasLength(3));
      expect(state.selectedPlateId, 0);
      expect(state.proxy, isNotNull);
      expect(state.error, isNull);
      expect(state.busy, isFalse);
      expect(state.progress, isNull);
      expect(repository.separateCalls, 1);
      expect(repository.proxyCalls, 1);
      expect(repository.lastPath, 'C:/designs/logo.png');
    });

    test('reuses an already separated document without re-running', () async {
      final notifier = container.read(platesProvider.notifier);

      await notifier.separate('C:/designs/logo.png');
      await notifier.separate('C:/designs/logo.png');

      expect(repository.separateCalls, 1);
    });

    test('force re-runs separation for the same document', () async {
      final notifier = container.read(platesProvider.notifier);

      await notifier.separate('C:/designs/logo.png');
      await notifier.separate('C:/designs/logo.png', force: true);

      expect(repository.separateCalls, 2);
    });

    test('setColorCount re-separates with the palette cap and threshold',
        () async {
      final notifier = container.read(platesProvider.notifier);

      await notifier.separate('C:/designs/logo.png');
      await notifier.setColorCount(1, threshold: 90, invert: true, bgTolerance: 30);

      expect(repository.separateCalls, 2);
      expect(repository.lastColors, 1);
      expect(repository.lastThreshold, 90);
      expect(repository.lastInvert, isTrue);
      expect(repository.lastBgTolerance, 30);
      final state = container.read(platesProvider);
      expect(state.colors, 1);
      expect(state.threshold, 90);
      expect(state.invert, isTrue);
      expect(state.bgTolerance, 30);

      // The same choice again is a no-op without force.
      await notifier.separate(
        'C:/designs/logo.png',
        colors: 1,
        threshold: 90,
        invert: true,
        bgTolerance: 30,
      );
      expect(repository.separateCalls, 2);
    });

    test('applyCleanup forwards despeckle and morph commands', () async {
      final notifier = container.read(platesProvider.notifier);
      await notifier.separate('C:/designs/logo.png');

      final despeckled = await notifier.applyCleanup(
        op: 'despeckle',
        minAreaPx: 558,
      );
      expect(despeckled, isTrue);
      expect(repository.lastExecuteCommand?['name'], 'despeckle');
      expect(repository.lastExecuteCommand?['plate_id'], 0);
      expect(repository.lastExecuteCommand?['min_area_px'], 558);

      final morphed = await notifier.applyCleanup(
        op: 'morph',
        morphOp: 'open',
        kernelPx: 5,
      );
      expect(morphed, isTrue);
      expect(repository.lastExecuteCommand?['name'], 'morph');
      expect(repository.lastExecuteCommand?['op'], 'open');
      expect(repository.lastExecuteCommand?['kernel_px'], 5);
    });

    test('smartBg forwards to the repository and sticks in state', () async {
      final notifier = container.read(platesProvider.notifier);

      await notifier.separate('C:/designs/logo.png', smartBg: true);

      expect(repository.lastSmartBg, isTrue);
      expect(container.read(platesProvider).smartBg, isTrue);

      // A later re-separation keeps the smart knockout unless changed.
      await notifier.setColorCount(4);
      expect(repository.lastSmartBg, isTrue);
      expect(container.read(platesProvider).smartBg, isTrue);
    });

    test('selection click re-separates and sticks across re-separation',
        () async {
      final notifier = container.read(platesProvider.notifier);
      await notifier.separate('C:/designs/logo.png');

      final ok = await notifier.applySelectionClick(10, 12);
      expect(ok, isTrue);
      expect(repository.selectionClickCalls, 1);
      expect(repository.executeCommandCalls, 1);
      expect(repository.lastExecuteCommand?['name'], 'set_color_count');
      expect(container.read(platesProvider).selectionActive, isTrue);

      // A plain re-separation replays the recorded click on the worker.
      await notifier.separate('C:/designs/logo.png', force: true);
      expect(repository.selectionClickCalls, 2);
      expect(container.read(platesProvider).selectionActive, isTrue);

      final cleared = await notifier.clearSelection();
      expect(cleared, isTrue);
      expect(repository.clearSelectionCalls, 1);
      expect(container.read(platesProvider).selectionActive, isFalse);
    });

    test('applyStroke forwards and refreshes history', () async {
      final notifier = container.read(platesProvider.notifier);
      await notifier.separate('C:/designs/logo.png');

      final ok = await notifier.applyStroke(
        <double>[4, 4],
        10,
        erase: false,
      );
      expect(ok, isTrue);
      expect(repository.strokeCalls, 1);
      expect(container.read(platesProvider).canUndo, isTrue);

      final undone = await notifier.undoStroke();
      expect(undone, isTrue);
      expect(repository.strokeUndoCalls, 1);
      expect(container.read(platesProvider).canUndo, isFalse);
    });

    test('applySentence executes the matched typed command', () async {
      final notifier = container.read(platesProvider.notifier);
      await notifier.separate('C:/designs/logo.png');

      final outcome = await notifier.applySentence('خليها لون واحد');

      expect(outcome, PlateCommandOutcome.applied);
      expect(repository.lastExecuteCommand?['name'], 'set_color_count');
      expect(repository.lastExecuteCommand?['colors'], 1);
      expect(container.read(platesProvider).colors, 1);
    });

    test('applySentence disables a plate by its spoken number', () async {
      final notifier = container.read(platesProvider.notifier);
      await notifier.separate('C:/designs/logo.png');

      final outcome = await notifier.applySentence('عطّل الشبلونة رقم ٢');

      expect(outcome, PlateCommandOutcome.applied);
      expect(repository.lastExecuteCommand?['name'], 'set_plate_enabled');
      expect(repository.lastExecuteCommand?['plate_id'], 1);
      expect(repository.lastExecuteCommand?['enabled'], isFalse);
    });

    test('applySentence reports no match without touching the session',
        () async {
      final notifier = container.read(platesProvider.notifier);
      await notifier.separate('C:/designs/logo.png');

      final outcome = await notifier.applySentence('hello world');

      expect(outcome, PlateCommandOutcome.noMatch);
      expect(repository.lastExecuteCommand, isNull);
      expect(repository.undoCalls, 0);
    });

    test('applySentence undoes through the command stack', () async {
      final notifier = container.read(platesProvider.notifier);
      await notifier.separate('C:/designs/logo.png');
      await notifier.applySentence('عطّل الشبلونة رقم ١');

      final outcome = await notifier.applySentence('رجّع آخر خطوة');

      expect(outcome, PlateCommandOutcome.applied);
      expect(repository.undoCalls, 1);
    });

    test('publishes progress while native separation runs', () async {
      final completer = Completer<List<Plate>>();
      repository.separateCompleter = completer;
      final notifier = container.read(platesProvider.notifier);

      final future = notifier.separate('C:/designs/logo.png');

      final running = container.read(platesProvider);
      expect(running.busy, isTrue);
      expect(running.progress, closeTo(0.5, 1e-9));
      expect(running.progressStage, 4);

      completer.complete(repository.plates);
      await future;

      final done = container.read(platesProvider);
      expect(done.busy, isFalse);
      expect(done.progress, isNull);
      expect(done.plates, hasLength(3));
    });

    test('cancel requests cooperative cancellation and returns to idle',
        () async {
      final completer = Completer<List<Plate>>();
      repository.separateCompleter = completer;
      final notifier = container.read(platesProvider.notifier);

      final future = notifier.separate('C:/designs/logo.png');
      notifier.cancel();

      expect(repository.cancelCalls, 1);
      expect(container.read(platesProvider).cancelling, isTrue);

      completer.completeError(const PlateCancelled());
      await future;

      final state = container.read(platesProvider);
      expect(state.busy, isFalse);
      expect(state.hasPlates, isFalse);
      expect(state.error, isNull);
      expect(state.cancelling, isFalse);
    });

    test('selects another plate and loads its own proxy', () async {
      final notifier = container.read(platesProvider.notifier);
      await notifier.separate('C:/designs/logo.png');

      await notifier.select(1);

      final state = container.read(platesProvider);
      expect(state.selectedPlateId, 1);
      expect(state.proxy?.rgbaBytes, repository.proxyFor(1).rgbaBytes);
      expect(repository.proxyCalls, 2);
    });

    test('updates plate options without re-separating', () async {
      final notifier = container.read(platesProvider.notifier);
      await notifier.separate('C:/designs/logo.png');

      await notifier.updateSettings(
        1,
        const PlateSettings(
          enabled: false,
          lpi: 45,
          angleDeg: 15,
          dotShape: 2,
        ),
      );

      final plate = container.read(platesProvider).plates[1];
      expect(plate.enabled, isFalse);
      expect(plate.lpi, 45);
      expect(plate.angleDeg, 15);
      expect(plate.dotShape, 2);
      expect(repository.separateCalls, 1);
      expect(repository.optionsCalls, 1);
    });

    test('surfaces a separation failure without keeping stale plates',
        () async {
      final notifier = container.read(platesProvider.notifier);
      await notifier.separate('C:/designs/logo.png');

      repository.separateError = const PlateFailure(
        'PP_ERR_LIMIT_EXCEEDED',
        code: PlateFailureCode.limitExceeded,
      );
      await notifier.separate('C:/designs/other.png', force: true);

      final state = container.read(platesProvider);
      expect(state.hasPlates, isFalse);
      expect(state.error, contains('PP_ERR_LIMIT_EXCEEDED'));
      expect(state.errorCode, PlateFailureCode.limitExceeded);
      expect(state.busy, isFalse);
    });

    test('clearError removes the technical details', () async {
      final notifier = container.read(platesProvider.notifier);
      repository.separateError = const PlateFailure('boom');
      await notifier.separate('C:/designs/logo.png');

      notifier.clearError();

      expect(container.read(platesProvider).error, isNull);
    });

    test('optimizes and stores suggestions', () async {
      final notifier = container.read(platesProvider.notifier);
      await notifier.separate('C:/designs/logo.png');

      await notifier.optimize(
        options: const PlateOptimizeOptions(maxDeltaE: 4),
      );

      final state = container.read(platesProvider);
      expect(state.optimizerRan, isTrue);
      expect(state.suggestions, hasLength(1));
      expect(repository.optimizeCalls, 1);
      expect(repository.lastOptimizeOptions?.maxDeltaE, 4);
      expect(state.busy, isFalse);
    });

    test('merges a suggestion and splits it back', () async {
      final notifier = container.read(platesProvider.notifier);
      await notifier.separate('C:/designs/logo.png');
      await notifier.optimize();
      final suggestion = container.read(platesProvider).suggestions.single;

      await notifier.mergeSuggestion(suggestion);

      var state = container.read(platesProvider);
      expect(repository.mergeCalls, 1);
      expect(state.plates, hasLength(2));
      expect(state.selectedPlateId, 0);
      expect(state.splitPlateId, 0);
      expect(state.suggestions, isEmpty);
      expect(state.optimizerRan, isFalse);
      expect(state.proxy, isNotNull);

      await notifier.splitLastMerge();

      state = container.read(platesProvider);
      expect(repository.splitCalls, 1);
      expect(state.plates, hasLength(3));
      expect(state.splitPlateId, isNull);
      expect(state.selectedPlateId, 0);
      expect(state.error, isNull);
    });

    test('clears suggestions when plate settings change', () async {
      final notifier = container.read(platesProvider.notifier);
      await notifier.separate('C:/designs/logo.png');
      await notifier.optimize();
      expect(container.read(platesProvider).suggestions, isNotEmpty);

      await notifier.updateSettings(0, const PlateSettings(lpi: 45));

      final state = container.read(platesProvider);
      expect(state.suggestions, isEmpty);
      expect(state.optimizerRan, isFalse);
    });

    test('maps an optimizer failure to a failure code', () async {
      final notifier = container.read(platesProvider.notifier);
      await notifier.separate('C:/designs/logo.png');
      repository.optimizeError = const PlateFailure(
        'PP_ERR_INVALID_ARG',
        code: PlateFailureCode.invalidArgument,
      );

      await notifier.optimize();

      final state = container.read(platesProvider);
      expect(state.errorCode, PlateFailureCode.invalidArgument);
      expect(state.busy, isFalse);
    });
  });
}

class _FakePlateRepository implements PlateRepository {
  final List<Plate> plates = <Plate>[
    _plate(0, coverage: 300),
    _plate(1, coverage: 200),
    _plate(2, coverage: 100),
  ];

  int separateCalls = 0;
  int proxyCalls = 0;
  int optionsCalls = 0;
  int optimizeCalls = 0;
  int mergeCalls = 0;
  int splitCalls = 0;
  int cancelCalls = 0;
  String? lastPath;
  int? lastColors;
  int? lastThreshold;
  bool? lastInvert;
  double? lastBgTolerance;
  bool lastSmartBg = false;
  PlateOptimizeOptions? lastOptimizeOptions;
  Completer<List<Plate>>? separateCompleter;
  Object? separateError;
  Object? optimizeError;
  List<Plate> _beforeMerge = const <Plate>[];

  List<PlateSuggestion> suggestions = const <PlateSuggestion>[
    PlateSuggestion(
      keepPlateId: 0,
      mergePlateId: 1,
      deltaE: 2.5,
      mergedCoveragePermille: 440,
    ),
  ];

  final Map<int, PlateProxy> _proxies = <int, PlateProxy>{};

  PlateProxy proxyFor(int id) => _proxies.putIfAbsent(
        id,
        () => PlateProxy(
          width: 2,
          height: 2,
          rgbaBytes: Uint8List.fromList(
            List<int>.generate(16, (index) => 255 - id),
          ),
        ),
      );

  @override
  Future<List<Plate>> separate(
    String sourcePath, {
    void Function(PlateProgress progress)? onProgress,
    int? colors,
    int? threshold,
    bool? invert,
    double? bgTolerance,
    bool smartBg = false,
  }) {
    separateCalls++;
    lastPath = sourcePath;
    lastColors = colors;
    lastThreshold = threshold;
    lastInvert = invert;
    lastBgTolerance = bgTolerance;
    lastSmartBg = smartBg;
    onProgress?.call(
      const PlateProgress(jobId: 1, progress: 0.5, stage: 4),
    );

    final completer = separateCompleter;
    if (completer != null) {
      return completer.future;
    }
    final failure = separateError;
    if (failure != null) {
      return Future<List<Plate>>.error(failure);
    }
    return Future<List<Plate>>.value(plates);
  }

  @override
  Future<List<Plate>> readPlates() => Future<List<Plate>>.value(plates);

  Map<String, Object?>? lastExecuteCommand;
  int undoCalls = 0;

  @override
  Future<Map<String, Object?>> executeCommand(
    Map<String, Object?> command,
  ) async {
    executeCommandCalls++;
    lastExecuteCommand = command;
    return <String, Object?>{
      'name': command['name'],
      'plate_count': plates.length,
      'colors': 0,
      'threshold': -1,
    };
  }

  @override
  Future<Map<String, Object?>> commandUndo() async {
    undoCalls++;
    return <String, Object?>{
      'name': 'set_plate_enabled',
      'colors': 0,
      'threshold': -1,
    };
  }

  int selectionClickCalls = 0;
  int selectionRectCalls = 0;
  int clearSelectionCalls = 0;
  int executeCommandCalls = 0;

  @override
  Future<void> selectionClick(double x, double y) async {
    selectionClickCalls++;
  }

  @override
  Future<void> selectionRect(double x0, double y0, double x1, double y1) async {
    selectionRectCalls++;
  }

  @override
  Future<void> clearSelection() async {
    clearSelectionCalls++;
  }

  int strokeCalls = 0;
  int strokeUndoCalls = 0;
  int strokeRedoCalls = 0;
  bool _strokeCanUndo = false;

  @override
  Future<void> applyStroke(
    int plateId,
    List<double> xyPoints,
    double radiusPx, {
    required bool erase,
  }) async {
    strokeCalls++;
    _strokeCanUndo = true;
  }

  @override
  Future<bool> undoStroke(int plateId) async {
    strokeUndoCalls++;
    _strokeCanUndo = false;
    return true;
  }

  @override
  Future<bool> redoStroke(int plateId) async {
    strokeRedoCalls++;
    _strokeCanUndo = true;
    return true;
  }

  @override
  Future<({bool canUndo, bool canRedo})> plateHistory(int plateId) async {
    return (canUndo: _strokeCanUndo, canRedo: false);
  }

  @override
  Future<PlateProxy> readProxy(int plateId) {
    proxyCalls++;
    return Future<PlateProxy>.value(proxyFor(plateId));
  }

  @override
  Future<Plate> setOptions(int plateId, PlateSettings settings) {
    optionsCalls++;
    final current = plates[plateId];
    final updated = current.copyWith(
      enabled: settings.enabled,
      lpi: settings.lpi,
      angleDeg: settings.angleDeg,
      dotShape: settings.dotShape,
    );
    plates[plateId] = updated;
    return Future<Plate>.value(updated);
  }

  @override
  Future<List<PlateSuggestion>> optimize(PlateOptimizeOptions options) {
    optimizeCalls++;
    lastOptimizeOptions = options;
    final failure = optimizeError;
    if (failure != null) {
      return Future<List<PlateSuggestion>>.error(failure);
    }
    return Future<List<PlateSuggestion>>.value(suggestions);
  }

  @override
  Future<List<Plate>> mergePlates(int keepPlateId, int mergePlateId) {
    mergeCalls++;
    _beforeMerge = List<Plate>.of(plates);
    final keep = plates[keepPlateId];
    final merge = plates[mergePlateId];
    final keptIndex = keepPlateId - (mergePlateId < keepPlateId ? 1 : 0);
    final mergedCoverage = keep.coveragePermille > merge.coveragePermille
        ? keep.coveragePermille
        : merge.coveragePermille;

    final result = <Plate>[
      for (var i = 0; i < plates.length; i++)
        if (i != mergePlateId) plates[i],
    ];
    result[keptIndex] = Plate(
      id: keptIndex,
      name: keep.name,
      kind: keep.kind,
      inkRgb: keep.inkRgb,
      enabled: keep.enabled,
      lpi: keep.lpi,
      angleDeg: keep.angleDeg,
      dotShape: keep.dotShape,
      coveragePermille: mergedCoverage,
    );
    plates
      ..clear()
      ..addAll(<Plate>[
        for (var i = 0; i < result.length; i++)
          Plate(
            id: i,
            name: result[i].name,
            kind: result[i].kind,
            inkRgb: result[i].inkRgb,
            enabled: result[i].enabled,
            lpi: result[i].lpi,
            angleDeg: result[i].angleDeg,
            dotShape: result[i].dotShape,
            coveragePermille: result[i].coveragePermille,
          ),
      ]);
    return Future<List<Plate>>.value(List<Plate>.of(plates));
  }

  @override
  Future<List<Plate>> splitPlate(int plateId) {
    splitCalls++;
    plates
      ..clear()
      ..addAll(_beforeMerge);
    return Future<List<Plate>>.value(List<Plate>.of(plates));
  }

  @override
  void cancelSeparation() {
    cancelCalls++;
  }

  @override
  Future<void> close() async {}
}

Plate _plate(int id, {required int coverage}) {
  return Plate(
    id: id,
    name: 'Spot $id',
    kind: PlateKind.spot,
    inkRgb: 0x143A44 + id,
    enabled: true,
    lpi: 0,
    angleDeg: 0,
    dotShape: 0,
    coveragePermille: coverage,
  );
}
