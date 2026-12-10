import 'package:flutter/material.dart';

import '../../../core/format.dart';
import '../../../core/l10n_ext.dart';
import '../domain/plate.dart';

/// Screen-Count Optimizer card: suggests close plate pairs by CIEDE2000,
/// applies a merge, and undoes the last merge.
class ScreenOptimizerCard extends StatefulWidget {
  const ScreenOptimizerCard({
    super.key,
    required this.plates,
    required this.suggestions,
    required this.optimizerRan,
    required this.busy,
    required this.canSplit,
    required this.onOptimize,
    required this.onMerge,
    required this.onSplit,
  });

  final List<Plate> plates;
  final List<PlateSuggestion> suggestions;

  /// True after the last optimizer run, so an empty plan can say so.
  final bool optimizerRan;

  final bool busy;

  /// True when the last merge can be split.
  final bool canSplit;

  final ValueChanged<double> onOptimize;
  final ValueChanged<PlateSuggestion> onMerge;
  final VoidCallback onSplit;

  @override
  State<ScreenOptimizerCard> createState() => _ScreenOptimizerCardState();
}

class _ScreenOptimizerCardState extends State<ScreenOptimizerCard> {
  late final TextEditingController _thresholdController;
  String? _thresholdError;

  @override
  void initState() {
    super.initState();
    _thresholdController = TextEditingController(text: '6');
  }

  @override
  void dispose() {
    _thresholdController.dispose();
    super.dispose();
  }

  void _run() {
    final l10n = context.l10n;
    final threshold = parseDecimal(_thresholdController.text);
    final valid = threshold != null &&
        threshold.isFinite &&
        threshold > 0 &&
        threshold <= 100;
    setState(() {
      _thresholdError = valid ? null : l10n.optimizerInvalidThreshold;
    });
    if (!valid) {
      return;
    }
    widget.onOptimize(threshold);
  }

  String _plateName(int id) {
    if (id >= 0 && id < widget.plates.length) {
      return widget.plates[id].name;
    }
    return '#${id + 1}';
  }

  @override
  Widget build(BuildContext context) {
    final l10n = context.l10n;
    final theme = Theme.of(context);
    final scheme = theme.colorScheme;
    final enabled = !widget.busy && widget.plates.length >= 2;

    return Card(
      child: Padding(
        padding: const EdgeInsets.all(20),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Row(
              children: [
                Icon(
                  Icons.call_merge,
                  size: 20,
                  color: scheme.primary,
                ),
                const SizedBox(width: 8),
                Expanded(
                  child: Text(
                    l10n.optimizerTitle,
                    style: theme.textTheme.titleMedium
                        ?.copyWith(fontWeight: FontWeight.w800),
                  ),
                ),
              ],
            ),
            const SizedBox(height: 6),
            Text(
              l10n.optimizerHint,
              style: theme.textTheme.bodySmall?.copyWith(
                color: scheme.onSurfaceVariant,
              ),
            ),
            const SizedBox(height: 8),
            Text(
              l10n.optimizerExplain,
              style: theme.textTheme.bodySmall?.copyWith(
                color: scheme.onSurfaceVariant,
              ),
            ),
            const SizedBox(height: 14),
            Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Expanded(
                  child: TextField(
                    controller: _thresholdController,
                    enabled: enabled,
                    keyboardType:
                        const TextInputType.numberWithOptions(decimal: true),
                    decoration: InputDecoration(
                      labelText: l10n.optimizerThresholdLabel,
                      hintText: l10n.optimizerThresholdHint,
                      errorText: _thresholdError,
                    ),
                  ),
                ),
                const SizedBox(width: 12),
                Padding(
                  padding: const EdgeInsetsDirectional.only(top: 4),
                  child: FilledButton.tonalIcon(
                    onPressed: enabled ? _run : null,
                    icon: const Icon(Icons.insights, size: 18),
                    label: Text(l10n.optimizerRun),
                  ),
                ),
              ],
            ),
            if (widget.busy) ...[
              const SizedBox(height: 14),
              const LinearProgressIndicator(minHeight: 2),
            ],
            if (widget.suggestions.isNotEmpty) ...[
              const SizedBox(height: 14),
              for (final suggestion in widget.suggestions) ...[
                _SuggestionTile(
                  plateName: _plateName(suggestion.keepPlateId),
                  absorbName: _plateName(suggestion.mergePlateId),
                  suggestion: suggestion,
                  enabled: enabled,
                  onMerge: () => widget.onMerge(suggestion),
                ),
                const SizedBox(height: 8),
              ],
            ] else if (widget.optimizerRan) ...[
              const SizedBox(height: 12),
              Text(
                l10n.optimizerEmpty,
                style: theme.textTheme.bodySmall?.copyWith(
                  color: scheme.onSurfaceVariant,
                ),
              ),
            ],
            if (widget.canSplit) ...[
              const SizedBox(height: 14),
              const Divider(height: 1),
              const SizedBox(height: 12),
              Row(
                children: [
                  Expanded(
                    child: Text(
                      l10n.optimizerSplitHint,
                      style: theme.textTheme.bodySmall?.copyWith(
                        color: scheme.onSurfaceVariant,
                      ),
                    ),
                  ),
                  const SizedBox(width: 12),
                  OutlinedButton.icon(
                    onPressed:
                        widget.busy || !widget.canSplit ? null : widget.onSplit,
                    icon: const Icon(Icons.undo, size: 18),
                    label: Text(l10n.optimizerSplitLast),
                  ),
                ],
              ),
            ],
          ],
        ),
      ),
    );
  }
}

