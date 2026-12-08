import 'dart:io';
import 'dart:isolate';
import 'dart:math' as math;

import 'package:path/path.dart' as p;

import '../../../../core/native/prepress_core.dart';
import '../application/artwork_repository.dart';
import '../domain/artwork_import.dart';

/// Decodes artwork on a short-lived isolate.
///
/// Native handles cannot cross isolate boundaries, so the engine and project
/// are created and destroyed inside the worker. Only the proxy bytes and
/// metadata travel back. The long-lived high-resolution buffers stay in C++.
final class NativeArtworkRepository implements ArtworkRepository {
  const NativeArtworkRepository();

  static const int _ramBudgetBytes = 1024 * 1024 * 1024;

  @override
  Future<ArtworkImport> importFile(String path) async {
    try {
      return await Isolate.run(() => _importOffThread(path));
    } on ArtworkImportFailure {
      rethrow;
    } on Object catch (error) {
      throw ArtworkImportFailure(error.toString());
    }
  }

  static ArtworkImport _importOffThread(String path) {
    final core = PrepressCore.open();
    final engine = core.createEngine(
      maxThreads: math.max(1, Platform.numberOfProcessors - 1),
      ramBudgetBytes: _ramBudgetBytes,
    );
    final project = engine.createProject();
    try {
      final info = project.importImage(path);
      final proxy = project.readProxy();
      return ArtworkImport(
        fileName: p.basename(path),
        sourcePath: path,
        width: info.width,
        height: info.height,
        sourceChannels: info.sourceChannels,
        bitDepth: info.bitDepth,
        hasAlpha: info.hasAlpha,
        previewWidth: proxy.width,
        previewHeight: proxy.height,
        rgbaBytes: proxy.rgbaBytes,
      );
    } on PrepressCoreLoadException catch (error) {
      throw ArtworkImportFailure(error.toString());
    } on PrepressCoreException catch (error) {
      throw ArtworkImportFailure(error.toString());
    } finally {
      project.dispose();
      engine.dispose();
    }
  }
}
