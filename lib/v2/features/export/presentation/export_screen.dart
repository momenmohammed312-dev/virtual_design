import 'dart:math' as math;
import 'dart:ui' as ui;

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';

import '../../../app/app_locale.dart';
import '../../../core/format.dart';
import '../../../core/l10n_ext.dart';
import '../../../l10n/gen/v2_localizations.dart';
import '../../artwork/application/artwork_notifier.dart';
import '../../job_setup/application/job_setup_notifier.dart';
import '../../job_setup/domain/job_setup.dart' as job_domain;
import '../../job_setup/presentation/widgets/step_rail.dart';
import '../../plates/application/plate_repository.dart';
import '../../plates/application/plates_notifier.dart';
import '../../plates/domain/plate.dart';
import '../../plates/domain/plate_composite.dart';
import '../../plates/presentation/film_preview.dart';
import '../application/export_notifier.dart';
import '../application/export_path_picker.dart';
import '../domain/export_film.dart';
import 'widgets/film_page_preview.dart';

/// Step 6 of the M1 workflow rail ("export"): write the film PDF.
///
/// The press template (sheet, DPI, margin) is read-only here and comes from
/// step 1; this screen only chooses the output file, the placement, and the
/// polarity/marks overrides applied at export time (RESEARCH-003).
class ExportScreen extends ConsumerStatefulWidget {
  const ExportScreen({super.key});

  @override
  ConsumerState<ExportScreen> createState() => _ExportScreenState();
}

class _ExportScreenState extends ConsumerState<ExportScreen> {
  String? _outputPath;
  bool _sourceDpiInvalid = false;
  bool _targetInvalid = false;
  late final TextEditingController _sourceDpiController;
  late final TextEditingController _targetWidthController;

  @override
  void initState() {
    super.initState();
    _sourceDpiController = TextEditingController(
      text: '${ref.read(exportProvider).sourceDpi}',
    );
    _targetWidthController = TextEditingController(
      text: formatDecimal(ref.read(exportProvider).targetWidthMm),
    );
  }

  @override
  void dispose() {
    _sourceDpiController.dispose();
    _targetWidthController.dispose();
    super.dispose();
  }

  Future<void> _pickSavePath() async {
    final l10n = context.l10n;
    final setup = ref.read(jobSetupProvider);
    final plates = ref.read(platesProvider);
    final suggested = suggestedExportFileName(
      jobName: setup.jobName,
      sourcePath: plates.sourcePath,
    );
    final path = await ref.read(exportPathPickerProvider).pickSavePath(
          dialogTitle: l10n.exportChoosePath,
          suggestedFileName: suggested,
        );
    if (!mounted || path == null) {
      return;
    }
    setState(() => _outputPath = path);
    ref.read(exportProvider.notifier).clearResult();
  }

  void _onSourceDpiChanged(String raw) {
    final parsed = parseDecimal(raw.trim());
    final valid = parsed != null &&
        parsed == parsed.roundToDouble() &&
        parsed >= ExportNotifier.minSourceDpi &&
        parsed <= ExportNotifier.maxSourceDpi;
    setState(() => _sourceDpiInvalid = !valid);
    if (valid) {
      ref.read(exportProvider.notifier).setSourceDpi(parsed.round());
    }
  }

  void _onTargetWidthChanged(String raw) {
    final parsed = parseDecimal(raw.trim());
    final valid =
        parsed != null && parsed.isFinite && parsed > 0 && parsed <= 2000;
    setState(() => _targetInvalid = !valid);
    if (valid) {
      ref.read(exportProvider.notifier).setTargetWidthMm(parsed);
    }
  }

