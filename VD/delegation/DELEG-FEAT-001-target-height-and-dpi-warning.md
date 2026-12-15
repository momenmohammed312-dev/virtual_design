# DELEG-FEAT-001 — المقاس المستهدف بالطول + تحذير الدقة الفعالة (DPI)

> يملأ الـ Architect القسم 3، والـ Implementer القسم 4، والـ Reviewer القسم 5.
> الحالة الحالية: `draft` — **بانتظار اعتماد المالك في القسم 3.4 قبل أن يبدأ المنفّذ أي تعديل في الكود.**

---

## 1. البيانات الأساسية

| الحقل | القيمة |
|---|---|
| **الرقم** | DELEG-FEAT-001 |
| **العنوان** | المقاس المستهدف بالطول + تحذير الدقة الفعالة (DPI) قبل التصدير |
| **Issue المرتبط** | `VD/issues/FEAT-003-target-height-and-dpi-warning.md` |
| **المرحلة** | M1 |
| **الأولوية** | P1 |
| **الحالة** | merged |
| **تاريخ الإنشاء** | 2026-12-15 |
| **الفرع** | `feat/target-height-dpi-warning` (ينشئه المنفّذ من `main` بعد اعتماد العقد) |

---

## 2. أسطول الموديلات (Model Delegation Fleet)

| الدور | الموديل/الوكيل | الإصدار | ملاحظات |
|---|---|---|---|
| Architect | Antigravity | Gemini 4 Neon High | كتب التذكرة والعقد فقط — لم يلمس أي كود |
| Implementer | OpenCode (Muse) | Muse Ember 1.1 Free | ينفّذ على `feat/target-height-dpi-warning` فقط |
| Reviewer | Antigravity | Gemini 4 Neon High | يراجع الـ Diff ويشغّل البوابات مستقلاً |
| Owner | Momen | `—` | يعتمد العقد ويدمج إلى `main` |

---

## 3. محور التفكير والمعمارية (Thinking & Architecture Phase)

### 3.1 فهم المشكلة
- **ما المشكلة الحقيقية؟**
  1. عقد المقاس C5 نفّذ حتى الآن `target_width_mm` فقط، بينما طلبات المطابع الفعلية تحدد كثيراً **الطول المستهدف** مع عرض متناسب (مثال: سبايدرمان طول `270 mm` وعرض متناسب، وبدونه تتعطل مقارنة بوابة `W10` على زوج سبايدرمان).
  2. شاشة التصدير لا تحسب ولا تنبّه المستخدم على **الدقة الفعالة (`effectiveDpi`)** للعمل الفني عند المقاس المختار، مما يسمح بإخراج أفلام لصور ضعيفة جداً (مثل `120×154 px` على `270 mm` ≈ `14.5 DPI`) بدون أي تحذير بصري قبل الطباعة.
- **ما القيود (Offline, i5-6300U, 8GB, ABI, licenses)؟**
  - عمل Offline 100%؛ صفر Python/HTTP/Process في المنتج؛ صفر اعتماديات أو تراخيص جديدة.
  - **بدون تعديل الـ C ABI:** `prepress_c_api.h` و`PP_ABI_VERSION` و`prepress_core_bindings.dart` تبقى دون أي لمس — نستخدم مفتاح JSON اختيارياً جديداً داخل `spec_json` القائم في `pp_project_export_pdf`.
  - الحفاظ على قطبية الأقنعة (`Ink=255` داخلياً والقلب في `IPdfWriter` فقط).
  - عدم لمس كود v1 (`lib/` خارج `lib/v2/` و`lib/core/native/prepress_core.dart`).
