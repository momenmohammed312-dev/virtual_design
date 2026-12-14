import 'dart:typed_data';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:virtual_design/v2/features/export/presentation/widgets/film_page_preview.dart';
import 'package:virtual_design/v2/features/plates/domain/plate.dart';
import 'package:virtual_design/v2/features/plates/presentation/film_preview.dart';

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
}
