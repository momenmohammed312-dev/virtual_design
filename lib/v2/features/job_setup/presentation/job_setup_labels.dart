import '../../../l10n/gen/v2_localizations.dart';
import '../domain/job_setup.dart';

/// Long label used in the preset selector and the template summary.
String paperLongLabel(V2Localizations l10n, PaperPreset paper) {
  return switch (paper) {
    PaperPreset.cm25x35 => l10n.paper25x35,
    PaperPreset.cm35x50 => l10n.paper35x50,
    PaperPreset.a4 => l10n.paperA4,
    PaperPreset.a3 => l10n.paperA3,
    PaperPreset.a3Plus => l10n.paperA3Plus,
    PaperPreset.sra3 => l10n.paperSra3,
    PaperPreset.cm50x70 => l10n.paper50x70,
    PaperPreset.cm60x90 => l10n.paper60x90,
    PaperPreset.cm70x100 => l10n.paper70x100,
    PaperPreset.cm100x140 => l10n.paper100x140,
    PaperPreset.custom => l10n.paperCustom,
  };
}

String polarityLabel(V2Localizations l10n, FilmPolarity polarity) {
  return switch (polarity) {
    FilmPolarity.positive => l10n.polarityPositive,
    FilmPolarity.negative => l10n.polarityNegative,
  };
}
