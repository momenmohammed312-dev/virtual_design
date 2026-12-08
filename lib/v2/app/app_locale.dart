import 'package:flutter/material.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';

/// Locale for the v2 shell. Arabic is the default because the first audience
/// is an Arabic-speaking screen-printing shop.
class AppLocaleNotifier extends Notifier<Locale> {
  @override
  Locale build() => const Locale('ar');

  bool get isArabic => state.languageCode == 'ar';

  void toggle() {
    state = isArabic ? const Locale('en') : const Locale('ar');
  }
}

final appLocaleProvider =
    NotifierProvider<AppLocaleNotifier, Locale>(AppLocaleNotifier.new);
