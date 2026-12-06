// ignore_for_file: type=lint

// TEMPORARY hand-written mirror of native/prepress_core/include/prepress_c_api.h.
//
// The C header is the single source of truth. This file exists because
// libclang/LLVM is not installed yet, so ffigen cannot run. Once LLVM is
// available, regenerate with:
//
//   dart run ffigen --config ffigen.yaml
//
// Then re-check lib/core/native/prepress_core.dart and the FFI smoke test.
// Do not hand-edit generated output after that point.

import 'dart:ffi' as ffi;

import 'package:ffi/ffi.dart';

/// Signature of [PPProgressFn] in the C header.
///
/// The callback may be invoked from a worker thread.
typedef PPProgressNative = ffi.Void Function(
  ffi.Uint64 jobId,
  ffi.Float progress,
  ffi.Int32 stage,
  ffi.Pointer<ffi.Void> userData,
);

/// Thin `lookupFunction` wrapper around the exported PP_* symbols.
///
/// Method names intentionally match the C names so that a future ffigen
/// regeneration produces a drop-in replacement for this class.
class PrepressCoreBindings {
  PrepressCoreBindings(this._library);

  final ffi.DynamicLibrary _library;

  late final int Function() pp_abi_version = _library
      .lookupFunction<ffi.Uint32 Function(), int Function()>('pp_abi_version');

  late final ffi.Pointer<Utf8> Function() pp_version_string = _library
      .lookupFunction<ffi.Pointer<Utf8> Function(),
          ffi.Pointer<Utf8> Function()>('pp_version_string');

  late final ffi.Pointer<Utf8> Function() pp_last_error = _library
      .lookupFunction<ffi.Pointer<Utf8> Function(),
          ffi.Pointer<Utf8> Function()>('pp_last_error');

  late final int Function(
    int maxThreads,
    int ramBudgetBytes,
    ffi.Pointer<ffi.Pointer<ffi.Void>> outEngine,
  ) pp_engine_create = _library.lookupFunction<
      ffi.Int32 Function(ffi.Uint32, ffi.Uint64,
          ffi.Pointer<ffi.Pointer<ffi.Void>>),
      int Function(int, int,
          ffi.Pointer<ffi.Pointer<ffi.Void>>)>('pp_engine_create');

  late final void Function(ffi.Pointer<ffi.Void> engine) pp_engine_destroy =
      _library.lookupFunction<ffi.Void Function(ffi.Pointer<ffi.Void>),
          void Function(ffi.Pointer<ffi.Void>)>('pp_engine_destroy');

  late final int Function(
    ffi.Pointer<ffi.Void> engine,
    ffi.Pointer<ffi.Pointer<ffi.Void>> outProject,
  ) pp_project_create = _library.lookupFunction<
      ffi.Int32 Function(
          ffi.Pointer<ffi.Void>, ffi.Pointer<ffi.Pointer<ffi.Void>>),
      int Function(ffi.Pointer<ffi.Void>,
          ffi.Pointer<ffi.Pointer<ffi.Void>>)>('pp_project_create');

  late final void Function(ffi.Pointer<ffi.Void> project) pp_project_destroy =
      _library.lookupFunction<ffi.Void Function(ffi.Pointer<ffi.Void>),
          void Function(ffi.Pointer<ffi.Void>)>('pp_project_destroy');

  late final int Function(
    ffi.Pointer<ffi.Void> project,
    ffi.Pointer<Utf8> pathUtf8,
    ffi.Pointer<ffi.NativeFunction<PPProgressNative>> callback,
    ffi.Pointer<ffi.Void> userData,
    ffi.Pointer<ffi.Pointer<ffi.Void>> outJob,
  ) pp_project_import = _library.lookupFunction<
      ffi.Int32 Function(
          ffi.Pointer<ffi.Void>,
          ffi.Pointer<Utf8>,
          ffi.Pointer<ffi.NativeFunction<PPProgressNative>>,
          ffi.Pointer<ffi.Void>,
          ffi.Pointer<ffi.Pointer<ffi.Void>>),
      int Function(
          ffi.Pointer<ffi.Void>,
          ffi.Pointer<Utf8>,
          ffi.Pointer<ffi.NativeFunction<PPProgressNative>>,
          ffi.Pointer<ffi.Void>,
          ffi.Pointer<ffi.Pointer<ffi.Void>>)>('pp_project_import');

