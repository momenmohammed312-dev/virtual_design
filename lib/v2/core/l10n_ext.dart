import 'package:flutter/widgets.dart';

import '../l10n/gen/v2_localizations.dart';

extension V2L10n on BuildContext {
  /// Localized strings for the Araby-first v2 shell.
  V2Localizations get l10n => V2Localizations.of(this);
}
