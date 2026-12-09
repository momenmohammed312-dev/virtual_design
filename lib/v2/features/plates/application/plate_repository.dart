import 'package:flutter_riverpod/flutter_riverpod.dart';

import '../domain/plate.dart';

/// The only path from the v2 separation screen into PrepressCore.
///
/// Implementations keep the native project alive between calls (a worker
/// isolate owns the handles), so plate options and proxies do not re-run the
/// separation.
abstract interface class PlateRepository {
  /// Imports [sourcePath], separates it, and returns the new plate list.
  ///
  /// [onProgress] is invoked on the main isolate while native work runs.
  /// Throws [PlateCancelled] when [cancelSeparation] stops the job.
  Future<List<Plate>> separate(
    String sourcePath, {
    void Function(PlateProgress progress)? onProgress,
  });

  /// Returns the display-only RGBA8 proxy of [plateId].
  Future<PlateProxy> readProxy(int plateId);

  /// Applies [settings] to [plateId] without re-separating and returns the
  /// updated plate.
  Future<Plate> setOptions(int plateId, PlateSettings settings);

  /// Requests cooperative cancellation of the running separation.
  ///
  /// The pending [separate] future completes with [PlateCancelled] once the
  /// native core observes the request.
  void cancelSeparation();

  /// Releases the worker and its native project.
  Future<void> close();
}

/// Native-backed repository. The default is replaced in the composition root.
final plateRepositoryProvider = Provider<PlateRepository>((ref) {
  throw UnimplementedError(
    'plateRepositoryProvider must be overridden by the composition root.',
  );
});
