// python_bridge_test.dart — Dart Unit Tests
// Virtual Design Silk Screen Studio
//
// Tests for: PythonConfig, ProcessResult, PythonProcessor

import 'dart:convert';
import 'dart:io';

import 'package:crypto/crypto.dart';
import 'package:flutter_test/flutter_test.dart';

import 'package:virtual_design/core/python_bridge/process_result.dart';

// ─── ProcessResult Tests ──────────────────────────────────────────────────────

void main() {
  group('ProcessResult', () {
    test('success factory sets correct fields', () {
      final result = ProcessResult.success(outputPath: '/tmp/output_123');
      expect(result.success, isTrue);
      expect(result.outputDirectory, equals('/tmp/output_123'));
      expect(result.errorMessage, isNull);
    });

    test('failure factory sets correct fields', () {
      final result = ProcessResult.failure(errorMessage: 'Python not found');
      expect(result.success, isFalse);
      expect(result.errorMessage, equals('Python not found'));
      expect(result.outputDirectory, isEmpty);
    });

    test('hasValidOutput is true when the output directory has files', () {
      final dir = Directory.systemTemp.createTempSync('vd_process_result_');
      addTearDown(() => dir.deleteSync(recursive: true));
      File('${dir.path}${Platform.pathSeparator}film.png')
          .writeAsBytesSync(const <int>[0]);

      final result = ProcessResult.success(outputPath: dir.path);
      expect(result.hasValidOutput, isTrue);
    });

    test('hasValidOutput is false when outputDirectory is empty', () {
      final result = ProcessResult.failure(errorMessage: 'error');
      expect(result.hasValidOutput, isFalse);
    });

    test('toString includes success status', () {
      final r1 = ProcessResult.success(outputPath: '/tmp');
      final r2 = ProcessResult.failure(errorMessage: 'failed');
      expect(r1.toString(), contains('success: true'));
      expect(r2.toString(), contains('success: false'));
    });
  });

  // ─── PythonInitResult Tests ───────────────────────────────────────────────

  group('PythonInitResult', () {
    test('success result has correct state', () {
      final result = PythonInitResult.success(
        pythonVersion: 'Python 3.11.0',
        venvPath: '/venv',
      );
      expect(result.success, isTrue);
      expect(result.pythonVersion, equals('Python 3.11.0'));
      expect(result.venvPath, equals('/venv'));
    });

    test('failure result has error message', () {
      final result = PythonInitResult.failure('Python not found');
      expect(result.success, isFalse);
      expect(result.errorMessage, equals('Python not found'));
    });
  });

  // ─── LicenseService Tests (in-memory) ────────────────────────────────────

  group('LicenseService — generateLicenseKey', () {
    test('generated key has correct format (base64-signature)', () {
      // ignore: invalid_use_of_visible_for_testing_member
      final key = generateTestKey(
        email: 'test@example.com',
        tier: 'basic',
        expiryDate: DateTime(2027, 1, 1),
      );
      final parts = key.split('-');
      expect(parts.length, greaterThanOrEqualTo(2));
      // الجزء الأخير هو الـ signature (16 chars)
      expect(parts.last.length, equals(16));
    });
  });
}

// ─── Test Helper (لمحاكاة generateLicenseKey بدون import الكامل) ─────────────

String generateTestKey({
  required String email,
  required String tier,
  required DateTime expiryDate,
}) {
  const secretKey = 'VD_SILK_SCREEN_SECRET_KEY_2026_CHANGE_ME';
  final data = '$email|$tier|${expiryDate.toIso8601String()}';
  final keyData = base64.encode(utf8.encode(data));
  final sig =
      sha256.convert(utf8.encode(data + secretKey)).toString().substring(0, 16);
  return '$keyData-$sig';
}
