import 'dart:async';
import 'dart:typed_data';

import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:virtual_design/v2/features/plates/application/plate_repository.dart';
import 'package:virtual_design/v2/features/plates/application/plates_notifier.dart';
import 'package:virtual_design/v2/features/plates/domain/plate.dart';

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

    test('surfaces a separation failure without keeping stale plates', () async {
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
  int cancelCalls = 0;
  String? lastPath;
  Completer<List<Plate>>? separateCompleter;
  Object? separateError;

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
  }) {
    separateCalls++;
    lastPath = sourcePath;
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
