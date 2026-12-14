import 'package:flutter_test/flutter_test.dart';
import 'package:virtual_design/v2/features/plates/application/command_parser.dart';
import 'package:virtual_design/v2/features/plates/domain/plate_command.dart';

/// C2 layer-1 keyword rules: Arabic/English sentences to typed commands.
void main() {
  group('PlateCommandParser', () {
    test('maps one-colour phrasing to a single plate', () {
      expect(PlateCommandParser.parse('خليها لون واحد'), const SetColorCount(1));
      expect(
        PlateCommandParser.parse('make it one color'),
        const SetColorCount(1),
      );
    });

    test('reads Arabic-Indic digits and number words for the colour count', () {
      expect(PlateCommandParser.parse('اعملها ٣ ألوان'), const SetColorCount(3));
      expect(
        PlateCommandParser.parse('خليها تلاتة ألوان'),
        const SetColorCount(3),
      );
      expect(PlateCommandParser.parse('خليها ٤ ألوان'), const SetColorCount(4));
    });

    test('maps an explicit threshold to the single-ink mode', () {
      expect(PlateCommandParser.parse('العتبة 80'), const SetThreshold(80));
      expect(
        PlateCommandParser.parse('لون واحد عتبة ٧٥'),
        const SetThreshold(75),
      );
    });

    test('maps disable/enable with 1-based plate numbers', () {
      expect(
        PlateCommandParser.parse('عطّل الشبلونة رقم ٢'),
        const SetPlateEnabled(1, false),
      );
      expect(
        PlateCommandParser.parse('فعل الشبلونة رقم 1'),
        const SetPlateEnabled(0, true),
      );
      expect(
        PlateCommandParser.parse('disable plate 3'),
        const SetPlateEnabled(2, false),
      );
    });

    test('maps undo phrasing', () {
      expect(
        PlateCommandParser.parse('رجّع آخر خطوة'),
        const UndoLastCommand(),
      );
      expect(PlateCommandParser.parse('undo'), const UndoLastCommand());
    });

    test('returns null when no rule matches', () {
      expect(PlateCommandParser.parse('hello world'), isNull);
      expect(PlateCommandParser.parse(''), isNull);
      expect(PlateCommandParser.parse('عطل الشبلونة'), isNull);
    });

    test('rejects out-of-range numbers as no match', () {
      expect(PlateCommandParser.parse('خليها 99 لون'), isNull);
      expect(PlateCommandParser.parse('العتبة 500'), isNull);
    });
  });
}
