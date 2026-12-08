import 'dart:ui' as ui;

import 'package:flutter_riverpod/flutter_riverpod.dart';

import '../domain/artwork_import.dart';

/// Converts the native RGBA8 proxy into a paintable [ui.Image].
///
/// This is a seam: real builds decode through the engine, while widget tests
/// override it with `createTestImage` because engine codec futures do not
/// complete under the fake clock.
typedef PreviewImageDecoder = Future<ui.Image> Function(
  ArtworkImport artwork,
);

/// Engine-backed decoder used by the v2 app.
Future<ui.Image> decodeRgbaPreview(ArtworkImport artwork) async {
  final buffer = await ui.ImmutableBuffer.fromUint8List(artwork.rgbaBytes);
  ui.ImageDescriptor? descriptor;
  ui.Codec? codec;
  try {
    descriptor = ui.ImageDescriptor.raw(
      buffer,
      width: artwork.previewWidth,
      height: artwork.previewHeight,
      pixelFormat: ui.PixelFormat.rgba8888,
    );
    codec = await descriptor.instantiateCodec();
    final frame = await codec.getNextFrame();
    return frame.image;
  } finally {
    codec?.dispose();
    descriptor?.dispose();
    buffer.dispose();
  }
}

/// Default preview decoder. Tests must override this with a synchronous fake.
final previewImageDecoderProvider = Provider<PreviewImageDecoder>(
  (ref) => decodeRgbaPreview,
);
