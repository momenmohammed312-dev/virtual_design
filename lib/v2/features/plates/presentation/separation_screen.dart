import 'dart:math' as math;
import 'dart:typed_data';

import 'package:flutter/material.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';

import '../../../app/app_locale.dart';
import '../../../core/format.dart';
import '../../../core/l10n_ext.dart';
import '../../artwork/application/artwork_notifier.dart';
import '../../export/presentation/export_screen.dart';
import '../../job_setup/application/job_setup_notifier.dart';
import '../../job_setup/presentation/widgets/step_rail.dart';
import '../application/plates_notifier.dart';
import '../domain/plate.dart';
import '../domain/plate_command.dart';
import '../domain/threshold_preview.dart';
import 'film_preview.dart';
import 'screen_optimizer_card.dart';

/// Step 2 of the M1 workflow: review the separated plates and their options.
class SeparationScreen extends ConsumerStatefulWidget {
  const SeparationScreen({super.key, required this.sourcePath});

  final String sourcePath;

  @override
  ConsumerState<SeparationScreen> createState() => _SeparationScreenState();
}

class _SeparationScreenState extends ConsumerState<SeparationScreen> {
  bool _negative = false;
  bool _brushOn = false;
  bool _erase = false;
  double _brushMm = 4;
  bool _selectionMode = false;
  bool _selectionClickTool = true;
  Offset? _rectStart;
  Offset? _rectCurrent;
  List<Offset> _strokeWidget = const <Offset>[];
  Size _previewSize = Size.zero;

