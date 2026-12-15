import 'dart:async';
import 'dart:convert';
import 'dart:ffi' as ffi;
import 'dart:io';
import 'dart:isolate';
import 'dart:math' as math;
import 'dart:typed_data';

import 'package:ffi/ffi.dart';

import '../../../../core/native/prepress_core.dart';
import '../../export/application/export_repository.dart';
import '../../export/domain/export_film.dart';
import '../../job_setup/domain/job_setup.dart';
import '../application/plate_repository.dart';
import '../domain/plate.dart';

/// Runs the whole native plate session inside one long-lived worker isolate.
///
/// The engine, project, image and full-resolution masks stay in the worker.
/// Only plate metadata and the display proxy (max 1500 px) travel back. The
/// session persists between calls, so selecting a plate or changing LPI/angle
/// does not re-separate.
///
/// A raw job-handle address is shared with the main isolate solely for
/// cooperative cancellation; the native function only flips an atomic flag.
///
/// The same session handed to the export step also implements
/// [FilmExportRepository], so film writing reuses the separated plates
/// instead of importing and separating again.
final class NativePlateRepository
    implements PlateRepository, FilmExportRepository {
  _PlateWorker? _worker;
  PrepressCore? _canceller;
  ffi.Pointer<PrepressJobHandle>? _jobSlot;
  Timer? _cancelTimer;
  bool _cancelRequested = false;

  Future<_PlateWorker> _ensureWorker() async {
    final existing = _worker;
    if (existing != null && !existing.isClosed) {
      return existing;
    }
    final worker = await _PlateWorker.spawn();
    _worker = worker;
    return worker;
  }

  @override
  Future<List<Plate>> separate(
    String sourcePath, {
    void Function(PlateProgress progress)? onProgress,
    int? colors,
    int? threshold,
    bool? invert,
    double? bgTolerance,
    bool smartBg = false,
  }) async {
    _cancelRequested = false;
    _cancelTimer?.cancel();
    _cancelTimer = null;

    final slot = _jobSlot ??= calloc<PrepressJobHandle>();
    slot.value = ffi.nullptr;

    // Import maps to the first 10% (decode + proxy), separation to the rest.
    final progressSink = onProgress;
    final importCallable = progressSink == null
        ? null
        : ffi.NativeCallable<PrepressProgressNative>.listener(
            (
              int jobId,
              double progress,
              int stage,
              ffi.Pointer<ffi.Void> userData,
            ) {
              progressSink(
                PlateProgress(
                  jobId: jobId,
                  progress: (progress * 0.1).clamp(0.0, 1.0).toDouble(),
                  stage: stage == 2 ? 1 : stage,
                ),
              );
            },
          );
    final separationCallable = progressSink == null
        ? null
        : ffi.NativeCallable<PrepressProgressNative>.listener(
            (
              int jobId,
              double progress,
              int stage,
              ffi.Pointer<ffi.Void> userData,
            ) {
              progressSink(
                PlateProgress(
                  jobId: jobId,
                  progress: (0.1 + progress * 0.9).clamp(0.0, 1.0).toDouble(),
                  stage: stage,
                ),
              );
            },
          );

    try {
      final worker = await _ensureWorker();
      final paramsJson =
          (colors == null &&
                  threshold == null &&
                  invert == null &&
                  bgTolerance == null &&
                  !smartBg)
              ? '{}'
              : jsonEncode(<String, Object?>{
                  if (colors != null) 'colors': colors,
                  if (threshold != null) 'threshold': threshold,
                  if (invert != null) 'invert': invert,
                  if (bgTolerance != null) 'bg_tolerance': bgTolerance,
                  if (smartBg) 'smart_bg': true,
                });
      final data = await worker.request('separate', <String, Object?>{
        'path': sourcePath,
        'paramsJson': paramsJson,
        'jobSlot': slot.address,
        'importProgress': importCallable?.nativeFunction.address ?? 0,
        'progress': separationCallable?.nativeFunction.address ?? 0,
      });
      final entries = data! as List<Object?>;
      return <Plate>[
        for (final entry in entries)
          _plateFromMap(entry! as Map<Object?, Object?>),
      ];
    } finally {
      importCallable?.close();
      separationCallable?.close();
      _cancelTimer?.cancel();
      _cancelTimer = null;
      _cancelRequested = false;
    }
  }

  @override
  void cancelSeparation() {
    if (_cancelRequested) {
      return;
    }
    _cancelRequested = true;
    _tryCancel();
    if (_cancelRequested) {
      // Native publishes the job handle at the start of the call; poll briefly
      // until it appears so a very early cancel is not lost.
      _cancelTimer ??= Timer.periodic(
        const Duration(milliseconds: 50),
        (_) => _tryCancel(),
      );
    }
  }

  void _tryCancel() {
    if (!_cancelRequested) {
      return;
    }
    final slot = _jobSlot;
    if (slot == null) {
      return;
    }
    final job = slot.value;
    if (job == ffi.nullptr) {
      return;
    }

    _cancelRequested = false;
    _cancelTimer?.cancel();
    _cancelTimer = null;
    try {
      (_canceller ??= PrepressCore.open()).cancelJobAtAddress(job.address);
    } on Object {
      // Best-effort cancel: if the DLL cannot be opened here the worker still
      // finishes normally and the UI simply keeps the result.
    }
  }

  @override
  Future<PlateProxy> readProxy(int plateId) async {
    final worker = await _ensureWorker();
    final data = await worker.request('proxy', <String, Object?>{
      'plateId': plateId,
    });
    final map = data! as Map<Object?, Object?>;
    final transferable = map['rgba']! as TransferableTypedData;
    return PlateProxy(
      width: map['width']! as int,
      height: map['height']! as int,
      rgbaBytes: transferable.materialize().asUint8List(),
    );
  }

  @override
  Future<List<Plate>> readPlates() async {
    final worker = await _ensureWorker();
    final data = await worker.request('readPlates', <String, Object?>{});
    return _platesFromData(data);
  }

  @override
  Future<Plate> setOptions(int plateId, PlateSettings settings) async {
    final worker = await _ensureWorker();
    final data = await worker.request('setOptions', <String, Object?>{
      'plateId': plateId,
      'enabled': settings.enabled,
      'lpi': settings.lpi,
      'angleDeg': settings.angleDeg,
      'dotShape': settings.dotShape,
    });
    return _plateFromMap(data! as Map<Object?, Object?>);
  }

  @override
  Future<List<PlateSuggestion>> optimize(PlateOptimizeOptions options) async {
    final worker = await _ensureWorker();
    final data = await worker.request('optimize', <String, Object?>{
      'mode': options.mode.index,
      'targetCount': options.targetCount,
      'maxDeltaE': options.maxDeltaE,
    });
    final entries = data! as List<Object?>;
    return <PlateSuggestion>[
      for (final entry in entries)
        _suggestionFromMap(entry! as Map<Object?, Object?>),
    ];
  }

  @override
  Future<List<Plate>> mergePlates(int keepPlateId, int mergePlateId) async {
    final worker = await _ensureWorker();
    final data = await worker.request('merge', <String, Object?>{
      'keepPlateId': keepPlateId,
      'mergePlateId': mergePlateId,
    });
    return _platesFromData(data);
  }

  @override
  Future<List<Plate>> splitPlate(int plateId) async {
    final worker = await _ensureWorker();
    final data = await worker.request('split', <String, Object?>{
      'plateId': plateId,
    });
    return _platesFromData(data);
  }

  /// Writes the film PDF from the current worker session (same project and
  /// plates as [separate]); the masks never leave the worker.
  ///
  /// [onProgress] is invoked on the main isolate while native work runs.
  /// Throws [ExportCancelled] when [cancelExport] stops the job.
  @override
  Future<void> exportPdf(
    ExportRequest request, {
    void Function(ExportProgress progress)? onProgress,
  }) async {
    _cancelRequested = false;
    _cancelTimer?.cancel();
    _cancelTimer = null;

    final slot = _jobSlot ??= calloc<PrepressJobHandle>();
    slot.value = ffi.nullptr;

    final progressSink = onProgress;
    final callable = progressSink == null
        ? null
        : ffi.NativeCallable<PrepressProgressNative>.listener(
            (
              int jobId,
              double progress,
              int stage,
              ffi.Pointer<ffi.Void> userData,
            ) {
              progressSink(
                ExportProgress(
                  jobId: jobId,
                  progress: progress.clamp(0.0, 1.0).toDouble(),
                  stage: stage,
                ),
              );
            },
          );

    try {
      final worker = await _ensureWorker();
      await worker.request('exportPdf', <String, Object?>{
        'outPath': request.outPath,
        'spec': _toPrepressSpec(request).toJson(),
        'jobSlot': slot.address,
        'progress': callable?.nativeFunction.address ?? 0,
      });
    } on PlateCancelled {
      throw const ExportCancelled();
    } on PlateFailure catch (failure) {
      throw ExportFailure(
        failure.details,
        code: _exportFailureCode(failure.code),
      );
    } finally {
      callable?.close();
      _cancelTimer?.cancel();
      _cancelTimer = null;
      _cancelRequested = false;
    }
  }

  /// Requests cooperative cancellation of the running export. Shares the
  /// separation job slot on purpose: the UI never runs both at once.
  @override
  void cancelExport() => cancelSeparation();

  /// FNV-1a hex hash of [plateId]'s composite mask in the worker session.
  Future<String> maskHash(int plateId) async {
    final worker = await _ensureWorker();
    final data = await worker.request('maskHash', <String, Object?>{
      'plateId': plateId,
    });
    return data! as String;
  }

  /// Executes one typed command on the worker's live project (C1 slice).
  @override
  Future<Map<String, Object?>> executeCommand(
    Map<String, Object?> command,
  ) async {
    final worker = await _ensureWorker();
    final data = await worker.request('executeCommand', <String, Object?>{
      'payload': command,
    });
    return (data! as Map).cast<String, Object?>();
  }

  /// Undoes the most recent recorded command in the worker session.
  @override
  Future<Map<String, Object?>> commandUndo() async {
    final worker = await _ensureWorker();
    final data = await worker.request('commandUndo', <String, Object?>{});
    return (data! as Map).cast<String, Object?>();
  }

  @override
  Future<void> selectionClick(double x, double y) async {
    final worker = await _ensureWorker();
    await worker.request('selectionClick', <String, Object?>{
      'x': x,
      'y': y,
    });
  }

  @override
  Future<void> selectionRect(double x0, double y0, double x1, double y1) async {
    final worker = await _ensureWorker();
    await worker.request('selectionRect', <String, Object?>{
      'x0': x0,
      'y0': y0,
      'x1': x1,
      'y1': y1,
    });
  }

  @override
  Future<void> clearSelection() async {
    final worker = await _ensureWorker();
    await worker.request('clearSelection', <String, Object?>{});
  }

  @override
  Future<void> applyStroke(
    int plateId,
    List<double> xyPoints,
    double radiusPx, {
    required bool erase,
  }) async {
    final worker = await _ensureWorker();
    await worker.request('applyStroke', <String, Object?>{
      'plateId': plateId,
      'points': xyPoints,
      'radius': radiusPx,
      'erase': erase,
    });
  }

  @override
  Future<bool> undoStroke(int plateId) async {
    final worker = await _ensureWorker();
    final data = await worker.request('plateUndo', <String, Object?>{
      'plateId': plateId,
    });
    return data! as bool;
  }

  @override
  Future<bool> redoStroke(int plateId) async {
    final worker = await _ensureWorker();
    final data = await worker.request('plateRedo', <String, Object?>{
      'plateId': plateId,
    });
    return data! as bool;
  }

  @override
  Future<({bool canUndo, bool canRedo})> plateHistory(int plateId) async {
    final worker = await _ensureWorker();
    final data = await worker.request('plateHistory', <String, Object?>{
      'plateId': plateId,
    });
    final map = data! as Map<Object?, Object?>;
    return (
      canUndo: map['canUndo']! as bool,
      canRedo: map['canRedo']! as bool,
    );
  }

  @override
  Future<void> close() async {
    _cancelTimer?.cancel();
    _cancelTimer = null;
    _cancelRequested = false;
    final worker = _worker;
    _worker = null;
    await worker?.close();
    final slot = _jobSlot;
    _jobSlot = null;
    if (slot != null) {
      calloc.free(slot);
    }
    _canceller = null;
  }
}