  late final int Function(
    ffi.Pointer<ffi.Void> project,
    ffi.Pointer<Utf8> paramsJson,
    ffi.Pointer<ffi.NativeFunction<PPProgressNative>> callback,
    ffi.Pointer<ffi.Void> userData,
    ffi.Pointer<ffi.Pointer<ffi.Void>> outJob,
  ) pp_project_separate = _library.lookupFunction<
      ffi.Int32 Function(
          ffi.Pointer<ffi.Void>,
          ffi.Pointer<Utf8>,
          ffi.Pointer<ffi.NativeFunction<PPProgressNative>>,
          ffi.Pointer<ffi.Void>,
          ffi.Pointer<ffi.Pointer<ffi.Void>>),
      int Function(
          ffi.Pointer<ffi.Void>,
          ffi.Pointer<Utf8>,
          ffi.Pointer<ffi.NativeFunction<PPProgressNative>>,
          ffi.Pointer<ffi.Void>,
          ffi.Pointer<ffi.Pointer<ffi.Void>>)>('pp_project_separate');

  late final int Function(
    ffi.Pointer<ffi.Void> project,
    int plateId,
    ffi.Pointer<ffi.Float> xyPoints,
    int pointCount,
    double radius,
    int mode,
  ) pp_plate_apply_stroke = _library.lookupFunction<
      ffi.Int32 Function(ffi.Pointer<ffi.Void>, ffi.Uint32,
          ffi.Pointer<ffi.Float>, ffi.Uint32, ffi.Float, ffi.Int32),
      int Function(ffi.Pointer<ffi.Void>, int, ffi.Pointer<ffi.Float>, int,
          double, int)>('pp_plate_apply_stroke');

  late final int Function(
    ffi.Pointer<ffi.Void> project,
    ffi.Pointer<Utf8> outPdfUtf8,
    ffi.Pointer<Utf8> specJson,
    ffi.Pointer<ffi.NativeFunction<PPProgressNative>> callback,
    ffi.Pointer<ffi.Void> userData,
    ffi.Pointer<ffi.Pointer<ffi.Void>> outJob,
  ) pp_project_export_pdf = _library.lookupFunction<
      ffi.Int32 Function(
          ffi.Pointer<ffi.Void>,
          ffi.Pointer<Utf8>,
          ffi.Pointer<Utf8>,
          ffi.Pointer<ffi.NativeFunction<PPProgressNative>>,
          ffi.Pointer<ffi.Void>,
          ffi.Pointer<ffi.Pointer<ffi.Void>>),
      int Function(
          ffi.Pointer<ffi.Void>,
          ffi.Pointer<Utf8>,
          ffi.Pointer<Utf8>,
          ffi.Pointer<ffi.NativeFunction<PPProgressNative>>,
          ffi.Pointer<ffi.Void>,
          ffi.Pointer<ffi.Pointer<ffi.Void>>)>('pp_project_export_pdf');

  late final int Function(ffi.Pointer<ffi.Void> job) pp_job_cancel = _library
      .lookupFunction<ffi.Int32 Function(ffi.Pointer<ffi.Void>),
          int Function(ffi.Pointer<ffi.Void>)>('pp_job_cancel');

  late final void Function(ffi.Pointer<ffi.Void> buffer) pp_buffer_release =
      _library.lookupFunction<ffi.Void Function(ffi.Pointer<ffi.Void>),
          void Function(ffi.Pointer<ffi.Void>)>('pp_buffer_release');
}
