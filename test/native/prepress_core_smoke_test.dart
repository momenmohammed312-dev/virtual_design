import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:path/path.dart' as p;
import 'package:virtual_design/core/native/prepress_core.dart';

/// Smoke test for the W1 C ABI v2 lifecycle and the W2 image import.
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

  group('PrepressProject W2 import', () {
    late PrepressCore core;
    late PrepressEngine engine;
    late Directory tempDir;
    late File pngFile;

    setUpAll(() {
      core = PrepressCore.open();
      engine = core.createEngine(
        maxThreads: 3,
        ramBudgetBytes: 1024 * 1024 * 1024,
      );
      tempDir = Directory.systemTemp.createTempSync('vd_w2_smoke_');
      pngFile = File(p.join(tempDir.path, 'fixture_4x4.png'))
        ..writeAsBytesSync(_fixturePng);
    });

    tearDownAll(() {
      engine.dispose();
      tempDir.deleteSync(recursive: true);
    });

    test('decodes a 4x4 RGBA PNG and exposes its metadata', () {
      final project = engine.createProject();
      addTearDown(project.dispose);

      final info = project.importImage(pngFile.path);

      expect(info.width, 4);
      expect(info.height, 4);
      expect(info.bitDepth, 8);
      expect(info.sourceChannels, 4);
      expect(info.hasAlpha, isTrue);
      expect(info.pixelBytes, 64);
      expect(project.imageInfo.width, 4);
    });

    test('returns a straight-alpha RGBA8 proxy', () {
      final project = engine.createProject();
      addTearDown(project.dispose);
      project.importImage(pngFile.path);

      final proxy = project.readProxy();

      expect(proxy.width, 4);
      expect(proxy.height, 4);
      expect(proxy.rgbaBytes, hasLength(64));
      expect(proxy.rgbaBytes.sublist(0, 4), <int>[255, 0, 0, 255]);
      expect(proxy.rgbaBytes.sublist(8, 12), <int>[0, 0, 0, 0]);
    });

    test('decodes an image from a Unicode (Arabic) path', () {
      final project = engine.createProject();
      addTearDown(project.dispose);

      final unicodeFile = File(p.join(tempDir.path, 'صورة_اختبار_٤×٤.png'))
        ..writeAsBytesSync(_fixturePng);

      final info = project.importImage(unicodeFile.path);

      expect(info.width, 4);
      expect(info.height, 4);
      unicodeFile.deleteSync();
    });

    test('reports a missing file as PP_ERR_DECODE_FAILED', () {
      final project = engine.createProject();
      addTearDown(project.dispose);

      expect(
        () => project.importImage(p.join(tempDir.path, 'missing.png')),
        throwsA(
          isA<PrepressCoreException>().having(
            (error) => error.status,
            'status',
            PrepressStatus.decodeFailed,
          ),
        ),
      );
    });

    test('rejects image metadata before any import', () {
      final project = engine.createProject();
      addTearDown(project.dispose);

      expect(
        () => project.imageInfo,
        throwsA(
          isA<PrepressCoreException>().having(
            (error) => error.status,
            'status',
            PrepressStatus.invalidArgument,
          ),
        ),
      );
    });
  });
}

/// A 4x4 RGBA PNG: red, green, transparent, half-transparent blue, then white.
const List<int> _fixturePng = <int>[
  0x89,
  0x50,
  0x4E,
  0x47,
  0x0D,
  0x0A,
  0x1A,
  0x0A,
  0x00,
  0x00,
  0x00,
  0x0D,
  0x49,
  0x48,
  0x44,
  0x52,
  0x00,
  0x00,
  0x00,
  0x04,
  0x00,
  0x00,
  0x00,
  0x04,
  0x08,
  0x06,
  0x00,
  0x00,
  0x00,
  0xA9,
  0xF1,
  0x9E,
  0x7E,
  0x00,
  0x00,
  0x00,
  0x01,
  0x73,
  0x52,
  0x47,
  0x42,
  0x00,
  0xAE,
  0xCE,
  0x1C,
  0xE9,
  0x00,
  0x00,
  0x00,
  0x04,
  0x67,
  0x41,
  0x4D,
  0x41,
  0x00,
  0x00,
  0xB1,
  0x8F,
  0x0B,
  0xFC,
  0x61,
  0x05,
  0x00,
  0x00,
  0x00,
  0x09,
  0x70,
  0x48,
  0x59,
  0x73,
  0x00,
  0x00,
  0x0E,
  0xC3,
  0x00,
  0x00,
  0x0E,
  0xC3,
  0x01,
  0xC7,
  0x6F,
  0xA8,
  0x64,
  0x00,
  0x00,
  0x00,
  0x1B,
  0x49,
  0x44,
  0x41,
  0x54,
  0x18,
  0x57,
  0x63,
  0xF8,
  0xCF,
  0x00,
  0x44,
  0x20,
  0x08,
  0x42,
  0x0C,
  0xFF,
  0x1B,
  0x18,
  0xFE,
  0xA3,
  0x01,
  0x42,
  0x02,
  0xFF,
  0xFF,
  0x03,
  0x00,
  0x47,
  0x6B,
  0x36,
  0x4B,
  0x58,
  0x87,
  0xEB,
  0x75,
  0x00,
  0x00,
  0x00,
  0x00,
  0x49,
  0x45,
  0x4E,
  0x44,
  0xAE,
  0x42,
  0x60,
  0x82,
];
