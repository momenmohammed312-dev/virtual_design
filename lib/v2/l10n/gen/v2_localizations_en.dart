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

  @override
  String get startSeparation => 'Start separation';

  @override
  String get separationTitle => 'Color separation';

  @override
  String get separationRunning => 'Separating colors…';

  @override
  String get separationEmpty =>
      'No separable colors were found in this artwork.';

  @override
  String get separationEmptyBody =>
      'Try a design that contains non-white colors.';

  @override
  String get separationFailedTitle => 'Could not separate the colors';

  @override
  String get separationFailedBody =>
      'Check the technical details, then try again.';

  @override
  String get separationLimitExceededTitle => 'Too many colors';

  @override
  String get separationLimitExceededBody =>
      'The limit is 32 inks per design. Reduce the color count or simplify the artwork, then try again.';

  @override
  String get separationStagePreparing => 'Preparing the image…';

  @override
  String get separationStageLab => 'Analyzing colors in Lab…';

  @override
  String get separationStageCluster => 'Clustering color shades…';

  @override
  String get separationStagePlates => 'Building plates…';

  @override
  String get separationStageDone => 'Separation complete';

  @override
  String get cancelSeparation => 'Cancel separation';

  @override
  String get separationCancelling => 'Cancelling…';

  @override
  String get platesTitle => 'Plates';

  @override
  String plateCount(String count) {
    return '$count plates';
  }

  @override
  String plateCoverage(String percent) {
    return 'Coverage $percent%';
  }

  @override
  String get plateSettingsTitle => 'Plate settings';

  @override
  String get plateLpiLabel => 'Frequency (LPI)';

  @override
  String get plateLpiHint => '0 = unset, or 10–300';

  @override
  String get plateLpiShort => 'LPI';

  @override
  String get plateAngleLabel => 'Angle (degrees)';

  @override
  String get plateAngleHint => 'From 0 up to less than 360';

  @override
  String get plateAngleShort => 'Angle';

  @override
  String get plateCoverageLabel => 'Coverage';

  @override
  String get plateInkLabel => 'Ink';

  @override
  String get platePreviewTitle => 'Plate preview';

  @override
  String get platePreviewHint =>
      'Approximate color preview — the final film is 1-bit on export.';

  @override
  String get plateEnabled => 'Enable plate';

  @override
  String get applyPlateSettings => 'Apply';

  @override
  String get invalidLpi => 'Enter 0 or a value between 10 and 300.';

  @override
  String get invalidAngle => 'Enter an angle from 0 up to less than 360.';

  @override
  String get optimizerTitle => 'Screen-count optimizer';

  @override
  String get optimizerHint =>
      'Compares plate colors by ΔE₀₀ and suggests merging the closest pair first. Masks change only after you press merge.';

  @override
  String get optimizerThresholdLabel => 'Color-distance limit (ΔE₀₀)';

  @override
  String get optimizerThresholdHint => 'Greater than zero — default 6';

  @override
  String get optimizerRun => 'Suggest merges';

  @override
  String get optimizerEmpty => 'No close colors within this limit.';

  @override
  String optimizerSuggestionLine(
      String absorb, String keep, String deltaE, String coverage) {
    return 'Merge $absorb into $keep — ΔE $deltaE · merged coverage $coverage%';
  }

  @override
  String get optimizerMergeAction => 'Merge';

  @override
  String get optimizerSplitLast => 'Undo last merge';

  @override
  String get optimizerSplitHint =>
      'Undoes only the last merge and restores both plates exactly.';

  @override
  String get optimizerInvalidThreshold =>
      'Enter a numeric value greater than zero.';

  @override
  String get exportTitle => 'Export film';

  @override
  String get nextExportStep => 'Next: export film';

  @override
  String get exportFileTitle => 'Output film file';

  @override
  String get exportChoosePath => 'Choose save location and file name';

  @override
  String get exportOutputPathHint => 'No file chosen yet';

  @override
  String get exportSummaryTitle => 'Press summary (from setup step)';

  @override
  String get exportSheetSize => 'Sheet size';

  @override
  String get exportSheetDpi => 'Output DPI';

  @override
  String get exportMargin => 'Safe margin';

  @override
  String get exportDesignArea => 'Design area';

  @override
  String get exportPagesReady => 'Film pages ready (enabled plates)';

  @override
  String get exportPlacementTitle => 'Artwork placement';

  @override
  String get exportPlacementFit => 'Fit printable area';

  @override
  String get exportPlacementFitHint =>
      'Largest size inside the margin, keeping the aspect ratio.';

  @override
  String get exportPlacementActual => 'Actual size 1:1';

  @override
  String get exportPlacementActualHint =>
      'True physical size from the source resolution.';

  @override
  String get exportSourceDpi => 'Source resolution (DPI)';

  @override
  String get exportSourceDpiInvalid => 'Enter an integer between 72 and 1200.';

  @override
  String get exportActualTooBig =>
      'Actual size exceeds the printable area — enlarge the sheet or choose Fit.';

  @override
  String get exportPolarityTitle => 'Film polarity';

  @override
  String get exportButton => 'Export film';

  @override
  String get exportCancelButton => 'Cancel export';

  @override
  String get exportCancelling => 'Cancelling export…';

  @override
  String get exportSuccessTitle => 'Film file created';

  @override
  String exportPagesCount(int count) {
    return '$count film pages (one plate per page)';
  }

  @override
  String get exportCopyPath => 'Copy path';

  @override
  String get exportCopiedPath => 'Output path copied';

  @override
  String get exportNoPlates => 'Separate the artwork first in the plates step.';

  @override
  String get exportNoEnabledPlates =>
      'No enabled plates — enable at least one plate.';

  @override
  String get exportInvalid => 'Invalid specification or path.';

  @override
  String get exportOutOfMemory => 'Out of memory while exporting.';

  @override
  String get exportLimit => 'The specification exceeds safety limits.';

  @override
  String get exportFailed => 'Export failed.';

  @override
  String get exportPreviewTitle => 'Film page preview';

  @override
  String get exportPreviewHint =>
      'Page preview with the artwork exactly as written to the file.';

  @override
  String get separationColorsTitle => 'Separation colours';

  @override
  String get separationColorsAuto => 'Auto';

  @override
  String get separationColorsHint =>
      'Maximum number of plates. 1 colour + threshold suits single-colour logos and text.';

  @override
  String get separationThresholdLabel => 'Single-ink threshold (L*)';

  @override
  String get thresholdPreviewHint =>
      'Approximate preview while dragging — the final result uses full resolution on release.';

  @override
  String get invertColorsLabel =>
      'Invert colours (light design on a dark background)';

  @override
  String get invertColorsHint =>
      'The dark background becomes empty; light parts become ink.';

  @override
  String get optimizerExplain =>
      'The optimizer only suggests merging plates whose colours are very close. This number is the colour-distance limit (ΔE) — not a plate count. Higher values merge more and distort more; stay near 6 unless you know why.';

  @override
  String get optimizerFarWarning =>
      'Distant colours — merging will distort the artwork.';

  @override
  String get commandCardHint => 'Type a command';

  @override
  String get commandCardExample =>
      'e.g. make it one colour / disable plate 2 / undo last step';

  @override
  String get commandRun => 'Run';

  @override
  String get commandApplied => 'Command applied';

  @override
  String get commandNoMatch =>
      'Command not understood — try: one colour, 3 colours, disable plate 2, undo last step';

  @override
  String get commandFailed => 'Command rejected — see details above';

  @override
  String get cleanupTitle => 'Clean the selected plate';

  @override
  String get cleanupHint =>
      'Remove small specks or adjust line weight. Undo from the command card (\"undo last step\").';

  @override
  String get cleanupDespeckle => 'Remove specks';

  @override
  String get cleanupOpen => 'Open';

  @override
  String get cleanupClose => 'Close';

  @override
  String get cleanupErode => 'Erode';

  @override
  String get cleanupDilate => 'Dilate';

  @override
  String get cleanupSizeMm => 'Size in millimetres';

  @override
  String get cleanupApply => 'Apply to plate';

  @override
  String get cleanupDone => 'Cleanup applied';

  @override
  String get bgRemoveLabel => 'Isolate background';

  @override
  String get selectionToggle => 'Select region';

  @override
  String get selectionClickTool => 'Tap';

  @override
  String get selectionRectTool => 'Rectangle';

  @override
  String get clearSelection => 'Clear selection';

  @override
  String get smartBgLabel => 'Smart background (subject cutout)';

  @override
  String get smartBgHint =>
      'Isolates the subject from any background — best for busy or smoky photos';

  @override
  String get bgRemoveHint =>
      'The border-connected background is removed; only the artwork stays.';

  @override
  String get bgToleranceLabel => 'Background tolerance';

  @override
  String get exportTargetWidthLabel => 'Actual ink width (mm)';

  @override
  String get targetAxisWidth => 'Width';

  @override
  String get targetAxisHeight => 'Height';

  @override
  String get exportTargetHeightLabel => 'Actual ink height (mm)';

  @override
  String get exportTargetTooBig =>
      'Target size exceeds the printable area — enlarge the sheet or reduce the size.';

  @override
  String get effectiveDpiLabel => 'Effective resolution';

  @override
  String get effectiveDpiOk => 'healthy';

  @override
  String get effectiveDpiWarning =>
      'medium — soft edges, continue at your own risk';

  @override
  String get effectiveDpiCritical => 'very low — detail will be lost';

  @override
  String get exportTargetInvalid => 'Enter a value between 1 and 2000 mm.';

  @override
  String get exportUseTargetSize => 'Exact target size';

  @override
  String get exportUseTargetSizeHint =>
      'The artwork is scaled uniformly to hit the target width or height exactly.';

  @override
  String get brushToggle => 'Brush';

  @override
  String get brushPaint => 'Paint';

  @override
  String get brushErase => 'Erase';

  @override
  String get undoStroke => 'Undo last stroke';

  @override
  String get redoStroke => 'Redo stroke';

  @override
  String get dismiss => 'Dismiss';
}
