import 'dart:typed_data';
import 'dart:ui' as ui;

import 'package:flutter/material.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:virtual_design/v2/app/v2_app.dart';
import 'package:virtual_design/v2/features/artwork/application/artwork_repository.dart';
import 'package:virtual_design/v2/features/artwork/domain/artwork_import.dart';
import 'package:virtual_design/v2/features/artwork/presentation/preview_decoder.dart';
import 'package:virtual_design/v2/features/job_setup/domain/job_setup.dart';

void main() {
  testWidgets('opens in Arabic with an RTL layout', (tester) async {
    _setDesktopSize(tester);
    await _pumpApp(tester);

    expect(find.text('استوديو تجهيز السلك سكرين'), findsOneWidget);
    expect(find.text('بيانات المهمة'), findsOneWidget);
    expect(find.text('لا يوجد تصميم بعد'), findsOneWidget);

    final context = tester.element(find.text('بيانات المهمة'));
    expect(Directionality.of(context), TextDirection.rtl);
  });

  testWidgets('language button switches the shell to English LTR', (
    tester,
  ) async {
    _setDesktopSize(tester);
    await _pumpApp(tester);

    await tester.tap(find.text('English'));
    await tester.pumpAndSettle();

    expect(find.text('Screen prepress studio'), findsOneWidget);
    expect(find.text('Job details'), findsOneWidget);
    final context = tester.element(find.text('Job details'));
    expect(Directionality.of(context), TextDirection.ltr);
  });

  testWidgets('paper preset updates the template summary', (tester) async {
    _setDesktopSize(tester);
    await _pumpApp(tester);

    expect(find.textContaining('3508'), findsOneWidget);

    await tester.tap(find.byType(DropdownButtonFormField<PaperPreset>));
    await tester.pumpAndSettle();
    await tester.tap(find.text('A4 — 210 × 297 مم').last);
    await tester.pumpAndSettle();

    expect(find.textContaining('2480'), findsOneWidget);
    expect(find.textContaining('A4 — 210 × 297 مم'), findsWidgets);
  });

  testWidgets('custom sheet size updates the pixel summary', (tester) async {
    _setDesktopSize(tester);
    await _pumpApp(tester);

    await tester.tap(find.byType(DropdownButtonFormField<PaperPreset>));
    await tester.pumpAndSettle();
    await tester.tap(find.text('مقاس مخصص').last);
    await tester.pumpAndSettle();

    expect(find.text('العرض (مم)'), findsOneWidget);
    expect(find.text('الارتفاع (مم)'), findsOneWidget);

    final fields = find.byType(TextFormField);
    await tester.enterText(fields.at(1), '120');
    await tester.enterText(fields.at(2), '180');
    await tester.pumpAndSettle();

    expect(find.textContaining('1417'), findsOneWidget);
    expect(find.textContaining('120 × 180 مم'), findsWidgets);
  });

  testWidgets('locks the custom width-height ratio like a design tool', (
    tester,
  ) async {
    _setDesktopSize(tester);
    await _pumpApp(tester);

    await tester.tap(find.byType(DropdownButtonFormField<PaperPreset>));
    await tester.pumpAndSettle();
    await tester.tap(find.text('مقاس مخصص').last);
    await tester.pumpAndSettle();

    final fields = find.byType(TextFormField);
    await tester.enterText(fields.at(1), '500');
    await tester.enterText(fields.at(2), '700');
    await tester.pumpAndSettle();

    await tester.tap(find.byTooltip('قفل نسبة العرض والارتفاع'));
    await tester.pumpAndSettle();
    expect(
      find.text(
        'النسبة مقفولة — تعديل العرض أو الارتفاع يضبط البُعد الآخر تلقائياً.',
      ),
      findsOneWidget,
    );

    await tester.enterText(fields.at(2), '1400');
    await tester.pumpAndSettle();

    expect(
      tester.widget<TextFormField>(fields.at(1)).controller?.text,
      '1000',
    );
    expect(find.textContaining('1000 × 1400 مم'), findsWidgets);

    await tester.tap(find.byTooltip('إلغاء قفل نسبة العرض والارتفاع'));
    await tester.pumpAndSettle();
    await tester.enterText(fields.at(2), '700');
    await tester.pumpAndSettle();

    expect(
      tester.widget<TextFormField>(fields.at(1)).controller?.text,
      '1000',
    );
  });

  testWidgets('import is blocked until the job name is filled', (tester) async {
    _setDesktopSize(tester);
    final picker = _FakePicker();
    await _pumpApp(tester, picker: picker);

    await tester.tap(find.text('استيراد تصميم'));
    await tester.pump();

    expect(picker.calls, 0);
    expect(find.text('اكتب اسم المهمة.'), findsAtLeastNWidgets(1));
  });

  testWidgets('imports artwork and shows its metadata', (tester) async {
    _setDesktopSize(tester);
    final repository = _FakeRepository();
    final picker = _FakePicker(path: 'C:/designs/logo.png');
    final previewImage = await tester.runAsync(
      () => createTestImage(width: 2, height: 2),
    );
    await _pumpApp(
      tester,
      repository: repository,
      picker: picker,
      previewImage: previewImage,
    );

    await tester.enterText(find.byType(TextFormField), 'مطعم النيل');
    await tester.tap(find.text('استيراد تصميم'));
    await tester.pumpAndSettle();

    expect(picker.calls, 1);
    expect(repository.calls, 1);
    expect(repository.lastPath, 'C:/designs/logo.png');
    expect(find.textContaining('logo.png'), findsOneWidget);
    expect(find.text('2 قناة'), findsOneWidget);
    expect(find.byType(RawImage), findsOneWidget);
  });

  testWidgets('shows a localized error with retry details', (tester) async {
    _setDesktopSize(tester);
    final repository = _FakeRepository(fail: true);
    final previewImage = await tester.runAsync(
      () => createTestImage(width: 2, height: 2),
    );
    await _pumpApp(
      tester,
      repository: repository,
      picker: _FakePicker(),
      previewImage: previewImage,
    );

    await tester.enterText(find.byType(TextFormField), 'مطعم النيل');
    await tester.tap(find.text('استيراد تصميم'));
    await tester.pumpAndSettle();

    expect(find.text('تعذّر استيراد التصميم'), findsOneWidget);

    await tester.tap(find.text('التفاصيل التقنية'));
    await tester.pumpAndSettle();
    expect(find.text('boom'), findsOneWidget);

    repository.fail = false;
    await tester.tap(find.text('إعادة المحاولة'));
    await tester.pumpAndSettle();

    expect(repository.calls, 2);
    expect(find.byType(RawImage), findsOneWidget);
  });
}

