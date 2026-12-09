# FEAT-001 — W9b: توسيع ABI للفصل والشبلونات + Film View

> **الحالة:** in-progress — S1/S2/S4/S5 مكتملة؛ المتبقي بنود التصدير المرتبطة بـ `pp_project_export_pdf` (AC3/AC5/AC11) وGoldens/القياس (AC9/AC10).
> المرجع السلوكي: `VD/research/RESEARCH-001-adobe-spot-separation.md` (الأدلة `E-01…E-38`).

---

## 1. البيانات الأساسية

| الحقل | القيمة |
|---|---|
| **الرقم** | FEAT-001 |
| **العنوان** | W9b — تعداد الشبلونات وخياراتها + معاينة الفيلم + Screen Optimizer |
| **النوع** | ميزة جديدة (توسيع ABI + واجهة) |
| **الأولوية** | P1 |
| **الحالة** | in-progress (S5 مكتمل — بنود التصدير مؤجلة إلى تنفيذ `export_pdf`) |
| **الطلب** | المالك — موافقة 2026-12-08 على توسيع ABI (additive) |
| **التاريخ** | 2026-12-08 |
| **الفرع** | `core/w8-pdf-export` |
| **المرحلة** | M1 |

---

## 2. القيمة والسبب

- **المشكلة التي يحلها:** الخطوة 1 في الواجهة تُنشئ قالب مطبعة فقط. لا يمكن للفني رؤية الشبلونات ولا تعديل LPI/الزاوية ولا تعطيل حبر قبل التصدير — أي أنه لا يستطيع اعتماد الفيلم.
- **النتيجة المتوقعة:** فتح التصميم → فصل → جدول شبلونات (اسم/تفعيل/LPI/زاوية/شكل النقطة/تغطية) → معاينة فيلم → تصدير PDF. بلا مغادرة التطبيق وبلا RIP.
- **لو تأجل، ما الضرر؟** يبقى W8 تصديراً أعمى: `pp_project_separate` و`pp_project_export_pdf` ما زالتا `PP_ERR_NOT_IMPLEMENTED`، فلا يوجد منتج قابل للتجربة.
- **هل يخدم بوابة M1؟** ☑ نعم — هو آخر حزمة قبل بوابة M1.

---

## 3. المتطلبات

**يجب أن يفعل (Must):**

1. **ABI (additive فقط، `PP_ABI_VERSION` يبقى 2):**
   - `pp_project_plate_count(project, uint32_t* out_count)`
   - `pp_project_plate_info(project, uint32_t index, PPPlateInfo* out_info)` — نسخة مهيكلة بـ `struct_size` + `abi_version`.
   - `pp_project_plate_set_options(project, uint32_t index, const PPPlateOptions* options)`
   - `pp_project_plate_proxy(project, uint32_t index, PPPixelBufferHandle* out_buffer)` — RGBA8 بحد 1500 px.
   - **S5 النهائي (بدل صيغة الاختزال القديمة `int32_t mode`):**
     - `PPPlateOptimizeMode` (`NEAREST=0` / `TARGET_COUNT=1` / `CLOSE_PAIRS=2`).
     - `PPPlateOptimizeOptions { struct_size, abi_version, mode, target_count, double max_delta_e }`.
     - `PPPlateMergeSuggestion { struct_size, abi_version, keep_plate_id, merge_plate_id, double delta_e, merged_coverage_permille, reserved }`.
     - `pp_project_plate_optimize(project, const PPPlateOptimizeOptions*, PPProgressFn, void*, PPJobHandle*)`، ثم `pp_project_plate_suggestion_count` / `pp_project_plate_suggestion(index)` / `pp_project_plate_merge(keep, merge)` / `pp_project_plate_split(plate_id)` / `pp_project_plate_merge_history_count`.
2. **`PPPlateInfo`:** `plate_id` · `ink_name[64]` UTF-8 · `ink_kind` (process/spot) · `ink_rgb` (0xRRGGBB، للعرض فقط) · `enabled` · `lpi` · `angle_deg` · `dot_shape` · `coverage_permille`.
   — الحقول مأخوذة من أعمدة جدول Illustrator الستة (`E-39`, `E-40`): أيقونة تفعيل، مربّع لون، اسم، تردد، زاوية، شكل نقطة. `ink_rgb` للواجهة فقط ولا يدخل الفيلم.