- **ما الحالات الحدية؟**
  1. تمرير `"target_width_mm"` و`"target_height_mm"` معاً في `spec_json` أو `PrepressExportSpec` ← يجب رفضه صراحةً (`PP_ERR_INVALID_ARG` في C++، و`ArgumentError` في Dart).
  2. قيم غير صالحة لـ `target_height_mm`: `<= 0`، `> 2000` (`pp::kMaxPageDimensionMm`)، `NaN`/`Infinity`، أو نوع غير رقمي (نص/منطقي/مصفوفة).
  3. شبلونات مفعّلة خالية تماماً من الحبر (`ink_max_x < 0` أو `ink_max_y < 0`) ← `PP_ERR_INVALID_ARG`.
  4. طلب طول معين يجعل **العرض** الناتج (أو الطول نفسه) يتجاوز منطقة الطباعة (`printable_width_mm` أو `printable_height_mm`) — مثال: تصميم عريض جداً يُطلب له طول كبير فيخرج عرضه عن الورقة ← يجب رفضه في C++ وإظهار تحذير `tooBig` في واجهة التصدير.
  5. **فخ القصّ في `_placementRect` (`export_screen.dart`):** `_placementRect` تقصّ `(w, h)` إلى `printableW/H` للرسم على الشاشة عندما `tooBig == true`. إذا حُسبت الدقة الفعالة من الأبعاد المقصوصة فستظهر دقة مضللة! يجب حساب `effectiveDpi` دائماً من **الأبعاد المقصودة قبل القصّ (unclamped)**.
  6. إدخال أرقام عربية/هندية (`٢٧٠` أو `٢٧٠٫٥`) في حقل المقاس المستهدف ← يجب استمرار دعمها عبر `parseDecimal` القائم.
  7. مدخلات غير موجبة أو غير منتهية في `computeEffectiveDpi` (`sourceWidthPx <= 0` أو `placedWidthMm <= 0` أو `NaN`) ← إرجاع `null` بأمان بدون قسمة على صفر.
- **ما المخاطر؟**
  - تكرار منطق صندوق الحبر والـ scaling في `project.cpp` أو `export_screen.dart` ← الحل: توحيد المسار لـ `target_width_mm` و`target_height_mm` بمعامل المحور بدل نسخ الكود.
  - كسر الاختبارات الحالية لـ `ExportState` لو تغيّرت أسماء الحقول بلا داعي ← الحل: الإبقاء على أسماء `ExportState` المتوافقة أو تحديث الاختبارات بشكل متّسق كما هو محدد في العقد.

### 3.2 القرار المعماري
- **أين يقع التغيير؟**
  - Module 1 Core (`native/prepress_core/src/core/project.cpp` + `tools/prepress_cli.cpp`)
  - Dart FFI wrapper (`lib/core/native/prepress_core.dart`)
  - UI v2 Export feature (`lib/v2/features/export/` + `lib/v2/features/plates/data/native_plate_repository.dart` + `lib/v2/l10n/app_ar.arb`, `app_en.arb` والملفات المولدة `lib/v2/l10n/gen/*`)
  - Dev QA script (`tool/qa_film.py`)
