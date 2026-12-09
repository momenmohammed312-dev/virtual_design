import 'package:flutter/widgets.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';

import 'app/v2_app.dart';
import 'features/artwork/application/artwork_repository.dart';
import 'features/artwork/data/file_picker_artwork_picker.dart';
import 'features/artwork/data/native_artwork_repository.dart';
import 'features/plates/application/plate_repository.dart';
import 'features/plates/data/native_plate_repository.dart';

/// Independent v2 entrypoint.
///
/// Run with `flutter run -d windows -t lib/v2/main_v2.dart`. v1 (`lib/main.dart`)
/// keeps its GetX routes and is not modified by this shell.
void main() {
  WidgetsFlutterBinding.ensureInitialized();
  runApp(
    ProviderScope(
      overrides: [
        artworkRepositoryProvider.overrideWithValue(
          const NativeArtworkRepository(),
        ),
        artworkPickerProvider.overrideWithValue(
          const FilePickerArtworkPicker(),
        ),
        plateRepositoryProvider.overrideWithValue(NativePlateRepository()),
      ],
      child: const V2App(),
    ),
  );
}