  /// Mirrors the native placement maths for the preview only; the core
  /// recomputes and re-validates, so a drift here can never write a wrong
  /// page — at worst the preview clips.
  ///
  /// `rawW`/`rawH` keep the intended size before preview clamping, so the
  /// effective-DPI report never reads the clipped numbers (DELEG-FEAT-001).
  ({double x, double y, double w, double h, double rawW, double rawH, bool tooBig})
      _placementRect({
    required job_domain.JobSetup setup,
    required ExportState state,
    required int artWidthPx,
    required int artHeightPx,
  }) {
    final printableW = setup.designWidthMm;
    final printableH = setup.designHeightMm;
    final margin = setup.marginMm;
    if (state.targetWidthEnabled) {
      // Parent-side approximation (ink spans the frame); the preview widget
      // recomputes the exact rect from the composited plates when ready.
      final double rawW;
      final double rawH;
      if (state.targetAxis == TargetSizeAxis.height) {
        rawH = state.targetWidthMm;
        rawW = rawH * artWidthPx / artHeightPx;
      } else {
        rawW = state.targetWidthMm;
        rawH = rawW * artHeightPx / artWidthPx;
      }
      final tooBig = rawW > printableW || rawH > printableH;
      final w = math.min(rawW, printableW);
      final h = math.min(rawH, printableH);
      return (
        x: margin + (printableW - w) / 2,
        y: margin + (printableH - h) / 2,
        w: w,
        h: h,
        rawW: rawW,
        rawH: rawH,
        tooBig: tooBig,
      );
    }
    if (state.placement == ExportPlacement.actualSize) {
      final wMm = artWidthPx * 25.4 / state.sourceDpi;
      final hMm = artHeightPx * 25.4 / state.sourceDpi;
      final tooBig = wMm > printableW || hMm > printableH;
      final w = math.min(wMm, printableW);
      final h = math.min(hMm, printableH);
      return (
        x: margin + (printableW - w) / 2,
        y: margin + (printableH - h) / 2,
        w: w,
        h: h,
        rawW: wMm,
        rawH: hMm,
        tooBig: tooBig,
      );
    }
    final aspect = artWidthPx / artHeightPx;
    var w = printableW;
    var h = w / aspect;
    if (h > printableH) {
      h = printableH;
      w = h * aspect;
    }
    return (
      x: margin + (printableW - w) / 2,
      y: margin + (printableH - h) / 2,
      w: w,
      h: h,
      rawW: w,
      rawH: h,
      tooBig: false,
    );
  }

