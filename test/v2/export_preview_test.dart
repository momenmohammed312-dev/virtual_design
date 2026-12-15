import 'dart:typed_data';

import 'package:flutter/material.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:virtual_design/v2/app/v2_theme.dart';
import 'package:virtual_design/v2/features/artwork/application/artwork_notifier.dart';
import 'package:virtual_design/v2/features/artwork/domain/artwork_import.dart';
import 'package:virtual_design/v2/features/export/application/export_repository.dart';
import 'package:virtual_design/v2/features/export/domain/export_film.dart';
import 'package:virtual_design/v2/features/export/presentation/export_screen.dart';
import 'package:virtual_design/v2/features/export/presentation/widgets/film_page_preview.dart';
import 'package:virtual_design/v2/features/plates/application/plate_repository.dart';
import 'package:virtual_design/v2/features/plates/application/plates_notifier.dart';
import 'package:virtual_design/v2/features/plates/domain/plate.dart';
import 'package:virtual_design/v2/features/plates/presentation/film_preview.dart';
import 'package:virtual_design/v2/l10n/gen/v2_localizations.dart';

/// The export page preview must paint its geometry with the artwork image
/// inside the placement rectangle (not an empty box).
void main() {
  const scene = FilmPageScene(
    sheetWidthMm: 210,
    sheetHeightMm: 297,
    marginMm: 10,
    artworkXmm: 10,
    artworkYmm: 10,
    artworkWidthMm: 190,
    artworkHeightMm: 277,
    showMarks: true,
  );

  testWidgets('paints geometry with the artwork image', (tester) async {
    final image = await tester.runAsync(
      () => decodePlateProxy(
        PlateProxy(
          width: 2,
          height: 2,
          rgbaBytes: Uint8List.fromList(List<int>.filled(16, 255)),
        ),
      ),
    );
    addTearDown(() => image?.dispose());

    await tester.pumpWidget(
      MaterialApp(home: FilmPagePreview(scene: scene.withImage(image))),
    );
    await tester.pump();

    expect(
      find.descendant(
        of: find.byType(FilmPagePreview),
        matching: find.byType(CustomPaint),
      ),
      findsOneWidget,
    );
    expect(tester.takeException(), isNull);
  });

  testWidgets('still paints geometry without an image', (tester) async {
    await tester.pumpWidget(
      const MaterialApp(home: FilmPagePreview(scene: scene)),
    );
    await tester.pump();

    expect(
      find.descendant(
        of: find.byType(FilmPagePreview),
        matching: find.byType(CustomPaint),
      ),
      findsOneWidget,
    );
    expect(tester.takeException(), isNull);
  });

  testWidgets(
    'target height axis shows critical effective DPI in RTL',
    (tester) async {
      tester.view.physicalSize = const Size(1400, 900);
      tester.view.devicePixelRatio = 1;
      addTearDown(tester.view.reset);

      await tester.pumpWidget(
        ProviderScope(
          overrides: [
            plateRepositoryProvider.overrideWithValue(_FakePlateRepository()),
            platesProvider.overrideWith(() => _SeededPlatesNotifier()),
            artworkProvider.overrideWith(() => _FakeArtworkNotifier()),
            exportFilmRepositoryProvider
                .overrideWithValue(_FakeExportRepository()),
          ],
          child: MaterialApp(
            locale: const Locale('ar'),
            localizationsDelegates: V2Localizations.localizationsDelegates,
            supportedLocales: V2Localizations.supportedLocales,
            theme: V2Theme.light(),
            home: const ExportScreen(),
          ),
        ),
      );
      await tester.pumpAndSettle();

      final context = tester.element(find.byType(AppBar).first);
      expect(Directionality.of(context), TextDirection.rtl);

      final targetSwitch = find.descendant(
        of: find.ancestor(
          of: find.text('مقاس مستهدف محدد للرسم'),
          matching: find.byType(SwitchListTile),
        ),
        matching: find.byType(Switch),
      );
      await tester.ensureVisible(targetSwitch);
      await tester.tap(targetSwitch);
      await tester.pumpAndSettle();

      expect(find.text('الطول'), findsOneWidget);
      await tester.ensureVisible(find.text('الطول'));
      await tester.tap(find.text('الطول'));
      await tester.pumpAndSettle();

      final field =
          find.widgetWithText(TextField, 'طول الحبر الفعلي (مم)');
      expect(field, findsOneWidget);
      await tester.ensureVisible(field);
      await tester.enterText(field, '200');
      await tester.pumpAndSettle();

      expect(find.textContaining('الدقة الفعالة'), findsOneWidget);
      expect(find.textContaining('منخفضة جداً'), findsOneWidget);
      expect(tester.takeException(), isNull);
    },
  );
}

