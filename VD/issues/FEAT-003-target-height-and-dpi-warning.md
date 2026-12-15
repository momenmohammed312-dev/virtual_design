# FEAT-003 — المقاس المستهدف بالطول + تحذير الدقة الفعالة (DPI) قبل التصدير

> **الحالة:** triaged — التذكرة والعقد جاهزان في `VD/delegation/DELEG-FEAT-001-target-height-and-dpi-warning.md` بانتظار اعتماد المالك قبل بدء التنفيذ على فرع `feat/target-height-dpi-warning`.
> المرجع: `VD/PLAN-M1-screen-printing.md` + `planning/AGENT_HANDOFF_VirtualDesign_v2.1.md` (C5) + `PROGRESS.md`.

---

## 1. البيانات الأساسية

| الحقل | القيمة |
|---|---|
| **الرقم** | FEAT-003 |
| **العنوان** | المقاس المستهدف بالطول + تحذير الدقة الفعالة (DPI) قبل التصدير |
| **النوع** | ميزة جديدة |
| **الأولوية** | P1 |
| **الحالة** | triaged |
| **الطلب** | المالك |
| **التاريخ** | 2026-12-15 |
| **الفرع** | `feat/target-height-dpi-warning` |
| **المرحلة** | M1 |

---

## 2. القيمة والسبب

- **المشكلة التي يحلها:** طلبات المطابع الفعلية تحدد **طول** الرسمة بقدر ما تحدد عرضها (مثال فعلي: تصميم سبايدرمان مطلوب طوله `270 mm` وعرضه متناسب)، بينما شاشة التصدير والنواة حالياً لا تدعمان إلا `target_width_mm` فقط. كذلك يرسل العملاء صوراً صغيرة الدقة دون ظهور تحذير رقمي للدقة الفعالة (`DPI`) قبل حرق الفيلم.
- **النتيجة المتوقعة:**
  1. ضبط طول الحبر الفعلي (union عبر الشبلونات المفعّلة) بمقياس موحّد بدقة `± max(0.05 mm, 25.4 / dpi)` بنفس آلية العرض.
  2. حساب وعرض الدقة الفعالة (`effectiveDpi`) قبل التصدير في كل أوضاع التموضع مع تحذير واضح عند `< 150 DPI` وتحذير حرج عند `< 100 DPI`.
- **لو تأجل، ما الضرر؟** يتعذر تشغيل بوابة الجودة `W10` على زوج سبايدرمان (`270 mm` طول)، وتظل أفلام الصور الضعيفة تصدّر بلا تنبيه مسبق للمطبعة.
- **هل يخدم بوابة M1؟** ☑ نعم.

---

## 3. المتطلبات

**يجب أن يفعل (Must):**
1. دعم مفتاح JSON اختياري `"target_height_mm"` في `spec_json` لدالة `pp_project_export_pdf` (`project.cpp`) بنطاق `(0, 2000]` ملم، ومقياس موحّد يحفظ نسبة الأبعاد على صندوق الحبر الفعلي (union عبر الشبلونات المفعّلة)، مع رفض `PP_ERR_INVALID_ARG` عند تمرير `"target_width_mm"` و`"target_height_mm"` معاً أو تجاوز منطقة الطباعة أو انعدام الحبر، وإعادة القياس الفعلي ضمن تفاوت `± max(0.05 mm, 25.4 / dpi)`.
2. توسيع الجسر (`PrepressExportSpec`, `ExportRequest`, `ExportNotifier`, `NativePlateRepository`) وشاشة التصدير (`ExportScreen`) لاختيار محور المقاس المستهدف (`TargetSizeAxis.width` / `TargetSizeAxis.height`: العرض / الطول)، وتحديث `_CompositedExportPreview` وتحذير تجاوز منطقة الطباعة (`tooBig`).
3. حساب الدقة الفعالة بدالة Dart نقية:
   `min(sourceWidthPx / (placedWidthMm / 25.4), sourceHeightPx / (placedHeightMm / 25.4))`
   باستخدام الأبعاد الفيزيائية المقصودة **قبل أي قصّ لمعاينة الشاشة (unclamped)** في جميع أوضاع التموضع (`fit`, `actualSize`, `targetSize` عرضاً أو طولاً).
