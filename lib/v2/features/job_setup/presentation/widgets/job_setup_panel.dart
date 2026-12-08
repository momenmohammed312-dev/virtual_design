import 'package:flutter/material.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';

import '../../../../core/format.dart';
import '../../../../core/l10n_ext.dart';
import '../../application/job_setup_notifier.dart';
import '../../domain/job_setup.dart';
import '../job_setup_labels.dart';
import 'template_summary.dart';

/// Step 1 editor: job identity, sheet size, resolution, margin, marks and film
/// polarity. Every field writes through [JobSetupNotifier].
class JobSetupPanel extends ConsumerWidget {
  const JobSetupPanel({
    super.key,
    required this.formKey,
    required this.jobNameController,
    required this.customWidthController,
    required this.customHeightController,
  });

  final GlobalKey<FormState> formKey;
  final TextEditingController jobNameController;
  final TextEditingController customWidthController;
  final TextEditingController customHeightController;

  @override
  Widget build(BuildContext context, WidgetRef ref) {
    final l10n = context.l10n;
    final theme = Theme.of(context);
    final setup = ref.watch(jobSetupProvider);
    final notifier = ref.read(jobSetupProvider.notifier);

    return Card(
      child: Padding(
        padding: const EdgeInsets.all(20),
        child: Form(
          key: formKey,
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              Text(
                l10n.jobDetailsTitle,
                style: theme.textTheme.titleMedium?.copyWith(
                  fontWeight: FontWeight.w800,
                ),
              ),
              const SizedBox(height: 4),
              Text(
                l10n.jobDetailsSubtitle,
                style: theme.textTheme.bodySmall?.copyWith(
                  color: theme.colorScheme.onSurfaceVariant,
                ),
              ),
              const SizedBox(height: 20),
              TextFormField(
                controller: jobNameController,
                textInputAction: TextInputAction.next,
                autovalidateMode: AutovalidateMode.onUserInteraction,
                decoration: InputDecoration(
                  labelText: l10n.jobNameLabel,
                  hintText: l10n.jobNameHint,
                  prefixIcon: const Icon(Icons.work_outline, size: 20),
                ),
                onChanged: notifier.setJobName,
                validator: (value) {
                  if (value == null || value.trim().isEmpty) {
                    return l10n.validationJobName;
                  }
                  return null;
                },
              ),
              const SizedBox(height: 22),
              _FieldLabel(text: l10n.paperSizeLabel),
              DropdownButtonFormField<PaperPreset>(
                initialValue: setup.paper,
                isExpanded: true,
                decoration: const InputDecoration(
                  prefixIcon: Icon(Icons.crop_outlined, size: 20),
                ),
                items: [
                  for (final paper in PaperPreset.values)
                    DropdownMenuItem<PaperPreset>(
                      value: paper,
                      child: Text(paperLongLabel(l10n, paper)),
                    ),
                ],
                onChanged: (value) {
                  if (value != null) {
                    notifier.setPaper(value);
                  }
                },
              ),
              const SizedBox(height: 6),
              Text(
                setup.isCustomSize
                    ? l10n.areaValue(
                        formatMm(setup.sheetWidthMm),
                        formatMm(setup.sheetHeightMm),
                      )
                    : paperLongLabel(l10n, setup.paper),
                style: theme.textTheme.bodySmall?.copyWith(
                  color: theme.colorScheme.onSurfaceVariant,
                ),
              ),
              if (setup.isCustomSize) ...[
                const SizedBox(height: 12),
                Row(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Expanded(
                      child: TextFormField(
                        controller: customWidthController,
                        keyboardType: const TextInputType.numberWithOptions(
                          decimal: true,
                        ),
                        autovalidateMode: AutovalidateMode.onUserInteraction,
                        decoration: InputDecoration(
                          labelText: l10n.customWidthLabel,
                          suffixText: l10n.mmUnit,
                        ),
                        onChanged: (value) {
                          final parsed = parseMm(value);
                          if (parsed != null) {
                            notifier.setCustomWidthMm(parsed);
                            _syncDependentController(
                              ref,
                              customHeightController,
                              editedWidth: true,
                              typedValue: parsed,
                            );
                          }
                        },
                        validator: (value) => _validateCustomSize(
                            value, l10n.validationCustomSize),
                      ),
                    ),
                    const SizedBox(width: 6),
                    SizedBox(
                      height: 56,
                      child: Center(
                        child: IconButton.filledTonal(
                          onPressed: () => notifier.setCustomAspectLocked(
                            !setup.customAspectLocked,
                          ),
                          isSelected: setup.customAspectLocked,
                          tooltip: setup.customAspectLocked
                              ? l10n.unlinkAspectRatio
                              : l10n.linkAspectRatio,
                          icon: Icon(
                            setup.customAspectLocked
                                ? Icons.link_rounded
                                : Icons.link_off_rounded,
                            size: 20,
                          ),
                        ),
                      ),
                    ),
                    const SizedBox(width: 6),
                    Expanded(
                      child: TextFormField(
                        controller: customHeightController,
                        keyboardType: const TextInputType.numberWithOptions(
                          decimal: true,
                        ),
                        autovalidateMode: AutovalidateMode.onUserInteraction,
                        decoration: InputDecoration(
                          labelText: l10n.customHeightLabel,
                          suffixText: l10n.mmUnit,
                        ),
                        onChanged: (value) {
                          final parsed = parseMm(value);
                          if (parsed != null) {
                            notifier.setCustomHeightMm(parsed);
                            _syncDependentController(
                              ref,
                              customWidthController,
                              editedWidth: false,
                              typedValue: parsed,
                            );
                          }
                        },
                        validator: (value) => _validateCustomSize(
                            value, l10n.validationCustomSize),
                      ),
                    ),
                  ],
                ),
                if (setup.customAspectLocked)
                  Padding(
                    padding: const EdgeInsetsDirectional.only(top: 8),
                    child: Text(
                      l10n.aspectRatioLockedHint,
                      style: theme.textTheme.bodySmall?.copyWith(
                        color: theme.colorScheme.primary,
                      ),
                    ),
                  ),
              ],
              const SizedBox(height: 22),
              _FieldLabel(text: l10n.dpiLabel),
              SegmentedButton<int>(
                showSelectedIcon: false,
                segments: [
                  for (final dpi in const [300, 600])
                    ButtonSegment<int>(
                      value: dpi,
                      label: Text(l10n.dpiValue('$dpi')),
                    ),
                ],
                selected: {setup.dpi},
                onSelectionChanged: (selection) {
                  notifier.setDpi(selection.first);
                },
              ),
              const SizedBox(height: 22),
              Row(
                children: [
                  Expanded(child: _FieldLabel(text: l10n.marginLabel)),
                  Text(
                    l10n.mmValue(formatMm(setup.marginMm)),
                    style: theme.textTheme.labelLarge?.copyWith(
                      fontWeight: FontWeight.w700,
                    ),
                  ),
                ],
              ),
              Slider(
                value: setup.marginMm,
                max: JobSetupNotifier.maxMarginMm,
                divisions: 60,
                label: l10n.mmValue(formatMm(setup.marginMm)),
                onChanged: notifier.setMarginMm,
              ),
              const SizedBox(height: 4),
              SwitchListTile(
                contentPadding: EdgeInsets.zero,
                dense: true,
                title: Text(
                  l10n.registrationMarksLabel,
                  style: theme.textTheme.bodyMedium,
                ),
                secondary: const Icon(Icons.crop_free, size: 20),
                value: setup.registrationMarks,
                onChanged: notifier.setRegistrationMarks,
              ),
              const SizedBox(height: 14),
              _FieldLabel(text: l10n.filmPolarityLabel),
              SegmentedButton<FilmPolarity>(
                showSelectedIcon: false,
                segments: [
                  for (final polarity in FilmPolarity.values)
                    ButtonSegment<FilmPolarity>(
                      value: polarity,
                      label: Text(polarityLabel(l10n, polarity)),
                    ),
                ],
                selected: {setup.polarity},
                onSelectionChanged: (selection) {
                  notifier.setPolarity(selection.first);
                },
              ),
              const SizedBox(height: 6),
              Text(
                setup.polarity == FilmPolarity.positive
                    ? l10n.polarityPositiveHint
                    : l10n.polarityNegativeHint,
                style: theme.textTheme.bodySmall?.copyWith(
                  color: theme.colorScheme.onSurfaceVariant,
                ),
              ),
              const SizedBox(height: 22),
              TemplateSummary(setup: setup),
            ],
          ),
        ),
      ),
    );
  }

  String? _validateCustomSize(String? value, String message) {
    final parsed = parseMm(value);
    if (parsed == null ||
        parsed < JobSetup.minSheetMm ||
        parsed > JobSetup.maxSheetMm) {
      return message;
    }
    return null;
  }

  /// Mirrors the notifier-computed dimension into the opposite text field.
  ///
  /// Only runs while the ratio lock is on, and only when the typed value was
  /// accepted, so an out-of-range entry never overwrites the other field.
  void _syncDependentController(
    WidgetRef ref,
    TextEditingController controller, {
    required bool editedWidth,
    required double typedValue,
  }) {
    final setup = ref.read(jobSetupProvider);
    if (!setup.customAspectLocked) {
      return;
    }
    final accepted =
        editedWidth ? setup.customWidthMm : setup.customHeightMm;
    if (accepted != typedValue) {
      return;
    }
    final linked =
        editedWidth ? setup.customHeightMm : setup.customWidthMm;
    final text = formatMm(linked);
    if (controller.text == text) {
      return;
    }
    controller.value = TextEditingValue(
      text: text,
      selection: TextSelection.collapsed(offset: text.length),
    );
  }
}

class _FieldLabel extends StatelessWidget {
  const _FieldLabel({required this.text});

  final String text;

  @override
  Widget build(BuildContext context) {
    return Padding(
      padding: const EdgeInsetsDirectional.only(bottom: 8),
      child: Text(
        text,
        style: Theme.of(context).textTheme.labelLarge?.copyWith(
              fontWeight: FontWeight.w600,
            ),
      ),
    );
  }
}
