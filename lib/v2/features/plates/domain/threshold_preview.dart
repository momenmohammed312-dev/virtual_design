import 'dart:typed_data';

/// Live single-ink threshold preview over the artwork proxy pixels.
///
/// This is an approximation of the native threshold separation (which works
/// on Lab L* at full resolution): here the sRGB luma of the <=1500 px proxy
/// is compared against the same 0..100 cutoff, sampled at stride 2 for wide
/// previews. Transparent pixels count as empty, exactly like the core.
/// The result is painted dark-on-light by the caller.
({Uint8List bytes, int width, int height}) applyInkThresholdPreview(
  Uint8List rgba,
  int width,
  int height,
  int thresholdLStar, {
  bool invert = false,
  double? bgTolerance,
}) {
  final stride = width > 900 ? 2 : 1;
  final outWidth = (width + stride - 1) ~/ stride;
  final outHeight = (height + stride - 1) ~/ stride;
  final out = Uint8List(outWidth * outHeight * 4);
  final grayLimit = thresholdLStar * 255.0 / 100.0;

  // Approximate corner-background removal: pixels close to the corner
  // colour (RGB distance scaled from the Lab tolerance) count as empty.
  double? cornerR;
  double? cornerG;
  double? cornerB;
  if (bgTolerance != null) {
    var sumR = 0.0;
    var sumG = 0.0;
    var sumB = 0.0;
    var corners = 0;
    for (final (cx, cy) in <(int, int)>[
      (0, 0),
      (width - 1, 0),
      (0, height - 1),
      (width - 1, height - 1),
    ]) {
      final at = (cy * width + cx) * 4;
      if (rgba[at + 3] != 0) {
        sumR += rgba[at];
        sumG += rgba[at + 1];
        sumB += rgba[at + 2];
        corners++;
      }
    }
    if (corners > 0) {
      cornerR = sumR / corners;
      cornerG = sumG / corners;
      cornerB = sumB / corners;
    }
  }
  final bgLimit = bgTolerance == null ? null : bgTolerance * 2.2;

  var outIndex = 0;
  for (var y = 0; y < height; y += stride) {
    final rowStart = y * width * 4;
    for (var x = 0; x < width; x += stride) {
      final src = rowStart + x * 4;
      final alpha = rgba[src + 3];
      var ink = false;
      if (alpha != 0) {
        final luma = 0.2126 * rgba[src] +
            0.7152 * rgba[src + 1] +
            0.0722 * rgba[src + 2];
        ink = invert ? luma >= grayLimit : luma <= grayLimit;
        if (bgLimit != null && cornerR != null) {
          final dr = rgba[src] - cornerR;
          final dg = rgba[src + 1] - cornerG!;
          final db = rgba[src + 2] - cornerB!;
          if (dr * dr + dg * dg + db * db <= bgLimit * bgLimit) {
            ink = false;
          }
        }
      }
      if (ink) {
        out[outIndex] = 26;
        out[outIndex + 1] = 26;
        out[outIndex + 2] = 26;
      } else {
        out[outIndex] = 255;
        out[outIndex + 1] = 255;
        out[outIndex + 2] = 255;
      }
      out[outIndex + 3] = 255;
      outIndex += 4;
    }
  }
  return (bytes: out, width: outWidth, height: outHeight);
}