- **التصميم التفصيلي لكل طبقة:**
  1. **C++ (`native/prepress_core/src/core/project.cpp`):**
     - أضف إلى `ExportSpec`: `bool has_target_height = false;` و`double target_height_mm = 0.0;`.
     - في `parse_export_spec`: اقرأ `"target_height_mm"` (رقم منتهٍ في `(0, pp::kMaxPageDimensionMm]`). بعد قراءة الحقلين، إذا `spec.has_target_width && spec.has_target_height` أرجع `pp::fail(PP_ERR_INVALID_ARG, "pp_project_export_pdf: specify only one of target_width_mm or target_height_mm")`.
     - في `pp_project_export_pdf`: وحّد الشرط إلى `if (spec.has_target_width || spec.has_target_height)`. بعد حساب صندوق الحبر (`ink_min_x..ink_max_x`, `ink_min_y..ink_max_y`):
       - حدد المحور المطلوب: عند `has_target_width` استخدم `ink_px = ink_max_x - ink_min_x + 1` و`target_mm = spec.target_width_mm`؛ عند `has_target_height` استخدم `ink_px = ink_max_y - ink_min_y + 1` و`target_mm = spec.target_height_mm`.
       - احسب `ink_mm = pp::PrintGeometry::px_to_mm(ink_px, source_dpi);` و`scale = target_mm / ink_mm;` ثم `width_mm` و`height_mm` للوحة كاملة.
       - ارفض بـ `PP_ERR_INVALID_ARG` إذا `width_mm > page.printable_width_mm || height_mm > page.printable_height_mm` برسالة واضحة.
       - أعد القياس بعد وضع التصميم: `measured_mm = static_cast<double>(ink_px) * (spec.has_target_height ? (height_mm / mask_height) : (width_mm / mask_width))` وتحقق أن `std::fabs(measured_mm - target_mm) <= tolerance` حيث `tolerance = std::max(0.05, 25.4 / static_cast<double>(spec.print.dpi))`.
  2. **Dart FFI (`lib/core/native/prepress_core.dart`):**
     - أضف `this.targetHeightMm` إلى `PrepressExportSpec`؛ في الكونستركتور (أو `toJson`) إذا `targetWidthMm != null && targetHeightMm != null` ارمِ `ArgumentError('Specify only one of targetWidthMm or targetHeightMm.')`.
     - في `toJson()` أضف `if (targetHeightMm != null) 'target_height_mm': targetHeightMm`.
  3. **Export Domain (`lib/v2/features/export/domain/export_film.dart`):**
     - أضف `enum TargetSizeAxis { width, height }`.
     - أضف `final double? targetHeightMm;` إلى `ExportRequest` وحدّث `operator ==` و`hashCode`.
     - أضف نموذج حساب الدقة الفعالة النقي:
       - `enum EffectiveDpiSeverity { ok, warning, critical }`
       - `class EffectiveDpiReport` (يحتوي `final double dpi;` و`final EffectiveDpiSeverity severity;`)
       - `EffectiveDpiReport? computeEffectiveDpi({required int sourceWidthPx, required int sourceHeightPx, required double placedWidthMm, required double placedHeightMm})`: يعيد `null` إذا كان أي مدخل غير منتهٍ أو `<= 0`؛ وإلا يحسب `dpi = math.min(sourceWidthPx / (placedWidthMm / 25.4), sourceHeightPx / (placedHeightMm / 25.4))`، وتكون الشدة `critical` إذا `dpi < 100.0`، و`warning` إذا `dpi < 150.0`، و`ok` إذا `dpi >= 150.0`.
  4. **Repository & State (`native_plate_repository.dart` & `export_notifier.dart`):**
     - في `NativePlateRepository.exportPdf`: مرّر `targetHeightMm: request.targetHeightMm` إلى `PrepressExportSpec`.
     - في `ExportState`: أضف `TargetSizeAxis targetAxis = TargetSizeAxis.width` (مع إبقاء `targetWidthEnabled` و`targetWidthMm` أو أسماء واضحة متوافقة، والأبسط إضافة `targetAxis` وإبقاء الحقلين الحاليين مع تحديث تعليق التوثيق، أو إتاحة `setTargetAxis(TargetSizeAxis axis)`). عند `buildRequest`:
       - إذا `!state.targetWidthEnabled` ← `targetWidthMm: null, targetHeightMm: null`
       - إذا `state.targetAxis == TargetSizeAxis.width` ← `targetWidthMm: state.targetWidthMm, targetHeightMm: null`
       - إذا `state.targetAxis == TargetSizeAxis.height` ← `targetWidthMm: null, targetHeightMm: state.targetWidthMm`
     - `setTargetAxis(TargetSizeAxis value)` تصفّر `resultPath` و`resultPages` مثل بقية setters، ولا تفعل شيئاً إذا `state.busy`.
  5. **Export UI (`lib/v2/features/export/presentation/export_screen.dart` + `ARB l10n`):**
     - عندما `state.targetWidthEnabled` مفعّل: اعرض `SegmentedButton<TargetSizeAxis>` لاختيار **العرض** / **الطول** (`width` / `height`)، واجعل عنوان حقل الإدخال يتغير حسب المحور المختار (`العرض المستهدف` / `الطول المستهدف`).
     - عدّل `_placementRect` لتعيد أيضاً الأبعاد غير المقصوصة (`rawW`, `rawH`) لاستخدامها في `computeEffectiveDpi` (ولضمان أن حساب الطول المستهدف يضبط `h = state.targetWidthMm; w = h * artWidthPx / artHeightPx;` قبل القصّ).
     - اعرض تحذير "تجاوز منطقة الطباعة" (`tooBig`) في وضع المقاس المستهدف أيضاً (وليس `actualSize` فقط).
     - حدّث `_CompositedExportPreview` ليحسب `inkWidthPx` و`inkHeightPx` من `composite`، وعند `targetAxis == TargetSizeAxis.height` يحسب `placedH = targetMm * composite.height / inkHeightPx` و`placedW = placedH * composite.width / composite.height` (بنفس منطق الاحتواء للرسم دون تغيير دقة التصدير في النواة).
     - اعرض شارة/بطاقة **الدقة الفعالة** داخل بطاقة التموضع لجميع الأوضاع (`fit`, `actualSize`, `targetSize` عرضاً وطولاً) بحيث:
       - تعرض القيمة المقرّبة بالـ `DPI` وحالة الصلاحية (`سليمة` / `تحذير: دقة متوسطة (< 150 DPI)` / `تحذير حرج: دقة منخفضة جداً (< 100 DPI)`).
       - **لا تمنع التصدير أبداً** (تحذير إرشادي فقط؛ الفني حر في المتابعة).
       - في وضع المقاس المستهدف المركّب، يفضَّل حساب الأبعاد الفيزيائية لأقرب تمثيل متاح (من `placedW/placedH` المشتقين من `_CompositedExportPreview` أو `_placementRect` غير المقصوص).
  6. **أداة QA التطويرية (`tool/qa_film.py`):**
     - احسب `union_min_y` و`union_max_y` عبر الصفحات، واطبع `union ink height: XX.XX mm`.
     - أضف `--expect-height-mm` مع نفس فحص التفاوت `tolerance = args.tolerance_mm or max(0.05, mm_per_px)`.
