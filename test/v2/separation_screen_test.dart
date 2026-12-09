import 'dart:async';
import 'dart:typed_data';
import 'dart:ui' as ui;

import 'package:flutter/material.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:virtual_design/v2/app/v2_theme.dart';
import 'package:virtual_design/v2/features/plates/application/plate_repository.dart';
import 'package:virtual_design/v2/features/plates/domain/plate.dart';
import 'package:virtual_design/v2/features/plates/presentation/film_preview.dart';
import 'package:virtual_design/v2/features/plates/presentation/separation_screen.dart';
import 'package:virtual_design/v2/l10n/gen/v2_localizations.dart';

void main() {
  testWidgets('renders the plate table and film preview in RTL', (tester) async {
    _setDesktopSize(tester);
    final image = await tester.runAsync(
      () => createTestImage(width: 2, height: 2),
    );
    final repository = _FakePlateRepository();
    await _pumpScreen(tester, repository: repository, image: image!);

    expect(find.text('الشبلونات'), findsOneWidget);
    expect(find.text('Spot 0'), findsOneWidget);
    expect(find.text('Spot 1'), findsOneWidget);
    expect(find.byKey(const ValueKey<String>('filmPreview')), findsOneWidget);
    expect(repository.separateCalls, 1);

    final context = tester.element(find.text('الشبلونات'));
    expect(Directionality.of(context), TextDirection.rtl);
  });

  testWidgets('disabling a plate updates it through the repository',
      (tester) async {
    _setDesktopSize(tester);
    final image = await tester.runAsync(
      () => createTestImage(width: 2, height: 2),
    );
    final repository = _FakePlateRepository();
    await _pumpScreen(tester, repository: repository, image: image!);

    await tester.tap(find.byType(Switch).first);
    await tester.pumpAndSettle();

    expect(repository.optionsCalls, 1);
    expect(repository.lastSettings?.enabled, isFalse);
    expect(repository.lastPlateId, 0);
  });

  testWidgets('rejects an LPI outside the ABI range', (tester) async {
    _setDesktopSize(tester);
    final image = await tester.runAsync(
      () => createTestImage(width: 2, height: 2),
    );
    final repository = _FakePlateRepository();
    await _pumpScreen(tester, repository: repository, image: image!);

    final lpiField = find.byType(TextField).first;
    await tester.ensureVisible(lpiField);
    await tester.enterText(lpiField, '999');
    await tester.ensureVisible(find.text('تطبيق'));
    await tester.tap(find.text('تطبيق'));
    await tester.pumpAndSettle();

    expect(find.text('أدخل 0 أو قيمة بين 10 و300.'), findsOneWidget);
    expect(repository.optionsCalls, 0);
  });

  testWidgets('maps a limit-exceeded failure to a localized message',
      (tester) async {
    _setDesktopSize(tester);
    final repository = _FakePlateRepository()
      ..separateError = const PlateFailure(
        'PP_ERR_LIMIT_EXCEEDED: 33 inks',
        code: PlateFailureCode.limitExceeded,
      );
    await _pumpScreen(tester, repository: repository, image: null);

    expect(find.text('عدد الألوان يتجاوز الحد'), findsOneWidget);
    expect(
      find.textContaining('الحد الأقصى 32 حبراً'),
      findsOneWidget,
    );
    expect(find.text('تعذّر فصل الألوان'), findsNothing);
  });

  testWidgets('shows native progress and cancels cooperatively',
      (tester) async {
    _setDesktopSize(tester);
    final repository = _FakePlateRepository()
      ..separateCompleter = Completer<List<Plate>>();
    await _pumpScreen(
      tester,
      repository: repository,
      image: null,
      settle: false,
    );

    await tester.pump();
    await tester.pump();

    expect(find.text('42%'), findsOneWidget);
    expect(find.text('إلغاء الفصل'), findsOneWidget);

    await tester.tap(find.text('إلغاء الفصل'));
    await tester.pump();

    expect(repository.cancelCalls, 1);
    expect(find.text('جارٍ الإلغاء…'), findsOneWidget);

    repository.separateCompleter!.completeError(const PlateCancelled());
    await tester.pumpAndSettle();

    expect(find.text('لم يُعثر على ألوان قابلة للفصل في هذا التصميم.'),
        findsOneWidget);
  });
}

Future<void> _pumpScreen(
  WidgetTester tester, {
  required _FakePlateRepository repository,
  required ui.Image? image,
  bool settle = true,
}) async {
  await tester.pumpWidget(
    ProviderScope(
      overrides: [
        plateRepositoryProvider.overrideWithValue(repository),
        if (image != null)
          plateImageDecoderProvider.overrideWithValue(
            (proxy) async => image,
          ),
      ],
      child: MaterialApp(
        locale: const Locale('ar'),
        localizationsDelegates: V2Localizations.localizationsDelegates,
        supportedLocales: V2Localizations.supportedLocales,
        theme: V2Theme.light(),
        home: const SeparationScreen(sourcePath: 'C:/designs/logo.png'),
      ),
    ),
  );
  if (settle) {
    await tester.pumpAndSettle();
  }
}

void _setDesktopSize(WidgetTester tester) {
  tester.view.physicalSize = const Size(1400, 900);
  tester.view.devicePixelRatio = 1;
  addTearDown(tester.view.reset);
}

class _FakePlateRepository implements PlateRepository {
  final List<Plate> plates = <Plate>[
    _plate(0, coverage: 300),
    _plate(1, coverage: 200),
  ];

  int separateCalls = 0;
  int cancelCalls = 0;
  int optionsCalls = 0;
  int? lastPlateId;
  PlateSettings? lastSettings;
  Completer<List<Plate>>? separateCompleter;
  Object? separateError;

  @override
  Future<List<Plate>> separate(
    String sourcePath, {
    void Function(PlateProgress progress)? onProgress,
  }) {
    separateCalls++;
    onProgress?.call(
      const PlateProgress(jobId: 1, progress: 0.42, stage: 5),
    );
    final failure = separateError;
    if (failure != null) {
      return Future<List<Plate>>.error(failure);
    }
    final completer = separateCompleter;
    if (completer != null) {
      return completer.future;
    }
    return Future<List<Plate>>.value(plates);
  }

  @override
  Future<PlateProxy> readProxy(int plateId) {
    return Future<PlateProxy>.value(
      PlateProxy(
        width: 2,
        height: 2,
        rgbaBytes: Uint8List.fromList(List<int>.filled(16, 255 - plateId)),
      ),
    );
  }

  @override
  Future<Plate> setOptions(int plateId, PlateSettings settings) {
    optionsCalls++;
    lastPlateId = plateId;
    lastSettings = settings;
    final updated = plates[plateId].copyWith(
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