  @override
  Widget build(BuildContext context) {
    final l10n = context.l10n;
    final setup = ref.watch(jobSetupProvider);
    final platesState = ref.watch(platesProvider);
    final state = ref.watch(exportProvider);
    final artwork = ref.watch(artworkProvider).value;

    final enabledCount =
        platesState.plates.where((plate) => plate.enabled).length;
    final artWidthPx = artwork?.width ?? 800;
    final artHeightPx = artwork?.height ?? 600;
    final rect = _placementRect(
      setup: setup,
      state: state,
      artWidthPx: artWidthPx,
      artHeightPx: artHeightPx,
    );
    final dpiReport = computeEffectiveDpi(
      sourceWidthPx: artWidthPx,
      sourceHeightPx: artHeightPx,
      placedWidthMm: rect.rawW,
      placedHeightMm: rect.rawH,
    );
    final canExport = !state.busy &&
        _outputPath != null &&
        enabledCount > 0 &&
        !_sourceDpiInvalid &&
        !_targetInvalid &&
        !rect.tooBig;

    final scene = FilmPageScene(
      sheetWidthMm: setup.sheetWidthMm,
      sheetHeightMm: setup.sheetHeightMm,
      marginMm: setup.marginMm,
      artworkXmm: rect.x,
      artworkYmm: rect.y,
      artworkWidthMm: rect.w,
      artworkHeightMm: rect.h,
      showMarks: state.effectiveRegistrationMarks(setup),
    );

    return Scaffold(
      appBar: AppBar(
        toolbarHeight: 64,
        titleSpacing: 16,
        title: Text(
          l10n.exportTitle,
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
          child: StepRail(activeIndex: 5),
        ),
      ),
      body: SafeArea(
        child: LayoutBuilder(
          builder: (context, constraints) {
            final controls = _controls(
              context,
              setup: setup,
              state: state,
              enabledCount: enabledCount,
              hasPlates: platesState.hasPlates,
              canExport: canExport,
              rectTooBig: rect.tooBig,
              dpiReport: dpiReport,
            );
            final preview = _preview(context, scene);

            if (constraints.maxWidth >= 1100) {
              return Padding(
                padding: const EdgeInsetsDirectional.fromSTEB(24, 20, 24, 24),
                child: Row(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: [
                    SizedBox(
                      width: 460,
                      child: SingleChildScrollView(child: controls),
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
                  controls,
                  const SizedBox(height: 16),
                  preview,
                ],
              ),
            );
          },
        ),
      ),
    );
  }

  Widget _controls(
    BuildContext context, {
    required job_domain.JobSetup setup,
    required ExportState state,
    required int enabledCount,
    required bool hasPlates,
    required bool canExport,
    required bool rectTooBig,
    required EffectiveDpiReport? dpiReport,
  }) {
    final l10n = context.l10n;
    final notifier = ref.read(exportProvider.notifier);
    final effectivePolarity = state.effectivePolarity(setup);
    final effectiveMarks = state.effectiveRegistrationMarks(setup);

    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        if (state.error != null) ...[
          _ErrorBanner(
            headline: _errorHeadline(l10n, state.errorCode),
            details: state.error!,
            onDismiss: notifier.clearError,
          ),
          const SizedBox(height: 16),
        ],
        _SectionCard(
          title: l10n.exportFileTitle,
          icon: Icons.save_alt_outlined,
          child: Row(
            children: [
              Expanded(
                child: Text(
                  _outputPath ?? l10n.exportOutputPathHint,
                  maxLines: 2,
                  overflow: TextOverflow.ellipsis,
                  style: _outputPath == null
                      ? Theme.of(context).textTheme.bodyMedium?.copyWith(
                            color: Theme.of(context).colorScheme.outline,
                          )
                      : null,
                ),
              ),
              const SizedBox(width: 12),
              Flexible(
                child: FilledButton.tonalIcon(
                  onPressed: state.busy ? null : _pickSavePath,
                  icon: const Icon(Icons.folder_open_outlined, size: 18),
                  label: Text(
                    l10n.exportChoosePath,
                    maxLines: 1,
                    overflow: TextOverflow.ellipsis,
                  ),
                ),
              ),
            ],
          ),
        ),
        const SizedBox(height: 16),
        _SectionCard(
          title: l10n.exportSummaryTitle,
          icon: Icons.summarize_outlined,
          child: Column(
            children: [
              _SummaryRow(
                label: l10n.exportSheetSize,
                value: '${formatMm(setup.sheetWidthMm)} × '
                    '${formatMm(setup.sheetHeightMm)} mm',
              ),
              _SummaryRow(
                label: l10n.exportSheetDpi,
                value: '${setup.dpi}',
              ),
              _SummaryRow(
                label: l10n.exportMargin,
                value: '${formatMm(setup.marginMm)} mm',
              ),
              _SummaryRow(
                label: l10n.exportDesignArea,
                value: '${formatMm(setup.designWidthMm)} × '
                    '${formatMm(setup.designHeightMm)} mm',
              ),
              _SummaryRow(
                label: l10n.exportPagesReady,
                value: '$enabledCount',
                last: true,
              ),
            ],
          ),
        ),
        const SizedBox(height: 16),
        _SectionCard(
          title: l10n.exportPlacementTitle,
          icon: Icons.fullscreen_outlined,
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              _PlacementTile(
                selected: state.placement == ExportPlacement.fit,
                title: l10n.exportPlacementFit,
                hint: l10n.exportPlacementFitHint,
                onTap: (state.busy || state.targetWidthEnabled)
                    ? null
                    : () => notifier.setPlacement(ExportPlacement.fit),
              ),
              const SizedBox(height: 8),
              _PlacementTile(
                selected: state.placement == ExportPlacement.actualSize,
                title: l10n.exportPlacementActual,
                hint: l10n.exportPlacementActualHint,
                onTap: (state.busy || state.targetWidthEnabled)
                    ? null
                    : () => notifier.setPlacement(ExportPlacement.actualSize),
              ),
              if (state.placement == ExportPlacement.actualSize) ...[
                const SizedBox(height: 12),
                TextField(
                  controller: _sourceDpiController,
                  enabled: !state.busy,
                  keyboardType: TextInputType.number,
                  decoration: InputDecoration(
                    labelText: l10n.exportSourceDpi,
                    errorText:
                        _sourceDpiInvalid ? l10n.exportSourceDpiInvalid : null,
                    border: const OutlineInputBorder(),
                  ),
                  onChanged: _onSourceDpiChanged,
                ),
                if (rectTooBig) ...[
                  const SizedBox(height: 8),
                  Row(
                    children: [
                      Icon(
                        Icons.warning_amber_outlined,
                        size: 18,
                        color: Theme.of(context).colorScheme.error,
                      ),
                      const SizedBox(width: 8),
                      Expanded(
                        child: Text(
                          l10n.exportActualTooBig,
                          style: TextStyle(
                            color: Theme.of(context).colorScheme.error,
                          ),
                        ),
                      ),
                    ],
                  ),
                ],
              ],
              const SizedBox(height: 8),
              SwitchListTile(
                contentPadding: EdgeInsets.zero,
                title: Text(l10n.exportUseTargetSize),
                subtitle: Text(l10n.exportUseTargetSizeHint),
                value: state.targetWidthEnabled,
                onChanged: state.busy
                    ? null
                    : notifier.setTargetWidthEnabled,
              ),
              if (state.targetWidthEnabled) ...[
                SegmentedButton<TargetSizeAxis>(
                  segments: [
                    ButtonSegment(
                      value: TargetSizeAxis.width,
                      label: Text(l10n.targetAxisWidth),
                    ),
                    ButtonSegment(
                      value: TargetSizeAxis.height,
                      label: Text(l10n.targetAxisHeight),
                    ),
                  ],
                  selected: <TargetSizeAxis>{state.targetAxis},
                  onSelectionChanged: state.busy
                      ? null
                      : (selection) => notifier.setTargetAxis(selection.first),
                ),
                const SizedBox(height: 12),
                TextField(
                  controller: _targetWidthController,
                  enabled: !state.busy,
                  keyboardType:
                      const TextInputType.numberWithOptions(decimal: true),
                  decoration: InputDecoration(
                    labelText: state.targetAxis == TargetSizeAxis.height
                        ? l10n.exportTargetHeightLabel
                        : l10n.exportTargetWidthLabel,
                    suffixText: 'mm',
                    errorText:
                        _targetInvalid ? l10n.exportTargetInvalid : null,
                    border: const OutlineInputBorder(),
                  ),
                  onChanged: _onTargetWidthChanged,
                ),
                if (rectTooBig) ...[
                  const SizedBox(height: 8),
                  Row(
                    children: [
                      Icon(
                        Icons.warning_amber_outlined,
                        size: 18,
                        color: Theme.of(context).colorScheme.error,
                      ),
                      const SizedBox(width: 8),
                      Expanded(
                        child: Text(
                          l10n.exportTargetTooBig,
                          style: TextStyle(
                            color: Theme.of(context).colorScheme.error,
                          ),
                        ),
                      ),
                    ],
                  ),
                ],
              ],
              if (dpiReport != null) ...[
                const SizedBox(height: 12),
                Row(
                  children: [
                    Icon(
                      switch (dpiReport.severity) {
                        EffectiveDpiSeverity.critical =>
                          Icons.error_outline,
                        EffectiveDpiSeverity.warning =>
                          Icons.warning_amber_outlined,
                        EffectiveDpiSeverity.ok =>
                          Icons.check_circle_outline,
                      },
                      size: 18,
                      color: switch (dpiReport.severity) {
                        EffectiveDpiSeverity.critical =>
                          Theme.of(context).colorScheme.error,
                        EffectiveDpiSeverity.warning =>
                          Theme.of(context).colorScheme.tertiary,
                        EffectiveDpiSeverity.ok =>
                          Theme.of(context).colorScheme.onSurfaceVariant,
                      },
                    ),
                    const SizedBox(width: 8),
                    Expanded(
                      child: Text(
                        '${l10n.effectiveDpiLabel}: '
                        '${dpiReport.dpi.round()} DPI — '
                        '${switch (dpiReport.severity) {
                          EffectiveDpiSeverity.critical =>
                            l10n.effectiveDpiCritical,
                          EffectiveDpiSeverity.warning =>
                            l10n.effectiveDpiWarning,
                          EffectiveDpiSeverity.ok => l10n.effectiveDpiOk,
                        }}',
                      ),
                    ),
                  ],
                ),
              ],
            ],
          ),
        ),
        const SizedBox(height: 16),
        _SectionCard(
          title: l10n.exportPolarityTitle,
          icon: Icons.contrast_outlined,
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              SegmentedButton<job_domain.FilmPolarity>(
                segments: [
                  ButtonSegment(
                    value: job_domain.FilmPolarity.positive,
                    label: Text(l10n.polarityPositive),
                  ),
                  ButtonSegment(
                    value: job_domain.FilmPolarity.negative,
                    label: Text(l10n.polarityNegative),
                  ),
                ],
                selected: <job_domain.FilmPolarity>{effectivePolarity},
                onSelectionChanged: state.busy
                    ? null
                    : (selection) => notifier.setPolarity(selection.first),
              ),
              const SizedBox(height: 8),
              Text(
                effectivePolarity == job_domain.FilmPolarity.positive
                    ? l10n.polarityPositiveHint
                    : l10n.polarityNegativeHint,
                style: Theme.of(context).textTheme.bodySmall?.copyWith(
                      color: Theme.of(context).colorScheme.onSurfaceVariant,
                    ),
              ),
              SwitchListTile(
                contentPadding: EdgeInsets.zero,
                title: Text(l10n.registrationMarksLabel),
                subtitle: Text(effectiveMarks ? l10n.marksOn : l10n.marksOff),
                value: effectiveMarks,
                onChanged: state.busy
                    ? null
                    : notifier.setRegistrationMarks,
              ),
            ],
          ),
        ),
        const SizedBox(height: 16),
        if (!hasPlates)
          _GuardHint(text: l10n.exportNoPlates)
        else if (enabledCount == 0)
          _GuardHint(text: l10n.exportNoEnabledPlates),
        FilledButton.icon(
          onPressed: canExport ? () => notifier.exportTo(_outputPath!) : null,
          icon: const Icon(Icons.picture_as_pdf_outlined),
          label: Text(l10n.exportButton),
          style: FilledButton.styleFrom(
            minimumSize: const Size.fromHeight(48),
          ),
        ),
        if (state.busy) ...[
          const SizedBox(height: 16),
          LinearProgressIndicator(value: state.progress),
          const SizedBox(height: 8),
          Row(
            children: [
              Text(
                state.cancelling
                    ? l10n.exportCancelling
                    : '${((state.progress ?? 0) * 100).round()}%',
              ),
              const Spacer(),
              TextButton(
                onPressed: state.cancelling ? null : notifier.cancel,
                child: Text(l10n.exportCancelButton),
              ),
            ],
          ),
        ],
        if (!state.busy && state.resultPath != null) ...[
          const SizedBox(height: 16),
          _SuccessCard(
            path: state.resultPath!,
            pages: state.resultPages,
          ),
        ],
      ],
    );
  }

  Widget _preview(BuildContext context, FilmPageScene scene) {
    final l10n = context.l10n;
    return Card(
      child: Padding(
        padding: const EdgeInsets.all(20),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Text(
              l10n.exportPreviewTitle,
              style: Theme.of(context).textTheme.titleMedium?.copyWith(
                    fontWeight: FontWeight.w700,
                  ),
            ),
            const SizedBox(height: 4),
            Text(
              l10n.exportPreviewHint,
              style: Theme.of(context).textTheme.bodySmall?.copyWith(
                    color: Theme.of(context).colorScheme.onSurfaceVariant,
                  ),
            ),
            const SizedBox(height: 16),
            Expanded(
              child: InteractiveViewer(
                minScale: 0.5,
                maxScale: 4.0,
                child: Center(
                  child: ConstrainedBox(
                    constraints: const BoxConstraints(maxWidth: 640),
                    child: _FilmPagePreviewWithArtwork(scene: scene),
                  ),
                ),
              ),
            ),
          ],
        ),
      ),
    );
  }

  String _errorHeadline(V2Localizations l10n, ExportFailureCode? code) {
    return switch (code) {
      ExportFailureCode.invalidArgument => l10n.exportInvalid,
      ExportFailureCode.outOfMemory => l10n.exportOutOfMemory,
      ExportFailureCode.limitExceeded => l10n.exportLimit,
      _ => l10n.exportFailed,
    };
  }
}