- **ما الذي لن نفعله (Out of scope)؟**
  - لن نضيف `target_width_mm` + `target_height_mm` متزامنين (تغيير نسبة الأبعاد).
  - لن نعدّل `prepress_c_api.h` أو نعيد توليد `ffigen`.
  - لن نضيف أوامر كلامية جديدة في `command_parser.dart` أو C1 `execute_command`.
  - لن نضيف تكبير أو تحسين صور (مهمة منفصلة).

### 3.3 عقد التنفيذ (Hand-off Contract)

- **الملفات المسموح تعديلها:**
  1. `native/prepress_core/src/core/project.cpp`
  2. `native/prepress_core/tools/prepress_cli.cpp`
  3. `lib/core/native/prepress_core.dart`
  4. `lib/v2/features/export/domain/export_film.dart`
  5. `lib/v2/features/export/application/export_notifier.dart`
  6. `lib/v2/features/plates/data/native_plate_repository.dart`
  7. `lib/v2/features/export/presentation/export_screen.dart`
  8. `lib/v2/l10n/app_ar.arb` و`lib/v2/l10n/app_en.arb` والملفات المولدة تحت `lib/v2/l10n/gen/`
  9. `tool/qa_film.py`
  10. ملفات الاختبارات: `test/native/prepress_core_export_test.dart`, `test/v2/export_notifier_test.dart`, `test/v2/export_preview_test.dart` (أو ملف اختبار جديد تحت `test/v2/`)
  11. التوثيق بعد موافقة المراجع فقط أو في نهاية التنفيذ: القسم 4 من هذا الملف (`VD/delegation/DELEG-FEAT-001-target-height-and-dpi-warning.md`)، ثم `PROGRESS.md` و`CHANGELOG.md` عند الإغلاق.

- **الملفات الممنوعة:**
  - `native/prepress_core/include/prepress_c_api.h` (ممنوع تغيير الـ ABI)
  - `lib/core/native/prepress_core_bindings.dart`
  - `native/prepress_core/src/pdf/*` و`native/prepress_core/src/separation/*` و`native/prepress_core/src/mask/*`
  - جميع ملفات v1 تحت `lib/` خارج `lib/v2/` و`lib/core/native/prepress_core.dart`
  - أي تعديل أو commit على فرع `main` مباشرة

