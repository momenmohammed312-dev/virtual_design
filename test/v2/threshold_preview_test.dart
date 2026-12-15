import 'dart:typed_data';

import 'package:flutter_test/flutter_test.dart';
import 'package:virtual_design/v2/features/plates/domain/threshold_preview.dart';

/// Pure transform behind the live threshold slider preview (RESEARCH-005 S-4).
Uint8List _rgba(List<(int, int, int, int)> pixels) {
  final bytes = Uint8List(pixels.length * 4);
  for (var i = 0; i < pixels.length; i++) {
    bytes[i * 4] = pixels[i].$1;
    bytes[i * 4 + 1] = pixels[i].$2;
    bytes[i * 4 + 2] = pixels[i].$3;
    bytes[i * 4 + 3] = pixels[i].$4;
  }
  return bytes;
}

void main() {
  group('applyInkThresholdPreview', () {
    test('black is ink and white is empty at a mid threshold', () {
      final result = applyInkThresholdPreview(
        _rgba(<(int, int, int, int)>[
          (0, 0, 0, 255),
          (255, 255, 255, 255),
        ]),
        2,
        1,
        50,
      );

      expect(result.width, 2);
      expect(result.height, 1);
      expect(result.bytes[0], 26); // ink
      expect(result.bytes[4], 255); // empty
    });

    test('transparent pixels are always empty', () {
      final result = applyInkThresholdPreview(
        _rgba(<(int, int, int, int)>[(0, 0, 0, 0)]),
        1,
        1,
        100,
      );

      expect(result.bytes[0], 255);
    });

    test('threshold 100 inks everything visible', () {
      final result = applyInkThresholdPreview(
        _rgba(<(int, int, int, int)>[(255, 255, 255, 255)]),
        1,
        1,
        100,
      );

      expect(result.bytes[0], 26);
    });

    test('threshold 0 inks only pure black', () {
      final result = applyInkThresholdPreview(
        _rgba(<(int, int, int, int)>[
          (0, 0, 0, 255),
          (10, 10, 10, 255),
        ]),
        2,
        1,
        0,
      );

      expect(result.bytes[0], 26);
      expect(result.bytes[4], 255);
    });

    test('inverted preview inks light pixels instead', () {
      final result = applyInkThresholdPreview(
        _rgba(<(int, int, int, int)>[
          (255, 255, 255, 255),
          (0, 0, 0, 255),
        ]),
        2,
        1,
        90,
        invert: true,
      );

      expect(result.bytes[0], 26);
      expect(result.bytes[4], 255);
    });

    test('background tolerance empties corner-coloured pixels', () {
      final pixels = _rgba(<(int, int, int, int)>[
        (255, 255, 255, 255),
        (210, 210, 210, 255),
        (255, 255, 255, 255),
      ]);
      // Control: the mid-gray pixel is ink at threshold 90 without bg.
      final withoutBg = applyInkThresholdPreview(pixels, 3, 1, 90);
      expect(withoutBg.bytes[4], 26);

      // Both corners are white, so the gray pixel (distance ~78 in RGB,
      // within 40*2.2) is emptied by the background tolerance.
      final withBg = applyInkThresholdPreview(
        pixels,
        3,
        1,
        90,
        bgTolerance: 40,
      );
      expect(withBg.bytes[4], 255);
    });

    test('wide previews are sampled at stride 2', () {
      final pixels = List<(int, int, int, int)>.filled(
        1000,
        (0, 0, 0, 255),
      );
      final result = applyInkThresholdPreview(_rgba(pixels), 1000, 1, 50);

      expect(result.width, 500);
      expect(result.bytes.length, 500 * 4);
    });
  });
}