class _SectionCard extends StatelessWidget {
  const _SectionCard({
    required this.title,
    required this.icon,
    required this.child,
  });

  final String title;
  final IconData icon;
  final Widget child;

  @override
  Widget build(BuildContext context) {
    return Card(
      child: Padding(
        padding: const EdgeInsets.all(16),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Row(
              children: [
                Icon(icon, size: 20),
                const SizedBox(width: 8),
                Expanded(
                  child: Text(
                    title,
                    maxLines: 1,
                    overflow: TextOverflow.ellipsis,
                    style: Theme.of(context).textTheme.titleSmall?.copyWith(
                          fontWeight: FontWeight.w700,
                        ),
                  ),
                ),
              ],
            ),
            const SizedBox(height: 12),
            child,
          ],
        ),
      ),
    );
  }
}

class _SummaryRow extends StatelessWidget {
  const _SummaryRow({
    required this.label,
    required this.value,
    this.last = false,
  });

  final String label;
  final String value;
  final bool last;

  @override
  Widget build(BuildContext context) {
    return Padding(
      padding: EdgeInsets.only(bottom: last ? 0 : 8),
      child: Row(
        children: [
          Expanded(
            child: Text(
              label,
              style: Theme.of(context).textTheme.bodyMedium?.copyWith(
                    color: Theme.of(context).colorScheme.onSurfaceVariant,
                  ),
            ),
          ),
          Text(
            value,
            style: Theme.of(context).textTheme.bodyMedium?.copyWith(
                  fontWeight: FontWeight.w600,
                ),
          ),
        ],
      ),
    );
  }
}