Plate _plateFromMap(Map<Object?, Object?> map) {
  return Plate(
    id: map['id']! as int,
    name: map['name']! as String,
    kind: (map['kind']! as int) == 0 ? PlateKind.process : PlateKind.spot,
    inkRgb: map['inkRgb']! as int,
    enabled: map['enabled']! as bool,
    lpi: (map['lpi']! as num).toDouble(),
    angleDeg: (map['angleDeg']! as num).toDouble(),
    dotShape: map['dotShape']! as int,
    coveragePermille: map['coveragePermille']! as int,
  );
}

Map<String, Object?> _plateToMap(PrepressPlateInfo plate) {
  return <String, Object?>{
    'id': plate.plateId,
    'name': plate.inkName,
    'kind': plate.inkKind == PrepressInkKind.process ? 0 : 1,
    'inkRgb': plate.inkRgb,
    'enabled': plate.enabled,
    'lpi': plate.lpi,
    'angleDeg': plate.angleDeg,
    'dotShape': plate.dotShape,
    'coveragePermille': plate.coveragePermille,
  };
}

List<Plate> _platesFromData(Object? data) {
  final entries = data! as List<Object?>;
  return <Plate>[
    for (final entry in entries) _plateFromMap(entry! as Map<Object?, Object?>),
  ];
}

