import 'dart:ffi' as ffi;
import 'dart:io';
import 'dart:typed_data';

import 'package:ffi/ffi.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:path/path.dart' as p;
import 'package:virtual_design/core/native/prepress_core.dart';

/// W9b S2: exercises the Dart bridge over the plate separation ABI.
///
/// Precondition: `powershell -ExecutionPolicy Bypass -File tool/build_native.ps1`
/// has produced `native/prepress_core/build/bin/<Config>/prepress_core.dll`, or
/// `VD_PREPRESS_CORE_DLL` points to it.
void main() {
  group('PrepressProject W9b plates', () {
    late PrepressCore core;
    late PrepressEngine engine;
    late Directory tempDir;
    late File paletteFile;
    late File wideFile;

    setUpAll(() {
      core = PrepressCore.open();
      engine = core.createEngine(
        maxThreads: 3,
        ramBudgetBytes: 1024 * 1024 * 1024,
      );
      tempDir = Directory.systemTemp.createTempSync('vd_w9b_plates_');
      wideFile = File(p.join(tempDir.path, 'wide_2000x4.bmp'))
        ..writeAsBytesSync(_buildBmp(2000, 4, (x, y) {
          return x < 1000 ? 0x000000 : 0xFFFFFF;
        }));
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

    test('reports zero plates before separation', () {
      final project = newProject();

      expect(project.plateCount, 0);
      expect(project.plates, isEmpty);
      expect(
        () => project.plateInfo(0),
        throwsA(
          isA<PrepressCoreException>().having(
            (error) => error.status,
            'status',
            PrepressStatus.invalidArgument,
          ),
        ),
      );
    });

    test('refuses to separate without an imported image', () {
      final project = newProject();

      expect(
        () => project.separate(),
        throwsA(
          isA<PrepressCoreException>().having(
            (error) => error.status,
            'status',
            PrepressStatus.invalidArgument,
          ),
        ),
      );
    });

    test('separates an imported palette into plate metadata', () {
      final project = newProject();
      project.importImage(paletteFile.path);

      final plates = project.separate();

      expect(plates, isNotEmpty);
      expect(plates.length, lessThanOrEqualTo(32));
      expect(project.plateCount, plates.length);
      expect(project.plates, hasLength(plates.length));

      for (var i = 0; i < plates.length; i++) {
        final plate = plates[i];
        expect(plate.plateId, i);
        expect(plate.inkName, matches(RegExp(r'^Spot \d+$')));
        expect(plate.inkKind, PrepressInkKind.spot);
        expect(plate.inkRgb, inInclusiveRange(0, 0xFFFFFF));
        expect(plate.enabled, isTrue);
        expect(plate.lpi, 0);
        expect(plate.angleDeg, 0);
        expect(plate.dotShape, 0);
        expect(plate.coveragePermille, inInclusiveRange(1, 1000));
        expect(plate.coverage, closeTo(plate.coveragePermille / 1000.0, 1e-9));
        expect(plate.inkHex, matches(RegExp(r'^#[0-9A-F]{6}$')));
      }

      // Black, red and green inks; the white quadrant is substrate.
      expect(plates.length, inInclusiveRange(1, 4));
      expect(plates.first.inkName, 'Spot 1');
    });

    test('reports native separation progress through the callback', () {
      final project = newProject();
      project.importImage(paletteFile.path);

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

      project.separate(progress: callable.nativeFunction);

      expect(events, isNotEmpty);
      expect(events.first.progress, closeTo(0.05, 1e-6));
      expect(events.last.progress, closeTo(1.0, 1e-6));
      expect(events.map((event) => event.stage), contains(5));
    });

    test('cancels a running separation through the job slot', () {
      final project = newProject();
      project.importImage(paletteFile.path);

      final slot = calloc<PrepressJobHandle>();
      addTearDown(() => calloc.free(slot));
      slot.value = ffi.nullptr;

      final callable = ffi.NativeCallable<PrepressProgressNative>.isolateLocal(
        (
          int jobId,
          double progress,
          int stage,
          ffi.Pointer<ffi.Void> userData,
        ) {
          if (progress < 0.05) {
            return;
          }
          final job = slot.value;
          if (job != ffi.nullptr) {
            core.cancelJobAtAddress(job.address);
          }
        },
      );
      addTearDown(callable.close);

      expect(
        () => project.separate(
          progress: callable.nativeFunction,
          outJobSlot: slot,
        ),
        throwsA(
          isA<PrepressCoreException>().having(
            (error) => error.status,
            'status',
            PrepressStatus.cancelled,
          ),
        ),
      );
      expect(project.plateCount, 0);
    });

    test('rejects reserved separation params instead of ignoring them', () {
      final project = newProject();
      project.importImage(paletteFile.path);

      expect(
        () => project.separate(paramsJson: '{"max_colors":4}'),
        throwsA(
          isA<PrepressCoreException>().having(
            (error) => error.status,
            'status',
            PrepressStatus.invalidArgument,
          ),
        ),
      );
      expect(project.plateCount, 0);
    });

    test('round-trips plate options without re-separating', () {
      final project = newProject();
      project.importImage(paletteFile.path);
      project.separate();

      project.setPlateOptions(
        0,
        const PrepressPlateOptions(
          enabled: false,
          lpi: 175,
          angleDeg: 45,
          dotShape: 1,
        ),
      );

      final updated = project.plateInfo(0);
      expect(updated.enabled, isFalse);
      expect(updated.lpi, 175);
      expect(updated.angleDeg, 45);
      expect(updated.dotShape, 1);
      // Other plates keep their defaults.
      expect(project.plateInfo(1).enabled, isTrue);
    });

    test('rejects out-of-range plate options and plate ids', () {
      final project = newProject();
      project.importImage(paletteFile.path);
      project.separate();

      Matcher invalidArgument() => throwsA(
            isA<PrepressCoreException>().having(
              (error) => error.status,
              'status',
              PrepressStatus.invalidArgument,
            ),
          );

      expect(
        () => project.setPlateOptions(
          0,
          const PrepressPlateOptions(lpi: 5),
        ),
        invalidArgument(),
      );
      expect(
        () => project.setPlateOptions(
          0,
          const PrepressPlateOptions(angleDeg: 360),
        ),
        invalidArgument(),
      );
      expect(
        () => project.setPlateOptions(
          project.plateCount,
          const PrepressPlateOptions(),
        ),
        invalidArgument(),
      );
      expect(() => project.plateInfo(project.plateCount), invalidArgument());
    });

    test('renders a display proxy for one plate', () {
      final project = newProject();
      project.importImage(paletteFile.path);
      project.separate();

      final proxy = project.readPlateProxy(0);

      expect(proxy.width, 8);
      expect(proxy.height, 8);
      expect(proxy.rgbaBytes, hasLength(8 * 8 * 4));
      for (var i = 3; i < proxy.rgbaBytes.length; i += 4) {
        expect(proxy.rgbaBytes[i], 255);
      }
      // The black quadrant must render darker than the paper quadrant.
      final blackPixel = _pixelAt(proxy, 1, 1);
      final paperPixel = _pixelAt(proxy, 6, 6);
      expect(blackPixel, isNot(paperPixel));

      // Reading a proxy must not mutate the stored mask or its metadata.
      final before = project.plateInfo(0);
      final again = project.readPlateProxy(0);
      expect(again.rgbaBytes, orderedEquals(proxy.rgbaBytes));
      expect(project.plateInfo(0).coveragePermille, before.coveragePermille);
      expect(project.plateInfo(0).inkRgb, before.inkRgb);
    });

    test('caps the plate proxy at 1500 px per side', () {
      final project = newProject();
      project.importImage(wideFile.path);
      project.separate();

      final proxy = project.readPlateProxy(0);

      expect(proxy.width, 1500);
      expect(proxy.height, 3);
      expect(proxy.rgbaBytes, hasLength(1500 * 3 * 4));
    });

    test('rejects a proxy request for an unknown plate', () {
      final project = newProject();
      project.importImage(paletteFile.path);
      project.separate();

      expect(
        () => project.readPlateProxy(project.plateCount),
        throwsA(
          isA<PrepressCoreException>().having(
            (error) => error.status,
            'status',
            PrepressStatus.invalidArgument,
          ),
        ),
      );
    });

    test('a re-import invalidates the previous plates', () {
      final project = newProject();
      project.importImage(paletteFile.path);
      project.separate();
      expect(project.plateCount, greaterThan(0));

      project.importImage(paletteFile.path);

      expect(project.plateCount, 0);
      expect(project.plates, isEmpty);
    });

    test('optimizes close plates into a deterministic plan', () {
      final project = newProject();
      project.importImage(paletteFile.path);
      project.separate();
      final plateCount = project.plateCount;
      expect(plateCount, greaterThanOrEqualTo(2));

      final suggestions = project.optimize(
        options: const PrepressOptimizeOptions(
          mode: PrepressOptimizeMode.closePairs,
          maxDeltaE: 1000,
        ),
      );

      expect(suggestions, hasLength(plateCount - 1));
      expect(project.suggestionCount, suggestions.length);
      expect(project.suggestions, hasLength(suggestions.length));
      for (final suggestion in suggestions) {
        expect(suggestion.keepPlateId, isNot(suggestion.mergePlateId));
        expect(suggestion.keepPlateId, inInclusiveRange(0, plateCount - 1));
        expect(suggestion.mergePlateId, inInclusiveRange(0, plateCount - 1));
        expect(suggestion.deltaE.isFinite, isTrue);
        expect(suggestion.deltaE, greaterThanOrEqualTo(0));
        expect(
          suggestion.mergedCoveragePermille,
          inInclusiveRange(0, 1000),
        );
        expect(
          suggestion.mergedCoverage,
          closeTo(suggestion.mergedCoveragePermille / 1000.0, 1e-9),
        );
      }
      expect(
        () => project.suggestionAt(suggestions.length),
        _invalidArgument(),
      );

      final target = plateCount > 2 ? 2 : 1;
      final targetPlan = project.optimize(
        options: PrepressOptimizeOptions(
          mode: PrepressOptimizeMode.targetCount,
          targetCount: target,
        ),
      );
      expect(targetPlan, hasLength(plateCount - target));
    });

    test('merges plates and splits the merge back exactly', () {
      final project = newProject();
      project.importImage(paletteFile.path);
      project.separate();
      final before = project.plates;
      expect(before.length, greaterThanOrEqualTo(2));

      final suggestion = project
          .optimize(
            options: const PrepressOptimizeOptions(
              mode: PrepressOptimizeMode.nearest,
              maxDeltaE: 1000,
            ),
          )
          .single;
      final keepBefore = suggestion.keepPlateId;
      final mergeBefore = suggestion.mergePlateId;
      final keepCurrent = keepBefore - (mergeBefore < keepBefore ? 1 : 0);

      project.mergePlates(keepBefore, mergeBefore);

      expect(project.plateCount, before.length - 1);
      expect(project.mergeHistoryCount, 1);
      expect(project.suggestionCount, 0);
      final kept = project.plateInfo(keepCurrent);
      expect(kept.inkName, before[keepBefore].inkName);
      expect(kept.inkRgb, before[keepBefore].inkRgb);
      expect(
        kept.coveragePermille,
        greaterThanOrEqualTo(
          before[keepBefore].coveragePermille <
                  before[mergeBefore].coveragePermille
              ? before[mergeBefore].coveragePermille
              : before[keepBefore].coveragePermille,
        ),
      );

      project.splitPlate(keepCurrent);

      expect(project.plateCount, before.length);
      expect(project.mergeHistoryCount, 0);
      final restored = project.plates;
      for (var i = 0; i < before.length; i++) {
        expect(restored[i].plateId, i);
        expect(restored[i].inkName, before[i].inkName);
        expect(restored[i].inkKind, before[i].inkKind);
        expect(restored[i].inkRgb, before[i].inkRgb);
        expect(restored[i].enabled, before[i].enabled);
        expect(restored[i].lpi, before[i].lpi);
        expect(restored[i].angleDeg, before[i].angleDeg);
        expect(restored[i].dotShape, before[i].dotShape);
        expect(restored[i].coveragePermille, before[i].coveragePermille);
      }
    });

    test('rejects invalid optimizer and merge requests', () {
      final empty = newProject();
      expect(() => empty.optimize(), _invalidArgument());

      final project = newProject();
      project.importImage(paletteFile.path);
      project.separate();
      expect(
        () => project.optimize(
          options: const PrepressOptimizeOptions(
            mode: PrepressOptimizeMode.targetCount,
          ),
        ),
        _invalidArgument(),
      );
      expect(
        () => project.optimize(
          options: const PrepressOptimizeOptions(maxDeltaE: 0),
        ),
        _invalidArgument(),
      );
      expect(() => project.mergePlates(0, 0), _invalidArgument());
      expect(
        () => project.mergePlates(0, project.plateCount),
        _invalidArgument(),
      );
      expect(() => project.splitPlate(0), _invalidArgument());

      // Changing enable state invalidates the plan.
      project.optimize(
        options: const PrepressOptimizeOptions(maxDeltaE: 1000),
      );
      expect(project.suggestionCount, greaterThan(0));
      project.setPlateOptions(0, const PrepressPlateOptions(enabled: false));
      expect(project.suggestionCount, 0);
    });
  });
}

Matcher _invalidArgument() => throwsA(
      isA<PrepressCoreException>().having(
        (error) => error.status,
        'status',
        PrepressStatus.invalidArgument,
      ),
    );

/// Returns `(r, g, b)` of one RGBA8 pixel packed as 0xRRGGBB.
int _pixelAt(PrepressProxy proxy, int x, int y) {
  final offset = (y * proxy.width + x) * 4;
  final bytes = proxy.rgbaBytes;
  return (bytes[offset] << 16) | (bytes[offset + 1] << 8) | bytes[offset + 2];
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