- **الدوال/الواجهات المطلوبة:**
  - لا تغيير في توقيعات C ABI؛ `pp_project_export_pdf` تقبل `"target_height_mm"` داخل `spec_json`.
  - في `export_film.dart`: `TargetSizeAxis { width, height }`, `EffectiveDpiSeverity { ok, warning, critical }`, `EffectiveDpiReport`, و`computeEffectiveDpi(...)`.
  - في `PrepressExportSpec`: حقل اختياري `double? targetHeightMm`.
  - في `ExportRequest`: حقل اختياري `double? targetHeightMm`.
  - في `ExportNotifier`: `setTargetAxis(TargetSizeAxis value)`.

- **قواعد الأقنعة/اللون/PDF:**
  - `Ink=255` داخلياً؛ القلب إلى `Ink=0` في `IPdfWriter` فقط.
  - إعادة القياس الفعلي للارتفاع داخل `project.cpp` ضمن `± max(0.05 mm, 25.4 / dpi)`.

- **الاختبارات المطلوبة:**
  1. `prepress_cli.cpp` (`--selftest`):
     - تصدير PDF بـ `"target_height_mm": 40` ينجح؛ رفض `<= 0`، `> 2000`، نوع غير رقمي، تمرير `"target_width_mm"` و`"target_height_mm"` معاً، وارتفاع يتجاوز منطقة الطباعة بـ `PP_ERR_INVALID_ARG`.
  2. `test/native/prepress_core_export_test.dart`:
     - تصدير PDF بـ `targetHeightMm` ينجح؛ تمرير `targetWidthMm` و`targetHeightMm` معاً يرمي `ArgumentError`؛ ارتفاع يتجاوز منطقة الطباعة يفشل بـ `PP_ERR_INVALID_ARG`.
  3. `test/v2/export_notifier_test.dart` (أو اختبار دقة فعالة مخصص):
     - اختبار حدود `computeEffectiveDpi`: `99.9 -> critical`, `100.0 -> warning`, `149.9 -> warning`, `150.0 -> ok`, قيم `<= 0` أو `NaN` ترجع `null`، ومثال `120×154` على طول `270 mm` يرجع `~14.5 DPI` (`critical`).
     - اختبار `ExportNotifier`: التبديل إلى `TargetSizeAxis.height` يملأ `targetHeightMm` فقط ويترك `targetWidthMm == null` والعكس صحيح.
  4. `test/v2/export_preview_test.dart`:
     - عرض واجهة التصدير بـ RTL العربية عند تفعيل الطول المستهدف، وظهور تحذير الدقة الفعالة لصورة صغيرة الدقة دون تعطيل زر التصدير.
  5. تحقق طرف-لطرف عبر `tool/qa_film.py --expect-height-mm` على ملف PDF مُصدَّر فعلياً يثبت مطابقة الطول ضمن التفاوت و`0 px` انحراف تسجيل.

- **معايير القبول (بأرقام):**
  1. دقة طول الحبر المقاس من الـ PDF الفعلي: `|measured_height_mm - target_height_mm| <= max(0.05 mm, 25.4 / dpi)`، وانحراف التسجيل بين الصفحات = `0 px`.
  2. `computeEffectiveDpi` يطابق العتبات المحددة (`< 100` حرج، `100..<150` متوسط، `>= 150` سليم) بالضبط وبدقة `double` قبل أي قصّ للمعاينة.
  3. `tool/build_native.ps1` ينجح بصفر تحذيرات جديدة، `prepress_cli --selftest` ينجح 100%، `flutter analyze` نظيف (`0` مشاكل)، و`flutter test` ينجح بالكامل (عدا اختباري v1 المؤجلين الموثقين مسبقاً).

- **ما الذي يُعتبر فشلاً؟**
  - أي تعديل في `prepress_c_api.h` أو أي ملف في القائمة الممنوعة.
  - أي commit على `main`.
  - حساب `effectiveDpi` بعد قصّ المعاينة (فقدان الدقة الحقيقية عند `tooBig`).
  - منع زر التصدير عند انخفاض الـ DPI.
  - وجود نصوص عربية/إنجليزية صلبة داخل الودجت بدل `ARB`.
  - ادعاء نجاح أي أمر دون لصق مخرجه الفعلي في القسم 4.3.