Future<void> _pumpApp(
  WidgetTester tester, {
  _FakeRepository? repository,
  _FakePicker? picker,
  ui.Image? previewImage,
}) async {
  await tester.pumpWidget(
    ProviderScope(
      overrides: [
        artworkRepositoryProvider.overrideWithValue(
          repository ?? _FakeRepository(),
        ),
        artworkPickerProvider.overrideWithValue(picker ?? _FakePicker()),
        if (previewImage != null)
          previewImageDecoderProvider.overrideWithValue(
            (artwork) async => previewImage,
          ),
      ],
      child: const V2App(),
    ),
  );
  await tester.pumpAndSettle();
}

void _setDesktopSize(WidgetTester tester) {
  tester.view.physicalSize = const Size(1400, 900);
  tester.view.devicePixelRatio = 1;
  addTearDown(tester.view.reset);
}

class _FakeRepository implements ArtworkRepository {
  _FakeRepository({this.fail = false});

  bool fail;
  int calls = 0;
  String? lastPath;

  @override
  Future<ArtworkImport> importFile(String path) async {
    calls++;
    lastPath = path;
    if (fail) {
      throw const ArtworkImportFailure('boom');
    }
    return ArtworkImport(
      fileName: 'logo.png',
      sourcePath: path,
      width: 2,
      height: 2,
      sourceChannels: 2,
      bitDepth: 8,
      hasAlpha: false,
      previewWidth: 2,
      previewHeight: 2,
      rgbaBytes: Uint8List.fromList(List<int>.filled(16, 255)),
    );
  }
}

class _FakePicker implements ArtworkPicker {
  _FakePicker({this.path = 'C:/designs/logo.png'});

  final String? path;
  int calls = 0;

  @override
  Future<String?> pickImage({required String dialogTitle}) async {
    calls++;
    return path;
  }
}