4. عرض شارة/بطاقة حالة الدقة الفعالة (غير مانعة للتصدير) في شاشة التصدير:
   - `>= 150 DPI`: سليم (`ok`)
   - `100 .. < 150 DPI`: تحذير جودة متوسطة (`warning`)
   - `< 100 DPI`: تحذير دقة منخفضة جداً (`critical`)
   مع وضع كل النصوص في `app_ar.arb` و`app_en.arb` ودعم RTL بالكامل.
5. توسيع أداة الفحص التطويرية `tool/qa_film.py` لقياس `union ink height` ودعم `--expect-height-mm` بنفس التفاوت (للتطوير فقط، لا تُشحن في المنتج).

**لا يجب أن يفعل (Out of scope):**
- شد غير منتظم لـ `W × H` مستقلين (تغيير نسبة الأبعاد).
- تكبير أو تحسين الصور الضعيفة آلياً (مهمة منفصلة).
- أي تعديل في `native/prepress_core/include/prepress_c_api.h` أو `abi_version` أو `ffigen`.
- إضافة جمل جديدة في طبقة الأوامر الكلامية (C2).
- المساس بـ `lib/` (v1) أو قطبية الأقنعة (`Ink=255`) أو `IPdfWriter`.

**قواعد عمل دقيقة:**
- التحويل الفيزيائي: `ink_height_mm = px_to_mm(ink_height_px, source_dpi)` و`scale = target_height_mm / ink_height_mm`، وتُرفض الصفحة إذا `width_mm > page.printable_width_mm` أو `height_mm > page.printable_height_mm`.
- التحقق بعد التدرج: `measured_mm = ink_height_px * (height_mm / mask_height)` ويجب أن يحقق `|measured_mm - target_height_mm| <= max(0.05, 25.4 / dpi)`.
- حساب الدقة الفعالة يستخدم الأبعاد الفعلية للعمل الفني الموضوع (أو صندوق الحبر المكافئ غير المقصوص) لا المستطيل المقصوص للعرض، ويعيد `null` إذا أي بُعد `<= 0` أو غير منتهٍ (`NaN`/`Infinity`).

---

## 4. معايير القبول (Acceptance Criteria) — إجبارية

- [ ] AC1: تصدير PDF بـ `"target_height_mm"` يضبط ارتفاع الحبر المقاس فعلياً من الـ PDF (عبر `tool/qa_film.py --expect-height-mm`) ضمن `± max(0.05 mm, 1 device px)` مع `0 px` انحراف ريجستريشن.
- [ ] AC2: تمرير `"target_width_mm"` و`"target_height_mm"` معاً في `spec_json` يرفض بـ `PP_ERR_INVALID_ARG` في النواة، ويرمي `ArgumentError` في `PrepressExportSpec`. كما تُرفض قيم `<= 0` أو `> 2000` أو غير الرقمية أو المتجاوزة لمنطقة الطباعة.
- [ ] AC3: `computeEffectiveDpi` يرجع القيم والشدة بدقة عند كل الحدود (`99.9 -> critical`, `100.0 -> warning`, `149.9 -> warning`, `150.0 -> ok`, `0 / NaN -> null`، ومثال `120×154` على طول `270 mm` ≈ `14.5 DPI` `critical`).
- [ ] AC4: شاشة التصدير تعرض اختيار المحور (عرض / طول) بالعربية RTL السليمة (وتقبل الأرقام العربية الهندية)، وتعرض شارة/بطاقة الدقة الفعالة في كل الأوضاع دون تعطيل زر التصدير، وتظهر تحذير تجاوز منطقة الطباعة عند `tooBig`.
- [ ] AC5: `flutter analyze` نظيف (`0` مشاكل)، `flutter test` ينجح بالكامل، `tool/build_native.ps1` ينجح، و`prepress_cli --selftest` ينجح بالكامل.
- [ ] AC6: لا تغييرات في `prepress_c_api.h` ولا `abi_version` ولا `IPdfWriter` ولا قطبية `Ink=255` في النواة / `Ink=0` في PDF.
- [ ] AC7: لا Python / HTTP / `Process` في مسار المنتج، ولا نصوص صلبة خارج `app_ar.arb` / `app_en.arb`.
- [ ] AC8: الحالات الحدية مغطاة: شبلونات خالية من الحبر، صورة أفقية تتجاوز العرض عند طلب طول معين، أرقام عربية، ودقة مصدر 0 أو سالبة.