  @override
  void initState() {
    super.initState();
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (!mounted) {
        return;
      }
      ref.read(platesProvider.notifier).separate(widget.sourcePath);
    });
  }

  Future<void> _retry() {
    return ref
        .read(platesProvider.notifier)
        .separate(widget.sourcePath, force: true);
  }

  ({double scale, double offsetX, double offsetY}) _previewTransform(
    PlateProxy proxy,
  ) {
    final scale = math.min(
      _previewSize.width / proxy.width,
      _previewSize.height / proxy.height,
    );
    return (
      scale: scale,
      offsetX: (_previewSize.width - proxy.width * scale) / 2,
      offsetY: (_previewSize.height - proxy.height * scale) / 2,
    );
  }

  Offset? _toFullResPoint(Offset local, PlateProxy proxy) {
    if (_previewSize.width <= 0 || _previewSize.height <= 0) {
      return null;
    }
    final transform = _previewTransform(proxy);
    if (transform.scale <= 0) {
      return null;
    }
    final px = ((local.dx - transform.offsetX) / transform.scale).clamp(
      0.0,
      (proxy.width - 1).toDouble(),
    );
    final py = ((local.dy - transform.offsetY) / transform.scale).clamp(
      0.0,
      (proxy.height - 1).toDouble(),
    );
    final artwork = ref.read(artworkProvider).value;
    final fullW = artwork?.width ?? proxy.width;
    final fullH = artwork?.height ?? proxy.height;
    return Offset(px * fullW / proxy.width, py * fullH / proxy.height);
  }

  double _brushWidgetWidth(PlateProxy proxy) {
    final dpi = ref.read(jobSetupProvider).dpi;
    final artwork = ref.read(artworkProvider).value;
    final fullW = artwork?.width ?? proxy.width;
    final radiusFullPx = (_brushMm / 2) * dpi / 25.4;
    final transform = _previewTransform(proxy);
    final scale = transform.scale > 0 ? transform.scale : 1.0;
    return 2 * radiusFullPx * (proxy.width / fullW) * scale;
  }

  void _beginStroke(Offset local) {
    setState(() => _strokeWidget = <Offset>[local]);
  }

  void _extendStroke(Offset local) {
    if (_strokeWidget.isNotEmpty &&
        (local - _strokeWidget.last).distance < 2) {
      return;
    }
    setState(() => _strokeWidget = <Offset>[..._strokeWidget, local]);
  }

  Future<void> _finishStroke() async {
    final points = _strokeWidget;
    setState(() => _strokeWidget = const <Offset>[]);
    final proxy = ref.read(platesProvider).proxy;
    if (points.isEmpty || proxy == null) {
      return;
    }
    final flat = <double>[];
    for (final point in points) {
      final full = _toFullResPoint(point, proxy);
      if (full != null) {
        flat
          ..add(full.dx)
          ..add(full.dy);
      }
    }
    if (flat.isEmpty) {
      return;
    }
    final dpi = ref.read(jobSetupProvider).dpi;
    await ref.read(platesProvider.notifier).applyStroke(
          flat,
          (_brushMm / 2) * dpi / 25.4,
          erase: _erase,
        );
  }

  Future<void> _finishRectSelection(PlateProxy proxy) async {
    final start = _rectStart;
    final current = _rectCurrent;
    setState(() {
      _rectStart = null;
      _rectCurrent = null;
    });
    if (start == null || current == null) {
      return;
    }
    final a = _toFullResPoint(start, proxy);
    final b = _toFullResPoint(current, proxy);
    if (a == null || b == null) {
      return;
    }
    await ref.read(platesProvider.notifier).applySelectionRect(
          math.min(a.dx, b.dx),
          math.min(a.dy, b.dy),
          math.max(a.dx, b.dx),
          math.max(a.dy, b.dy),
        );
  }

  @override
  Widget build(BuildContext context) {
    final l10n = context.l10n;
    final state = ref.watch(platesProvider);

    return Scaffold(
      appBar: AppBar(
        toolbarHeight: 64,
        titleSpacing: 16,
        title: Text(
          l10n.separationTitle,
          style: Theme.of(context).textTheme.titleLarge?.copyWith(
                fontWeight: FontWeight.w800,
              ),
        ),
        actions: [
          TextButton.icon(
            onPressed: () => ref.read(appLocaleProvider.notifier).toggle(),
            icon: const Icon(Icons.translate, size: 18),
            label: Text(l10n.switchLanguage),
          ),
          const SizedBox(width: 16),
        ],
        bottom: const PreferredSize(
          preferredSize: Size.fromHeight(48),
          child: StepRail(activeIndex: 1),
        ),
      ),
      body: SafeArea(
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            if (state.busy && state.hasPlates)
              const LinearProgressIndicator(minHeight: 2),
            Expanded(child: _buildBody(state)),
          ],
        ),
      ),
    );
  }

  Widget _buildBody(PlatesState state) {
    if (state.busy && !state.hasPlates) {
      return _SeparationProgress(
        state: state,
        onCancel: () => ref.read(platesProvider.notifier).cancel(),
      );
    }

    if (state.error != null && !state.hasPlates) {
      return _SeparationError(
        details: state.error!,
        code: state.errorCode,
        onRetry: _retry,
      );
    }

    if (!state.hasPlates) {
      return _SeparationEmpty(onRetry: _retry);
    }

    return LayoutBuilder(
      builder: (context, constraints) {
        final wide = constraints.maxWidth >= 1100;
        final sidebar = _sidebarChildren(state);
        final preview = _buildPreview(state);

        if (wide) {
          return Padding(
            padding: const EdgeInsetsDirectional.fromSTEB(24, 20, 24, 24),
            child: Row(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                SizedBox(
                  width: 460,
                  child: SingleChildScrollView(
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.stretch,
                      children: [
                        if (state.error != null) ...[
                          _ErrorBanner(
                            details: state.error!,
                            onDismiss: () =>
                                ref.read(platesProvider.notifier).clearError(),
                          ),
                          const SizedBox(height: 12),
                        ],
                        ...sidebar,
                      ],
                    ),
                  ),
                ),
                const SizedBox(width: 20),
                Expanded(child: preview),
              ],
            ),
          );
        }

        return SingleChildScrollView(
          padding: const EdgeInsetsDirectional.fromSTEB(16, 16, 16, 24),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              if (state.error != null) ...[
                _ErrorBanner(
                  details: state.error!,
                  onDismiss: () =>
                      ref.read(platesProvider.notifier).clearError(),
                ),
                const SizedBox(height: 12),
              ],
              ...sidebar,
              const SizedBox(height: 16),
              SizedBox(height: 520, child: preview),
            ],
          ),
        );
      },
    );
  }

  List<Widget> _sidebarChildren(PlatesState state) {
    final selected = state.selectedPlate;
    final artworkPreview = ref.watch(artworkProvider).value;
    return <Widget>[
      _SeparationColorsCard(
        colors: state.colors,
        threshold: state.threshold ?? 90,
        invert: state.invert ?? false,
        bgTolerance: state.bgTolerance,
        smartBg: state.smartBg,
        busy: state.busy,
        previewRgba: artworkPreview?.rgbaBytes,
        previewWidth: artworkPreview?.previewWidth,
        previewHeight: artworkPreview?.previewHeight,
        onChanged: (colors, threshold, invert, bgTolerance, smartBg) =>
            ref.read(platesProvider.notifier).setColorCount(
                  colors,
                  threshold: threshold,
                  invert: invert,
                  bgTolerance: bgTolerance,
                  smartBg: smartBg,
                ),
      ),
      const SizedBox(height: 16),
      PlateListPanel(
        plates: state.plates,
        selectedId: state.selectedPlateId,
        onSelect: (id) => ref.read(platesProvider.notifier).select(id),
        onToggle: (plate, enabled) {
          ref.read(platesProvider.notifier).updateSettings(
                plate.id,
                PlateSettings(
                  enabled: enabled,
                  lpi: plate.lpi,
                  angleDeg: plate.angleDeg,
                  dotShape: plate.dotShape,
                ),
              );
        },
      ),
      if (selected != null) ...[
        const SizedBox(height: 16),
        PlateSettingsEditor(
          key: ValueKey<int>(selected.id),
          plate: selected,
          onApply: (settings) => ref
              .read(platesProvider.notifier)
              .updateSettings(selected.id, settings),
        ),
      ],
      if (selected != null) ...[
        const SizedBox(height: 16),
        _CleanupCard(plateId: selected.id, busy: state.busy),
      ],
      if (state.plates.length >= 2 || state.canSplitMerge) ...[
        const SizedBox(height: 16),
        ScreenOptimizerCard(
          plates: state.plates,
          suggestions: state.suggestions,
          optimizerRan: state.optimizerRan,
          busy: state.busy,
          canSplit: state.canSplitMerge,
          onOptimize: (threshold) => ref.read(platesProvider.notifier).optimize(
                options: PlateOptimizeOptions(maxDeltaE: threshold),
              ),
          onMerge: (suggestion) =>
              ref.read(platesProvider.notifier).mergeSuggestion(suggestion),
          onSplit: () => ref.read(platesProvider.notifier).splitLastMerge(),
        ),
      ],
      const SizedBox(height: 16),
      _CommandCard(busy: state.busy),
      const SizedBox(height: 16),
      FilledButton.icon(
        onPressed: state.busy
            ? null
            : () => Navigator.of(context).push(
                  MaterialPageRoute<void>(
                    builder: (_) => const ExportScreen(),
                  ),
                ),
        icon: const Icon(Icons.picture_as_pdf_outlined),
        label: Text(context.l10n.nextExportStep),
      ),
    ];
  }

  Widget _buildPreview(PlatesState state) {
    final l10n = context.l10n;
    final plate = state.selectedPlate;
    final proxy = state.proxy;

    return Card(
      child: Padding(
        padding: const EdgeInsets.all(20),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Row(
              children: [
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(
                        l10n.platePreviewTitle,
                        style: Theme.of(context)
                            .textTheme
                            .titleMedium
                            ?.copyWith(fontWeight: FontWeight.w800),
                      ),
                      const SizedBox(height: 3),
                      Text(
                        l10n.platePreviewHint,
                        style: Theme.of(context).textTheme.bodySmall?.copyWith(
                              color: Theme.of(context)
                                  .colorScheme
                                  .onSurfaceVariant,
                            ),
                      ),
                    ],
                  ),
                ),
                const SizedBox(width: 12),
                SegmentedButton<bool>(
                  showSelectedIcon: false,
                  segments: <ButtonSegment<bool>>[
                    ButtonSegment<bool>(
                      value: false,
                      label: Text(l10n.polarityPositive),
                    ),
                    ButtonSegment<bool>(
                      value: true,
                      label: Text(l10n.polarityNegative),
                    ),
                  ],
                  selected: <bool>{_negative},
                  onSelectionChanged: (selection) {
                    setState(() => _negative = selection.first);
                  },
                ),
              ],
            ),
            const SizedBox(height: 14),
            Wrap(
              spacing: 8,
              runSpacing: 8,
              crossAxisAlignment: WrapCrossAlignment.center,
              children: [
                IconButton.filledTonal(
                  tooltip: l10n.brushToggle,
                  isSelected: _brushOn,
                  onPressed: state.busy
                      ? null
                      : () => setState(() => _brushOn = !_brushOn),
                  icon: const Icon(Icons.brush_outlined),
                ),
                if (_brushOn) ...[
                  ChoiceChip(
                    label: Text(l10n.brushPaint),
                    selected: !_erase,
                    onSelected: state.busy
                        ? null
                        : (_) => setState(() => _erase = false),
                  ),
                  ChoiceChip(
                    label: Text(l10n.brushErase),
                    selected: _erase,
                    onSelected: state.busy
                        ? null
                        : (_) => setState(() => _erase = true),
                  ),
                  SizedBox(
                    width: 200,
                    child: Row(
                      children: [
                        Expanded(
                          child: Slider(
                            value: _brushMm,
                            min: 0.5,
                            max: 20,
                            divisions: 39,
                            label: '${formatDecimal(_brushMm)} mm',
                            onChanged: state.busy
                                ? null
                                : (value) => setState(() => _brushMm = value),
                          ),
                        ),
                        Text('${formatDecimal(_brushMm)} mm'),
                      ],
                    ),
                  ),
                ],
                IconButton(
                  tooltip: l10n.undoStroke,
                  icon: const Icon(Icons.undo),
                  onPressed: (state.canUndo && !state.busy)
                      ? () => ref.read(platesProvider.notifier).undoStroke()
                      : null,
                ),
                IconButton(
                  tooltip: l10n.redoStroke,
                  icon: const Icon(Icons.redo),
                  onPressed: (state.canRedo && !state.busy)
                      ? () => ref.read(platesProvider.notifier).redoStroke()
                      : null,
                ),
                IconButton.filledTonal(
                  tooltip: l10n.selectionToggle,
                  isSelected: _selectionMode,
                  onPressed: state.busy
                      ? null
                      : () => setState(() => _selectionMode = !_selectionMode),
                  icon: const Icon(Icons.touch_app_outlined),
                ),
                if (_selectionMode) ...[
                  ChoiceChip(
                    label: Text(l10n.selectionClickTool),
                    selected: _selectionClickTool,
                    onSelected: state.busy
                        ? null
                        : (_) => setState(() => _selectionClickTool = true),
                  ),
                  ChoiceChip(
                    label: Text(l10n.selectionRectTool),
                    selected: !_selectionClickTool,
                    onSelected: state.busy
                        ? null
                        : (_) => setState(() => _selectionClickTool = false),
                  ),
                  IconButton(
                    tooltip: l10n.clearSelection,
                    icon: const Icon(Icons.clear_all_outlined),
                    onPressed: (state.selectionActive && !state.busy)
                        ? () =>
                            ref.read(platesProvider.notifier).clearSelection()
                        : null,
                  ),
                ],
              ],
            ),
            const SizedBox(height: 12),
            Expanded(
              child: DecoratedBox(
                decoration: BoxDecoration(
                  borderRadius: BorderRadius.circular(12),
                  border: Border.all(
                    color: Theme.of(context).colorScheme.outlineVariant,
                  ),
                ),
                child: ClipRRect(
                  borderRadius: BorderRadius.circular(11),
                  child: proxy == null
                      ? const Center(child: CircularProgressIndicator())
                      : LayoutBuilder(
                          builder: (context, constraints) {
                            _previewSize = constraints.biggest;
                            final stack = Stack(
                              children: [
                                FilmPreview(
                                  proxy: proxy,
                                  negative: _negative,
                                ),
                                if (_strokeWidget.isNotEmpty)
                                  Positioned.fill(
                                    child: CustomPaint(
                                      painter: _StrokeOverlayPainter(
                                        points: _strokeWidget,
                                        erasing: _erase,
                                        strokeWidth: _brushWidgetWidth(proxy),
                                      ),
                                    ),
                                  ),
                                if (_rectStart != null && _rectCurrent != null)
                                  Positioned.fill(
                                    child: CustomPaint(
                                      painter: _RectOverlayPainter(
                                        rect: Rect.fromPoints(
                                          _rectStart!,
                                          _rectCurrent!,
                                        ),
                                      ),
                                    ),
                                  ),
                              ],
                            );
                            if (state.busy) {
                              return stack;
                            }
                            if (_selectionMode) {
                              return GestureDetector(
                                behavior: HitTestBehavior.opaque,
                                onTapDown: _selectionClickTool
                                    ? (d) {
                                        final point = _toFullResPoint(
                                          d.localPosition,
                                          proxy,
                                        );
                                        if (point != null) {
                                          ref
                                              .read(platesProvider.notifier)
                                              .applySelectionClick(
                                                point.dx,
                                                point.dy,
                                              );
                                        }
                                      }
                                    : null,
                                onPanStart: _selectionClickTool
                                    ? null
                                    : (d) => setState(() {
                                          _rectStart = d.localPosition;
                                          _rectCurrent = d.localPosition;
                                        }),
                                onPanUpdate: _selectionClickTool
                                    ? null
                                    : (d) => setState(() {
                                          _rectCurrent = d.localPosition;
                                        }),
                                onPanEnd: _selectionClickTool
                                    ? null
                                    : (_) => _finishRectSelection(proxy),
                                child: stack,
                              );
                            }
                            if (!_brushOn) {
                              return stack;
                            }
                            return GestureDetector(
                              behavior: HitTestBehavior.opaque,
                              onPanStart: (d) =>
                                  _beginStroke(d.localPosition),
                              onPanUpdate: (d) =>
                                  _extendStroke(d.localPosition),
                              onPanEnd: (_) => _finishStroke(),
                              onTapDown: (d) {
                                _beginStroke(d.localPosition);
                                _finishStroke();
                              },
                              child: stack,
                            );
                          },
                        ),
                ),
              ),
            ),
            const SizedBox(height: 12),
            if (plate != null)
              Wrap(
                spacing: 8,
                runSpacing: 8,
                children: <Widget>[
                  _InfoChip(
                    label: l10n.plateLpiShort,
                    value: formatDecimal(plate.lpi),
                  ),
                  _InfoChip(
                    label: l10n.plateAngleShort,
                    value: '${formatDecimal(plate.angleDeg)}°',
                  ),
                  _InfoChip(
                    label: l10n.plateCoverageLabel,
                    value: '${(plate.coverage * 100).toStringAsFixed(1)}%',
                  ),
                  _InfoChip(
                    label: l10n.plateInkLabel,
                    value: plate.inkHex,
                  ),
                ],
              ),
          ],
        ),
      ),
    );
  }
}

