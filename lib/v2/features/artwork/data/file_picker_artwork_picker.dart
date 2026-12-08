import 'package:file_picker/file_picker.dart';

import '../application/artwork_repository.dart';

/// Windows file picker restricted to the formats PrepressCore can decode.
final class FilePickerArtworkPicker implements ArtworkPicker {
  const FilePickerArtworkPicker();

  @override
  Future<String?> pickImage({required String dialogTitle}) async {
    final result = await FilePicker.platform.pickFiles(
      dialogTitle: dialogTitle,
      type: FileType.custom,
      allowedExtensions: supportedArtworkExtensions,
      allowMultiple: false,
      withData: false,
    );
    if (result == null || result.files.isEmpty) {
      return null;
    }
    return result.files.single.path;
  }
}