class _PlacementTile extends StatelessWidget {
  const _PlacementTile({
    required this.selected,
    required this.title,
    required this.hint,
    required this.onTap,
  });

  final bool selected;
  final String title;
  final String hint;
  final VoidCallback? onTap;

  @override
  Widget build(BuildContext context) {
    final scheme = Theme.of(context).colorScheme;
    return InkWell(
      onTap: onTap,
      borderRadius: BorderRadius.circular(12),
      child: Container(
        padding: const EdgeInsetsDirectional.fromSTEB(12, 10, 12, 10),
        decoration: BoxDecoration(
          borderRadius: BorderRadius.circular(12),
          border: Border.all(
            color: selected ? scheme.primary : scheme.outlineVariant,
            width: selected ? 2 : 1,
          ),
          color: selected ? scheme.primaryContainer.withValues(alpha: 0.35) : null,
        ),
        child: Row(
          children: [
            Icon(
              selected
                  ? Icons.radio_button_checked
                  : Icons.radio_button_unchecked,
              color: selected ? scheme.primary : scheme.onSurfaceVariant,
            ),
            const SizedBox(width: 10),
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(
                    title,
                    style: Theme.of(context).textTheme.bodyLarge?.copyWith(
                          fontWeight: FontWeight.w600,
                        ),
                  ),
                  Text(
                    hint,
                    style: Theme.of(context).textTheme.bodySmall?.copyWith(
                          color: scheme.onSurfaceVariant,
                        ),
                  ),
                ],
              ),
            ),
          ],
        ),
      ),
    );
  }
}

