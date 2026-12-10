import 'package:flutter_riverpod/flutter_riverpod.dart';

/// Opens the platform "save as" dialog for the film PDF.
abstract interface class ExportPathPicker {
  /// Returns the chosen absolute path, or null when the user cancels.
  ///
  /// [suggestedFileName] pre-fills the dialog's file-name field.
  Future<String?> pickSavePath({
    required String dialogTitle,
    required String suggestedFileName,
  });
}

/// Default is replaced in the composition root / tests.
final exportPathPickerProvider = Provider<ExportPathPicker>((ref) {
  throw UnimplementedError(
    'exportPathPickerProvider must be overridden by the composition root.',
  );
});
