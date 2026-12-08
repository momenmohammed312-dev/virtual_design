import 'package:flutter_riverpod/flutter_riverpod.dart';

import '../domain/artwork_import.dart';

/// Formats accepted by PrepressCore's M1 decoder.
const List<String> supportedArtworkExtensions = <String>[
  'png',
  'jpg',
  'jpeg',
  'tif',
  'tiff',
  'bmp',
];

/// The only path from the v2 UI into image decoding.
abstract interface class ArtworkRepository {
  /// Decodes [path] inside PrepressCore and returns a proxy for display.
  Future<ArtworkImport> importFile(String path);
}

/// Native-backed repository. The default is replaced in tests.
final artworkRepositoryProvider = Provider<ArtworkRepository>((ref) {
  throw UnimplementedError(
    'artworkRepositoryProvider must be overridden by the composition root.',
  );
});

/// Opens the platform image picker.
abstract interface class ArtworkPicker {
  /// Returns the selected path, or null when the user cancels.
  Future<String?> pickImage({required String dialogTitle});
}

final artworkPickerProvider = Provider<ArtworkPicker>((ref) {
  throw UnimplementedError(
    'artworkPickerProvider must be overridden by the composition root.',
  );
});
