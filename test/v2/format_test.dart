import 'package:flutter_test/flutter_test.dart';
import 'package:virtual_design/v2/core/format.dart';

void main() {
  group('formatMm', () {
    test('drops trailing zeros for whole millimetres', () {
      expect(formatMm(210), '210');
      expect(formatMm(210.0), '210');
    });

    test('keeps one decimal for fractional millimetres', () {
      expect(formatMm(12.5), '12.5');
      expect(formatMm(0.4), '0.4');
    });
  });

  group('parseMm', () {
    test('accepts Western digits', () {
      expect(parseMm('500'), 500);
      expect(parseMm(' 120.5 '), 120.5);
    });

    test('normalizes Arabic-Indic digits and the Arabic decimal separator', () {
      expect(parseMm('١٢٠'), 120);
      expect(parseMm('١٨٠٫٥'), 180.5);
      expect(parseMm('۹۰۰'), 900);
    });

    test('rejects empty and non-numeric input', () {
      expect(parseMm(null), isNull);
      expect(parseMm(''), isNull);
      expect(parseMm('مخصص'), isNull);
    });
  });
}