3. **الفصل الحقيقي:** `pp_project_separate` يعمل على الصورة المستوردة (Classificer W4 + K-Means Lab + PlateStore W5) بنفس ترتيب Process ثم Spot، مع `PPJobHandle` للإلغاء التعاوني وتقدّم عبر callback.
4. **القطبية:** كل الأقنعة داخلياً `Ink=255`؛ القلب الوحيد في `IPdfWriter`.
5. **الواجهة (خطوة 2):** شريط شبلونات + جدول خيارات + تقدّم/إلغاء + معاينة فيلم (Positive/Negative) عبر CustomPainter يفصل `View/Painter/Scene`.
6. **l10n:** كل نص عبر `AppLocalizations` (`app_ar.arb` / `app_en.arb`)، وRTL أولاً.

**لا يجب أن يفعل (Out of scope):**

- Halftone الفعلي (LPI/Angle/Dot Shape كمعالجة) — M2. نخزّن القيم فقط.
- Overprint / Trapping / White Underbase — M2.
- Solidity / Opacity — مفاهيم 8-bit لا معنى لها في فيلم 1-bit (E-34).
- Solidity أو أي تسمية من Adobe تُنسخ حرفياً في الـ ABI.
- أي Python/HTTP/Process.

**قواعد عمل دقيقة:**

- `Px = round(mm × DPI / 25.4)` و`pt = mm × 72 / 25.4` — لا تقريب مبكر (W7).
- `lpi ∈ [10, 300]` و`angle ∈ [0, 360)` تُفحص في الـ ABI وتُرفض بـ `PP_ERR_INVALID_ARG`.
- اسم الحبر الفارغ يُرفض في preflight (مطابق لمنطق Duotone، E-38).
- سقف عدد الشبلونات `PP_MAX_PLATES = 32` → `PP_ERR_LIMIT_EXCEEDED` (استلهام من E-14 لا نسخ الرقم 27).
- ترتيب الشبلونات في M1: من الأغمق إلى الأفتح حسب L* (عقد `SeparationEngine`) — لا يوجد تصنيف Process/CMYK بعد، وكل الشبلونات `PP_PLATE_KIND_SPOT`. ترتيب Process ثم Spot مؤجَّل إلى مرحلة الفصل CMYK.
- `params_json` محجوز في ABI v2: تُقبل `""` أو `"{}"` فقط، وأي محتوى آخر يُرفض بـ `PP_ERR_INVALID_ARG` بدل تجاهله صامتاً.
- **S5:** الافتراضي `close_pairs` و`max_delta_e = 6.0`؛ تُختبر الشبلونات المفعلة فقط، ويُحتفظ بالشبلونة الأعلى تغطية (التعادل → الأقل معرّفاً). `nearest` يدمج زوجاً واحداً، و`close_pairs` يكرر الدمج ما دام ΔE₀₀ ≤ الحد، و`target_count` يدمج حتى العدد المطلوب متجاهلاً الحد.
- **S5 merge/split:** دمج الأقنعة بـ OR (`Ink=255` يغلب)، وإعادة ترقيم المعرّفات، و`split` تراجع LIFO لآخر 4 عمليات دمج يعيد الأقنعة والبيانات الوصفية والترتيب بدقة. أي استيراد/فصل/تغيير تفعيل/دمج/فصل يُبطل قائمة الاقتراحات. الواجهة تعرض فكّ الدمج الأخير فقط بينما تحتفظ النواة بأربعة.

---

## 4. معايير القبول (Acceptance Criteria)