PlateSuggestion _suggestionFromMap(Map<Object?, Object?> map) {
  return PlateSuggestion(
    keepPlateId: map['keepPlateId']! as int,
    mergePlateId: map['mergePlateId']! as int,
    deltaE: (map['deltaE']! as num).toDouble(),
    mergedCoveragePermille: map['mergedCoveragePermille']! as int,
  );
}

Map<String, Object?> _suggestionToMap(PrepressMergeSuggestion suggestion) {
  return <String, Object?>{
    'keepPlateId': suggestion.keepPlateId,
    'mergePlateId': suggestion.mergePlateId,
    'deltaE': suggestion.deltaE,
    'mergedCoveragePermille': suggestion.mergedCoveragePermille,
  };
}

PrepressOptimizeMode _toPrepressMode(PlateOptimizeMode mode) {
  return switch (mode) {
    PlateOptimizeMode.nearest => PrepressOptimizeMode.nearest,
    PlateOptimizeMode.targetCount => PrepressOptimizeMode.targetCount,
    PlateOptimizeMode.closePairs => PrepressOptimizeMode.closePairs,
  };
}

/// Maps the UI-facing export request to the FFI spec. The mark style stays
/// cross in M1 (JobSetup has no style field yet; RESEARCH-003 S-4).
PrepressExportSpec _toPrepressSpec(ExportRequest request) {
  return PrepressExportSpec(
    pageWidthMm: request.pageWidthMm,
    pageHeightMm: request.pageHeightMm,
    dpi: request.dpi,
    marginMm: request.marginMm,
    registrationMarks: request.registrationMarks,
    markStyle: switch (request.markStyle) {
      ExportMarkStyle.circle => PrepressMarkStyle.circle,
      ExportMarkStyle.crossedCircle => PrepressMarkStyle.crossedCircle,
      ExportMarkStyle.cross => PrepressMarkStyle.cross,
    },
    polarity: request.polarity == FilmPolarity.negative
        ? PrepressFilmPolarity.negative
        : PrepressFilmPolarity.positive,
    jobId: request.jobId,
    placement: request.placement == ExportPlacement.actualSize
        ? PrepressPlacement.actualSize
        : PrepressPlacement.fit,
    sourceDpi: request.sourceDpi,
    targetWidthMm: request.targetWidthMm,
    targetHeightMm: request.targetHeightMm,
  );
}

