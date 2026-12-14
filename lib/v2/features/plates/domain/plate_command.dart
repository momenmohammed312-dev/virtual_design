import 'package:flutter/foundation.dart';

/// One typed operation on the plate session (C1 command layer).
///
/// The UI and the optional AI/rule layer call the same commands; nothing
/// outside the native executor touches masks directly.
@immutable
sealed class PlateCommand {
  const PlateCommand();
}

/// Cap the palette at [colors] (null = engine default) by re-separating.
final class SetColorCount extends PlateCommand {
  const SetColorCount(this.colors);

  /// 1..16, or null for the engine default.
  final int? colors;

  @override
  bool operator ==(Object other) =>
      identical(this, other) ||
      other is SetColorCount && other.colors == colors;

  @override
  int get hashCode => colors.hashCode;

  @override
  String toString() => 'SetColorCount($colors)';
}

/// Single-ink plate from an L* threshold (0..100).
final class SetThreshold extends PlateCommand {
  const SetThreshold(this.threshold);

  final int threshold;

  @override
  bool operator ==(Object other) =>
      identical(this, other) ||
      other is SetThreshold && other.threshold == threshold;

  @override
  int get hashCode => threshold.hashCode;

  @override
  String toString() => 'SetThreshold($threshold)';
}

/// Enable or disable one plate (0-based [plateId] in the native session).
final class SetPlateEnabled extends PlateCommand {
  const SetPlateEnabled(this.plateId, this.enabled);

  final int plateId;
  final bool enabled;

  @override
  bool operator ==(Object other) =>
      identical(this, other) ||
      other is SetPlateEnabled &&
          other.plateId == plateId &&
          other.enabled == enabled;

  @override
  int get hashCode => Object.hash(plateId, enabled);

  @override
  String toString() => 'SetPlateEnabled($plateId, $enabled)';
}

/// Undo the most recent recorded command.
final class UndoLastCommand extends PlateCommand {
  const UndoLastCommand();

  @override
  bool operator ==(Object other) => other is UndoLastCommand;

  @override
  int get hashCode => 0;

  @override
  String toString() => 'UndoLastCommand()';
}

/// Outcome of applying one parsed sentence.
enum PlateCommandOutcome {
  /// The command ran on the native session.
  applied,

  /// No rule matched the sentence.
  noMatch,

  /// A rule matched but the session rejected it (details in state.error).
  failed,
}