- [x] AC1: `pp_project_plate_count` يعيد 0 على مشروع بلا صورة، و`PP_ERR_INVALID_ARG` عند `out_count == NULL`. — مغطى في `prepress_cli --selftest`.
- [x] AC2: بعد الفصل على تصميم اختباري، `plate_count ≥ 1` وكل `ink_name` غير فارغ، والترتيب من الأغمق للأفتح حسب L*. — العدد والاسم مغطيان في selftest؛ ترتيب L* يغطيه CTest الداخلي لـ `SeparationEngine`.
- [ ] AC3: `plate_set_options` بتفعيل/تعطيل و LPI/زاوية يغيّر `PPPlateInfo` فوراً، و`export_pdf` يحترم `enabled=false` (لا صفحة للشبلونة المعطّلة). — **جزئي:** التغيير الفوري مغطى في selftest وجسر Dart؛ احترام `enabled` في التصدير ينتظر تنفيذ `pp_project_export_pdf`.
- [x] AC4: `plate_proxy` يعيد RGBA8 وأبعاده ≤ 1500 px ولا يغيّر الأقنعة الداخلية. — مغطى في selftest وجسر Dart: صورة 2000×4 تعطي معاينة 1500×3، وقراءة المعاينة مرتين تعطي نفس البايتات ونفس التغطية/اللون.
- [ ] AC5: اختبار قطبية: أقنعة داخلية `Ink=255`، وفيلم PDF `Ink=0` — كلاهما مغطى.
- [x] AC6: `PP_ERR_LIMIT_EXCEEDED` عند تجاوز 32 حبراً، ورسالة ARB واضحة في الواجهة. — مغطى في selftest/CTest، و`PlateFailureCode.limitExceeded` يصل من الـ worker ويعرض `separationLimitExceededTitle/Body` بالعربية (اختبار ودجت).
- [x] AC7: واجهة عربية RTL سليمة: الأرقام، النص المختلط، واسم الحبر اللاتيني داخل RTL. — مغطى في `test/v2/separation_screen_test.dart`: اتجاه RTL، أسماء `Spot N` اللاتينية داخل جدول عربي، وتنسيق النسب.
- [x] AC8: لا Python/HTTP/`Process` في مسار المنتج. — فحص `lib/v2/` بلا أي مطابقة.
- [ ] AC9: Goldens مقابل Python Oracle لأقنعة الفصل (أو مبرر موثق لغيابه).
- [ ] AC10: قياس فعلي لزمن الفصل على i5-6300U A3/4 ألوان/300 DPI، مسجّل في `PROGRESS.md`.
- [ ] AC11: `ink_rgb` يعود بقيمة ثابتة لكل شبلونة عبر الاستدعاءات، ولا يؤثر في بايتات الفيلم (اختبار: تغييره في الواجهة لا يغيّر PDF). — **جزئي:** الثبات عبر الاستدعاءات مغطى في جسر Dart؛ أثر PDF ينتظر التصدير.
- [x] AC12 (S5): Screen Optimizer يعرض تغطية الدمج ويقترح دمجاً حسب ΔE₀₀، ويعمل الدمج/الفصل على طبقتين مع إعادة الأقنعة والبيانات الوصفية والترتيب بدقة. — مغطى في `prepress_optimizer_tests` (25 فحصاً)، و`prepress_mask_tests` (84)، وselftest (117)، وجسر Dart (15/15)، و4 اختبارات notifier + اختبار ودجت للبطاقة.
- [ ] الحالات الحدية: صورة شفافة · حبر واحد · 33 حبراً · إلغاء أثناء الفصل · إعادة الفصل بعد تعديل الفرشاة.

---

## 5. الأثر التقني

| البُعد | التقييم |
|---|---|
| **الطبقات المتأثرة** | FFI · C++ · UI · Dart/State · PDF · Build |
| **وحدات PrepressCore** | 4 Separation · 5 Mask · 7 Production · 8 PDF |
| **يمس الـ ABI؟** | ☑ نعم — **additive**، موافقة المالك 2026-12-08؛ راجع `SOP-03`؛ لا كسر للنسخة 2 |
| **يمس قطبية الأقنعة؟** | ☑ لا تغيير في القاعدة، لكن ☑ اختبار إلزامي للحالتين |
| **اعتمادية/ترخيص جديد؟** | ☑ لا |
| **الذاكرة** | الشبلونات تبقى في C++، ولا يُرسل إلى Dart إلا proxy ≤1500 px؛ سقف 32 شبلونة يمنع الانفجار |
| **الخيوط** | worker pool `max(1, logical_cores-1)`؛ `cv::setNumThreads(1)` داخل الحلقات |
| **التراجع** | الوظائف الجديدة additive؛ تعطيل الخطوة 2 في الواجهة يعيد السلوك الحالي |

---

## 6. خطة التنفيذ والاختبار

**خطوات صغيرة قابلة للمراجعة:**

1. **S1 — ABI + PlateStore:** الهيدر (additive) + تطبيقات C++ + selftest في `prepress_cli` (بلا واجهة).
2. **S2 — Dart FFI bridge:** `lib/core/native/` + اختبارات smoke.
3. **S3 — الفصل الفعلي:** `pp_project_separate` + تقدّم/إلغاء + CTest.
4. **S4 — الواجهة:** step-2 (خيارات/تقدّم/إلغاء/شريط شبلونات/معاينة فيلم) + ARB + widget tests.
5. **S5 — Screen Optimizer:** `pp_project_plate_optimize` + اقتراحات في الواجهة.

كل خطوة: `analyze` + اختبارات + بناء النواة + `--selftest`، ثم عرض النتيجة قبل التالية.

**اختبارات مطلوبة:**