/// One row per plate: enable switch, swatch, name, coverage.
class PlateListPanel extends StatelessWidget {
  const PlateListPanel({
    super.key,
    required this.plates,
    required this.selectedId,
    required this.onSelect,
    required this.onToggle,
  });

  final List<Plate> plates;
  final int? selectedId;
  final ValueChanged<int> onSelect;
  final void Function(Plate plate, bool enabled) onToggle;

  @override
  Widget build(BuildContext context) {
    final l10n = context.l10n;
    final theme = Theme.of(context);

    return Card(
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Padding(
            padding: const EdgeInsetsDirectional.fromSTEB(16, 14, 16, 12),
            child: Row(
              children: [
                Expanded(
                  child: Text(
                    l10n.platesTitle,
                    style: theme.textTheme.titleMedium
                        ?.copyWith(fontWeight: FontWeight.w800),
                  ),
                ),
                Text(
                  l10n.plateCount('${plates.length}'),
                  style: theme.textTheme.labelSmall?.copyWith(
                    color: theme.colorScheme.onSurfaceVariant,
                  ),
                ),
              ],
            ),
          ),
          const Divider(height: 1),
          for (var index = 0; index < plates.length; index++) ...[
            if (index > 0) const Divider(height: 1, indent: 16, endIndent: 16),
            _PlateRow(
              plate: plates[index],
              selected: plates[index].id == selectedId,
              onSelect: () => onSelect(plates[index].id),
              onToggle: (enabled) => onToggle(plates[index], enabled),
            ),
          ],
        ],
      ),
    );
  }
}

