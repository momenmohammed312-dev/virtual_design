import 'package:flutter/material.dart';
import 'package:flutter_riverpod/flutter_riverpod.dart';

import '../features/job_setup/presentation/job_setup_screen.dart';
import '../l10n/gen/v2_localizations.dart';
import 'app_locale.dart';
import 'v2_theme.dart';

/// Root of the v2 UI. It runs beside v1 and is launched with
/// `flutter run -d windows -t lib/v2/main_v2.dart`, so v1 stays untouched.
class V2App extends ConsumerWidget {
  const V2App({super.key});

  @override
  Widget build(BuildContext context, WidgetRef ref) {
    final locale = ref.watch(appLocaleProvider);

    return MaterialApp(
      debugShowCheckedModeBanner: false,
      onGenerateTitle: (context) => V2Localizations.of(context).appTitle,
      locale: locale,
      localizationsDelegates: V2Localizations.localizationsDelegates,
      supportedLocales: V2Localizations.supportedLocales,
      theme: V2Theme.light(),
      home: const JobSetupScreen(),
    );
  }
}