ExportFailureCode _exportFailureCode(PlateFailureCode code) {
  return switch (code) {
    PlateFailureCode.limitExceeded => ExportFailureCode.limitExceeded,
    PlateFailureCode.invalidArgument => ExportFailureCode.invalidArgument,
    PlateFailureCode.outOfMemory => ExportFailureCode.outOfMemory,
    PlateFailureCode.decodeFailed ||
    PlateFailureCode.notImplemented ||
    PlateFailureCode.internal => ExportFailureCode.internal,
  };
}

/// Main-isolate handle to the worker. Requests are correlated by an integer id.
final class _PlateWorker {
  _PlateWorker._(this._isolate, this._commands, this._responses, this._pending);

  final Isolate _isolate;
  final SendPort _commands;
  final ReceivePort _responses;
  final Map<int, Completer<Object?>> _pending;
  int _nextId = 1;
  bool _closed = false;

  bool get isClosed => _closed;

  static Future<_PlateWorker> spawn() async {
    final responses = ReceivePort();
    final ready = Completer<SendPort>();
    final pending = <int, Completer<Object?>>{};

    responses.listen((message) {
      if (message is SendPort) {
        if (!ready.isCompleted) {
          ready.complete(message);
        }
        return;
      }
      if (message is List && message.length == 2) {
        final failure = PlateFailure('Plate worker failed: ${message.first}');
        for (final completer in pending.values) {
          if (!completer.isCompleted) {
            completer.completeError(failure);
          }
        }
        pending.clear();
        return;
      }
      if (message is! Map) {
        return;
      }
      final id = message['id'];
      if (id is! int) {
        return;
      }
      final completer = pending.remove(id);
      if (completer == null) {
        return;
      }
      if (message['ok'] == true) {
        completer.complete(message['data']);
      } else if (message['cancelled'] == true) {
        completer.completeError(const PlateCancelled());
      } else {
        completer.completeError(
          PlateFailure(
            '${message['error']}',
            code: _failureCode(message['status']),
          ),
        );
      }
    });

    final isolate = await Isolate.spawn(
      _plateWorkerMain,
      responses.sendPort,
      onError: responses.sendPort,
    );
    final commands = await ready.future;
    return _PlateWorker._(isolate, commands, responses, pending);
  }

