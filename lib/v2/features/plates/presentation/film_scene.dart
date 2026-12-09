import 'dart:math' as math;
import 'dart:ui' as ui;

import 'package:flutter/material.dart';

/// Everything the film painter needs, as one comparable value.
@immutable
final class FilmScene {
  const FilmScene({required this.image, required this.negative});

  final ui.Image image;

  /// Negative preview inverts the proxy so paper reads black.
  final bool negative;

  @override
  bool operator ==(Object other) {
    return identical(this, other) ||
        other is FilmScene &&
            identical(other.image, image) &&
            other.negative == negative;
  }

  @override
  int get hashCode => Object.hash(identityHashCode(image), negative);
}

/// Paints one plate preview, centred and aspect-preserving.
///
/// The painter is deliberately dumb: it reads [FilmScene] and draws. The view
/// owns decoding and disposal, so `shouldRepaint` is a single value compare.
class FilmPainter extends CustomPainter {
  const FilmPainter(this.scene);

  final FilmScene scene;

  static final ColorFilter _invert = ColorFilter.matrix(<double>[
    -1, 0, 0, 0, 255, //
    0, -1, 0, 0, 255, //
    0, 0, -1, 0, 255, //
    0, 0, 0, 1, 0, //
  ]);

  @override
  void paint(Canvas canvas, Size size) {
    final background = Paint()
      ..color = scene.negative ? const Color(0xFF101010) : const Color(0xFFF7F4ED);
    canvas.drawRect(Offset.zero & size, background);

    if (size.width <= 0 || size.height <= 0) {
      return;
    }

    final image = scene.image;
    final scale = math.min(
      size.width / image.width,
      size.height / image.height,
    );
    final destination = Rect.fromCenter(
      center: size.center(Offset.zero),
      width: image.width * scale,
      height: image.height * scale,
    );
    final paint = Paint()
      ..filterQuality = FilterQuality.medium
      ..colorFilter = scene.negative ? _invert : null;
    canvas.drawImageRect(
      image,
      Rect.fromLTWH(0, 0, image.width.toDouble(), image.height.toDouble()),
      destination,
      paint,
    );
  }

  @override
  bool shouldRepaint(FilmPainter oldDelegate) => oldDelegate.scene != scene;
}