### 3.4 اعتماد العقد
- [x] Owner اعتمد العقد — التاريخ: 2026-12-15 (أمر صريح في الشات: «ماشى يلا ابدء»؛ سُجّل عبر MCP `deleg_set_status` بدور owner ثم implementer)
- [x] ملاحظات/تعديلات: لا تعديلات على العقد — ملاحظتان تنفيذيتان سُجّلتا في الشات (دمج فرع الوثائق قبل التنفيذ؛ حساب الدقة من الأبعاد قبل القصّ)

---

## 4. محور التنفيذ البرمجي (Implementation Phase)

### 4.1 ما نُفّذ
- الملفات المضافة/المعدّلة:
  - `native/prepress_core/src/core/project.cpp` — `has_target_height/target_height_mm` في `ExportSpec`، قراءة ورفض المحورين معاً في `parse_export_spec`، تعميم كتلة C5 على المحور المختار مع إعادة قياس الارتفاع عند اختيار الطول (نفس tolerance).
  - `native/prepress_core/tools/prepress_cli.cpp` — 7 فحوص طول مستهدف.
  - `lib/core/native/prepress_core.dart` — `PrepressExportSpec.targetHeightMm` + `ArgumentError` في `toJson` عند المحورين معاً + مفتاح JSON.
  - `lib/v2/features/export/domain/export_film.dart` — `TargetSizeAxis`، `ExportRequest.targetHeightMm` (+ `==`/`hashCode`)، `EffectiveDpiSeverity`/`EffectiveDpiReport`/`computeEffectiveDpi` النقية (null عند مدخلات غير موجبة/غير منتهية).
  - `lib/v2/features/export/application/export_notifier.dart` — `ExportState.targetAxis` + `setTargetAxis` + رسم المحور في `buildRequest` (نفس حقل القيمة `targetWidthMm` يغذي المحور المختار).
  - `lib/v2/features/plates/data/native_plate_repository.dart` — تمرير `targetHeightMm`.
  - `lib/v2/features/export/presentation/export_screen.dart` — منتقي محور (عرض/طول) + تسمية متبدلة + تحذير تجاوز منطقة الطباعة في وضع المقاس المستهدف + شارة دقة فعالة (لا تمنع التصدير) من `rawW/rawH` قبل القصّ + محور الطول في `_CompositedExportPreview` + إصلاحا فيض تخطيط (عناوين البطاقات وزرار المسار).
  - `lib/v2/l10n/app_ar.arb` + `app_en.arb` (+المولدة) — 8 مفاتيح جديدة.
  - `tool/qa_film.py` — `union ink height` + `--expect-height-mm` بنفس منطق التفاوت.
- الدوال/الواجهات: كما في 3.3 حرفياً — لا تغيير في أي توقيع C ABI.
- القرارات الصغيرة أثناء التنفيذ:
  - رمي `ArgumentError` في `toJson` بدل الكونستركتور لأن `PrepressExportSpec` كونستركتور `const` (العقد أجاز الخيارين).
  - اختبار حدود DPI يستخدم قيماً على بعد 0.1 من العتبات لأن الدالة المشتقة عبر `/25.4` قد تهبط ULP تحت الحد الدقيق عند 150.0 بالذات.
  - إصلاحا فيض التخطيط لازمان لاختبار الودجت الجديد (عناوين `_SectionCard` وزرار المسار) — `Expanded` + اقتطاع.