---

## 5. الأثر التقني

| البُعد | التقييم |
|---|---|
| **الطبقات المتأثرة** | UI · Dart/State · Dart FFI wrapper · C++ (`src/core/project.cpp` و`tools/prepress_cli.cpp`) · Dev QA tool (`tool/qa_film.py`) |
| **وحدات PrepressCore** | 1 Core (`project.cpp` — parsing وplacement فقط) |
| **يمس الـ ABI؟** | ☑ لا — مفتاح اختياري داخل `spec_json` القائم فقط دون تعديل `prepress_c_api.h` أو أي `struct` |
| **يمس قطبية الأقنعة؟** | ☑ لا — `Ink=255` داخلياً والقلب في `IPdfWriter` فقط |
| **اعتمادية/ترخيص جديد؟** | ☑ لا |
| **الذاكرة** | صفر تخصيصات صور إضافية؛ يعيد استخدام نفس مصفوفات الأقنعة المجمّعة |
| **الخيوط** | يعمل داخل نفس worker isolate والـ PDF export job القائم |
| **التراجع** | عدم دمج أو التراجع عن فرع `feat/target-height-dpi-warning` |

---

## 6. خطة التنفيذ والاختبار

**خطوات صغيرة قابلة للمراجعة:**
1. تفصيل العقد في `VD/delegation/DELEG-FEAT-001-target-height-and-dpi-warning.md` واعتماده من المالك.
2. تنفيذ C++ في `project.cpp` + اختبارات `prepress_cli.cpp`، ثم `PrepressExportSpec` واختبارات `test/native/prepress_core_export_test.dart`.
3. تنفيذ `ExportFilm` (`computeEffectiveDpi`, `TargetSizeAxis`) + `ExportNotifier` + `NativePlateRepository` + `ExportScreen` + `ARB l10n` + اختبارات الوحدة والودجت.
4. توسيع `tool/qa_film.py` وتشغيل فحص PDF حقيقي بـ `--expect-height-mm`، ثم مراجعة مستقلة لكل البوابات.

**اختبارات مطلوبة:**

| النوع | الملف | ماذا يغطي |
|---|---|---|
| C++ (selftest) | `native/prepress_core/tools/prepress_cli.cpp` | `target_height_mm` صالح، رفض `<= 0` / `> 2000` / كلا المحورين / تجاوز منطقة الطباعة |
| FFI (Dart) | `test/native/prepress_core_export_test.dart` | تصدير PDF بـ `targetHeightMm`، رمي `ArgumentError` عند تمرير المحورين، رفض التجاوز |
| Unit (Dart) | `test/v2/export_notifier_test.dart` (واختبار الدقة الفعالة) | حدود `computeEffectiveDpi`، تبديل المحور في `ExportNotifier`، عدم إرسال المحورين معاً |
| Widget / RTL | `test/v2/export_preview_test.dart` | اختيار الطول بالعربية RTL، ظهور تحذير الدقة الفعالة للصور الضعيفة بدون منع التصدير |
| Dev QA | `tool/qa_film.py` | التحقق الفعلي من `union ink height` والتفاوت و`0 px` انحراف تسجيل على PDF حقيقي |

**أوامر التحقق:**
```powershell
flutter analyze
flutter test
powershell -ExecutionPolicy Bypass -File tool/build_native.ps1
native\prepress_core\build\bin\Release\prepress_cli.exe --selftest
```

---

## 7. قرار النطاق / التسعير (عند طلب عميل)

| البند | القرار |
|---|---|
| ما هو داخل الاتفاق الحالي؟ | إكمال عقد المقاس C5 (طول + عرض) وتحذير الدقة الفعالة ضمن M1 |
| ما يحتاج إضافة مدفوعة؟ | لا شيء |
| تقدير الجهد/الجدول | شريحة واحدة على فرع `feat/target-height-dpi-warning` |
| **موافقة المالك** | ☐ موافق ☐ مرفوض — التاريخ: |

---

## 8. سجل الحالة

| التاريخ | من | التغيير |
|---|---|---|
| 2026-12-15 | Antigravity (Architect) | إنشاء التذكرة وربطها بعقد `DELEG-FEAT-001` |