  Future<Object?> request(String command, Map<String, Object?> arguments) {
    if (_closed) {
      return Future<Object?>.error(
        const PlateFailure('The plate worker is closed.'),
      );
    }
    final id = _nextId++;
    final completer = Completer<Object?>();
    _pending[id] = completer;
    _commands
        .send(<String, Object?>{'id': id, 'command': command, ...arguments});
    return completer.future;
  }

  Future<void> close() async {
    if (_closed) {
      return;
    }
    _closed = true;

    final id = _nextId++;
    final completer = Completer<Object?>();
    _pending[id] = completer;
    _commands.send(<String, Object?>{'id': id, 'command': 'dispose'});
    try {
      await completer.future.timeout(const Duration(seconds: 2));
    } on Object {
      // The isolate is killed below even when dispose does not reply in time.
    }
    _pending.remove(id);

    _isolate.kill(priority: Isolate.immediate);
    _responses.close();
    const failure = PlateFailure('The plate worker was closed.');
    for (final pending in _pending.values) {
      if (!pending.isCompleted) {
        pending.completeError(failure);
      }
    }
    _pending.clear();
  }
}

/// Owns the native project inside the worker isolate.
final class _WorkerSession {
  PrepressEngine? _engine;
  PrepressProject? _project;

  void _ensureEngine() {
    if (_engine != null) {
      return;
    }
    final core = PrepressCore.open();
    _engine = core.createEngine(
      maxThreads: math.max(1, Platform.numberOfProcessors - 1),
      ramBudgetBytes: 1 << 30,
    );
  }

