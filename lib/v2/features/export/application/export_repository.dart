import 'package:flutter_riverpod/flutter_riverpod.dart';

import '../domain/export_film.dart';

/// The only path from the v2 export screen into PrepressCore film writing.
///
/// Implementations write from the live native project session (the same one
/// that separated the plates), so exporting never re-runs the separation.
abstract interface class FilmExportRepository {
  /// Writes the film PDF for [request]. One page per enabled plate.
  ///
  /// [onProgress] is invoked on the main isolate while native work runs.
  /// Throws [ExportCancelled] when [cancelExport] stops the job and
  /// [ExportFailure] for every native rejection.
  Future<void> exportPdf(
    ExportRequest request, {
    void Function(ExportProgress progress)? onProgress,
  });

  /// Requests cooperative cancellation of the running export. The pending
  /// [exportPdf] future completes with [ExportCancelled] once the native
  /// core observes the request; no partial PDF is kept.
  void cancelExport();
}

/// Native-backed repository. The default is replaced in the composition
/// root with the same worker session that owns the plates.
final exportFilmRepositoryProvider = Provider<FilmExportRepository>((ref) {
  throw UnimplementedError(
    'exportFilmRepositoryProvider must be overridden by the composition root.',
  );
});