class _GuardHint extends StatelessWidget {
  const _GuardHint({required this.text});

  final String text;

  @override
  Widget build(BuildContext context) {
    final scheme = Theme.of(context).colorScheme;
    return Padding(
      padding: const EdgeInsets.only(bottom: 12),
      child: Row(
        children: [
          Icon(Icons.info_outline, size: 18, color: scheme.error),
          const SizedBox(width: 8),
          Expanded(
            child: Text(text, style: TextStyle(color: scheme.error)),
          ),
        ],
      ),
    );
  }
}

class _ErrorBanner extends StatelessWidget {
  const _ErrorBanner({
    required this.headline,
    required this.details,
    required this.onDismiss,
  });

  final String headline;
  final String details;
  final VoidCallback onDismiss;

  @override
  Widget build(BuildContext context) {
    final scheme = Theme.of(context).colorScheme;
    return Container(
      padding: const EdgeInsetsDirectional.fromSTEB(12, 10, 4, 10),
      decoration: BoxDecoration(
        color: scheme.errorContainer,
        borderRadius: BorderRadius.circular(12),
      ),
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Icon(Icons.error_outline, color: scheme.onErrorContainer),
          const SizedBox(width: 10),
          Expanded(
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(
                  headline,
                  style: TextStyle(
                    color: scheme.onErrorContainer,
                    fontWeight: FontWeight.w700,
                  ),
                ),
                const SizedBox(height: 2),
                SelectableText(
                  details,
                  style: TextStyle(
                    color: scheme.onErrorContainer,
                    fontSize: 12,
                  ),
                ),
              ],
            ),
          ),
          IconButton(
            onPressed: onDismiss,
            icon: Icon(Icons.close, color: scheme.onErrorContainer),
            tooltip: context.l10n.dismiss,
          ),
        ],
      ),
    );
  }
}

