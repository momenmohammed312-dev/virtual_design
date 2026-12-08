import 'package:flutter/material.dart';

import '../../../../core/format.dart';
import '../../../../core/l10n_ext.dart';
import '../../domain/job_setup.dart';
import '../job_setup_labels.dart';

/// Read-only recap of the press template, always visible while editing.
class TemplateSummary extends StatelessWidget {
  const TemplateSummary({super.key, required this.setup});

  final JobSetup setup;

  @override
  Widget build(BuildContext context) {
    final l10n = context.l10n;
    final scheme = Theme.of(context).colorScheme;

    return Container(
      padding: const EdgeInsets.all(14),
      decoration: BoxDecoration(
        color: scheme.surfaceContainerHighest.withValues(alpha: 0.55),
        borderRadius: BorderRadius.circular(12),
        border: Border.all(color: scheme.outlineVariant),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Row(
            children: [
              Icon(Icons.straighten_outlined, size: 18, color: scheme.primary),
              const SizedBox(width: 8),
              Expanded(
                child: Text(
                  l10n.summaryTitle,
                  style: Theme.of(context).textTheme.labelLarge?.copyWith(
                        fontWeight: FontWeight.w700,
                      ),
                ),
              ),
            ],
          ),
          const SizedBox(height: 10),
          Divider(color: scheme.outlineVariant, height: 1),
          const SizedBox(height: 10),
          _SummaryRow(
            label: l10n.summaryPaper,
            value: setup.isCustomSize
                ? l10n.areaValue(
                    formatMm(setup.sheetWidthMm),
                    formatMm(setup.sheetHeightMm),
                  )
                : paperLongLabel(l10n, setup.paper),
          ),
          _SummaryRow(
            label: l10n.summaryPixels,
            value: l10n.pixelValue(
              '${setup.outputWidthPx}',
              '${setup.outputHeightPx}',
            ),
          ),
          _SummaryRow(
            label: l10n.summaryDesignArea,
            value: l10n.areaValue(
              formatMm(setup.designWidthMm),
              formatMm(setup.designHeightMm),
            ),
          ),
          _SummaryRow(
            label: l10n.summaryMargin,
            value: l10n.mmValue(formatMm(setup.marginMm)),
          ),
          _SummaryRow(
            label: l10n.summaryMarks,
            value: setup.registrationMarks ? l10n.marksOn : l10n.marksOff,
          ),
          _SummaryRow(
            label: l10n.summaryPolarity,
            value: polarityLabel(l10n, setup.polarity),
            last: true,
          ),
        ],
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
    final theme = Theme.of(context);
    return Padding(
      padding: EdgeInsetsDirectional.only(bottom: last ? 0 : 6),
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Expanded(
            child: Text(
              label,
              style: theme.textTheme.bodySmall?.copyWith(
                color: theme.colorScheme.onSurfaceVariant,
              ),
            ),
          ),
          const SizedBox(width: 12),
          Flexible(
            child: Text(
              value,
              textAlign: TextAlign.end,
              style: theme.textTheme.bodySmall?.copyWith(
                fontWeight: FontWeight.w600,
              ),
            ),
          ),
        ],
      ),
    );
  }
}
