import 'package:file_picker/file_picker.dart';

import '../application/export_path_picker.dart';

/// Windows "save as" dialog restricted to PDF, pre-filled with the
/// suggested film file name (RESEARCH-003 D-02).
final class FilePickerExportPathPicker implements ExportPathPicker {
  const FilePickerExportPathPicker();

  @override
  Future<String?> pickSavePath({
    required String dialogTitle,
    required String suggestedFileName,
  }) async {
    return FilePicker.platform.saveFile(
      dialogTitle: dialogTitle,
      fileName: suggestedFileName,
      type: FileType.custom,
      allowedExtensions: const <String>['pdf'],
    );
  }
}