  List<Map<String, Object?>> separate(
    String path,
    String paramsJson,
    int jobSlotAddress,
    int importProgressAddress,
    int progressAddress,
  ) {
    _ensureEngine();
    _project?.dispose();
    _project = null;

    final project = _engine!.createProject();
    try {
      final importProgress = importProgressAddress == 0
          ? null
          : ffi.Pointer<ffi.NativeFunction<PrepressProgressNative>>.fromAddress(
              importProgressAddress,
            );
      final progress = progressAddress == 0
          ? null
          : ffi.Pointer<ffi.NativeFunction<PrepressProgressNative>>.fromAddress(
              progressAddress,
            );
      final jobSlot =
          ffi.Pointer<PrepressJobHandle>.fromAddress(jobSlotAddress);
      project.importImage(path, progress: importProgress);
      final plates = project.separate(
        paramsJson: paramsJson,
        progress: progress,
        outJobSlot: jobSlot,
      );
      _project = project;
      return <Map<String, Object?>>[
        for (final plate in plates) _plateToMap(plate),
      ];
    } on Object {
      project.dispose();
      rethrow;
    }
  }

  List<Map<String, Object?>> readPlates() {
    final project = _project;
    if (project == null) {
      throw const PlateFailure('No artwork has been imported.');
    }
    return _allPlates(project);
  }

  Map<String, Object?> readProxy(int plateId) {
    final project = _project;
    if (project == null) {
      throw const PlateFailure('No artwork has been imported.');
    }
    final proxy = project.readPlateProxy(plateId);
    return <String, Object?>{
      'width': proxy.width,
      'height': proxy.height,
      'rgba': TransferableTypedData.fromList(<Uint8List>[proxy.rgbaBytes]),
    };
  }

  Map<String, Object?> setOptions(int plateId, PlateSettings settings) {
    final project = _project;
    if (project == null) {
      throw const PlateFailure('No artwork has been imported.');
    }
    project.setPlateOptions(
      plateId,
      PrepressPlateOptions(
        enabled: settings.enabled,
        lpi: settings.lpi,
        angleDeg: settings.angleDeg,
        dotShape: settings.dotShape,
      ),
    );
    return _plateToMap(project.plateInfo(plateId));
  }

  List<Map<String, Object?>> optimize(PlateOptimizeOptions options) {
    final project = _project;
    if (project == null) {
      throw const PlateFailure('No artwork has been imported.');
    }
    final suggestions = project.optimize(
      options: PrepressOptimizeOptions(
        mode: _toPrepressMode(options.mode),
        targetCount: options.targetCount,
        maxDeltaE: options.maxDeltaE,
      ),
    );
    return <Map<String, Object?>>[
      for (final suggestion in suggestions) _suggestionToMap(suggestion),
    ];
  }

  List<Map<String, Object?>> merge(int keepPlateId, int mergePlateId) {
    final project = _project;
    if (project == null) {
      throw const PlateFailure('No artwork has been imported.');
    }
    project.mergePlates(keepPlateId, mergePlateId);
    return _allPlates(project);
  }

  List<Map<String, Object?>> split(int plateId) {
    final project = _project;
    if (project == null) {
      throw const PlateFailure('No artwork has been imported.');
    }
    project.splitPlate(plateId);
    return _allPlates(project);
  }

  bool exportPdf(
    String outPath,
    Map<String, Object?> specJson,
    int jobSlotAddress,
    int progressAddress,
  ) {
    final project = _project;
    if (project == null) {
      throw const PlateFailure('No artwork has been imported.');
    }
    final progress = progressAddress == 0
        ? null
        : ffi.Pointer<ffi.NativeFunction<PrepressProgressNative>>.fromAddress(
            progressAddress,
          );
    final jobSlot =
        ffi.Pointer<PrepressJobHandle>.fromAddress(jobSlotAddress);
    project.exportPdf(
      outPath,
      spec: _specFromJson(specJson),
      progress: progress,
      outJobSlot: jobSlot,
    );
    return true;
  }

