/// Formats a millimetre value without trailing zeros.
///
/// Dimensions stay in Western digits because shop templates and film headers
/// use them; only the surrounding words are localized.
String formatMm(double value) => formatDecimal(value);

/// Formats a decimal without trailing zeros (LPI, angle, millimetres).
String formatDecimal(double value) {
  if (value == value.roundToDouble()) {
    return value.toStringAsFixed(0);
  }
  return value.toStringAsFixed(1);
}

const Map<String, String> _digitMap = <String, String>{
  '٠': '0',
  '١': '1',
  '٢': '2',
  '٣': '3',
  '٤': '4',
  '٥': '5',
  '٦': '6',
  '٧': '7',
  '٨': '8',
  '٩': '9',
  '۰': '0',
  '۱': '1',
  '۲': '2',
  '۳': '3',
  '۴': '4',
  '۵': '5',
  '۶': '6',
  '۷': '7',
  '۸': '8',
  '۹': '9',
};

/// Parses a millimetre entry typed on an Arabic keyboard.
///
/// Arabic-Indic digits and the Arabic decimal separator are normalized to
/// ASCII before parsing, so `٥٠٠` and `500` mean the same size.
double? parseMm(String? value) => parseDecimal(value);

/// Parses a decimal entry, normalizing Arabic-Indic digits and separators.
double? parseDecimal(String? value) {
  if (value == null) {
    return null;
  }
  var normalized = value.trim();
  for (final entry in _digitMap.entries) {
    normalized = normalized.replaceAll(entry.key, entry.value);
  }
  normalized =
      normalized.replaceAll('٫', '.').replaceAll('٬', '').replaceAll(',', '.');
  return double.tryParse(normalized);
}
