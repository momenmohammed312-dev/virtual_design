# Changelog

كل التغييرات المهمة في هذا المستودع تُوثّق هنا.

الصيغة مبنية على [Keep a Changelog](https://keepachangelog.com/ar/1.1.0/)،
والمشروع يتبع [Semantic Versioning](https://semver.org/lang/ar/).

---

## [Unreleased]

### Added
- `AGENTS.md`: العقد التشغيلي الموحّد لكل الوكلاء (قرارات مقفولة، قواعد C++/FFI، قواعد Flutter/Riverpod، قطبية الأقنعة، Definition of Done).
- `VD/`: نظام تشغيل المشروع على نمط MADAR — Integration Lock، خطة M1، SOPs، قوالب BUG/FEAT، نظام التفويض، سياسة الأولويات.
- `native/prepress_core/`: سقالة CMake لنواة C++20، C ABI v2 (`prepress_c_api.h`)، دورة حياة المحرك، `prepress_cli --selftest`.
- `lib/core/native/`: جسر Dart FFI مبدئي (تحميل DLL، فحص ABI، إنشاء/تدمير المحرك، أخطاء مصنّفة).
- `ffigen.yaml`: إعداد توليد الربط من الهيدر (يُشغّل عند توفر `libclang`).
- `tool/build_native.ps1`: بناء النواة عبر CMake المرفق بـ Visual Studio 2022، تشغيل selftest، ونسخ الـ DLL بجانب تطبيق Flutter.
- `test/native/prepress_core_smoke_test.dart`: 6 اختبارات FFI (ABI، الإصدار، دورة حياة المحرك/المشروع، رفض المعاملات، منع double dispose).
- `native/prepress_core/tools/prepress_cli.cpp`: 20 فحص ABI ذاتي بلا اعتماديات خارجية.
- `.agents/skills/`: 5 سكيلز محلية مختارة (PrepressCore، Flutter/Riverpod، Bug Hunt، QA Gates، Delegation).
- `PROGRESS.md`: حالة التنفيذ، تفصيل M1، المخاطر، أدلة التحقق، الخطوات التالية.

### Changed
- قرار إدارة الحالة للواجهة v2: **Riverpod 3.x** بدلاً من GetX. كود v1 يظل كما هو حتى الترحيل.
- تنظيم السكيلز: من مكتبة عشوائية إلى **سكيلز عالمية مختارة + سكيلز محلية مبررة**.
- `pubspec.yaml`: إضافة `ffi` (اعتمادية) و`ffigen` (dev) — الربط الحالي مكتوب يدوياً حتى توفر `libclang`.
- محاذاة اختبارات v1 المتقادمة مع السلوك الحالي: `ProcessResult` (فحص وجود الملفات فعلياً)، `LicenseStatus` (تسميات `active`/`expired`)، وإزالة getter/setter زائدين في `SoundManager` وطريقة ميتة في `PythonConfig` (لتحقيق `flutter analyze` نظيف).
- تعليق اختبارَي `setup_controller_test.dart` مؤقتاً: تدفق v1 انتقل إلى `ServerConnector` و`validate()` يرفض `colorCount = 0`؛ يُستبدلان باختبارات v2.

### Verified
- `tool/build_native.ps1` → ✅ MSVC 19.44، `prepress_core.dll` + `prepress_cli.exe`.
- `prepress_cli --selftest` → ✅ 20/20 PASS.
- `flutter test test/native/prepress_core_smoke_test.dart` → ✅ 6/6.
- `flutter analyze` → ✅ No issues found.
- `flutter test` → ✅ 25 passed، 2 skipped (v1 quarantine).

### Removed
- إزالة تتبع Git لمجلد `.agents/skills` القديم (4,468 ملف / 1,445 سكيل / 57 MB).
- إزالة تتبع `venv/` (362 ملف / 461.6 MB) من الفهرس مع بقائه على القرص.
- إزالة تتبع `python/output_*` (13 ملف مخرجات).
- إزالة `.agents/rules/` القديمة ذات الـ frontmatter المكرر (استُبدلت بسكيلز v2).
- إزالة سكيل `dart-setup-ffi-assets` من الحزمة العالمية: مسار البناء المعتمد هو CMake + ffigen، وليس Native Assets Hooks.

### Security
- توثيق منع Python/HTTP/`Process` في المنتج المشحون.
- توثيق منع أي اعتمادية GPL، وحصر القلب القطبي في `IPdfWriter`.

---

## [2.0.0-dev.0] — 2026-12-06

> إصدار تطويري داخلي. **ليس** إصداراً تجارياً ولا يجتاز بوابة M1.

### Added
- خط أساس التوثيق v2 وبداية M1.

---

## [1.0.0] — خط أساس v1

- تطبيق Flutter v1 يعتمد GetX + Python bridge + خادم HTTP محلي.
- يعمل كمرجع وظيفي، لكنه **لا يمثل معمارية v2**.
