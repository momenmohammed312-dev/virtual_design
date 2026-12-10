import 'dart:ui' as ui;

import 'package:flutter/material.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';

import '../../../core/l10n_ext.dart';
import '../domain/plate.dart';
import 'film_scene.dart';

/// Converts the native RGBA8 plate proxy into a paintable [ui.Image].
typedef PlateImageDecoder = Future<ui.Image> Function(PlateProxy proxy);

/// Engine-backed decoder used by the v2 app.
Future<ui.Image> decodePlateProxy(PlateProxy proxy) async {
  final buffer = await ui.ImmutableBuffer.fromUint8List(proxy.rgbaBytes);
  ui.ImageDescriptor? descriptor;
  ui.Codec? codec;
  try {
    descriptor = ui.ImageDescriptor.raw(
      buffer,
      width: proxy.width,
      height: proxy.height,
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

/// Default plate decoder. Tests must override this with a synchronous fake.
final plateImageDecoderProvider = Provider<PlateImageDecoder>(
  (ref) => decodePlateProxy,
);

/// Decodes one plate proxy once and paints it through [FilmPainter].
///
/// The view owns the [ui.Image]; the state layer never holds GPU resources.
class FilmPreview extends ConsumerStatefulWidget {
  const FilmPreview({
    super.key,
    required this.proxy,
    required this.negative,
  });

  final PlateProxy proxy;
  final bool negative;

  @override
  ConsumerState<FilmPreview> createState() => _FilmPreviewState();
}

class _FilmPreviewState extends ConsumerState<FilmPreview> {
  ui.Image? _image;
  Object? _error;
  bool _loading = true;
  int _generation = 0;

  @override
  void initState() {
    super.initState();
    _load();
  }

  @override
  void didUpdateWidget(covariant FilmPreview oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (!identical(oldWidget.proxy, widget.proxy)) {
      _load();
    }
  }

  @override
  void dispose() {
    _generation++;
    _image?.dispose();
    super.dispose();
  }

  Future<void> _load() async {
    final generation = ++_generation;
    if (!_loading || _error != null) {
      setState(() {
        _loading = true;
        _error = null;
      });
    }

    try {
      final image =
          await ref.read(plateImageDecoderProvider)(widget.proxy);
      if (!mounted || generation != _generation) {
        image.dispose();
        return;
      }
      final previous = _image;
      setState(() {
        _image = image;
        _loading = false;
      });
      if (previous != null) {
        WidgetsBinding.instance.addPostFrameCallback((_) {
          previous.dispose();
        });
      }
    } on Object catch (error) {
      if (!mounted || generation != _generation) {
        return;
      }
      setState(() {
        _error = error;
        _loading = false;
      });
    }
  }

  @override
  Widget build(BuildContext context) {
    if (_loading) {
      return const Center(child: CircularProgressIndicator());
    }
    if (_error != null) {
      final theme = Theme.of(context);
      return Center(
        child: Padding(
          padding: const EdgeInsets.all(24),
          child: Column(
            mainAxisSize: MainAxisSize.min,
            children: [
              Icon(
                Icons.broken_image_outlined,
                size: 40,
                color: theme.colorScheme.error,
              ),
              const SizedBox(height: 10),
              Text(
                context.l10n.previewDecodeFailed,
                textAlign: TextAlign.center,
                style: theme.textTheme.bodyMedium,
              ),
            ],
          ),
        ),
      );
    }

    final image = _image!;
    return LayoutBuilder(
      builder: (context, constraints) {
        final width =
            constraints.maxWidth.isFinite ? constraints.maxWidth : 640.0;
        final height =
            constraints.maxHeight.isFinite ? constraints.maxHeight : 420.0;
        return Semantics(
          image: true,
          label: widget.negative
              ? context.l10n.polarityNegative
              : context.l10n.polarityPositive,
          child: InteractiveViewer(
            minScale: 0.5,
            maxScale: 4.0,
            child: CustomPaint(
              key: const ValueKey<String>('filmPreview'),
              size: Size(width, height),
              painter: FilmPainter(
                FilmScene(image: image, negative: widget.negative),
              ),
            ),
          ),
        );
      },
    );
  }
}
