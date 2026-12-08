// ignore: unused_import
import 'package:intl/intl.dart' as intl;
import 'v2_localizations.dart';

// ignore_for_file: type=lint

/// The translations for English (`en`).
class V2LocalizationsEn extends V2Localizations {
  V2LocalizationsEn([String locale = 'en']) : super(locale);

  @override
  String get appTitle => 'Virtual Design';

  @override
  String get appSubtitle => 'Screen prepress studio';

  @override
  String get switchLanguage => 'العربية';

  @override
  String get stepSetup => 'Setup & press template';

  @override
  String get stepSeparation => 'Separation';

  @override
  String get stepMasks => 'Cleanup & masks';

  @override
  String get stepUnderbase => 'Underbase & trap';

  @override
  String get stepHalftone => 'Halftone';

  @override
  String get stepExport => 'Film PDF export';

  @override
  String get jobDetailsTitle => 'Job details';

  @override
  String get jobDetailsSubtitle =>
      'Set the paper size and output resolution before importing artwork.';

  @override
  String get jobNameLabel => 'Job name';

  @override
  String get jobNameHint => 'e.g. Nile Restaurant logo';

  @override
  String get paperSizeLabel => 'Print paper size';

  @override
  String get dpiLabel => 'Output resolution';

  @override
  String get marginLabel => 'Safety margin';

  @override
  String get registrationMarksLabel => 'Registration marks';

  @override
  String get filmPolarityLabel => 'Film polarity';

  @override
  String get polarityPositive => 'Positive';

  @override
  String get polarityNegative => 'Negative';

  @override
  String get polarityPositiveHint => 'Ink is black on clear film.';

  @override
  String get polarityNegativeHint => 'Inverted film for negative printing.';

  @override
  String get summaryTitle => 'Template summary';

  @override
  String get summaryPaper => 'Paper';

  @override
  String get summaryPixels => 'Output pixels';

  @override
  String get summaryDesignArea => 'Design area';

  @override
  String get summaryMargin => 'Margin';

  @override
  String get summaryMarks => 'Marks';

  @override
  String get summaryPolarity => 'Polarity';

  @override
  String get marksOn => 'On';

  @override
  String get marksOff => 'Off';

  @override
  String get startImport => 'Import artwork';

  @override
  String get importFormats => 'PNG · JPEG · TIFF · BMP';

  @override
  String get changeImage => 'Change artwork';

  @override
  String get previewTitle => 'Artwork preview';

  @override
  String get previewEmptyTitle => 'No artwork yet';

  @override
  String get previewEmptyBody =>
      'Import a design file to preview it before separation.';

  @override
  String get previewZoomHint => 'Drag to pan and use the mouse wheel to zoom.';

  @override
  String get previewDecodeFailed => 'Could not render the preview.';

  @override
  String get imageInfoTitle => 'Image info';

  @override
  String get imageDimensions => 'Dimensions';

  @override
  String get imageChannels => 'Source channels';

  @override
  String get imageBitDepth => 'Bit depth';

  @override
  String get imageAlpha => 'Alpha channel';

  @override
  String channelValue(String count) {
    return '$count ch';
  }

  @override
  String bitDepthValue(String bits) {
    return '$bits-bit';
  }

  @override
  String get yes => 'Yes';

  @override
  String get no => 'No';

  @override
  String get effectiveDpi => 'Effective resolution';

  @override
  String get importFailedTitle => 'Could not import the artwork';

  @override
  String get importFailedBody =>
      'Make sure the file is a valid image in a supported format.';

  @override
  String get technicalDetails => 'Technical details';

  @override
  String get retry => 'Retry';

  @override
  String get statusReady => 'Ready';

  @override
  String get statusImporting => 'Importing…';

  @override
  String get validationJobName => 'Enter a job name.';

  @override
  String get unsupportedFormat =>
      'Unsupported format. Use PNG, JPEG, TIFF, or BMP.';

  @override
  String get paper25x35 => '25 × 35 cm — 250 × 350 mm';

  @override
  String get paper35x50 => '35 × 50 cm — 350 × 500 mm';

  @override
  String get paperA4 => 'A4 — 210 × 297 mm';

  @override
  String get paperA3 => 'A3 — 297 × 420 mm';

  @override
  String get paperA3Plus => 'A3+ — 329 × 483 mm';

  @override
  String get paperSra3 => 'SRA3 — 320 × 450 mm';

  @override
  String get paper50x70 => '50 × 70 cm — 500 × 700 mm';

  @override
  String get paper60x90 => '60 × 90 cm — 600 × 900 mm';

  @override
  String get paper70x100 => '70 × 100 cm — 700 × 1000 mm';

  @override
  String get paper100x140 => '100 × 140 cm — 1000 × 1400 mm';

  @override
  String get paperCustom => 'Custom size';

  @override
  String get customWidthLabel => 'Width (mm)';

  @override
  String get customHeightLabel => 'Height (mm)';

  @override
  String get mmUnit => 'mm';

  @override
  String get validationCustomSize => 'Enter a size between 100 and 2000 mm.';

  @override
  String get linkAspectRatio => 'Lock width–height ratio';

  @override
  String get unlinkAspectRatio => 'Unlock width–height ratio';

  @override
  String get aspectRatioLockedHint =>
      'Ratio locked — editing width or height updates the other dimension.';

  @override
  String pixelValue(String width, String height) {
    return '$width × $height px';
  }

  @override
  String areaValue(String width, String height) {
    return '$width × $height mm';
  }

  @override
  String mmValue(String value) {
    return '$value mm';
  }

  @override
  String dpiValue(String value) {
    return '$value DPI';
  }

  @override
  String fileSummary(String name, String width, String height) {
    return '$name — $width × $height px';
  }
}