class _SuggestionTile extends StatelessWidget {
  const _SuggestionTile({
    required this.plateName,
    required this.absorbName,
    required this.suggestion,
    required this.enabled,
    required this.onMerge,
  });

  final String plateName;
  final String absorbName;
  final PlateSuggestion suggestion;
  final bool enabled;
  final VoidCallback onMerge;

  @override
  Widget build(BuildContext context) {
    final l10n = context.l10n;
    final theme = Theme.of(context);
    final scheme = theme.colorScheme;
    final coveragePercent =
        (suggestion.mergedCoverage * 100).toStringAsFixed(1);

    return Container(
      padding: const EdgeInsets.all(12),
      decoration: BoxDecoration(
        color: scheme.surfaceContainerHighest,
        borderRadius: BorderRadius.circular(10),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Text(
            l10n.optimizerSuggestionLine(
              absorbName,
              plateName,
              formatDecimal(suggestion.deltaE),
              coveragePercent,
            ),
            style: theme.textTheme.bodySmall?.copyWith(
              fontWeight: FontWeight.w600,
            ),
          ),
          if (suggestion.deltaE > 12) ...[
            const SizedBox(height: 6),
            Row(
              children: [
                Icon(
                  Icons.warning_amber_outlined,
                  size: 16,
                  color: scheme.error,
                ),
                const SizedBox(width: 6),
                Expanded(
                  child: Text(
                    l10n.optimizerFarWarning,
                    style: theme.textTheme.labelSmall?.copyWith(
                      color: scheme.error,
                      fontWeight: FontWeight.w700,
                    ),
                  ),
                ),
              ],
            ),
          ],
          const SizedBox(height: 8),
          Row(
            children: [
              Expanded(
                child: ClipRRect(
                  borderRadius: BorderRadius.circular(999),
                  child: LinearProgressIndicator(
                    value: suggestion.mergedCoverage.clamp(0.0, 1.0).toDouble(),
                    minHeight: 6,
                  ),
                ),
              ),
              const SizedBox(width: 8),
              Text(
                '$coveragePercent%',
                style: theme.textTheme.labelSmall?.copyWith(
                  color: scheme.onSurfaceVariant,
                  fontWeight: FontWeight.w700,
                ),
              ),
              const SizedBox(width: 10),
              FilledButton.tonal(
                onPressed: enabled ? onMerge : null,
                child: Text(l10n.optimizerMergeAction),
              ),
            ],
          ),
        ],
      ),
    );
  }
}
