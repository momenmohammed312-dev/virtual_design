---
name: vd-flutter-riverpod
description: Enforces Virtual Design's Flutter v2 UI rules: Riverpod 3.x only, feature-first MVVM, Arabic RTL first, gen-l10n, CustomPainter film view, desktop performance, and no GetX/provider/get_it/http/Process in new code. Use when building or reviewing lib/ screens, providers, localization, canvas/film view, or Windows desktop layout.
---

# VD Flutter v2 — Riverpod + RTL

## اقرأ أولاً
1. `AGENTS.md` (القسم 6).
2. `VD/PLAN-M1-screen-printing.md` (W9).
3. السكيلز العالمية ذات الصلة: `flutter-architecture`, `state-management-riverpod`, `i18n-rtl-l10n`, `custom-canvas-and-gestures`, `flutter-performance`, `adaptive-layout`.

## قواعد لا تُكسر

- **Riverpod 3.x فقط** للكود الجديد. ممنوع `GetX` / `provider` / `get_it` / `ChangeNotifierProvider`.
- **Feature-first MVVM**: View غبي + ViewModel واحد لكل feature + Repository كمصدر وحيد للكتابة.
- **حالة immutable** + `copyWith`؛ لا تعديل في المكان.
- **`ref.watch` للعرض**، `ref.read(...notifier)` في الـ callbacks، `ref.listen` للآثار الجانبية.
- **RTL أولاً**: `EdgeInsetsDirectional` / `AlignmentDirectional` / `TextAlign.start`.
- **لا نصوص مكتوبة في الـ widgets**: كل نص عبر `AppLocalizations` و`app_ar.arb` / `app_en.arb`.
- **لا `DateTime.now()`** في منطق الحالة؛ مرّر `Clock`.
- **لا `http` / `Process` / Python** من الواجهة الجديدة.
- **لا تكسر v1**: أي شاشة v2 خلف مسار مستقل حتى الاعتماد.

## Film View / Canvas

- افصل `View / Painter / Scene`.
- `shouldRepaint` = مقارنة قيمة واحدة.
- استخدم تحويلاً واحداً مشتركاً بين الرسام والـ hit-testing.
- لا تخصص حقيقيات (`allocation`) داخل `paint()`.
- الأقنعة تُرسم من Proxy/Tiles القادمة من C++، وليس من صورة كاملة في Dart.

## الأداء

- `const` حيث أمكن، `ref.watch(select)` لتقليل الـ rebuilds.
- `ListView.builder` / `GridView.builder` / slivers للقوائم الكبيرة.
- `cacheWidth` / `ResizeImage` للصور.
- `RepaintBoundary` عند الحاجة فقط.
- قِس في **profile mode** على جهاز floor، لا في debug.

## Definition of Done

- [ ] `flutter analyze` نظيف.
- [ ] `flutter test` ينجح + Widget/Golden test للشاشة.
- [ ] RTL + العربية + الأرقام المختلطة مختبرة.
- [ ] لا GetX/http/Process في الملفات الجديدة.
- [ ] الأداء مقاس إن كان الـ AC يذكر زمناً.
- [ ] `PROGRESS.md` / `CHANGELOG.md` محدّثان.
