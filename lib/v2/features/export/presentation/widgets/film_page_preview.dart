import 'dart:ui' as ui;

import 'package:flutter/material.dart';

/// Immutable geometry of one film page, in millimetres (page origin
/// top-left, matching `PrintGeometry`). The painter is a dumb renderer of
/// this value; `shouldRepaint` is a single value comparison.
@immutable
final class FilmPageScene {
  const FilmPageScene({
    required this.sheetWidthMm,
    required this.sheetHeightMm,
    required this.marginMm,
    required this.artworkXmm,
    required this.artworkYmm,
    required this.artworkWidthMm,
    required this.artworkHeightMm,
    required this.showMarks,
    this.artworkImage,
  });

  final double sheetWidthMm;
  final double sheetHeightMm;
  final double marginMm;
  final double artworkXmm;
  final double artworkYmm;
  final double artworkWidthMm;
  final double artworkHeightMm;
  final bool showMarks;

  /// Optional source artwork painted inside the artwork rectangle.
  final ui.Image? artworkImage;

  /// Same geometry with the artwork image attached (or replaced).
  FilmPageScene withImage(ui.Image? image) {
    return FilmPageScene(
      sheetWidthMm: sheetWidthMm,
      sheetHeightMm: sheetHeightMm,
      marginMm: marginMm,
      artworkXmm: artworkXmm,
      artworkYmm: artworkYmm,
      artworkWidthMm: artworkWidthMm,
      artworkHeightMm: artworkHeightMm,
      showMarks: showMarks,
      artworkImage: image,
    );
  }

  @override
  bool operator ==(Object other) {
    return identical(this, other) ||
        other is FilmPageScene &&
            other.sheetWidthMm == sheetWidthMm &&
            other.sheetHeightMm == sheetHeightMm &&
            other.marginMm == marginMm &&
            other.artworkXmm == artworkXmm &&
            other.artworkYmm == artworkYmm &&
            other.artworkWidthMm == artworkWidthMm &&
            other.artworkHeightMm == artworkHeightMm &&
            other.showMarks == showMarks &&
            identical(other.artworkImage, artworkImage);
  }

  @override
  int get hashCode => Object.hash(
        sheetWidthMm,
        sheetHeightMm,
        marginMm,
        artworkXmm,
        artworkYmm,
        artworkWidthMm,
        artworkHeightMm,
        showMarks,
        artworkImage,
      );
}

/// Pure geometry preview of the film page the writer will produce:
/// sheet, printable margin, registration crosses and the artwork rectangle
/// after placement. No mask pixels are drawn (RESEARCH-003 D-03).
class FilmPagePreview extends StatelessWidget {
  const FilmPagePreview({super.key, required this.scene});

  final FilmPageScene scene;

  @override
  Widget build(BuildContext context) {
    return AspectRatio(
      aspectRatio: scene.sheetWidthMm / scene.sheetHeightMm,
      child: CustomPaint(
        painter: _FilmPagePainter(scene, Theme.of(context).colorScheme),
        child: const SizedBox.expand(),
      ),
    );
  }
}

class _FilmPagePainter extends CustomPainter {
  const _FilmPagePainter(this.scene, this.scheme);

  final FilmPageScene scene;
  final ColorScheme scheme;

  static const double _markInsetMm = 5.0;
  static const double _markLengthMm = 6.0;

  @override
  void paint(Canvas canvas, Size size) {
    final scene = this.scene;
    final scale = (size.width / scene.sheetWidthMm)
        .clamp(0.0, size.height / scene.sheetHeightMm)
        .toDouble();
    final originX = (size.width - scene.sheetWidthMm * scale) / 2;
    final originY = (size.height - scene.sheetHeightMm * scale) / 2;

    Offset point(double xMm, double yMm) =>
        Offset(originX + xMm * scale, originY + yMm * scale);

    final sheet = Rect.fromLTWH(
      originX,
      originY,
      scene.sheetWidthMm * scale,
      scene.sheetHeightMm * scale,
    );
    canvas.drawRect(
      sheet,
      Paint()..color = scheme.surfaceContainerLowest,
    );
    canvas.drawRect(
      sheet,
      Paint()
        ..style = PaintingStyle.stroke
        ..strokeWidth = 1.5
        ..color = scheme.onSurfaceVariant,
    );

    final marginRect = Rect.fromLTWH(
      point(scene.marginMm, scene.marginMm).dx,
      point(scene.marginMm, scene.marginMm).dy,
      (scene.sheetWidthMm - 2 * scene.marginMm) * scale,
      (scene.sheetHeightMm - 2 * scene.marginMm) * scale,
    );
    canvas.drawRect(
      marginRect,
      Paint()
        ..style = PaintingStyle.stroke
        ..strokeWidth = 1.0
        ..color = scheme.onSurfaceVariant.withValues(alpha: 0.55),
    );

    final artwork = Rect.fromLTWH(
      point(scene.artworkXmm, scene.artworkYmm).dx,
      point(scene.artworkXmm, scene.artworkYmm).dy,
      scene.artworkWidthMm * scale,
      scene.artworkHeightMm * scale,
    );
    canvas.drawRect(
      artwork,
      Paint()..color = scheme.primary.withValues(alpha: 0.18),
    );
    final image = scene.artworkImage;
    if (image != null) {
      canvas.save();
      canvas.clipRect(artwork);
      canvas.drawImageRect(
        image,
        Rect.fromLTWH(0, 0, image.width.toDouble(), image.height.toDouble()),
        artwork,
        Paint()..filterQuality = FilterQuality.medium,
      );
      canvas.restore();
    }
    canvas.drawRect(
      artwork,
      Paint()
        ..style = PaintingStyle.stroke
        ..strokeWidth = 1.5
        ..color = scheme.primary,
    );

    if (scene.showMarks) {
      final markPaint = Paint()
        ..style = PaintingStyle.stroke
        ..strokeWidth = 1.5
        ..strokeCap = StrokeCap.round
        ..color = scheme.onSurface;
      final half = _markLengthMm / 2;
      final centers = <Offset>[
        point(_markInsetMm, _markInsetMm),
        point(scene.sheetWidthMm - _markInsetMm, _markInsetMm),
        point(_markInsetMm, scene.sheetHeightMm - _markInsetMm),
        point(
          scene.sheetWidthMm - _markInsetMm,
          scene.sheetHeightMm - _markInsetMm,
        ),
      ];
      for (final center in centers) {
        final arm = half * scale;
        canvas.drawLine(
          Offset(center.dx - arm, center.dy),
          Offset(center.dx + arm, center.dy),
          markPaint,
        );
        canvas.drawLine(
          Offset(center.dx, center.dy - arm),
          Offset(center.dx, center.dy + arm),
          markPaint,
        );
      }
    }
  }

  @override
  bool shouldRepaint(_FilmPagePainter oldDelegate) =>
      oldDelegate.scene != scene || oldDelegate.scheme != scheme;
}
