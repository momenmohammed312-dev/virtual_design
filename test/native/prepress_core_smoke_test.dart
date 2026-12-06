import 'package:flutter_test/flutter_test.dart';
import 'package:virtual_design/core/native/prepress_core.dart';

/// Smoke test for the W1 C ABI v2 lifecycle.
///
/// Precondition: `powershell -ExecutionPolicy Bypass -File tool/build_native.ps1`
/// has produced `native/prepress_core/build/bin/<Config>/prepress_core.dll`, or
/// `VD_PREPRESS_CORE_DLL` points to it.
void main() {
  group('PrepressCore native bridge', () {
    late PrepressCore core;

    setUpAll(() {
      core = PrepressCore.open();
    });

    test('reports the expected ABI version', () {
      expect(core.abiVersion, PrepressCore.expectedAbiVersion);
    });

    test('reports a non-empty version string', () {
      expect(core.versionString, isNotEmpty);
    });

    test('creates and disposes an engine', () {
      final engine = core.createEngine(
        maxThreads: 3,
        ramBudgetBytes: 1024 * 1024 * 1024,
      );

      expect(engine.isDisposed, isFalse);
      engine.dispose();
      expect(engine.isDisposed, isTrue);
    });

    test('creates and disposes a project owned by an engine', () {
      final engine = core.createEngine(
        maxThreads: 3,
        ramBudgetBytes: 1024 * 1024 * 1024,
      );
      addTearDown(engine.dispose);

      final project = engine.createProject();
      expect(project.isDisposed, isFalse);
      project.dispose();
      expect(project.isDisposed, isTrue);
    });

    test('rejects an invalid engine configuration', () {
      final matcher = throwsA(
        isA<PrepressCoreException>().having(
          (error) => error.status,
          'status',
          PrepressStatus.invalidArgument,
        ),
      );

      expect(
        () => core.createEngine(maxThreads: 0, ramBudgetBytes: 1 << 30),
        matcher,
      );
      expect(
        () => core.createEngine(maxThreads: 3, ramBudgetBytes: 1024),
        matcher,
      );
    });

    test('rejects a double dispose instead of corrupting memory', () {
      final engine = core.createEngine(
        maxThreads: 1,
        ramBudgetBytes: 1024 * 1024 * 1024,
      );
      engine.dispose();

      expect(engine.dispose, throwsStateError);
    });
  });
}