final class _SeededPlatesNotifier extends PlatesNotifier {
  @override
  PlatesState build() => const PlatesState(
        sourcePath: 'C:/designs/tiny.png',
        plates: [
          Plate(
            id: 0,
            name: 'Spot 0',
            kind: PlateKind.spot,
            inkRgb: 0x143A44,
            enabled: true,
            lpi: 0,
            angleDeg: 0,
            dotShape: 0,
            coveragePermille: 300,
          ),
        ],
        selectedPlateId: 0,
      );
}

final class _FakeArtworkNotifier extends ArtworkNotifier {
  @override
  Future<ArtworkImport?> build() async => ArtworkImport(
        fileName: 'tiny.png',
        sourcePath: 'C:/designs/tiny.png',
        width: 120,
        height: 154,
        sourceChannels: 4,
        bitDepth: 8,
        hasAlpha: false,
        previewWidth: 120,
        previewHeight: 154,
        rgbaBytes: Uint8List(120 * 154 * 4),
      );
}

final class _FakeExportRepository implements FilmExportRepository {
  @override
  Future<void> exportPdf(
    ExportRequest request, {
    void Function(ExportProgress progress)? onProgress,
  }) async {}

  @override
  void cancelExport() {}
}

final class _FakePlateRepository implements PlateRepository {
  final List<Plate> _plates = const [
    Plate(
      id: 0,
      name: 'Spot 0',
      kind: PlateKind.spot,
      inkRgb: 0x143A44,
      enabled: true,
      lpi: 0,
      angleDeg: 0,
      dotShape: 0,
      coveragePermille: 300,
    ),
  ];

  @override
  Future<List<Plate>> separate(
    String sourcePath, {
    void Function(PlateProgress progress)? onProgress,
    int? colors,
    int? threshold,
    bool? invert,
    double? bgTolerance,
    bool smartBg = false,
  }) async =>
      _plates;

  @override
  Future<PlateProxy> readProxy(int plateId) async => PlateProxy(
        width: 2,
        height: 2,
        rgbaBytes: Uint8List.fromList(List<int>.filled(16, 0)),
      );

  @override
  Future<List<Plate>> readPlates() async => _plates;

  @override
  Future<Map<String, Object?>> executeCommand(
    Map<String, Object?> command,
  ) async =>
      <String, Object?>{'name': command['name']};

  @override
  Future<Map<String, Object?>> commandUndo() async =>
      <String, Object?>{'name': 'set_plate_enabled', 'colors': 0, 'threshold': -1};

  @override
  Future<void> selectionClick(double x, double y) async {}

  @override
  Future<void> selectionRect(double x0, double y0, double x1, double y1) async {}

  @override
  Future<void> clearSelection() async {}

  @override
  Future<void> applyStroke(
    int plateId,
    List<double> xyPoints,
    double radiusPx, {
    required bool erase,
  }) async {}

  @override
  Future<bool> undoStroke(int plateId) async => false;

  @override
  Future<bool> redoStroke(int plateId) async => false;

  @override
  Future<({bool canUndo, bool canRedo})> plateHistory(int plateId) async =>
      (canUndo: false, canRedo: false);

  @override
  Future<Plate> setOptions(int plateId, PlateSettings settings) async =>
      _plates.first;

  @override
  Future<List<PlateSuggestion>> optimize(PlateOptimizeOptions options) async =>
      const <PlateSuggestion>[];

  @override
  Future<List<Plate>> mergePlates(int keepPlateId, int mergePlateId) async =>
      _plates;

  @override
  Future<List<Plate>> splitPlate(int plateId) async => _plates;

  @override
  void cancelSeparation() {}

  @override
  Future<void> close() async {}
}
