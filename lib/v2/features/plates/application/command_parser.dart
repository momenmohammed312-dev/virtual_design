import '../domain/plate_command.dart';

/// Deterministic keyword rules that map one Arabic/English sentence to a
/// typed [PlateCommand] (C2 layer 1: rules only, no model).
///
/// Normalization: Arabic-Indic digits become ASCII, Alef variants unify,
/// diacritics are stripped, and common Egyptian number words are accepted.
/// Numbers are the first integer in the sentence. Plate references are
/// 1-based in speech («الشبلونة رقم ٢») and converted to the native
/// 0-based ids here.
abstract final class PlateCommandParser {
  static const Map<String, int> _numberWords = <String, int>{
    'واحد': 1,
    'واحدة': 1,
    'واحداً': 1,
    'اثنين': 2,
    'اتنين': 2,
    'اثنان': 2,
    'تلاتة': 3,
    'ثلاثة': 3,
    'اربعة': 4,
    'أربعة': 4,
    'خمسة': 5,
    'ستة': 6,
    'سبعة': 7,
    'ثمانية': 8,
  };

  static String _normalize(String raw) {
    final buffer = StringBuffer();
    for (final rune in raw.runes) {
      final char = String.fromCharCode(rune);
      final code = rune;
      if (code >= 0x660 && code <= 0x669) {
        // Arabic-Indic digits ٠-٩.
        buffer.write('${code - 0x660}');
      } else if (code >= 0x6F0 && code <= 0x6F9) {
        // Extended Arabic-Indic digits ۰-۹.
        buffer.write('${code - 0x6F0}');
      } else if (char == 'إ' || char == 'أ' || char == 'آ') {
        buffer.write('ا');
      } else if (code >= 0x64B && code <= 0x652) {
        // Arabic diacritics (fathatan..sukun) are dropped.
        continue;
      } else {
        buffer.write(char);
      }
    }
    return buffer.toString().toLowerCase();
  }

  static int? _firstNumber(String text) {
    final match = RegExp(r'\d+').firstMatch(text);
    if (match != null) {
      return int.tryParse(match.group(0)!);
    }
    for (final entry in _numberWords.entries) {
      if (text.contains(entry.key)) {
        return entry.value;
      }
    }
    return null;
  }

  static bool _containsAny(String text, List<String> words) =>
      words.any(text.contains);

  /// Parses [raw] into a command, or null when no rule matches.
  static PlateCommand? parse(String raw) {
    final text = _normalize(raw);
    if (text.trim().isEmpty) {
      return null;
    }

    // Undo last action.
    if (_containsAny(text, <String>['رجع', 'تراجع', 'undo']) &&
        _containsAny(text, <String>['خطوة', 'خطوه', 'اخر', 'اخير', 'فات', 'السابق'])) {
      return const UndoLastCommand();
    }
    if (text.contains('undo')) {
      return const UndoLastCommand();
    }

    // Explicit threshold (single-ink mode).
    if (_containsAny(text, <String>['عتبة', 'العتبة', 'threshold'])) {
      final value = _firstNumber(text);
      if (value != null && value >= 0 && value <= 100) {
        return SetThreshold(value);
      }
      return null;
    }

    // Enable / disable one plate (1-based in speech).
    final disableWords = <String>['عطل', 'عطّل', 'disable', 'اوقف', 'أوقف', 'اوقّف'];
    final enableWords = <String>['فعل', 'فعّل', 'شغل', 'شغّل', 'enable'];
    if (_containsAny(text, disableWords)) {
      final number = _firstNumber(text);
      if (number != null && number >= 1) {
        return SetPlateEnabled(number - 1, false);
      }
      return null;
    }
    if (_containsAny(text, enableWords)) {
      final number = _firstNumber(text);
      if (number != null && number >= 1) {
        return SetPlateEnabled(number - 1, true);
      }
      return null;
    }

    // Single colour phrasing.
    if (_containsAny(text, <String>[
      'لون واحد',
      'لوناً واحد',
      'one color',
      'one colour',
      'single color',
      'single colour',
    ])) {
      return const SetColorCount(1);
    }

    // Colour count.
    if (_containsAny(text, <String>['الوان', 'ألوان', 'لون', 'colors', 'colours', 'color', 'colour'])) {
      final number = _firstNumber(text);
      if (number != null && number >= 1 && number <= 16) {
        return SetColorCount(number);
      }
      return null;
    }

    return null;
  }
}
