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
  /// [colors] caps the palette (1..16; null = engine default),
  /// [threshold] (0..100, L* cutoff) applies only with `colors` == 1, and
  /// [invert] treats the dark background as substrate (light-on-dark art),
  /// [bgTolerance] isolates the corner-connected background within a
  /// Lab distance, and [smartBg] runs the edge-barrier smart knockout
  /// (enclosed subject from any background texture) instead.
  /// [onProgress] is invoked on the main isolate while native work runs.
  /// Throws [PlateCancelled] when [cancelSeparation] stops the job.
  Future<List<Plate>> separate(
    String sourcePath, {
    void Function(PlateProgress progress)? onProgress,
    int? colors,
    int? threshold,
    bool? invert,
    double? bgTolerance,
    bool smartBg = false,
  });

  /// Returns the display-only RGBA8 proxy of [plateId].
  Future<PlateProxy> readProxy(int plateId);

  /// Returns every current plate (metadata only) in the live session.
  Future<List<Plate>> readPlates();

  /// Executes one typed command on the live session (C1 command layer).
  ///
  /// Supported names: `set_plate_enabled`, `set_color_count`,
  /// `set_threshold`. Returns the native result map (including the
  /// resulting mask hash). Throws [PlateFailure] on rejection.
  Future<Map<String, Object?>> executeCommand(Map<String, Object?> command);

  /// Undoes the most recent recorded command on the live session.
  Future<Map<String, Object?>> commandUndo();

  /// Adds the gradient-connected region around ([x], [y]) (full-resolution
  /// pixels) to the user selection keep-region of the live session.
  Future<void> selectionClick(double x, double y);

  /// Replaces the user selection with the inclusive rectangle
  /// ([x0], [y0])..([x1], [y1]) in full-resolution pixels.
  Future<void> selectionRect(double x0, double y0, double x1, double y1);

  /// Removes the user selection from the live session.
  Future<void> clearSelection();

  /// Applies one brush stroke to [plateId] (full-resolution mask pixels).
  Future<void> applyStroke(
    int plateId,
    List<double> xyPoints,
    double radiusPx, {
    required bool erase,
  });

  /// Undoes/redoes the latest brush stroke on [plateId].
  Future<bool> undoStroke(int plateId);
  Future<bool> redoStroke(int plateId);

  /// Whether [plateId] currently has undo/redo strokes available.
  Future<({bool canUndo, bool canRedo})> plateHistory(int plateId);

  /// Applies [settings] to [plateId] without re-separating and returns the
  /// updated plate.
  Future<Plate> setOptions(int plateId, PlateSettings settings);

  /// Runs the Screen Optimizer and returns merge suggestions.
  ///
  /// The native core only compares representative Lab inks and coverage; no
  /// mask is modified. Any previous suggestion list is replaced.
  Future<List<PlateSuggestion>> optimize(PlateOptimizeOptions options);

  /// Merges [mergePlateId] into [keepPlateId] and returns the renumbered plate
  /// list. The kept plate keeps its name and screen options; the masks are
  /// OR-ed with `Ink = 255` winning.
  Future<List<Plate>> mergePlates(int keepPlateId, int mergePlateId);

  /// Restores the most recent merge. [plateId] must be the current id of the
  /// plate that kept the merge.
  Future<List<Plate>> splitPlate(int plateId);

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