/// Film page preview with the enabled plates composited into the placement
/// rectangle, so the page shows what will actually print (ink only, no
/// source background).
class _FilmPagePreviewWithArtwork extends ConsumerStatefulWidget {
  const _FilmPagePreviewWithArtwork({required this.scene});

  final FilmPageScene scene;

  @override
  ConsumerState<_FilmPagePreviewWithArtwork> createState() =>
      _FilmPagePreviewWithArtworkState();
}

class _FilmPagePreviewWithArtworkState
    extends ConsumerState<_FilmPagePreviewWithArtwork> {
  ui.Image? _image;
  PlateProxy? _compositeProxy;
  String? _seenKey;
  int _generation = 0;

  @override
  void dispose() {
    _image?.dispose();
    super.dispose();
  }

  Future<void> _decodeComposite(List<Plate> enabled) async {
    final generation = ++_generation;
    final previous = _image;
    try {
      final repository = ref.read(plateRepositoryProvider);
      final proxies = <PlateProxy>[];
      for (final plate in enabled) {
        try {
          proxies.add(await repository.readProxy(plate.id));
        } on Object {
          // Skip an unreadable plate; the rest still composite.
        }
      }
      if (!mounted || generation != _generation) {
        return;
      }
      final composite = compositePlateProxies(proxies);
      _compositeProxy = composite;
      final image = await decodePlateProxy(composite);
      if (!mounted || generation != _generation) {
        image.dispose();
        return;
      }
      setState(() => _image = image);
      if (previous != null) {
        WidgetsBinding.instance.addPostFrameCallback(
          (_) => previous.dispose(),
        );
      }
    } on Object {
      // Geometry-only preview remains valid without the composite.
    }
  }

  @override
  Widget build(BuildContext context) {
    final platesState = ref.watch(platesProvider);
    final enabled =
        platesState.plates.where((plate) => plate.enabled).toList();
    final key =
        '${enabled.map((plate) => plate.id).join(',')}|${platesState.plates.length}|${identityHashCode(platesState)}';
    if (key != _seenKey) {
      _seenKey = key;
      if (enabled.isEmpty) {
        _image = null;
      } else {
        WidgetsBinding.instance.addPostFrameCallback(
          (_) => _decodeComposite(enabled),
        );
      }
    }
    var effectiveScene = widget.scene;
    final exportState = ref.watch(exportProvider);
    final composite = _compositeProxy;
    if (exportState.targetWidthEnabled && composite != null) {
      var minX = composite.width;
      var maxX = -1;
      var minY = composite.height;
      var maxY = -1;
      final bytes = composite.rgbaBytes;
      for (var y = 0; y < composite.height; y++) {
        for (var x = 0; x < composite.width; x++) {
          final i = (y * composite.width + x) * 4;
          if (bytes[i] != 255 || bytes[i + 1] != 255 || bytes[i + 2] != 255) {
            if (x < minX) minX = x;
            if (x > maxX) maxX = x;
            if (y < minY) minY = y;
            if (y > maxY) maxY = y;
          }
        }
      }
      if (maxX >= 0) {
        final inkWidthPx = maxX - minX + 1;
        final scene = widget.scene;
        final printableW = scene.sheetWidthMm - 2 * scene.marginMm;
        final printableH = scene.sheetHeightMm - 2 * scene.marginMm;
        final inkHeightPx = maxY - minY + 1;
        var placedW = 0.0;
        var placedH = 0.0;
        if (exportState.targetAxis == TargetSizeAxis.height) {
          placedH =
              exportState.targetWidthMm * composite.height / inkHeightPx;
          placedW = placedH * composite.width / composite.height;
        } else {
          placedW =
              exportState.targetWidthMm * composite.width / inkWidthPx;
          placedH = placedW * composite.height / composite.width;
        }
        if (placedW > printableW) {
          placedH *= printableW / placedW;
          placedW = printableW;
        }
        if (placedH > printableH) {
          placedW *= printableH / placedH;
          placedH = printableH;
        }
        effectiveScene = FilmPageScene(
          sheetWidthMm: scene.sheetWidthMm,
          sheetHeightMm: scene.sheetHeightMm,
          marginMm: scene.marginMm,
          artworkXmm: scene.marginMm + (printableW - placedW) / 2,
          artworkYmm: scene.marginMm + (printableH - placedH) / 2,
          artworkWidthMm: placedW,
          artworkHeightMm: placedH,
          showMarks: scene.showMarks,
        );
      }
    }
    return FilmPagePreview(scene: effectiveScene.withImage(_image));
  }
}