  String maskHash(int plateId) {
    final project = _project;
    if (project == null) {
      throw const PlateFailure('No artwork has been imported.');
    }
    return project.maskHash(plateId);
  }

  Map<String, Object?> executeCommand(Map<String, Object?> command) {
    final project = _project;
    if (project == null) {
      throw const PlateFailure('No artwork has been imported.');
    }
    return project.executeCommand(command);
  }

  Map<String, Object?> commandUndo() {
    final project = _project;
    if (project == null) {
      throw const PlateFailure('No artwork has been imported.');
    }
    return project.commandUndo();
  }

  bool applyStroke(
    int plateId,
    List<double> xyPoints,
    double radiusPx,
    bool erase,
  ) {
    final project = _project;
    if (project == null) {
      throw const PlateFailure('No artwork has been imported.');
    }
    project.applyStroke(plateId, xyPoints, radiusPx, erase: erase);
    return true;
  }

  bool plateUndo(int plateId) {
    final project = _project;
    if (project == null) {
      throw const PlateFailure('No artwork has been imported.');
    }
    return project.plateUndo(plateId);
  }

  bool plateRedo(int plateId) {
    final project = _project;
    if (project == null) {
      throw const PlateFailure('No artwork has been imported.');
    }
    return project.plateRedo(plateId);
  }

  bool selectionClick(double x, double y) {
    final project = _project;
    if (project == null) {
      throw const PlateFailure('No artwork has been imported.');
    }
    project.selectionClick(x, y);
    return true;
  }

  bool selectionRect(double x0, double y0, double x1, double y1) {
    final project = _project;
    if (project == null) {
      throw const PlateFailure('No artwork has been imported.');
    }
    project.selectionRect(x0, y0, x1, y1);
    return true;
  }

  bool clearSelection() {
    final project = _project;
    if (project == null) {
      throw const PlateFailure('No artwork has been imported.');
    }
    project.clearSelection();
    return true;
  }

  Map<String, Object?> plateHistory(int plateId) {
    final project = _project;
    if (project == null) {
      throw const PlateFailure('No artwork has been imported.');
    }
    final history = project.plateHistory(plateId);
    return <String, Object?>{
      'canUndo': history.canUndo,
      'canRedo': history.canRedo,
    };
  }

  PrepressExportSpec _specFromJson(Map<String, Object?> json) {
    double numberOf(String key) => (json[key]! as num).toDouble();
    return PrepressExportSpec(
      pageWidthMm: numberOf('page_width_mm'),
      pageHeightMm: numberOf('page_height_mm'),
      dpi: (json['dpi']! as num).toInt(),
      marginMm: numberOf('margin_mm'),
      registrationMarks: json['registration_marks']! as bool,
      markStyle: switch (json['mark_style']) {
        'circle' => PrepressMarkStyle.circle,
        'crossed_circle' => PrepressMarkStyle.crossedCircle,
        _ => PrepressMarkStyle.cross,
      },
      polarity: json['polarity'] == 'negative'
          ? PrepressFilmPolarity.negative
          : PrepressFilmPolarity.positive,
      jobId: json['job_id'] as String? ?? '',
      placement: json['placement'] == 'actual_size'
          ? PrepressPlacement.actualSize
          : PrepressPlacement.fit,
      sourceDpi: (json['source_dpi'] as num?)?.toInt(),
    );
  }

  List<Map<String, Object?>> _allPlates(PrepressProject project) {
    return <Map<String, Object?>>[
      for (final plate in project.plates) _plateToMap(plate),
    ];
  }

  void dispose() {
    _project?.dispose();
    _project = null;
    _engine?.dispose();
    _engine = null;
  }
}

