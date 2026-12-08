import 'dart:math' as math;
import 'dart:ui' as ui;

import 'package:flutter/material.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';

import '../../../core/l10n_ext.dart';
import '../domain/artwork_import.dart';
import 'preview_decoder.dart';

/// Decodes the native RGBA8 proxy into a `ui.Image` once and renders it inside
/// an interactive viewport. The state layer never owns GPU resources.
class RgbaPreview extends ConsumerStatefulWidget {
  const RgbaPreview({super.key, required this.artwork});

  final ArtworkImport artwork;

  @override
  ConsumerState<RgbaPreview> createState() => _RgbaPreviewState();
}

class _RgbaPreviewState extends ConsumerState<RgbaPreview> {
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
  void didUpdateWidget(covariant RgbaPreview oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (!identical(oldWidget.artwork, widget.artwork)) {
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
      final image = await ref.read(previewImageDecoderProvider)(widget.artwork);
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
        final maxWidth =
            constraints.maxWidth.isFinite ? constraints.maxWidth : 800.0;
        final maxHeight =
            constraints.maxHeight.isFinite ? constraints.maxHeight : 600.0;
        final scale = math.min(
          1.0,
          math.min(maxWidth / image.width, maxHeight / image.height),
        );
        final width = math.max(1.0, image.width * scale);
        final height = math.max(1.0, image.height * scale);

        return Semantics(
          image: true,
          label: widget.artwork.fileName,
          child: InteractiveViewer(
            minScale: 0.5,
            maxScale: 12,
            child: Center(
              child: SizedBox(
                width: width,
                height: height,
                child: DecoratedBox(
                  decoration: BoxDecoration(
                    border: Border.all(
                      color: Theme.of(context).colorScheme.outlineVariant,
                    ),
                  ),
                  child: RawImage(
                    image: image,
                    fit: BoxFit.fill,
                    filterQuality: FilterQuality.medium,
                  ),
                ),
              ),
            ),
          ),
        );
      },
    );
  }
}