class _SuccessCard extends ConsumerWidget {
  const _SuccessCard({required this.path, required this.pages});

  final String path;
  final int? pages;

  @override
  Widget build(BuildContext context, WidgetRef ref) {
    final l10n = context.l10n;
    final scheme = Theme.of(context).colorScheme;
    return Card(
      color: scheme.secondaryContainer,
      child: Padding(
        padding: const EdgeInsets.all(16),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Row(
              children: [
                Icon(Icons.check_circle_outline, color: scheme.primary),
                const SizedBox(width: 8),
                Text(
                  l10n.exportSuccessTitle,
                  style: Theme.of(context).textTheme.titleSmall?.copyWith(
                        fontWeight: FontWeight.w700,
                      ),
                ),
              ],
            ),
            const SizedBox(height: 8),
            SelectableText(path),
            if (pages != null) ...[
              const SizedBox(height: 4),
              Text(l10n.exportPagesCount(pages!)),
            ],
            const SizedBox(height: 8),
            Align(
              alignment: AlignmentDirectional.centerStart,
              child: TextButton.icon(
                onPressed: () async {
                  await Clipboard.setData(ClipboardData(text: path));
                  if (context.mounted) {
                    ScaffoldMessenger.of(context).showSnackBar(
                      SnackBar(content: Text(l10n.exportCopiedPath)),
                    );
                  }
                },
                icon: const Icon(Icons.copy_outlined, size: 18),
                label: Text(l10n.exportCopyPath),
              ),
            ),
          ],
        ),
      ),
    );
  }
}
