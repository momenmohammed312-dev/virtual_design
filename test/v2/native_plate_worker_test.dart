import 'dart:io';
import 'dart:typed_data';

import 'package:flutter_test/flutter_test.dart';
import 'package:path/path.dart' as p;
import 'package:virtual_design/v2/features/plates/data/native_plate_repository.dart';
import 'package:virtual_design/v2/features/plates/domain/plate.dart';

/// Regression coverage for the worker-isolate plate session end-to-end.
///
/// The trial build hung at separation 100%: the worker sent its replies to
/// its own command port (`commands.sendPort`) instead of the main isolate's
/// response port (`ready`), so every request future never completed even
/// though progress callbacks arrived. These tests drive the real worker
/// (spawn, separate, proxy) instead of a fake repository.
void main() {
  group('NativePlateRepository worker session', () {
    late Directory tempDir;
    late File paletteFile;
    late NativePlateRepository repo;

    setUp(() {
      tempDir = Directory.systemTemp.createTempSync('vd_worker_');
      paletteFile = File(p.join(tempDir.path, 'palette_8x8.bmp'))
        ..writeAsBytesSync(_buildBmp(8, 8, (x, y) {
          if (x < 4 && y < 4) return 0x000000;
          if (x >= 4 && y < 4) return 0xFF0000;
          if (x < 4) return 0x00A000;
          return 0xFFFFFF;
        }));
      repo = NativePlateRepository();
    });

    tearDown(() async {
      await repo.close();
      tempDir.deleteSync(recursive: true);
    });

    test('answers a proxy request before import with a fast failure',
        () async {
      await expectLater(
        repo.readProxy(0).timeout(const Duration(seconds: 15)),
        throwsA(isA<PlateFailure>()),
      );
    });

    test('separates through the worker and reads a plate proxy', () async {
      final stages = <int>[];
      final plates = await repo
          .separate(
            paletteFile.path,
            onProgress: (progress) => stages.add(progress.stage),
          )
          .timeout(const Duration(seconds: 30));

      expect(plates, isNotEmpty);
      expect(stages, contains(3)); // Lab stage reached the main isolate.
      expect(stages.last, 2); // Done stage reported before returning.

      final proxy = await repo
          .readProxy(plates.first.id)
          .timeout(const Duration(seconds: 30));
      expect(proxy.width, greaterThan(0));
      expect(proxy.rgbaBytes.length, proxy.width * proxy.height * 4);
    });

    test('honours the colors cap and the single-ink threshold', () async {
      final capped = await repo
          .separate(paletteFile.path, colors: 1)
          .timeout(const Duration(seconds: 30));
      expect(capped, hasLength(1));

      final thresholded = await repo
          .separate(paletteFile.path, colors: 1, threshold: 90)
          .timeout(const Duration(seconds: 30));
      expect(thresholded, hasLength(1));

      final inverted = await repo
          .separate(
            paletteFile.path,
            colors: 1,
            threshold: 50,
            invert: true,
          )
          .timeout(const Duration(seconds: 30));
      expect(inverted, hasLength(1));

      final isolated = await repo
          .separate(
            paletteFile.path,
            colors: 2,
            bgTolerance: 30,
          )
          .timeout(const Duration(seconds: 30));
      expect(isolated.length, lessThanOrEqualTo(2));
    });

    test('executes a typed command and undoes it with the same mask hash',
        () async {
      await repo
          .separate(paletteFile.path)
          .timeout(const Duration(seconds: 30));
      final before = await repo.maskHash(0);

      final result = await repo.executeCommand(<String, Object?>{
        'name': 'set_plate_enabled',
        'plate_id': 0,
        'enabled': false,
      });
      expect(result['enabled'], isFalse);
      expect(result['mask_hash'], before);

      final undone = await repo.commandUndo();
      expect(undone['enabled'], isTrue);
      expect(await repo.maskHash(0), before);

      await expectLater(
        repo.executeCommand(<String, Object?>{'name': 'bogus'}),
        throwsA(isA<PlateFailure>()),
      );
    });

    test('reseparates through typed commands and undoes to the previous palette',
        () async {
      final before = await repo
          .separate(paletteFile.path)
          .timeout(const Duration(seconds: 30));

      final capped = await repo.executeCommand(<String, Object?>{
        'name': 'set_color_count',
        'colors': 1,
      });
      expect(capped['plate_count'], 1);
      expect(await repo.readPlates(), hasLength(1));

      await repo.commandUndo();
      final restored = await repo.readPlates();
      expect(restored, hasLength(before.length));
    });

    test('brush stroke changes the mask and undo/redo round-trips', () async {
      await repo
          .separate(paletteFile.path)
          .timeout(const Duration(seconds: 30));
      final before = await repo.maskHash(0);

      await repo.applyStroke(0, <double>[4, 4], 10, erase: false);
      expect(await repo.maskHash(0), isNot(before));
      final history = await repo.plateHistory(0);
      expect(history.canUndo, isTrue);

      expect(await repo.undoStroke(0), isTrue);
      expect(await repo.maskHash(0), before);

      expect(await repo.redoStroke(0), isTrue);
      expect(await repo.maskHash(0), isNot(before));
    });

    test('rect selection restricts plates and clear restores them', () async {
      await repo
          .separate(paletteFile.path)
          .timeout(const Duration(seconds: 30));
      final before = await repo.readPlates();
      expect(before.length, greaterThan(1));

      // Keep only the top-left 4x4 quadrant (one palette colour).
      await repo.selectionRect(0, 0, 3, 3);
      await repo.executeCommand(<String, Object?>{
        'name': 'set_color_count',
        'colors': 0,
      });
      final selected = await repo.readPlates();
      expect(selected, hasLength(1));

      await repo.clearSelection();
      await repo.executeCommand(<String, Object?>{
        'name': 'set_color_count',
        'colors': 0,
      });
      final restored = await repo.readPlates();
      expect(restored.length, before.length);
    });

    test('cleans a plate mask and undoes by snapshot', () async {
      await repo
          .separate(paletteFile.path)
          .timeout(const Duration(seconds: 30));
      final before = await repo.maskHash(0);

      final wiped = await repo.executeCommand(<String, Object?>{
        'name': 'despeckle',
        'plate_id': 0,
        'min_area_px': 100000000,
      });
      expect(wiped['changed'], isTrue);
      expect(await repo.maskHash(0), isNot(before));

      await repo.commandUndo();
      expect(await repo.maskHash(0), before);
    });
  });
}

Uint8List _buildBmp(int width, int height, int Function(int x, int y) rgb) {
  final rowBytes = (width * 3 + 3) & ~3;
  final pixelBytes = rowBytes * height;
  final data = ByteData(54 + pixelBytes)
    ..setUint8(0, 0x42)
    ..setUint8(1, 0x4D)
    ..setUint32(2, 54 + pixelBytes, Endian.little)
    ..setUint32(10, 54, Endian.little)
    ..setUint32(14, 40, Endian.little)
    ..setInt32(18, width, Endian.little)
    ..setInt32(22, height, Endian.little)
    ..setUint16(26, 1, Endian.little)
    ..setUint16(28, 24, Endian.little)
    ..setUint32(34, pixelBytes, Endian.little)
    ..setInt32(38, 2835, Endian.little)
    ..setInt32(42, 2835, Endian.little);

  for (var y = 0; y < height; y++) {
    final sourceY = height - 1 - y;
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