class _PlateRow extends StatelessWidget {
  const _PlateRow({
    required this.plate,
    required this.selected,
    required this.onSelect,
    required this.onToggle,
  });

  final Plate plate;
  final bool selected;
  final VoidCallback onSelect;
  final ValueChanged<bool> onToggle;

  @override
  Widget build(BuildContext context) {
    final l10n = context.l10n;
    final theme = Theme.of(context);
    final scheme = theme.colorScheme;

    return Material(
      color: selected
          ? scheme.primary.withValues(alpha: 0.06)
          : Colors.transparent,
      child: InkWell(
        onTap: onSelect,
        child: Padding(
          padding: const EdgeInsetsDirectional.fromSTEB(6, 4, 16, 4),
          child: Row(
            children: [
              Semantics(
                label: l10n.plateEnabled,
                child: Switch(
                  value: plate.enabled,
                  onChanged: onToggle,
                ),
              ),
              const SizedBox(width: 4),
              Container(
                width: 20,
                height: 20,
                decoration: BoxDecoration(
                  color: Color(0xFF000000 | plate.inkRgb),
                  shape: BoxShape.circle,
                  border: Border.all(color: scheme.outlineVariant),
                ),
              ),
              const SizedBox(width: 10),
              Expanded(
                child: Column(
                  mainAxisSize: MainAxisSize.min,
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      plate.name,
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                      style: theme.textTheme.labelLarge?.copyWith(
                        fontWeight: FontWeight.w700,
                      ),
                    ),
                    Text(
                      l10n.plateCoverage(
                        (plate.coverage * 100).toStringAsFixed(1),
                      ),
                      style: theme.textTheme.bodySmall?.copyWith(
                        color: scheme.onSurfaceVariant,
                      ),
                    ),
                  ],
                ),
              ),
              if (plate.lpi > 0)
                Text(
                  '${formatDecimal(plate.lpi)} ${l10n.plateLpiShort}',
                  style: theme.textTheme.labelSmall?.copyWith(
                    color: scheme.onSurfaceVariant,
                  ),
                ),
            ],
          ),
        ),
      ),
    );
  }
}

/// LPI / angle editor for the selected plate.
class PlateSettingsEditor extends StatefulWidget {
  const PlateSettingsEditor({
    super.key,
    required this.plate,
    required this.onApply,
  });

  final Plate plate;
  final ValueChanged<PlateSettings> onApply;

  @override
  State<PlateSettingsEditor> createState() => _PlateSettingsEditorState();
}

class _PlateSettingsEditorState extends State<PlateSettingsEditor> {
  late final TextEditingController _lpiController;
  late final TextEditingController _angleController;
  String? _lpiError;
  String? _angleError;

  @override
  void initState() {
    super.initState();
    _lpiController =
        TextEditingController(text: formatDecimal(widget.plate.lpi));
    _angleController =
        TextEditingController(text: formatDecimal(widget.plate.angleDeg));
  }

  @override
  void dispose() {
    _lpiController.dispose();
    _angleController.dispose();
    super.dispose();
  }

  void _apply() {
    final l10n = context.l10n;
    final lpi = parseDecimal(_lpiController.text);
    final angle = parseDecimal(_angleController.text);

    final lpiError =
        lpi == null || !PlateSettings.isValidLpi(lpi) ? l10n.invalidLpi : null;
    final angleError = angle == null || !PlateSettings.isValidAngle(angle)
        ? l10n.invalidAngle
        : null;

    setState(() {
      _lpiError = lpiError;
      _angleError = angleError;
    });
    if (lpiError != null || angleError != null) {
      return;
    }

    widget.onApply(
      PlateSettings(
        enabled: widget.plate.enabled,
        lpi: lpi!,
        angleDeg: angle!,
        dotShape: widget.plate.dotShape,
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final l10n = context.l10n;
    final theme = Theme.of(context);

    return Card(
      child: Padding(
        padding: const EdgeInsets.all(20),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Text(
              l10n.plateSettingsTitle,
              style: theme.textTheme.titleMedium
                  ?.copyWith(fontWeight: FontWeight.w800),
            ),
            const SizedBox(height: 14),
            Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Expanded(
                  child: TextField(
                    controller: _lpiController,
                    keyboardType:
                        const TextInputType.numberWithOptions(decimal: true),
                    decoration: InputDecoration(
                      labelText: l10n.plateLpiLabel,
                      hintText: l10n.plateLpiHint,
                      errorText: _lpiError,
                    ),
                  ),
                ),
                const SizedBox(width: 12),
                Expanded(
                  child: TextField(
                    controller: _angleController,
                    keyboardType:
                        const TextInputType.numberWithOptions(decimal: true),
                    decoration: InputDecoration(
                      labelText: l10n.plateAngleLabel,
                      hintText: l10n.plateAngleHint,
                      errorText: _angleError,
                    ),
                  ),
                ),
              ],
            ),
            const SizedBox(height: 14),
            Align(
              alignment: AlignmentDirectional.centerEnd,
              child: FilledButton(
                onPressed: _apply,
                child: Text(l10n.applyPlateSettings),
              ),
            ),
          ],
        ),
      ),
    );
  }
}

