import 'package:flutter/material.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:path/path.dart' as p;

import '../../../app/app_locale.dart';
import '../../../core/format.dart';
import '../../../core/l10n_ext.dart';
import '../../artwork/application/artwork_notifier.dart';
import '../../artwork/application/artwork_repository.dart';
import '../../artwork/presentation/artwork_panel.dart';
import '../../plates/presentation/separation_screen.dart';
import '../application/job_setup_notifier.dart';
import 'widgets/job_setup_panel.dart';
import 'widgets/step_rail.dart';

/// First v2 screen: the press template (step 1) plus artwork import/preview.
class JobSetupScreen extends ConsumerStatefulWidget {
  const JobSetupScreen({super.key});

  @override
  ConsumerState<JobSetupScreen> createState() => _JobSetupScreenState();
}

class _JobSetupScreenState extends ConsumerState<JobSetupScreen> {
  final GlobalKey<FormState> _formKey = GlobalKey<FormState>();
  late final TextEditingController _jobNameController;
  late final TextEditingController _customWidthController;
  late final TextEditingController _customHeightController;

  @override
  void initState() {
    super.initState();
    final setup = ref.read(jobSetupProvider);
    _jobNameController = TextEditingController(text: setup.jobName);
    _customWidthController = TextEditingController(
      text: formatMm(setup.customWidthMm),
    );
    _customHeightController = TextEditingController(
      text: formatMm(setup.customHeightMm),
    );
  }

  @override
  void dispose() {
    _jobNameController.dispose();
    _customWidthController.dispose();
    _customHeightController.dispose();
    super.dispose();
  }

  Future<void> _pickArtwork() async {
    final l10n = context.l10n;
    final valid = _formKey.currentState?.validate() ?? false;
    if (!valid) {
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(content: Text(l10n.validationJobName)),
      );
      return;
    }

    final path = await ref.read(artworkPickerProvider).pickImage(
          dialogTitle: l10n.startImport,
        );
    if (!mounted || path == null) {
      return;
    }

    final extension = p.extension(path).toLowerCase().replaceFirst('.', '');
    if (!supportedArtworkExtensions.contains(extension)) {
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(content: Text(l10n.unsupportedFormat)),
      );
      return;
    }

    await ref.read(artworkProvider.notifier).importPath(path);
  }

  Future<void> _startSeparation() async {
    final l10n = context.l10n;
    final artwork = ref.read(artworkProvider).value;
    if (artwork == null) {
      return;
    }
    final valid = _formKey.currentState?.validate() ?? false;
    if (!valid) {
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(content: Text(l10n.validationJobName)),
      );
      return;
    }

    await Navigator.of(context).push<void>(
      MaterialPageRoute<void>(
        builder: (_) => SeparationScreen(sourcePath: artwork.sourcePath),
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final l10n = context.l10n;
    final artwork = ref.watch(artworkProvider);
    final isImporting = artwork.isLoading;
    final screenWidth = MediaQuery.sizeOf(context).width;
    final compactHeader = screenWidth < 900;

    return Scaffold(
      appBar: AppBar(
        toolbarHeight: 76,
        titleSpacing: 24,
        title: _BrandBlock(showSubtitle: !compactHeader),
        actions: [
          if (!compactHeader)
            _StatusPill(
              label: isImporting ? l10n.statusImporting : l10n.statusReady,
              busy: isImporting,
            ),
          const SizedBox(width: 8),
          TextButton.icon(
            onPressed: () {
              ref.read(appLocaleProvider.notifier).toggle();
            },
            icon: const Icon(Icons.translate, size: 18),
            label: Text(l10n.switchLanguage),
          ),
          const SizedBox(width: 16),
        ],
        bottom: const PreferredSize(
          preferredSize: Size.fromHeight(48),
          child: StepRail(activeIndex: 0),
        ),
      ),
      body: SafeArea(
        child: LayoutBuilder(
          builder: (context, constraints) {
            final wide = constraints.maxWidth >= 980;
            if (wide) {
              return Padding(
                padding: const EdgeInsetsDirectional.fromSTEB(24, 20, 24, 24),
                child: Row(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: [
                    SizedBox(
                      width: 380,
                      child: SingleChildScrollView(
                        child: JobSetupPanel(
                          formKey: _formKey,
                          jobNameController: _jobNameController,
                          customWidthController: _customWidthController,
                          customHeightController: _customHeightController,
                        ),
                      ),
                    ),
                    const SizedBox(width: 20),
                    Expanded(
                      child: ArtworkPanel(
                        onImport: _pickArtwork,
                        onStartSeparation: _startSeparation,
                      ),
                    ),
                  ],
                ),
              );
            }

            return SingleChildScrollView(
              padding: const EdgeInsetsDirectional.fromSTEB(16, 16, 16, 24),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [
                  JobSetupPanel(
                    formKey: _formKey,
                    jobNameController: _jobNameController,
                    customWidthController: _customWidthController,
                    customHeightController: _customHeightController,
                  ),
                  const SizedBox(height: 16),
                  SizedBox(
                    height: 560,
                    child: ArtworkPanel(
                      onImport: _pickArtwork,
                      onStartSeparation: _startSeparation,
                    ),
                  ),
                ],
              ),
            );
          },
        ),
      ),
    );
  }
}