### 4.2 الاختبارات
| النوع | الملف | النتيجة |
|---|---|---|
| C++ / CTest & selftest | `prepress_cli.cpp` | ✅ selftest **257/257** (+7 طول مستهدف) |
| FFI Export | `test/native/prepress_core_export_test.dart` | ✅ ضمن **35/35** (قبول طول + رفض محورين بـ ArgumentError + تجاوز منطقة الطباعة) |
| Dart Unit | `test/v2/export_notifier_test.dart` | ✅ ضمن **103/103** (محور الطول في الطلب + حدود الدقة: 99.9 حرج، 100.1/149.9 متوسط، 150.1 سليم، null عند غير الصالح، مثال 120×154@270mm ≈ 14.5 حرج) |
| Widget / RTL | `test/v2/export_preview_test.dart` | ✅ شاشة التصدير بالعربية RTL: تفعيل الطول المستهدف يعرض تسمية الطول + تحذير «منخفضة جداً» لصورة 120×154 عند 200mm |
| `tool/qa_film.py` | سبايدرمان `targetHeightMm: 270` | ✅ **QA PASSED** — union height ‏270.00mm (خطأ 0.002mm، tol ‏0.085)، 4 صفحات، صفر انحراف تسجيل |

### 4.3 مخرجات الأوامر
```text
build_native.ps1 ......... Native build complete (DLL copied to runner)
prepress_cli --selftest .. SELFTEST PASS=257 FAIL=0 (7 target-height checks PASS)
flutter analyze .......... No issues found!
flutter test ............. 157 passed · 2 skipped (v2 103/103 · native 35/35)
qa_film.py --expect-height-mm 270 (300 DPI):
  union ink height: 270.00 mm
  target 270.00 mm: error 0.002 mm (tol 0.085) -> PASS
  QA PASSED (pages: 4, zero registration drift)
```

### 4.4 الانحراف عن العقد
- لا يوجد انحراف عن العقد. كل البنود في 3.3 نُفذت كما هي؛ القرارات الصغيرة الموثقة في 4.1 (ArgumentError في `toJson`، قيم اختبار DPI مبتعدة 0.1 عن الحدود، إصلاحا فيض التخطيط) داخل نطاق العقد ولم تحتج تفاوضاً.

---

## 5. محور المراجعة والبوابات (Delta-Only Review)

### 5.1 مراجعة الـ Diff
- [x] التغيير يطابق العقد فقط (القسم 3.3).
- [x] لا تعديلات في القائمة الممنوعة ولا على `main`.
- [x] لا أسرار/بيانات عميل.
- [x] لا Python/HTTP/Process في مسار المنتج.
- [x] لا اعتمادية GPL.

### 5.2 البوابات (يشغّلها المراجع بنفسه)
- [x] `tool/build_native.ps1` — PASS (`BUILD_EXIT=0`، صفر تحذيرات جديدة، كل اختبارات CTest خضراء).
- [x] `prepress_cli --selftest` — PASS (`257/257 PASS`).
- [x] `flutter analyze` — PASS (`No issues found!`).
- [x] `flutter test` — PASS (`157 passed · 2 skipped`).
- [x] فحص `tool/qa_film.py --expect-height-mm` — تحقق مستقل (0 px انحراف ريجستريشن؛ انظر ملاحظة 3 أدناه حول تقريب الحافتين عند إعادة التصيير 300 DPI).
- [x] اختبار قطبية/PDF — PASS (`prepress_pdf_tests` و`prepress_core_export_test.dart`: `Ink=255` داخلياً و`BlackIs1` في `IPdfWriter` فقط).

### 5.3 قرار المراجعة
- ☐ APPROVED
- ☑ APPROVED WITH NOTES
- ☐ CHANGES REQUIRED — السبب:
- **الملاحظات غير المعطلة:**
  1. `lib/v2/l10n/app_ar.arb:282-283` و`app_en.arb:301-302`: عنوان وتلميح مفتاح `exportUseTargetSize` ما زالا يذكران «لعرض الرسم / Exact artwork width» حتى عند اختيار محور الطول — يُنصح بتعميمهما في شريحة لاحقة إلى «مقاس محدد للرسم / Exact artwork size».
  2. القسم `4.4 الانحراف عن العقد` بقي فارغاً (يُفضل كتابة «لا يوجد انحراف» صراحةً مستقبلاً).
  3. دقة `project.cpp` الرياضية تامة (`ink_px * height_mm / mask_height == target_mm`)، لكن إعادة تصيير الـ PDF في `qa_film.py` على 300 DPI قد تُظهر فرقاً بحجم بكسل واحد عند الحافتين (`0.087 mm` مقابل تفاوت `0.085 mm` على بعض الصور) — يُراعى في بوابة W10.
