import 'dart:ffi' as ffi;
import 'dart:io';
import 'dart:typed_data';

import 'package:flutter_test/flutter_test.dart';
import 'package:path/path.dart' as p;
import 'package:virtual_design/core/native/prepress_core.dart';

/// Film export bridge: exercises `pp_project_export_pdf` through Dart FFI
/// against the separated palette fixture (RESEARCH-002/003).
///
/// Precondition: `powershell -ExecutionPolicy Bypass -File tool/build_native.ps1`
/// has produced `native/prepress_core/build/bin/<Config>/prepress_core.dll`, or
/// `VD_PREPRESS_CORE_DLL` points to it.
void main() {
  group('PrepressProject film export', () {
    late PrepressCore core;
    late PrepressEngine engine;
    late Directory tempDir;
    late File paletteFile;

    setUpAll(() {
      core = PrepressCore.open();
      engine = core.createEngine(
        maxThreads: 3,
        ramBudgetBytes: 1024 * 1024 * 1024,
      );
      tempDir = Directory.systemTemp.createTempSync('vd_export_');
      paletteFile = File(p.join(tempDir.path, 'palette_8x8.bmp'))
        ..writeAsBytesSync(_buildBmp(8, 8, (x, y) {
          if (x < 4 && y < 4) {
            return 0x000000; // black
          }
          if (x >= 4 && y < 4) {
            return 0xFF0000; // red
          }
          if (x < 4) {
            return 0x00A000; // green
          }
          return 0xFFFFFF; // paper
        }));
    });

    tearDownAll(() {
      engine.dispose();
      tempDir.deleteSync(recursive: true);
    });

    PrepressProject newProject() {
      final project = engine.createProject();
      addTearDown(project.dispose);
      return project;
    }

    PrepressProject separatedProject() {
      final project = newProject();
      project.importImage(paletteFile.path);
      project.separate();
      return project;
    }

    String outPath(String name) => p.join(tempDir.path, name);

    String readPdfText(String path) =>
        String.fromCharCodes(File(path).readAsBytesSync());

    const spec = PrepressExportSpec(
      pageWidthMm: 210,
      pageHeightMm: 297,
      dpi: 300,
      marginMm: 10,
      jobId: 'export-test',
    );

    test('rejects export before separation', () {
      final project = newProject();
      project.importImage(paletteFile.path);

      expect(
        () => project.exportPdf(outPath('early.pdf'), spec: spec),
        throwsA(
          isA<PrepressCoreException>().having(
            (error) => error.status,
            'status',
            PrepressStatus.invalidArgument,
          ),
        ),
      );
      expect(File(outPath('early.pdf')).existsSync(), isFalse);
    });

    test('writes a positive film PDF with one page per plate', () {
      final project = separatedProject();
      final path = outPath('positive.pdf');

      project.exportPdf(path, spec: spec);

      expect(File(path).existsSync(), isTrue);
      final text = readPdfText(path);
      expect(text.startsWith('%PDF-'), isTrue);
      expect(text, contains('/DeviceGray'));
      expect(text, contains('/BlackIs1 false'));
      expect(text, contains('/Count ${project.plateCount}'));
      // A4 in points: 210mm = 595.28pt, 297mm = 841.89pt.
      expect(text, contains('595.27'));
      expect(text, contains('841.88'));
    });

    test('flips BlackIs1 for a negative film', () {
      final project = separatedProject();
      final path = outPath('negative.pdf');

      project.exportPdf(
        path,
        spec: const PrepressExportSpec(
          pageWidthMm: 210,
          pageHeightMm: 297,
          polarity: PrepressFilmPolarity.negative,
        ),
      );

      expect(readPdfText(path), contains('/BlackIs1 true'));
    });

    test('accepts actual-size placement with a source DPI', () {
      final project = separatedProject();
      final path = outPath('actual.pdf');

      project.exportPdf(
        path,
        spec: const PrepressExportSpec(
          pageWidthMm: 210,
          pageHeightMm: 297,
          placement: PrepressPlacement.actualSize,
          sourceDpi: 600,
        ),
      );

      expect(File(path).existsSync(), isTrue);
    });

    test('rejects actual size larger than the printable area', () {
      final project = separatedProject();
      final path = outPath('too_big.pdf');

      expect(
        () => project.exportPdf(
          path,
          spec: const PrepressExportSpec(
            pageWidthMm: 21,
            pageHeightMm: 21,
            marginMm: 10,
            registrationMarks: false,
            placement: PrepressPlacement.actualSize,
            sourceDpi: 72,
          ),
        ),
        throwsA(
          isA<PrepressCoreException>().having(
            (error) => error.status,
            'status',
            PrepressStatus.invalidArgument,
          ),
        ),
      );
      expect(File(path).existsSync(), isFalse);
    });

    test('rejects when every plate is disabled', () {
      final project = separatedProject();
      for (final plate in project.plates) {
        project.setPlateOptions(
          plate.plateId,
          PrepressPlateOptions(enabled: false),
        );
      }

      expect(
        () => project.exportPdf(outPath('none.pdf'), spec: spec),
        throwsA(
          isA<PrepressCoreException>().having(
            (error) => error.message,
            'message',
            contains('no enabled plates'),
          ),
        ),
      );
    });

    test('rejects an out-of-range DPI from the core', () {
      final project = separatedProject();

      expect(
        () => project.exportPdf(
          outPath('dpi.pdf'),
          spec: const PrepressExportSpec(
            pageWidthMm: 210,
            pageHeightMm: 297,
            dpi: 0,
          ),
        ),
        throwsA(
          isA<PrepressCoreException>().having(
            (error) => error.status,
            'status',
            PrepressStatus.invalidArgument,
          ),
        ),
      );
    });

    test('accepts a target height and rejects both axes together', () {
      final project = separatedProject();

      project.exportPdf(
        outPath('target-height.pdf'),
        spec: const PrepressExportSpec(
          pageWidthMm: 210,
          pageHeightMm: 297,
          dpi: 300,
          targetHeightMm: 40,
        ),
      );
      expect(File(outPath('target-height.pdf')).existsSync(), isTrue);

      expect(
        () => project.exportPdf(
          outPath('both-axes.pdf'),
          spec: const PrepressExportSpec(
            pageWidthMm: 210,
            pageHeightMm: 297,
            dpi: 300,
            targetWidthMm: 40,
            targetHeightMm: 40,
          ),
        ),
        throwsArgumentError,
      );

      expect(
        () => project.exportPdf(
          outPath('too-tall.pdf'),
          spec: const PrepressExportSpec(
            pageWidthMm: 210,
            pageHeightMm: 297,
            dpi: 300,
            marginMm: 10,
            targetHeightMm: 290,
          ),
        ),
        throwsA(
          isA<PrepressCoreException>().having(
            (error) => error.status,
            'status',
            PrepressStatus.invalidArgument,
          ),
        ),
      );
    });

    test('reports export progress through the callback', () {
      final project = separatedProject();
      final events = <({double progress, int stage})>[];
      final callable = ffi.NativeCallable<PrepressProgressNative>.isolateLocal(
        (
          int jobId,
          double progress,
          int stage,
          ffi.Pointer<ffi.Void> userData,
        ) {
          events.add((progress: progress, stage: stage));
        },
      );
      addTearDown(callable.close);

      project.exportPdf(
        outPath('progress.pdf'),
        spec: spec,
        progress: callable.nativeFunction,
      );

      expect(events, isNotEmpty);
      expect(events.last.progress, closeTo(1.0, 1e-6));
      expect(events.last.stage, 2);
    });
  });
}