| النوع | الملف | ماذا يغطي |
|---|---|---|
| C++ (CTest) | `native/prepress_core/tests/` | count/info/options/proxy/limits/ordering |
| FFI Smoke | `test/native/` | تحميل + توقيعات جديدة + ABI version |
| Unit (Dart) | `test/v2/` | Notifier: تفعيل/تعطيل، LPI/زاوية، سقف |
| Widget | `test/v2/` | step-2 RTL + تقدّم/إلغاء + شريط الشبلونات |
| Golden vs Python | `test/golden/` | أقنعة الفصل |
| يدوي | Acrobat/Illustrator | مقاس الفيلم mm + القطبية + العلامات |

**أوامر التحقق:**
```powershell
flutter analyze
flutter test
powershell -ExecutionPolicy Bypass -File tool/build_native.ps1
native\prepress_core\build\bin\Release\prepress_cli.exe --selftest
```

---

## 7. قرار النطاق / التسعير

| البند | القرار |
|---|---|
| ما هو داخل الاتفاق الحالي؟ | W9b كاملة ضمن M1 |
| ما يحتاج إضافة مدفوعة؟ | لا شيء |
| تقدير الجهد/الجدول | 5 خطوات، كل خطوة جلسة مراجعة |
| **موافقة المالك** | ☑ موافق على توسيع الـ ABI — 2026-12-08 · ☑ S1 مكتمل — 2026-12-08 · ☑ S2 مكتمل — 2026-12-08 · ☑ S4 مكتمل — 2026-12-09 · ☑ S5 مكتمل — 2026-12-09 |

---

## 8. سجل الحالة

| التاريخ | من | التغيير |
|---|---|---|
| 2026-12-08 | وكيل | إنشاء الطلب من بحث RESEARCH-001 + PROGRESS W9b |
| 2026-12-08 | وكيل | S1 مكتمل: ABI additive + فصل K-Means فعلي + تعداد/خيارات/معاينة شبلونة. selftest 99/99، CTest 302/302، analyze نظيف، Flutter 63. تعديل قاعدة الترتيب إلى L* تصاعدي لأن M1 لا يصنّف Process/CMYK. |
| 2026-12-08 | وكيل | S2 مكتمل: جسر Dart (`PrepressPlateInfo`/`PrepressPlateOptions`/`separate`/`plateCount`/`plates`/`plateInfo`/`setPlateOptions`/`readPlateProxy`) + 10 اختبارات `test/native` (BMP مولّد برمجياً، سقف 1500 px، رفض المحجوز والحدود، ثبات القناع). `flutter test test/native` 21/21 وanalyze نظيف. **ملاحظة:** S3 (الفصل الفعلي) دُمج في S1 لأن دوال الـ ABI الجديدة تتطلب فصلًا حقيقيًا؛ التالي S4 واجهة الشبلونات والفيلم. |
| 2026-12-09 | وكيل | S4 مكتمل: شاشة الخطوة 2 (جدول شبلونات RTL، تفعيل/LPI/زاوية/شكل نقطة، تقدّم live وإلغاء تعاوني، معاينة فيلم Positive/Negative بـ CustomPainter). جلسة النواة في worker isolate واحد، والـ main يملك job slot + `NativeCallable.listener`؛ لا ABI جديد. `PlateFailureCode` يربط `PP_ERR_LIMIT_EXCEEDED` برسالة ARB. `test/v2` 47/47 · `test/native` 23/23 · full Flutter 89 + 2 skipped · selftest 99/99 · CTest 302/302 · analyze نظيف. |
| 2026-12-09 | وكيل | S5 مكتمل: Screen Optimizer حتمي في C++ (`screen_optimizer.*` — `nearest`/`target_count`/`close_pairs`، افتراضي ΔE₀₀ = 6.0، الاحتفاظ بالأعلى تغطية) + ABI additive (`PPPlateOptimizeOptions`، `PPPlateMergeSuggestion`، `optimize`/`suggestion_count`/`suggestion`/`merge`/`split`/`merge_history_count`) + `PlateStore` structural edits + دمج OR وفصل LIFO بعمق 4 واستعادة دقيقة. Dart: أنواع domain، أوامر worker، حالة `suggestions`/`optimizerRan`/`splitPlateId`/`canSplitMerge`، وبطاقة `ScreenOptimizerCard` في شاشة الفصل (حد ΔE₀₀، سطر اقتراح بالاسم وΔE والتغطية، دمج، فك آخر دمج). الأرقام: selftest **117/117** · CTest **342/342** (54 ألوان + 52 فصل + 84 أقنعة + 25 optimizer + 83 هندسة + 44 PDF) · `test/v2` **52/52** · `test/native` **26/26** · full Flutter **97 + 2 skipped** · analyze نظيف. بلا bump للـ ABI. |