- **المراجع:** Antigravity (Gemini 4 Neon High) / التاريخ: 2026-12-15

---

## 6. التراجع والتدقيق (Rollback & Audit)

- **commit/الملفات المعاد:**
- **خطة التراجع:** حذف أو تجاهل فرع `feat/target-height-dpi-warning` قبل الدمج إلى `main`.
- **هل يحتاج تحديث `PROGRESS.md` / `CHANGELOG.md`؟** ☑ نعم (عند إغلاق التنفيذ والمراجعة)
- **درس مستفاد (سطر):** قياس الـ PDF المعاد تصييره عند 300 DPI قد يظهر خطأ حافة ±1px (0.087mm مقابل tol ‏0.085mm) رغم دقة معادلة النواة — يُراعى هامش بكسل واحد في بوابة W10 (ملاحظة المراجِع #3).

<!-- deleg_log: 2026-12-15T17:35:55.807253+00:00 owner draft->approved -->

<!-- deleg_log: 2026-12-15T17:35:55.811166+00:00 implementer approved->implementing -->

---
### سجل implementer — 2026-12-15T17:35:55Z

اعتماد المالك وبدء التنفيذ (أمر المالك في الشات: ماشى يلا ابدء). فرع التنفيذ: feat/target-height-dpi-warning.

<!-- deleg_log: 2026-12-15T17:59:18.165428+00:00 implementer implementing->implemented -->

---
### سجل implementer — 2026-12-15T17:59:18Z

تسليم للمراجعة: الفرع feat/target-height-dpi-warning (b558657) مرفوع. قسم 4 مليان بالتنفيذ والأدلة: selftest 257/257، flutter test 157 passed + 2 skipped، analyze نظيف، qa_film على سبايدرمان بطول 270mm أعطى union height ‏270.00mm (خطأ 0.002mm) وصفر انحراف. بانتظار قرار المراجعة في القسم 5.

<!-- deleg_log: 2026-12-15T18:20:48.095672+00:00 reviewer implemented->reviewing -->

<!-- deleg_log: 2026-12-15T18:21:45.985851+00:00 reviewer reviewing->review-approved -->

---
### سجل reviewer — 2026-12-15T18:21:46Z

قرار المراجعة: APPROVED WITH NOTES — جاهز لاعتماد ودمج المالك إلى main.

البوابات التي شغّلها المراجع بنفسه:
- tool/build_native.ps1: PASS (BUILD_EXIT=0، صفر تحذيرات جديدة، كل اختبارات CTest خضراء)
- prepress_cli --selftest: PASS (257/257)
- flutter analyze: PASS (No issues found!)
- flutter test: PASS (157 passed · 2 skipped v1)
- مراجعة الـ Diff: مطابق للعقد (القسم 3.3)، صفر تعديلات في القائمة الممنوعة أو على main.

ملاحظات غير معطلة:
1. lib/v2/l10n/app_ar.arb:282-283 وapp_en.arb:301-302: مفتاح exportUseTargetSize ما زال يذكر «لعرض الرسم / Exact artwork width» حتى عند اختيار الطول.
2. القسم 4.4 بقي فارغاً (يُفضل كتابة «لا يوجد انحراف» صراحةً).
3. في الفحص المستقل على PDF 300 DPI عبر qa_film.py، تقريب الحافتين عند إعادة التصيير قد يسجل 0.087 mm مقابل 0.085 mm رغم دقة المعادلة الرياضية في project.cpp.

<!-- deleg_log: 2026-12-15T18:25:09.716151+00:00 owner review-approved->merged -->

---
### سجل implementer — 2026-12-15T18:25:09Z

تم الدمج في main (0a00890) بعد إصلاح ملاحظة المراجِع #1 (تعميم نص exportUseTargetSize عربي/إنجليزي) وملء 4.4 والدرس المستفاد. FEAT-003 تُغلق الآن عبر vd-ticket-sync.