/// Builds an uncompressed 24-bit BMP (bottom-up) with `rgb(x, y)` pixels.
Uint8List _buildBmp(int width, int height, int Function(int x, int y) rgb) {
  final rowBytes = (width * 3 + 3) & ~3;
  final pixelBytes = rowBytes * height;
  final data = ByteData(54 + pixelBytes)
    ..setUint8(0, 0x42) // 'B'
    ..setUint8(1, 0x4D) // 'M'
    ..setUint32(2, 54 + pixelBytes, Endian.little)
    ..setUint32(10, 54, Endian.little)
    ..setUint32(14, 40, Endian.little)
    ..setInt32(18, width, Endian.little)
    ..setInt32(22, height, Endian.little)
    ..setUint16(26, 1, Endian.little) // planes
    ..setUint16(28, 24, Endian.little) // bits per pixel
    ..setUint32(34, pixelBytes, Endian.little)
    ..setInt32(38, 2835, Endian.little) // ~72 DPI
    ..setInt32(42, 2835, Endian.little);

  for (var y = 0; y < height; y++) {
    final sourceY = height - 1 - y; // BMP rows are bottom-up.
    for (var x = 0; x < width; x++) {
      final color = rgb(x, sourceY);
      final offset = 54 + y * rowBytes + x * 3;
      data
        ..setUint8(offset, color & 0xFF)
        ..setUint8(offset + 1, (color >> 8) & 0xFF)
        ..setUint8(offset + 2, (color >> 16) & 0xFF);
    }
  }
  return data.buffer.asUint8List();
}