/// Indeterminate-to-determinate progress with a cooperative cancel button.
class _SeparationProgress extends StatelessWidget {
  const _SeparationProgress({required this.state, required this.onCancel});

  final PlatesState state;
  final VoidCallback onCancel;

  @override
  Widget build(BuildContext context) {
    final l10n = context.l10n;
    final theme = Theme.of(context);
    final progress = state.progress;
    final percent = progress == null
        ? null
        : (progress.clamp(0.0, 1.0).toDouble() * 100).round();
    final stageLabel = switch (state.progressStage) {
      0 || 1 => l10n.separationStagePreparing,
      3 => l10n.separationStageLab,
      4 => l10n.separationStageCluster,
      5 => l10n.separationStagePlates,
      2 => l10n.separationStageDone,
      _ => l10n.separationRunning,
    };

    return Center(
      child: SingleChildScrollView(
        padding: const EdgeInsets.all(24),
        child: ConstrainedBox(
          constraints: const BoxConstraints(maxWidth: 460),
          child: Column(
            mainAxisSize: MainAxisSize.min,
            children: [
              Icon(
                Icons.auto_awesome_outlined,
                size: 44,
                color: theme.colorScheme.primary,
              ),
              const SizedBox(height: 14),
              Text(
                l10n.separationRunning,
                textAlign: TextAlign.center,
                style: theme.textTheme.titleMedium
                    ?.copyWith(fontWeight: FontWeight.w700),
              ),
              const SizedBox(height: 18),
              ClipRRect(
                borderRadius: BorderRadius.circular(999),
                child: LinearProgressIndicator(
                  value: progress,
                  minHeight: 8,
                ),
              ),
              const SizedBox(height: 10),
              Row(
                children: [
                  Expanded(
                    child: Text(
                      stageLabel,
                      style: theme.textTheme.bodySmall?.copyWith(
                        color: theme.colorScheme.onSurfaceVariant,
                      ),
                    ),
                  ),
                  if (percent != null)
                    Text(
                      '$percent%',
                      style: theme.textTheme.labelLarge?.copyWith(
                        fontWeight: FontWeight.w700,
                      ),
                    ),
                ],
              ),
              const SizedBox(height: 20),
              FilledButton.tonalIcon(
                onPressed: state.cancelling ? null : onCancel,
                icon: state.cancelling
                    ? const SizedBox(
                        width: 16,
                        height: 16,
                        child: CircularProgressIndicator(strokeWidth: 2),
                      )
                    : const Icon(Icons.stop_circle_outlined, size: 18),
                label: Text(
                  state.cancelling
                      ? l10n.separationCancelling
                      : l10n.cancelSeparation,
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }
}

class _SeparationError extends StatelessWidget {
  const _SeparationError({
    required this.details,
    required this.code,
    required this.onRetry,
  });

  final String details;
  final PlateFailureCode? code;
  final Future<void> Function() onRetry;

  @override
  Widget build(BuildContext context) {
    final l10n = context.l10n;
    final theme = Theme.of(context);
    final limitExceeded = code == PlateFailureCode.limitExceeded;

    return Center(
      child: SingleChildScrollView(
        padding: const EdgeInsets.all(24),
        child: ConstrainedBox(
          constraints: const BoxConstraints(maxWidth: 560),
          child: Column(
            mainAxisSize: MainAxisSize.min,
            children: [
              Icon(
                Icons.error_outline,
                size: 44,
                color: theme.colorScheme.error,
              ),
              const SizedBox(height: 12),
              Text(
                limitExceeded
                    ? l10n.separationLimitExceededTitle
                    : l10n.separationFailedTitle,
                textAlign: TextAlign.center,
                style: theme.textTheme.titleMedium
                    ?.copyWith(fontWeight: FontWeight.w700),
              ),
              const SizedBox(height: 6),
              Text(
                limitExceeded
                    ? l10n.separationLimitExceededBody
                    : l10n.separationFailedBody,
                textAlign: TextAlign.center,
                style: theme.textTheme.bodySmall?.copyWith(
                  color: theme.colorScheme.onSurfaceVariant,
                ),
              ),
              const SizedBox(height: 8),
              ExpansionTile(
                tilePadding: EdgeInsets.zero,
                childrenPadding: EdgeInsets.zero,
                title: Text(
                  l10n.technicalDetails,
                  style: theme.textTheme.bodySmall?.copyWith(
                    color: theme.colorScheme.onSurfaceVariant,
                  ),
                ),
                children: [
                  Container(
                    width: double.infinity,
                    padding: const EdgeInsets.all(10),
                    decoration: BoxDecoration(
                      color: theme.colorScheme.surfaceContainerHighest,
                      borderRadius: BorderRadius.circular(8),
                    ),
                    child: SelectableText(
                      details,
                      style: theme.textTheme.bodySmall
                          ?.copyWith(fontFamily: 'Consolas'),
                    ),
                  ),
                ],
              ),
              const SizedBox(height: 8),
              FilledButton.tonalIcon(
                onPressed: onRetry,
                icon: const Icon(Icons.refresh, size: 18),
                label: Text(l10n.retry),
              ),
            ],
          ),
        ),
      ),
    );
  }
}

class _SeparationEmpty extends StatelessWidget {
  const _SeparationEmpty({required this.onRetry});

  final Future<void> Function() onRetry;

  @override
  Widget build(BuildContext context) {
    final l10n = context.l10n;
    final theme = Theme.of(context);

    return Center(
      child: SingleChildScrollView(
        padding: const EdgeInsets.all(24),
        child: Column(
          mainAxisSize: MainAxisSize.min,
          children: [
            Icon(
              Icons.layers_clear_outlined,
              size: 48,
              color: theme.colorScheme.onSurfaceVariant,
            ),
            const SizedBox(height: 12),
            Text(
              l10n.separationEmpty,
              textAlign: TextAlign.center,
              style: theme.textTheme.titleMedium
                  ?.copyWith(fontWeight: FontWeight.w700),
            ),
            const SizedBox(height: 6),
            Text(
              l10n.separationEmptyBody,
              textAlign: TextAlign.center,
              style: theme.textTheme.bodySmall?.copyWith(
                color: theme.colorScheme.onSurfaceVariant,
              ),
            ),
            const SizedBox(height: 16),
            FilledButton.tonalIcon(
              onPressed: onRetry,
              icon: const Icon(Icons.refresh, size: 18),
              label: Text(l10n.retry),
            ),
          ],
        ),
      ),
    );
  }
}

class _ErrorBanner extends StatelessWidget {
  const _ErrorBanner({required this.details, required this.onDismiss});

  final String details;
  final VoidCallback onDismiss;

  @override
  Widget build(BuildContext context) {
    final l10n = context.l10n;
    final theme = Theme.of(context);

    return Material(
      color: theme.colorScheme.errorContainer,
      borderRadius: BorderRadius.circular(12),
      child: Padding(
        padding: const EdgeInsetsDirectional.fromSTEB(14, 10, 6, 10),
        child: Row(
          children: [
            Icon(
              Icons.error_outline,
              size: 18,
              color: theme.colorScheme.onErrorContainer,
            ),
            const SizedBox(width: 8),
            Expanded(
              child: Text(
                '${l10n.separationFailedTitle}: $details',
                maxLines: 3,
                overflow: TextOverflow.ellipsis,
                style: theme.textTheme.bodySmall?.copyWith(
                  color: theme.colorScheme.onErrorContainer,
                ),
              ),
            ),
            IconButton(
              onPressed: onDismiss,
              tooltip: l10n.dismiss,
              icon: const Icon(Icons.close, size: 18),
            ),
          ],
        ),
      ),
    );
  }
}

class _InfoChip extends StatelessWidget {
  const _InfoChip({required this.label, required this.value});

  final String label;
  final String value;

  @override
  Widget build(BuildContext context) {
    final theme = Theme.of(context);
    return Container(
      padding:
          const EdgeInsetsDirectional.symmetric(horizontal: 10, vertical: 6),
      decoration: BoxDecoration(
        color: theme.colorScheme.surface,
        borderRadius: BorderRadius.circular(999),
        border: Border.all(color: theme.colorScheme.outlineVariant),
      ),
      child: Row(
        mainAxisSize: MainAxisSize.min,
        children: [
          Text(
            '$label: ',
            style: theme.textTheme.labelSmall?.copyWith(
              color: theme.colorScheme.onSurfaceVariant,
            ),
          ),
          Text(
            value,
            style: theme.textTheme.labelSmall?.copyWith(
              fontWeight: FontWeight.w700,
            ),
          ),
        ],
      ),
    );
  }
}

/// Paints the in-progress selection rectangle over the film preview.
class _RectOverlayPainter extends CustomPainter {
  const _RectOverlayPainter({required this.rect});

  final Rect rect;

  @override
  void paint(Canvas canvas, Size size) {
    if (rect.isEmpty) {
      return;
    }
    final fill = Paint()..color = const Color(0x331976D2);
    final stroke = Paint()
      ..style = PaintingStyle.stroke
      ..strokeWidth = 1.5
      ..color = const Color(0xFF1976D2);
    canvas
      ..drawRect(rect, fill)
      ..drawRect(rect, stroke);
  }

  @override
  bool shouldRepaint(_RectOverlayPainter oldDelegate) {
    return oldDelegate.rect != rect;
  }
}

/// Paints the in-progress brush stroke over the film preview.
class _StrokeOverlayPainter extends CustomPainter {
  const _StrokeOverlayPainter({
    required this.points,
    required this.erasing,
    required this.strokeWidth,
  });

  final List<Offset> points;
  final bool erasing;
  final double strokeWidth;

  @override
  void paint(Canvas canvas, Size size) {
    if (points.isEmpty || size.width <= 0 || size.height <= 0) {
      return;
    }
    final paint = Paint()
      ..style = PaintingStyle.stroke
      ..strokeCap = StrokeCap.round
      ..strokeJoin = StrokeJoin.round
      ..strokeWidth = strokeWidth
      ..color = erasing
          ? const Color(0xEFFFFFFF)
          : const Color(0xCCC62828);
    if (points.length == 1) {
      canvas.drawCircle(points.first, strokeWidth / 2, paint);
      return;
    }
    final path = Path()..moveTo(points.first.dx, points.first.dy);
    for (final point in points.skip(1)) {
      path.lineTo(point.dx, point.dy);
    }
    canvas.drawPath(path, paint);
  }

  @override
  bool shouldRepaint(_StrokeOverlayPainter oldDelegate) {
    return oldDelegate.erasing != erasing ||
        oldDelegate.strokeWidth != strokeWidth ||
        oldDelegate.points.length != points.length ||
        (points.isNotEmpty &&
            oldDelegate.points.isNotEmpty &&
            oldDelegate.points.last != points.last);
  }
}

/// Mask cleanup for the selected plate (despeckle / morph ops), sized in
/// millimetres and converted with the template DPI at apply time.
class _CleanupCard extends ConsumerStatefulWidget {
  const _CleanupCard({required this.plateId, required this.busy});

  final int plateId;
  final bool busy;

  @override
  ConsumerState<_CleanupCard> createState() => _CleanupCardState();
}

class _CleanupCardState extends ConsumerState<_CleanupCard> {
  final TextEditingController _sizeController =
      TextEditingController(text: '2');
  String _op = 'despeckle';

  @override
  void dispose() {
    _sizeController.dispose();
    super.dispose();
  }

  int _oddKernel(double px) {
    var kernel = px.round();
    if (kernel < 3) kernel = 3;
    if (kernel > 101) kernel = 101;
    if (kernel.isEven) kernel++;
    return kernel;
  }

  Future<void> _apply() async {
    final l10n = context.l10n;
    final mm = parseDecimal(_sizeController.text) ?? 2;
    final dpi = ref.read(jobSetupProvider).dpi;
    final pxPerMm = dpi / 25.4;
    final notifier = ref.read(platesProvider.notifier);
    final ok = _op == 'despeckle'
        ? await notifier.applyCleanup(
            op: 'despeckle',
            minAreaPx: (mm * mm * pxPerMm * pxPerMm).round().clamp(1, 250000000),
          )
        : await notifier.applyCleanup(
            op: 'morph',
            morphOp: _op,
            kernelPx: _oddKernel(mm * pxPerMm),
          );
    if (!mounted) {
      return;
    }
    ScaffoldMessenger.of(context).showSnackBar(
      SnackBar(content: Text(ok ? l10n.cleanupDone : l10n.commandFailed)),
    );
  }

  @override
  Widget build(BuildContext context) {
    final l10n = context.l10n;
    final theme = Theme.of(context);
    final ops = <(String, String)>[
      ('despeckle', l10n.cleanupDespeckle),
      ('open', l10n.cleanupOpen),
      ('close', l10n.cleanupClose),
      ('erode', l10n.cleanupErode),
      ('dilate', l10n.cleanupDilate),
    ];

    return Card(
      child: Padding(
        padding: const EdgeInsets.all(20),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Row(
              children: [
                Icon(
                  Icons.cleaning_services_outlined,
                  size: 20,
                  color: theme.colorScheme.primary,
                ),
                const SizedBox(width: 8),
                Text(
                  l10n.cleanupTitle,
                  style: theme.textTheme.titleMedium
                      ?.copyWith(fontWeight: FontWeight.w800),
                ),
              ],
            ),
            const SizedBox(height: 6),
            Text(
              l10n.cleanupHint,
              style: theme.textTheme.bodySmall?.copyWith(
                color: theme.colorScheme.onSurfaceVariant,
              ),
            ),
            const SizedBox(height: 12),
            Wrap(
              spacing: 8,
              runSpacing: 8,
              children: [
                for (final (op, label) in ops)
                  ChoiceChip(
                    label: Text(label),
                    selected: _op == op,
                    onSelected: widget.busy
                        ? null
                        : (_) => setState(() => _op = op),
                  ),
              ],
            ),
            const SizedBox(height: 12),
            TextField(
              controller: _sizeController,
              enabled: !widget.busy,
              keyboardType:
                  const TextInputType.numberWithOptions(decimal: true),
              decoration: InputDecoration(
                labelText: l10n.cleanupSizeMm,
                border: const OutlineInputBorder(),
              ),
            ),
            const SizedBox(height: 8),
            Align(
              alignment: AlignmentDirectional.centerEnd,
              child: FilledButton.tonalIcon(
                onPressed: widget.busy ? null : _apply,
                icon: const Icon(Icons.cleaning_services_outlined, size: 18),
                label: Text(l10n.cleanupApply),
              ),
            ),
          ],
        ),
      ),
    );
  }
}

/// Keyword-rule command entry (C2 layer 1): one Arabic/English sentence
/// mapped to a typed command by [PlatesNotifier.applySentence].
class _CommandCard extends ConsumerStatefulWidget {
  const _CommandCard({required this.busy});

  final bool busy;

  @override
  ConsumerState<_CommandCard> createState() => _CommandCardState();
}

class _CommandCardState extends ConsumerState<_CommandCard> {
  final TextEditingController _controller = TextEditingController();

  @override
  void dispose() {
    _controller.dispose();
    super.dispose();
  }

  Future<void> _run() async {
    final outcome =
        await ref.read(platesProvider.notifier).applySentence(_controller.text);
    if (!mounted) {
      return;
    }
    final l10n = context.l10n;
    final message = switch (outcome) {
      PlateCommandOutcome.applied => l10n.commandApplied,
      PlateCommandOutcome.noMatch => l10n.commandNoMatch,
      PlateCommandOutcome.failed => l10n.commandFailed,
    };
    ScaffoldMessenger.of(context).showSnackBar(
      SnackBar(content: Text(message)),
    );
    if (outcome == PlateCommandOutcome.applied) {
      _controller.clear();
    }
  }

  @override
  Widget build(BuildContext context) {
    final l10n = context.l10n;
    return Card(
      child: Padding(
        padding: const EdgeInsets.all(16),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            TextField(
              controller: _controller,
              enabled: !widget.busy,
              textInputAction: TextInputAction.go,
              decoration: InputDecoration(
                labelText: l10n.commandCardHint,
                hintText: l10n.commandCardExample,
                border: const OutlineInputBorder(),
                prefixIcon: const Icon(Icons.terminal_outlined),
              ),
              onSubmitted: (_) => _run(),
            ),
            const SizedBox(height: 8),
            Align(
              alignment: AlignmentDirectional.centerEnd,
              child: FilledButton.tonalIcon(
                onPressed: widget.busy ? null : _run,
                icon: const Icon(Icons.play_arrow, size: 18),
                label: Text(l10n.commandRun),
              ),
            ),
          ],
        ),
      ),
    );
  }
}

/// Palette-size control for the separation (RESEARCH-004): an automatic
/// engine default or an explicit cap, plus the single-ink threshold slider
/// shown only for the 1-colour mode. Changing the selection re-separates.
class _SeparationColorsCard extends StatefulWidget {
  const _SeparationColorsCard({
    required this.colors,
    required this.threshold,
    required this.invert,
    required this.bgTolerance,
    required this.smartBg,
    required this.busy,
    required this.previewRgba,
    required this.previewWidth,
    required this.previewHeight,
    required this.onChanged,
  });

  /// Null = engine default.
  final int? colors;

  /// Last single-ink threshold (0..100 L*); seeds the slider.
  final int threshold;

  /// True when the dark background counts as substrate (light-on-dark art).
  final bool invert;

  /// Corner-seeded background isolation tolerance; null = off.
  final double? bgTolerance;

  /// Smart edge-barrier background knockout (overrides [bgTolerance]).
  final bool smartBg;

  final bool busy;

  /// Artwork proxy pixels for the live threshold preview (null = none).
  final Uint8List? previewRgba;
  final int? previewWidth;
  final int? previewHeight;

  final void Function(
    int? colors,
    int? threshold,
    bool invert,
    double? bgTolerance,
    bool smartBg,
  ) onChanged;

  @override
  State<_SeparationColorsCard> createState() => _SeparationColorsCardState();
}

class _SeparationColorsCardState extends State<_SeparationColorsCard> {
  late double _threshold;
  late double _bgTol;
  PlateProxy? _previewProxy;

  @override
  void initState() {
    super.initState();
    _threshold = widget.threshold.toDouble();
    _bgTol = widget.bgTolerance ?? 25;
    if (widget.colors == 1) {
      _refreshPreview();
    }
  }

  @override
  void didUpdateWidget(_SeparationColorsCard oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (oldWidget.threshold != widget.threshold) {
      _threshold = widget.threshold.toDouble();
    }
    if (widget.bgTolerance != null &&
        oldWidget.bgTolerance != widget.bgTolerance) {
      _bgTol = widget.bgTolerance!;
    }
    if (widget.colors == 1 &&
        (oldWidget.colors != 1 ||
            oldWidget.invert != widget.invert ||
            oldWidget.bgTolerance != widget.bgTolerance ||
            !identical(oldWidget.previewRgba, widget.previewRgba))) {
      _refreshPreview();
    }
  }

  void _refreshPreview() {
    final rgba = widget.previewRgba;
    final width = widget.previewWidth;
    final height = widget.previewHeight;
    if (rgba == null || width == null || height == null) {
      _previewProxy = null;
      return;
    }
    final result = applyInkThresholdPreview(
      rgba,
      width,
      height,
      _threshold.round(),
      invert: widget.invert,
      bgTolerance: widget.bgTolerance,
    );
    _previewProxy = PlateProxy(
      width: result.width,
      height: result.height,
      rgbaBytes: result.bytes,
    );
  }

  void _onSliderChanged(double value) {
    setState(() {
      _threshold = value;
      _refreshPreview();
    });
  }

  @override
  Widget build(BuildContext context) {
    final l10n = context.l10n;
    final theme = Theme.of(context);
    const options = <int?>[null, 1, 2, 3, 4, 6, 8];

    return Card(
      child: Padding(
        padding: const EdgeInsets.all(20),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Row(
              children: [
                Icon(
                  Icons.palette_outlined,
                  size: 20,
                  color: theme.colorScheme.primary,
                ),
                const SizedBox(width: 8),
                Text(
                  l10n.separationColorsTitle,
                  style: theme.textTheme.titleMedium
                      ?.copyWith(fontWeight: FontWeight.w800),
                ),
              ],
            ),
            const SizedBox(height: 6),
            Text(
              l10n.separationColorsHint,
              style: theme.textTheme.bodySmall?.copyWith(
                color: theme.colorScheme.onSurfaceVariant,
              ),
            ),
            const SizedBox(height: 12),
            Wrap(
              spacing: 8,
              runSpacing: 8,
              children: [
                for (final value in options)
                  ChoiceChip(
                    label: Text(
                      value == null ? l10n.separationColorsAuto : '$value',
                    ),
                    selected: widget.colors == value,
                    onSelected: widget.busy
                        ? null
                        : (_) => widget.onChanged(
                              value,
                              value == 1 ? _threshold.round() : null,
                              widget.invert,
                              widget.bgTolerance,
                              widget.smartBg,
                            ),
                  ),
              ],
            ),
            SwitchListTile(
              contentPadding: EdgeInsets.zero,
              title: Text(l10n.invertColorsLabel),
              subtitle: Text(l10n.invertColorsHint),
              value: widget.invert,
              onChanged: widget.busy
                  ? null
                  : (value) => widget.onChanged(
                        widget.colors,
                        widget.colors == 1 ? _threshold.round() : null,
                        value,
                        widget.bgTolerance,
                        widget.smartBg,
                      ),
            ),
            SwitchListTile(
              contentPadding: EdgeInsets.zero,
              title: Text(l10n.bgRemoveLabel),
              subtitle: Text(l10n.bgRemoveHint),
              value: widget.bgTolerance != null,
              onChanged: widget.busy
                  ? null
                  : (value) => widget.onChanged(
                        widget.colors,
                        widget.colors == 1 ? _threshold.round() : null,
                        widget.invert,
                        value ? _bgTol : null,
                        value && widget.smartBg,
                      ),
            ),
            SwitchListTile(
              contentPadding: EdgeInsets.zero,
              title: Text(l10n.smartBgLabel),
              subtitle: Text(l10n.smartBgHint),
              value: widget.smartBg,
              onChanged: widget.busy
                  ? null
                  : (value) => widget.onChanged(
                        widget.colors,
                        widget.colors == 1 ? _threshold.round() : null,
                        widget.invert,
                        widget.bgTolerance ?? _bgTol,
                        value,
                      ),
            ),
            if (widget.bgTolerance != null && !widget.smartBg) ...[
              Row(
                children: [
                  Expanded(child: Text(l10n.bgToleranceLabel)),
                  Text(
                    '${_bgTol.round()}',
                    style: theme.textTheme.titleSmall
                        ?.copyWith(fontWeight: FontWeight.w700),
                  ),
                ],
              ),
              Slider(
                value: _bgTol,
                min: 5,
                max: 60,
                divisions: 55,
                label: '${_bgTol.round()}',
                onChanged: widget.busy
                    ? null
                    : (value) => setState(() => _bgTol = value),
                onChangeEnd: widget.busy
                    ? null
                    : (value) => widget.onChanged(
                          widget.colors,
                          widget.colors == 1 ? _threshold.round() : null,
                          widget.invert,
                          value,
                          widget.smartBg,
                        ),
              ),
            ],
            if (widget.colors == 1) ...[
              const SizedBox(height: 16),
              Row(
                children: [
                  Expanded(child: Text(l10n.separationThresholdLabel)),
                  Text(
                    '${_threshold.round()}',
                    style: theme.textTheme.titleSmall
                        ?.copyWith(fontWeight: FontWeight.w700),
                  ),
                ],
              ),
              Slider(
                value: _threshold,
                min: 0,
                max: 100,
                divisions: 100,
                label: '${_threshold.round()}',
                onChanged: widget.busy ? null : _onSliderChanged,
                onChangeEnd: widget.busy
                    ? null
                    : (value) => widget.onChanged(
                          1,
                          value.round(),
                          widget.invert,
                          widget.bgTolerance,
                          widget.smartBg,
                        ),
              ),
              if (_previewProxy != null) ...[
                const SizedBox(height: 8),
                SizedBox(
                  height: 180,
                  child: InteractiveViewer(
                    minScale: 0.5,
                    maxScale: 4.0,
                    child: FilmPreview(
                      proxy: _previewProxy!,
                      negative: false,
                    ),
                  ),
                ),
                const SizedBox(height: 6),
                Text(
                  l10n.thresholdPreviewHint,
                  style: theme.textTheme.bodySmall?.copyWith(
                    color: theme.colorScheme.onSurfaceVariant,
                  ),
                ),
              ],
            ],
          ],
        ),
      ),
    );
  }
}