Future<void> _plateWorkerMain(SendPort ready) async {
  final commands = ReceivePort();
  ready.send(commands.sendPort);
  final session = _WorkerSession();

  try {
    await for (final message in commands) {
      if (message is! Map) {
        continue;
      }
      final id = message['id'];
      final command = message['command'];
      if (id is! int || command is! String) {
        continue;
      }

      if (command == 'dispose') {
        session.dispose();
        ready.send(<String, Object?>{'id': id, 'ok': true});
        break;
      }

      try {
        final Object data = switch (command) {
          'separate' => session.separate(
              message['path']! as String,
              message['paramsJson']! as String,
              message['jobSlot']! as int,
              message['importProgress']! as int,
              message['progress']! as int,
            ),
          'proxy' => session.readProxy(message['plateId']! as int),
          'readPlates' => session.readPlates(),
          'setOptions' => session.setOptions(
              message['plateId']! as int,
              PlateSettings(
                enabled: message['enabled']! as bool,
                lpi: (message['lpi']! as num).toDouble(),
                angleDeg: (message['angleDeg']! as num).toDouble(),
                dotShape: message['dotShape']! as int,
              ),
            ),
          'optimize' => session.optimize(
              PlateOptimizeOptions(
                mode: PlateOptimizeMode.values[message['mode']! as int],
                targetCount: message['targetCount']! as int,
                maxDeltaE: (message['maxDeltaE']! as num).toDouble(),
              ),
            ),
          'merge' => session.merge(
              message['keepPlateId']! as int,
              message['mergePlateId']! as int,
            ),
          'split' => session.split(message['plateId']! as int),
          'exportPdf' => session.exportPdf(
              message['outPath']! as String,
              (message['spec']! as Map).cast<String, Object?>(),
              message['jobSlot']! as int,
              message['progress']! as int,
            ),
          'maskHash' => session.maskHash(message['plateId']! as int),
          'executeCommand' => session.executeCommand(
              (message['payload']! as Map).cast<String, Object?>(),
            ),
          'commandUndo' => session.commandUndo(),
          'applyStroke' => session.applyStroke(
              message['plateId']! as int,
              (message['points']! as List).cast<double>(),
              (message['radius']! as num).toDouble(),
              message['erase']! as bool,
            ),
          'plateUndo' => session.plateUndo(message['plateId']! as int),
          'plateRedo' => session.plateRedo(message['plateId']! as int),
          'plateHistory' => session.plateHistory(message['plateId']! as int),
          'selectionClick' => session.selectionClick(
              (message['x']! as num).toDouble(),
              (message['y']! as num).toDouble(),
            ),
          'selectionRect' => session.selectionRect(
              (message['x0']! as num).toDouble(),
              (message['y0']! as num).toDouble(),
              (message['x1']! as num).toDouble(),
              (message['y1']! as num).toDouble(),
            ),
          'clearSelection' => session.clearSelection(),
          _ => throw PlateFailure('Unknown plate command "$command".'),
        };
        ready.send(<String, Object?>{
          'id': id,
          'ok': true,
          'data': data,
        });
      } on Object catch (error) {
        final cancelled = error is PrepressCoreException &&
            error.status == PrepressStatus.cancelled;
        ready.send(<String, Object?>{
          'id': id,
          'ok': false,
          'cancelled': cancelled,
          'status': error is PrepressCoreException
              ? error.status
              : PrepressStatus.internal,
          'error': error.toString(),
        });
      }
    }
  } finally {
    session.dispose();
    commands.close();
  }
}

/// Maps a PPStatus to the UI-facing failure code.
PlateFailureCode _failureCode(Object? status) {
  return switch (status) {
    PrepressStatus.limitExceeded => PlateFailureCode.limitExceeded,
    PrepressStatus.invalidArgument => PlateFailureCode.invalidArgument,
    PrepressStatus.outOfMemory => PlateFailureCode.outOfMemory,
    PrepressStatus.decodeFailed => PlateFailureCode.decodeFailed,
    PrepressStatus.notImplemented => PlateFailureCode.notImplemented,
    _ => PlateFailureCode.internal,
  };
}
