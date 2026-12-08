import 'package:flutter_riverpod/flutter_riverpod.dart';

import '../application/artwork_repository.dart';
import '../domain/artwork_import.dart';

/// Owns the current import request and its async result.
class ArtworkNotifier extends AsyncNotifier<ArtworkImport?> {
  String? _lastPath;

  @override
  Future<ArtworkImport?> build() async => null;

  Future<void> importPath(String path) async {
    _lastPath = path;
    state = const AsyncValue<ArtworkImport?>.loading();
    state = await AsyncValue.guard(
      () => ref.read(artworkRepositoryProvider).importFile(path),
    );
  }

  Future<void> retry() async {
    final path = _lastPath;
    if (path != null) {
      await importPath(path);
    }
  }
}

final artworkProvider =
    AsyncNotifierProvider<ArtworkNotifier, ArtworkImport?>(ArtworkNotifier.new);