class _BrandBlock extends StatelessWidget {
  const _BrandBlock({required this.showSubtitle});

  final bool showSubtitle;

  @override
  Widget build(BuildContext context) {
    final l10n = context.l10n;
    final theme = Theme.of(context);

    return Row(
      mainAxisSize: MainAxisSize.min,
      children: [
        Container(
          width: 38,
          height: 38,
          decoration: BoxDecoration(
            color: theme.colorScheme.primary,
            borderRadius: BorderRadius.circular(10),
          ),
          child: Icon(
            Icons.print_outlined,
            size: 21,
            color: theme.colorScheme.onPrimary,
          ),
        ),
        const SizedBox(width: 12),
        Flexible(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            mainAxisSize: MainAxisSize.min,
            children: [
              Text(
                l10n.appTitle,
                maxLines: 1,
                overflow: TextOverflow.ellipsis,
                style: theme.textTheme.titleLarge?.copyWith(
                  fontWeight: FontWeight.w800,
                  letterSpacing: 0.2,
                ),
              ),
              if (showSubtitle)
                Text(
                  l10n.appSubtitle,
                  maxLines: 1,
                  overflow: TextOverflow.ellipsis,
                  style: theme.textTheme.bodySmall?.copyWith(
                    color: theme.colorScheme.onSurfaceVariant,
                  ),
                ),
            ],
          ),
        ),
      ],
    );
  }
}

class _StatusPill extends StatelessWidget {
  const _StatusPill({required this.label, required this.busy});

  final String label;
  final bool busy;

  @override
  Widget build(BuildContext context) {
    final theme = Theme.of(context);
    final color = busy ? const Color(0xFFB7791F) : const Color(0xFF2F855A);

    return Container(
      padding: const EdgeInsetsDirectional.symmetric(
        horizontal: 10,
        vertical: 6,
      ),
      decoration: BoxDecoration(
        color: color.withValues(alpha: 0.10),
        borderRadius: BorderRadius.circular(999),
        border: Border.all(color: color.withValues(alpha: 0.35)),
      ),
      child: Row(
        mainAxisSize: MainAxisSize.min,
        children: [
          Container(
            width: 7,
            height: 7,
            decoration: BoxDecoration(color: color, shape: BoxShape.circle),
          ),
          const SizedBox(width: 6),
          Text(
            label,
            style: theme.textTheme.labelSmall?.copyWith(
              color: color,
              fontWeight: FontWeight.w700,
            ),
          ),
        ],
      ),
    );
  }
}
