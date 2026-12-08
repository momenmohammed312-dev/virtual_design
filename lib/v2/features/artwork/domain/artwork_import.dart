import 'package:flutter/foundation.dart';

/// Decoded source metadata plus a ready-to-render RGBA8 proxy.
///
/// Only the proxy leaves native memory; the full-resolution image stays inside
/// PrepressCore. The import runs in a short-lived isolate, so this object is a
/// plain Dart value with no native handles attached.
@immutable
class ArtworkImport {
  const ArtworkImport({
    required this.fileName,
    required this.sourcePath,
    required this.width,
    required this.height,
    required this.sourceChannels,
    required this.bitDepth,
    required this.hasAlpha,
    required this.previewWidth,
    required this.previewHeight,
    required this.rgbaBytes,
  });

  final String fileName;
  final String sourcePath;

  /// Decoded source dimensions in pixels.
  final int width;
  final int height;

  final int sourceChannels;
  final int bitDepth;
  final bool hasAlpha;

  /// Proxy dimensions (capped by the native core at 1500 px).
  final int previewWidth;
  final int previewHeight;

  /// Straight-alpha RGBA8 pixels for [previewWidth] x [previewHeight].
  final Uint8List rgbaBytes;
}

/// A user-facing import failure. [details] holds the technical cause and is
/// shown only inside an expandable diagnostics section.
class ArtworkImportFailure implements Exception {
  const ArtworkImportFailure(this.details);

  final String details;

  @override
  String toString() => details;
}
