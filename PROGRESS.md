# PROGRESS — Virtual Design v2

> **مصدر الحقيقة لحالة التنفيذ.** يُحدّث بعد كل مهمة أو مرحلة، وليس بعد "اكتمال المشروع".
> آخر تحديث: **2026-12-10** · الفرع: `core/w8-pdf-export` · خط الأساس: `6f25f90` + W2 (`bead126`) + W3 (`cbc297e`) + W4 (`b6ec71b`) + W5 (`e72a70c`) + W7 (`ac8ed7d`) + W8 (`9de0995`) + W9a (`0d18608`، غير مدموج بعد) + W9b S1 (`2c61d94`/`1704897`) + S2 (`7498f4f`/`c97d4e0`) + S4 (`bd8c58b`) + S5 (`e025203`) + W6 (`f89a9de`) + تصدير النواة (`cae083f`) + واجهة التصدير (`3aa97e7`) + إصلاح رد الـ worker (`036ff98`) + تحكمات الفصل (`c40396d`) + أوامر C1 ومزامنة التيكتس (`fc7e9b4`) + أوامر إعادة الفصل وقواعد الكلام (`99a87b1`) + معاينة العتبة الحية (`0f1d193`) + عكس الألوان (`7c5d5ce`) + تنعيم العتبة ومعاينة التصدير (`044d84b`) + أدوات التنضيف (`91ae308`) + عزل الخلفية ومعاينة مركبة (`582b9b1`) + حقل المقاس المستهدف (`848116f`) + تصويت الجزر والفلتر الثنائي (`e973db9`).

---

## 1. الحالة العامة

| المحور | الحالة | الدليل / الملاحظة |
|---|---|---|
| **البلوبرينت v2** | ⚠️ خارج شجرة العمل | النسخة الرسمية عند المالك في `G:\Designs\design app\planning\blueprint_v2_ar.md` وقُرئت في مرحلة تصدير النواة؛ إيداعها داخل الريبو قرار مالك — الاعتماد الحالي عليها + `VD/PLAN-M1-screen-printing.md` + README |
| **نظام تشغيل المشروع** | ✅ مُنشأ | `AGENTS.md` + `VD/` + هذا الملف + `CHANGELOG.md` |
| **تنظيف Git** | ✅ تم | إزالة تتبع `venv/` (362) و`python/output_*` (13) و`.agents/skills` (4,468) |
| **السكيلز** | ✅ مختارة ومثبتة | 24 سكيل عالمي مختار + 5 سكيلز محلية (بدون مكتبة ضخمة) |
| **سقالة C++ / CMake** | ✅ W1 مكتمل | DLL + CLI + CTest — بلا اعتماديات خارجية |
| **جسر Dart FFI** | ✅ W1 + W2 | Bindings ffigen 13 + libclang 18.1.3.2 — 11/11 FFI smoke tests |
| **بوابات W1–W9b + W6** | ✅ خضراء | `analyze` نظيف · 157 اختبار Flutter · 2 v1 مؤجلة · selftest 257/257 · وحدات النواة 409/409 · ألوان 54/54 · فصل 65/65 · أقنعة 84/84 · راستر 52/52 · optimizer 25/25 · هندسة 83/83 · PDF 44/44 |
| **الاعتماديات الأصلية** | ✅ مثبتة | vcpkg `2026.10.16` · OpenCV 4.14.0 + lcms 2.19.1 + libharu 2.4.6 (static-md) |
| **واجهة v1** | ✅ تعمل كما هي | GetX + Python bridge — لا تُمس أثناء التأسيس |
| **واجهة v2 (Riverpod)** | ✅ W9a + W9b + تصدير | هيكل RTL + قالب مطبعة + استيراد/معاينة + شاشة فصل كاملة (جدول شبلونات، خيارات، تقدّم/إلغاء، فيلم Positive/Negative، Screen Optimizer) + شاشة تصدير فيلم (ملخص القالب، حفظ PDF، تموضع، قطبية/علامات، معاينة هندسية، تقدّم/إلغاء، نسخ المسار) · 103 اختبار v2 (منها 8 جلسات worker حقيقية + معاينة عتبة حية وعكس ألوان وعزل خلفية وقصّ ذكي وتحديد منطقة ومعاينة تصدير مركبة وتنضيف ومقاس مستهدف بالعرض/الطول وتحذير دقة فعالة وفرشاة) |
| **ميزات M1** | 🟡 جارية | W1–W9b + W6 + تصدير النواة والواجهة مكتملة؛ المتبقي Goldens والقياس (W10) ثم بوابة المطابع |
| **بوابة M1** | ⛔ لم تبدأ | 10 تصاميم + 3 مطابع |

**الخلاصة الصادقة:** نحن في **نهاية التأسيس / بداية M1**، وليس في مرحلة "المنتج جاهز". لا توجد أي أرقام أداء حقيقية بعد.

---

## 2. المراحل

| المرحلة | الوصف | الحالة |
|---|---|---|
| **M0 — التأسيس** | تنظيف المستودع، نظام التشغيل، السكيلز، سقالة النواة والـ ABI | ✅ مكتمل (W1) |
| **M1 — الشريحة الرأسية** | استيراد آمن، مصنّف C++، K-Means Lab، Proxy، Threshold / Ignore White / Fabric Knockout، فرشاة 256×256 + Undo/Redo، PDF 1-bit، UI RTL | 🟡 جارية (W1–W9b + W6 + تصدير النواة والواجهة مكتملة، المتبقي W10 وبوابة المطابع) |
| **M1 GATE** | 10 تصاميم مرجعية + 3 مطابع + قياس أداء على i5-6300U | ⛔ لم تبدأ |
| **M2 — استبدال Photoshop** | Halftone + White Underbase + Choke/Trapping + Shop Presets + `.vdproj` | ⛔ لم تبدأ |
| **M3 — التحرير الاحترافي** | Magic Wand / Lasso / Feathering + حفظ تعديلات إعادة الفصل | ⛔ لم تبدأ |
| **M4 — Vector بلا فجوات** | VTracer / متتبع داخلي + SVG / Vector PDF + PDFium اختياري | ⛔ لم تبدأ |
| **M5 — التغليف والترخيص** | مثبّت Windows + Ed25519 + THIRD_PARTY_LICENSES + استعادة الأعطال | ⛔ لم تبدأ |
| **Go-Live** | Pilot 3 → Beta 10 → GA | ⛔ لم تبدأ |

---

## 3. تفصيل M1 (Work Breakdown)

| # | الحزمة | الحالة | ملاحظات |
|---|---|---|---|
| W1 | CMake + C ABI v2 + Engine lifecycle + Selftest | ✅ مكتمل | MSVC 19.44 · DLL + CLI · 20/20 selftest · FFI 6/6 |
| W2 | Image I/O آمن (Header-first + حدود + Straight Alpha + Proxy) | ✅ مكتمل | PNG/BMP مفكوكان فعلياً · رفض Header كبير لـ PNG/JPEG/TIFF/BMP · Proxy ≤1500 px · ABI getters · 61 فحص CLI + 5 FFI |
| W3 | Color Management (ICC → Linear sRGB / Lab + ΔE₀₀) | ✅ مكتمل | lcms 2.19.1 · `ColorManager` + `IccProfile` + `DeltaE2000` · 54 فحص CTest (ΔE₀₀ مطابق لمرجع Sharma، sRGB/Lab/Linear، CMYK حقيقي) |
| W4 | ArtworkClassifier + K-Means++ حتمي في Lab + Ignore White + Fabric Knockout | ✅ مكتمل | مصنّف حتمي (4 فئات) · K-Means++ ببذرة ثابتة · دمج ΔE₀₀ · استبعاد أبيض/شفاف/قماش · 52 فحص CTest |
| W5 | PlateStore + DeltaMask 256×256 + Brush/Eraser + Undo/Redo | ✅ مكتمل | بلاطات متفرقة تُحرَّر عند العودة للأساس · فرشاة/ممحاة Capsule · Undo/Redo بفروق البلاطات · تحرير بنيوي (reset/insert/erase/restore) لدمج الشبلونات وفصلها · 84 فحص CTest |
| W6 | Threshold / Adaptive / Despeckle / MorphOps | ✅ مكتمل (نواة) | OpenCV `imgproc` · عتبة ثابتة/Gaussian متكيفة مع `invert` · Despeckle بمكوّنات 8-connectivity وحذف ما دون `min_area_px` · Erode/Dilate/Open/Close بنوى Rect/Ellipse/Cross · حدود الصفحة: ink في Erode وempty في Dilate · 52/52 فحص CTest · بلا ABI/واجهة |
| W7 | PrintGeometry (mm/DPI) + Registration Marks | ✅ مكتمل | تحويلات دقيقة mm↔px↔pt · A4/A3/A3+ · هامش طباعة · تمركز aspect-preserving · علامات `+`/دوائر Vector خارج منطقة التصميم · 83 فحص CTest |
| W8 | IPdfWriter + LibHaruWriter + 1-bit + Preflight | ✅ مكتمل | libharu 2.4.6 · تعبئة MSB-first مع حشو الصفوف · PDF 1-bit DeviceGray وCCITT G4 · `BlackIs1` مفصول لكل شبلونة (Positive=الأسود حبر، Negative=معكوس) · علامات تسجيل Vector · ترويسة `Job | Plate # | Ink | LPI | Angle` · تحذير `DPI/LPI < 8` · مسارات عربية عبر الذاكرة · 44/44 فحص CTest · بلا تغيير في الـ ABI |
| W9a | UI v2 RTL: الهيكل + قالب المطبعة + الاستيراد والمعاينة | ✅ مكتمل | Riverpod 3.3.2 · مقاسات A4/A3/A3+/SRA3 و25×35/35×50/50×70/60×90/70×100/100×140 + مخصص 100–2000 مم · قفل نسبة العرض/الارتفاع (Constrain Proportions) · l10n ARB ar/en · 33 اختبار v2 · بلا ABI |
| W9b | Film View + Film Positive + Layers + Screen Optimizer | 🟡 جارٍ — S1/S2/S4/S5 مكتملة | موافقة ABI 2026-12-08 · S1: هيدر additive + فصل K-Means فعلي + تعداد/خيارات/معاينة شبلونة · S2: جسر Dart + 10 اختبارات native · S4: شاشة الخطوة 2 (جدول/خيارات/تقدّم/إلغاء/فيلم) + 14 اختبار Dart/ودجت + 2 native · S5: Screen Optimizer (ΔE₀₀، دمج/فصل LIFO) + 5 اختبارات Dart + 3 native + 25 CTest · المتبقي: احترام `enabled` في `export_pdf` اكتمل في مرحلة تصدير النواة؛ والآن Goldens والقياس وربط التصدير بالواجهة |
| تصدير النواة | ✅ مكتمل (نواة) | `pp_project_export_pdf` فعلي (RESEARCH-002): ‏`spec_json` مسطّح بـ Parser يدوي بلا اعتماديات vcpkg جديدة، الشبلونات المفعّلة فقط بترتيب المشروع، ‏placement ‏`fit`/`actual_size`، ‏`job_id` من المواصفات أو Stem المصدر، تقدّم/إلغاء تعاوني. selftest 133/133 · عيّنة بنيوية مطابقة العائلة لمرجع ZeroGirl (CCITT G4 ‏1-bit ‏DeviceGray) عدا فوارق مقصودة موثّقة. بلا تغيير توقيع ABI (توثيق المخطط في الهيدر) |
| واجهة التصدير (خطوة 3) | ✅ مكتمل | جسر Dart `exportPdf`/`PrepressExportSpec` + جلسة worker مشتركة (`NativePlateRepository` ينفّذ `FilmExportRepository`) + شاشة تصدير: ملخص القالب للقراءة فقط (مصدر حقيقة واحد)، حوار حفظ باسم مقترح، تموضع `fit`/`actual_size`+‏`sourceDpi`، قطبية وعلامات كOverrides، معاينة هندسية للصفحة، تقدّم/إلغاء، نجاح مع نسخ المسار. بحث RESEARCH-003 (Illustrator+Photoshop). 8 اختبارات جسر + 9 notifier · بناء Windows تجريبي ناجح (86s) |
| تحكمات الفصل والمعاينة | ✅ مكتمل | `params_json` للفصل صار مخططاً فعلياً (`colors` ‏1–16 + عتبة `L*` للون الواحد) في النواة والجسر والواجهة (بطاقة ألوان الفصل بشرائح ومنزلق عتبة)؛ شرح ΔE وتحذير عند ‏`ΔE > 12` في محسّن الشاشات؛ بان/زوم (`InteractiveViewer`) لمعاينتي الفصل والتصدير. بحث RESEARCH-004 (Image Trace) + معاينة عتبة حية أثناء السحب (RESEARCH-004 S-4) + عكس ألوان للتصاميم الفاتحة على الغامق + تنضيف أقنعة (despeckle/morph بتراجع لقطة). selftest ‏209/209 + عزل خلفية من الزوايا + حقل مقاس مستهدف في واجهة التصدير (إكمال C5) + تصويت جزر وفلتر ثنائي (RESEARCH-006) |
| طبقة الأوامر C1 (شريحة أولى) | ✅ مكتمل (نواة+جسر+worker) | ‏`pp_project_mask_hash`/`execute_command`/`command_undo` additive: أمر `set_plate_enabled` typed كامل (تحقق JSON صارم + هاش FNV-1a قبل/بعد + سجل Undo بحد 64 يُبطل عند الاستيراد/الفصل). جسر Dart وربط worker مثبتان باختبارات حقيقية. الواجهة لم تُوصَّل بعد (شريحة تالية باتفاق). توثيق العقد محدث في AGENTS.md ثم وُسّعت الشريحة: أمران إضافيان (`set_color_count`/`set_threshold` عبر محرك فصل مشترك مستخرج من `pp_project_separate`)، وطبقة كلام بالقواعد (C2 Layer 1: بارزر عربي/إنجليزي + بطاقة أوامر نصية في شاشة الفصل + `applySentence`) — RESEARCH-005 |
| W10 | prepress_bench + Golden Tests + قياس i5-6300U | ⛔ | بعد W2–W9b |

---

## 4. قرارات معمارية جديدة (تحتاج تثبيتاً)

| القرار | الحالة | السبب |
|---|---|---|
| إضافة `pp_project_create` / `pp_project_destroy` إلى الـ ABI | ✅ منفّذ في v2 | البلوبرينت يعلن `pp_project_import(PPProjectHandle)` دون طريقة لإنشاء المقبض |
| استخدام `PP_ERR_NOT_IMPLEMENTED = 7` مؤقتاً | ✅ منفّذ في v2 | تمييز الـ stubs عن الأخطاء الحقيقية أثناء السقالة |
| ربط Dart المولّد بـ ffigen | ✅ منفّذ | `libclang` محمول في `.tooling/` عبر `tool/setup_llvm.ps1`؛ Bindings مولّدة من الهيدر |
| إدارة الاعتماديات عبر `vcpkg` manifest | ✅ منفّذ | `vcpkg.json` مثبّت على tag `2026.10.16` · triplet `x64-windows-static-md` · OpenCV/lcms/libharu ستاتيك داخل DLL واحد |
| إضافة `pp_project_image_info` + `pp_project_get_proxy` + `pp_buffer_get_view` | ✅ موافقة المالك 2026-12-07 | البلوبرينت لم يعرّف قراءة الصورة/الـ Proxy من Dart؛ إضافة additive بلا bump للـ ABI، structs تبدأ بـ `struct_size`/`abi_version` |
| ترويسة الفيلم ASCII مع استبدال غير ASCII بـ `?` | ✅ منفّذ في W8 | خطوط libharu المدمجة لا تشكّل العربية؛ التحذير لا يمنع التصدير، ويُبقي اسم المهمة العربيّ في الواجهة لا على الفيلم |
| تثبيت `flutter_riverpod 3.3.2` | ✅ منفّذ في W9a | الإصدار 3.5.0 يجرّ `material_ui` غير المطلوب؛ 3.3.2 متوافق مع Dart 3.12.2 ومخزّن محلياً |
| إزالة `hive_generator` من `dev_dependencies` | ✅ منفّذ في W9a | يثبّت `analyzer <7` فيتعارض مع Riverpod 3 → `test` → `analyzer ≥8`؛ adapters Hive المولّدة تبقى وv1 مجمّد |
| `l10n` v2 مستقلة عبر gen-l10n/ARB | ✅ منفّذ في W9a | `lib/v2/l10n` + `V2Localizations`؛ لا تمس l10n v1 اليدوي |
| توسيع ABI للفصل وقراءة الشبلونات | ✅ موافقة المالك 2026-12-08 | W9b: إضافة `additive` بلا bump — دوال فصل، تعداد شبلونات، ومعاينة قناع |
| جلسة الشبلونات داخل worker isolate طويل العمر | ✅ منفّذ في W9b/S4 | النواة والمقابض والأقنعة تبقى في isolate واحد؛ يعبر فقط metadata وproxy ≤1500 px — لا مقابض FFI عبر الحدود |
| تمرير عنوان `PPJobHandle` إلى worker isolate للإلغاء | ✅ منفّذ في W9b/S4 | الـ slot يملكه الـ main isolate ويُقرأ عنوانه فقط؛ النواة تقلب atomic flag ولا تلمس ذاكرة Dart |
| Screen Optimizer حتمي + ABI additive للدمج/الفصل | ✅ منفّذ في W9b/S5 | `PPPlateOptimizeOptions`/`PPPlateMergeSuggestion` ودوال optimize/suggestion/merge/split؛ بلا bump للـ ABI. القرار: `close_pairs` افتراضياً وΔE₀₀ = 6.0، والاحتفاظ بالأعلى تغطية |
| فصل الدمج LIFO بعمق 4 | ✅ منفّذ في W9b/S5 | يحفظ أقنعة ما قبل الدمج للاستعادة الدقيقة، ويحدّ الذاكرة على A3/300 DPI. الواجهة تعرض فكّ آخر دمج فقط |
| مخطط `spec_json` مسطّح + Parser يدوي للتصدير | ✅ منفّذ في تصدير النواة | حقول اختيارية بقيم `PrintSpec` الافتراضية؛ تجاهل المفاتيح غير المعروفة ورفض الخاطئة نوعاً/مدىً؛ وضع `fit` افتراضي و`actual_size` يُرفض عند تجاوز منطقة الطباعة (لا قصّ صامت). بلا اعتماديات JSON جديدة (RESEARCH-002 D-01) |
| بروتوكول مقارنة الجودة لكل مرحلة | ✅ قرار مالك 2026-12-10 | بحث مقارنة سلوكية مع Illustrator وPhotoshop قبل الكود + اختبارات مقارنة (ذهبية/بنيوية) بعد الكود؛ تطابق قابل للقياس 100% حيث وُجد مرجع، وتفوّق مرقّم فقط أينما أمكن. موثّق في RESEARCH-002 §6 |
| مساران متوازيان: يدوي افتراضي + AI اختياري | ✅ قرار مالك 2026-12-14 | البرنامج يقدّم مسار التحكم اليدوي الكامل (نمط Illustrator من v2.0 — المسار الافتراضي) ومسار AI اختيارياً فوق طبقة الأوامر نفسها؛ الـ API المدفوع (موديل بفلوس عند البيع) مؤجل تصميمياً ومحفوظ بالحسبان، والموديل المحلي بديله المجاني — لا شيء منهما افتراضياً |
| اعتماد ملحق v2.1 على البلوبرينت | ✅ قرار مالك 2026-12-14 | ‏`AGENT_HANDOFF_VirtualDesign_v2.1.md` ملحق (C1–C11) على v2.0 لا بديل؛ القرارات المقفولة ثابتة. ممارسة الإضافات المتوافقة في الـ ABI بلا رفع `abi_version` تبقى (استثناء موثق عن صياغة §3.7 في الملحق). النموذج المرجعي Python مرجع ذهبي فقط لا يُشحن |
| بحث Find-Skills لاحتياجات المرحلة القادمة | ✅ 2026-12-14 | لا مهارات ناضجة كافية لاحتياجاتنا الدقيقة (llama.cpp محلي خفيف، تقييم أوامر عربي، تجزئة حتمية)؛ الموجود يكفي حالياً (`reverse-engineer-anything`، `computer-vision-opencv`، `context-budget`، `handoff` مثبّتة عالمياً). مرشحات مؤجلة لوقتها: ‏`llama-factory` (LoRA فقط لو فشلت بوابة C3 وقرر المالك)، ‏Clipper2 (M2)، ومكتبات التقييم تُبنى عند بوابة C3 |

> أي قرار منها يصبح ملزماً بعد تسجيله في `CHANGELOG.md` أو ADR.

---

## 5. الموانع والمخاطر الحالية

| # | الخطر | الأثر | التخفيف |
|---|---|---|---|
| R1 | `libclang` غير موجود على PATH | — | ✅ حُلّ: `tool/setup_llvm.ps1` ينزّله إلى `.tooling/llvm` (بدون مدير) |
| R2 | لا يوجد OpenCV / lcms2 / libharu | — | ✅ حُلّ: vcpkg 2026.10.16 + triplet `x64-windows-static-md` (703 MB داخل `vcpkg_installed/` غير المتتبع) |
| R3 | CMake غير موجود في PATH | — | ✅ حُلّ: السكربت يجد CMake المرفق بـ VS2022 تلقائياً |
| R4 | v1 GetX + Python ما زالت في `lib/` | خطر خلط الأنماط | أي كود v2 في مسار مستقل + Riverpod فقط |
| R5 | لا توجد Golden Baselines من Python بعد | لا يمكن إثبات التطابق | إنشاء `test/golden/` ومقارنة تدريجية |
| R6 | الأداء غير مقاس | لا ادعاءات | `prepress_bench` على الجهاز المرجعي فقط |
| R7 | اختباران v1 مؤجلان في `setup_controller_test.dart` | تغطية v1 ناقصة مؤقتاً | يُستبدلان باختبارات v2 في W9؛ السبب موثّق في الملف |
| R8 | البلوبرينت v2 خارج شجرة العمل | مرجع رسمي غير مُصدَّر مع الريبو | ✅ موجود عند المالك (`G:\Designs\design app\planning\blueprint_v2_ar.md`) وقُرئ قبل مرحلة تصدير النواة؛ قرار إيداعه داخل الريبو يعود للمالك، والاعتماد الحالي عليه + `VD/PLAN-M1-screen-printing.md` |

---

## 6. الأرقام المقاسة فعلياً

| المقياس | القيمة | الجهاز / التاريخ |
|---|---|---|
| زمن استيراد صورة | — | لم يُقس |
| زمن فصل A3 @ 300 DPI | — | لم يُقس |
| زمن استجابة الفرشاة | — | لم يُقس |
| ذروة RAM | — | لم يُقس |

> ❗ لا تُملأ هذا الجدول بأرقام من البلوبرينت (`ESTIMATE`). يُملأ فقط بقياس فعلي من `prepress_bench`.

### 6.1 أدلة التحقق الفعلية (W1–W8)

| البوابة | الأمر | النتيجة الفعلية |
|---|---|---|
| بناء النواة | `tool/build_native.ps1` | ✅ CMake + MSVC 19.44 + vcpkg `x64-windows-static-md` · `prepress_core.dll` (3.0 MB، اعتماد CRT فقط) |
| ABI selftest | `prepress_cli --selftest` | ✅ 209/209 PASS · `SELFTEST PASSED` (استيراد PNG وBMP، progress/cancel، قراءة الـ Proxy، رفض Header كبير للصيغ الأربع، فصل K-Means فعلي بـ `colors`/`threshold` ورفض القيم الخارجة، تعداد/خيارات/معاينة شبلونات، أوامر C1: هاش/تنفيذ/تراجع/إعادة فصل بالألوان والعتبة وعكسها وتنضيف أقنعة باللقطة وعزل خلفية، Screen Optimizer، دمج/فصل الشبلونات، تصدير فيلم PDF: صفحات بعدد المفعّلة و`BlackIs1` للقطبيتين ورفض spec مشوّه و`actual_size`، وإعادة الاستيراد تُبطل الشبلونات وترفض التصدير) |
| اختبارات الألوان | `prepress_color_tests` | ✅ 54/54 PASS · `COLOUR TESTS PASSED` (ΔE₀₀ مطابق لـ Sharma 2005، sRGB→Lab، 16-bit، Linear sRGB، CMYK عبر RSWOP.icm، رفض المدخلات غير الصالحة) |
| اختبارات الفصل | `prepress_separation_tests` | ✅ 65/65 PASS · `SEPARATION TESTS PASSED` (K-Means++ حتمي، استرجاع الألوان، Ignore White، Alpha، دمج ΔE₀₀، حد التغطية، Fabric Knockout، و4 فئات مصنّف، تصويت جزر مضاد للتسرّب، قصّ خلفية ذكي بحواجز الحواف، قناع تحديد المنطقة) |
| اختبارات الأقنعة | `prepress_mask_tests` | ✅ 84/84 PASS · `MASK TESTS PASSED` (قطبية Ink=255، بلاطات 256×256، فرشاة/ممحاة، تحرير البلاطات، Undo/Redo، التحرير البنيوي للدمج/الفصل، حدود الأمان) |
| اختبارات Screen Optimizer | `prepress_optimizer_tests` | ✅ 25/25 PASS · `SCREEN OPTIMIZER TESTS PASSED` (الأنماط الثلاثة، ΔE₀₀، الاحتفاظ بالأعلى تغطية، التعادل، الشبلونات المعطلة، والتحقق من الخيارات) |
| اختبارات الراستر | `prepress_raster_tests` | ✅ 52/52 PASS · `RASTER TESTS PASSED` (عتبة ثابتة/متكيفة وحتميتها، despeckle، Erode/Dilate/Open/Close، الحدود، in-place، والتحقق من الحدود والأخطاء) |
| اختبارات الهندسة | `prepress_print_tests` | ✅ 83/83 PASS · `PRINT GEOMETRY TESTS PASSED` (تحويلات mm/px/pt، A4/A3/A3+، الهامش، التمركز، علامات التسجيل، وحدود الأمان) |
| اختبارات PDF | `prepress_pdf_tests` | ✅ 44/44 PASS · `FILM PDF TESTS PASSED` (تعبئة 1-bit MSB-first وحشو الصفوف، رفض الأقنعة غير القانونية، Preflight، PDF 1-bit DeviceGray/CCITT مع `BlackIs1` لكل شبلونة، صفحات متعددة، تحقق بصري من القطبية، ومسار إخراج عربي) |
| FFI smoke | `flutter test test/native/prepress_core_smoke_test.dart` | ✅ 11/11 passed (6 دورة حياة + 5 استيراد/Proxy/مسار عربي) |
| توليد الربط | `dart run ffigen --config ffigen.yaml` | ✅ Bindings مولّدة من الهيدر (ffigen 13 + libclang 18.1.3.2) |
| اختبارات UI v2 | `flutter test test/v2` | ✅ 103/103 (5 تنسيق/أرقام + 20 هندسة job_setup + 8 ودجت job_setup + 13 notifier شبلونات + 6 ودجت فصل/فيلم/optimizer + 9 notifier تصدير + 8 جلسات worker حقيقية + 7 بارزر أوامر + 4 ‏applySentence + 7 معاينة عتبة منها عكس وخلفية + 3 معاينة تصدير + 1 تنضيف notifier + 3 مركّب شبلونات + 2 فرشاة + 1 قصّ ذكي + 2 تحديد منطقة + 5 مقاس مستهدف بالطول/دقة فعالة) |
| اختبارات FFI | `flutter test test/native` | ✅ 35/35 (11 smoke + 15 جسر شبلونات: تعداد/خيارات/معاينة/تقدّم/إلغاء/optimizer/دمج/فصل + 9 جسر تصدير فيلم: موجب/سالب و`actual_size` ومقاس مستهدف بالطول ورفض الحدود والتقدّم) |
| بناء تطبيق v2 | `flutter build windows -t lib/v2/main_v2.dart` | ✅ `build\windows\x64\runner\Release\virtual_design.exe` (191.0s) |
| فحص بصري v2 | تشغيل الـ exe | ✅ نافذة عربية RTL + استيراد صورة فعلية 1536×1024 (4 قنوات، 8-بت، Alpha) وعرض المعاينة والبيانات |
| التحليل | `flutter analyze` | ✅ `No issues found!` |
| الاختبارات | `flutter test` | ✅ 157 passed · 2 skipped (v1 quarantine) |

---

## 7. الخطوات الخمس التالية

1. ✅ تثبيت `libclang` وتوليد الربط بـ ffigen — انتهى.
2. ✅ اعتماد `vcpkg.json` وتثبيت OpenCV + lcms + libharu، وبناء `prepress_core.dll` كامل — انتهى.
3. ✅ تنفيذ W2 (Image I/O آمن + Proxy + ABI getters) — النواة والـ FFI مكتملان.
4. ✅ تنفيذ W3 (Color Management + ΔE₀₀) — النواة الداخلية واختباراتها مكتملة.
5. ✅ تنفيذ W4 (المصنّف + K-Means++ + Ignore White + Fabric Knockout) — داخلياً مع CTest.
6. ✅ تنفيذ W5 (PlateStore + DeltaMask + فرشاة/ممحاة + Undo/Redo) — داخلياً مع CTest.
7. ✅ تنفيذ W7 (PrintGeometry + علامات التسجيل) — داخلياً مع CTest.
8. ✅ تنفيذ W8 (`IPdfWriter` + `LibHaruWriter` + 1-bit + Preflight) — داخلياً مع CTest، بلا ABI.
9. ✅ تنفيذ W9a (هيكل Riverpod + قالب المطبعة + الاستيراد والمعاينة + 10 مقاسات ومخصص + قفل نسبة العرض/الارتفاع) — 33 اختبار v2، بلا ABI.
10. ✅ تنفيذ W9b S1/S2/S4/S5 (ABI الفصل + جسر Dart + شاشة الخطوة 2 + Screen Optimizer بدمج/فصل LIFO).
11. ✅ تنفيذ W6 RasterOps (Threshold ثابت/متكيف + Despeckle + MorphOps) — 52 فحص CTest؛ ثم ✅ تصدير النواة `pp_project_export_pdf` مع احترام `enabled` (RESEARCH-002). ثم ✅ واجهة التصدير (Dart bridge + شاشة خطوة 3 وفق بروتوكول مقارنة الجودة، RESEARCH-003) وبناء Windows تجريبي. التالي: Golden Baselines من Python Oracle لـ TC-01 وTC-10، ثم W10 القياس الفعلي على i5-6300U، ثم بوابة M1 (10 تصاميم + 3 مطابع). ومن ملاحظات التجربة اليدوية: ✅ تحكمات فصل (ألوان/عتبة) وبان/زوم معاينات وشرح وتحذير محسّن الشاشات (RESEARCH-004)؛ وفي الانتظار فيديوهات سير عمل المالك (Image Trace) كمرجع ذهبي إضافي.

---

## 8. سجل التحديثات

| التاريخ | التغيير |
|---|---|
| 2026-12-06 | إنشاء الملف. تنظيف Git (venv / outputs / 4,468 سكيل). تثبيت 24 سكيل عالمي. إنشاء `AGENTS.md` و`VD/`. بدء سقالة `native/prepress_core`. |
| 2026-12-06 | إكمال W1: بناء `prepress_core.dll` + CLI، نجاح selftest 20/20، ربط Dart FFI يدوي ونجاح 6/6، `flutter analyze` نظيف، `flutter test` 25 passed / 2 skipped. تحديث اختبارات v1 المتقادمة وعزل اختبارين بسبب تدفق `ServerConnector`. |
| 2026-12-07 | تثبيت `libclang` محمولاً (18.1.3.2) عبر `tool/setup_llvm.ps1`، توليد `prepress_core_bindings.dart` بـ ffigen، محاذاة الـ wrapper مع الأنواع المولّدة، وإعادة نجاح البوابات: analyze نظيف + 6/6 FFI + 25 passed / 2 skipped. |
| 2026-12-07 | إكمال W2: vcpkg manifest (OpenCV 4.14 / lcms 2.19.1 / libharu 2.4.6، triplet `x64-windows-static-md`)، فك ترميز PNG/BMP فعلياً ورفض Header كبير لـ PNG/JPEG/TIFF/BMP قبل Decode، تحويل Straight-alpha RGBA8/16، Proxy ≤1500 px بإعادة أخذ عينات واعية للـ Alpha، دوال ABI إضافية للقراءة، وتحديث CLI (61/61) و FFI (11/11). `flutter analyze` نظيف و`flutter test` 30 passed / 2 skipped. |
| 2026-12-07 | إكمال W3: وحدة ألوان داخلية (`ColorManager` + `IccProfile` + `DeltaE2000`) فوق lcms 2.19.1 — تحويل RGBA8/16 إلى Lab D50 وLinear sRGB، CMYK8→Lab، ملفات ICC v2/v4 من القرص أو الذاكرة، وΔE₀₀ مطابق لمرجع Sharma. 54/54 فحص CTest تُشغَّل الآن ضمن `build_native.ps1`. بلا تغيير في الـ ABI. |
| 2026-12-07 | إكمال W4: `ArtworkClassifier` حتمي (flat_spot / line_art / tonal_halftone / hybrid)، `KMeans++` ببذرة ثابتة وSplitMix64 في Lab، دمج العناقيد بـ ΔE₀₀، Ignore White، استبعاد الشفاف، Fabric Knockout، حدود تغطية 0.1%، وترتيب الشبلونات حسب L*. 52/52 فحص CTest داخل `build_native.ps1`. بلا تغيير في الـ ABI. |
| 2026-12-07 | إكمال W5: `PlateStore` + `DeltaMaskLayer` ببلاطات 256×256، فرشاة وممحاة Capsule، تحرير البلاطة تلقائياً عند مطابقتها للأساس، و`UndoStack` يحفظ فروق البلاطات فقط (عمق 32). 69/69 فحص CTest داخل `build_native.ps1`. بلا تغيير في الـ ABI. |
| 2026-12-07 | إكمال W7: `PrintGeometry` بتحويلات دقيقة `mm↔px↔pt` (تقريب واحد عند الحدود)، مقاسات A4/A3/A3+، هامش طباعة، تمركز aspect-preserving، وعلامات تسجيل Vector (`+`/دوائر) مضمونة خارج منطقة التصميم. 83/83 فحص CTest داخل `build_native.ps1`. بلا تغيير في الـ ABI. |
| 2026-12-07 | إكمال W8: `IPdfWriter` + `LibHaruWriter` فوق libharu 2.4.6 — تعبئة أقنعة Ink=255 إلى 1-bit MSB-first مع حشو الصفوف، ضغط CCITT G4، صفحة `DeviceGray` 1-bit لكل شبلونة، `BlackIs1` مفصول لكل شبلونة (تحقق بصري: Positive = الحبر أسود، Negative = معكوس)، علامات تسجيل Vector، ترويسة `Job \| Plate # \| Ink \| LPI \| Angle`، Preflight يمنع الأقنعة/الأبعاد غير الصالحة ويحذّر عند `DPI/LPI < 8`، وكتابة المسارات العربية عبر الذاكرة بدل واجهات libharu ANSI. 44/44 فحص CTest + CTest 6/6 + selftest 61/61 + analyze نظيف + 30 اختبار Flutter. بلا تغيير في الـ ABI. |
| 2026-12-08 | إكمال W9a: أول شريحة واجهة v2 بـ Riverpod 3.3.2 على مسار مستقل (`lib/v2/main_v2.dart`) — هيكل عربي RTL، قالب مطبعة بعشرة مقاسات (A4/A3/A3+/SRA3 و25×35/35×50/50×70/60×90/70×100/100×140) ومقاس مخصص 100–2000 مم يقبل الأرقام العربية، استيراد صور عبر FFI داخل `Isolate.run` ومعاينة RGBA8، l10n ARB عربي/إنجليزي، وحالات خطأ/إعادة محاولة. 26 اختبار v2 + `flutter test` 56/56 (2 مؤجلة) + analyze نظيف + CTest 6/6 + selftest 61/61 + بناء Windows وتشغيل بصري. بلا تغيير في الـ ABI. |
| 2026-12-08 | إضافة قفل نسبة العرض/الارتفاع للمقاس المخصص (Constrain Proportions): زر Link/Unlink بين الحقلين، تعديل أي بُعد يضبط الآخر بنفس النسبة مع حد 100–2000 مم، ومزامنة نص الحقل الآخر. 7 اختبارات جديدة (6 notifier + 1 ودجت) → 33/33 v2 و63/63 Flutter (2 مؤجلة) + analyze نظيف. بلا تغيير في الـ ABI. |
| 2026-12-08 | اكتمال بحث المقارنة السلوكية مع Adobe (`RESEARCH-001`) وتخطيط W9b (`FEAT-001`). تحليل `Print.aip` بـ REA 7.0.0 + Ghidra 12.2: 2,502 دالة مختارة، 1,811 مكتوبة، 691 خارجية، 0 فشل — أثبت أن جدول الحبرات **6 أعمدة** (22/22/160/80/64/80 px): تفعيل + لون + اسم + تردد + زاوية + شكل نقطة، وأن سقف 27 Spot سببه PostScript. أُضيف `ink_rgb` (للعرض فقط) إلى مقترح `PPPlateInfo`، واستُبعد `Solidity`/`Opacity` لأنهما بلا معنى في فيلم 1-bit. أُصلحت بيئة Ghidra/JDK الناقصة أثناء العمل. بلا كود منتج وبلا تغيير في الـ ABI. |
| 2026-12-08 | إكمال W9b/S1: توسيع ABI v2 **additive** (`PP_MAX_PLATES=32`، `PPPlateInfo`، `PPPlateOptions`، `pp_project_plate_count/info/set_options/proxy`) وتنفيذ `pp_project_separate` فعليًا (K-Means حتمي في Lab → أقنعة Ink=255 كاملة الدقة في `PlateStore` → تسمية `Spot N` من الأغمق للأفتح وتغطية permille). `ColorManager::lab_to_srgb8` للون العرض، ومعاينة RGBA8 بمتوسط مساحي وسقف 1500 px. `params_json` محجوز في v2. selftest 61→**99/99**، واختبارات CTest الخمسة **302/302**، analyze نظيف، Flutter 63 (2 مؤجلة). تحديث الربط المولّد بـ ffigen. لا bump للـ ABI. |
| 2026-12-08 | إكمال W9b/S2: جسر Dart للشبلونات في `lib/core/native/prepress_core.dart` — `PrepressInkKind`، `PrepressPlateInfo` (اسم/نوع/لون/تفعيل/LPI/زاوية/شكل نقطة/تغطية + `inkHex`)، `PrepressPlateOptions`، ودوال `separate`/`plateCount`/`plates`/`plateInfo`/`setPlateOptions`/`readPlateProxy`. استُخرج `_copyBuffer` من `readProxy` وأُعيد استخدامه للمعاينة. 10 اختبارات جديدة في `test/native/prepress_core_plate_test.dart` (BMP مولّد برمجياً): التعداد قبل/بعد الفصل، رفض `params_json` المحجوز، جولة الخيارات، رفض الحدود، ثبات القناع بعد قراءة المعاينة، سقف 1500 px على صورة 2000×4، وإبطال الشبلونات بعد إعادة الاستيراد. `analyze` نظيف و`flutter test test/native` **21/21**. بلا تغيير في الـ ABI. |
| 2026-12-09 | إكمال W9b/S4: شاشة الخطوة 2 في `lib/v2/features/plates/` — `Plate`/`PlateSettings`/`PlateProgress`/`PlateCancelled`/`PlateFailureCode`، `PlateRepository`، `NativePlateRepository` بجلسة نواة داخل worker isolate واحد (metadata وproxy فقط عبر الحدود)، جدول شبلونات RTL مع تفعيل فوري ومحرر LPI/زاوية/شكل نقطة، تقدّم live عبر `NativeCallable.listener` وإلغاء تعاوني عبر `pp_job_cancel`، ومعاينة فيلم Positive/Negative. `PlateFailureCode.limitExceeded` يعرض رسالة ARB عند تجاوز 32 حبراً. 14 اختبار Dart/ودجت جديداً → `test/v2` **47/47**، و`test/native` **23/23**، وfull Flutter **89 + 2 مؤجلة**، analyze نظيف، selftest **99/99**، CTest **302/302**. بلا تغيير في الـ ABI. |
| 2026-12-09 | إكمال W9b/S5: Screen Optimizer حتمي (`screen_optimizer.*`) بأنماط `nearest`/`target_count`/`close_pairs` وΔE₀₀ افتراضي 6.0، وABI additive (`PPPlateOptimizeOptions`، `PPPlateMergeSuggestion`، `optimize`/`suggestion_count`/`suggestion`/`merge`/`split`/`merge_history_count`)، و`PlateStore` تحرير بنيوي. الدمج OR والإعادة ترقيم، والفصل LIFO بعمق 4 يستعيد الأقنعة/البيانات/الترتيب بدقة. Dart: domain + worker commands + حالة suggestions/optimizerRan/splitPlateId + بطاقة `ScreenOptimizerCard` (حد ΔE₀₀، الاقتراح بالاسم وΔE والتغطية، دمج، فك آخر دمج). selftest **117/117**، CTest **342/342** (+25 optimizer، +15 mask)، `test/v2` **52/52**، `test/native` **26/26**، full Flutter **97 + 2 مؤجلة**، analyze نظيف. بلا bump للـ ABI. |
| 2026-12-09 | إكمال W6 (نواة): `RasterOps` في `native/prepress_core/src/raster/` — عتبة ثابتة (`ink = gray <= value` مع `invert`) وGaussian متكيفة، `despeckle` بمكوّنات 8-connectivity (يحذف ما دون `min_area_px` ويعيد العدد)، وErode/Dilate/Open/Close بنوى Rect/Ellipse/Cross. حدود الصفحة: ink في Erode وempty في Dilate؛ كل النواتج `{0,255}`. تحقق صارم (أبعاد/spans/قناع ثنائي/خيارات) بحد 250M بكسل. **52/52** `prepress_raster_tests`، وإجمالي وحدات النواة **394/394**، وselftest **117/117**، وFlutter **97 + 2 مؤجلة**، analyze نظيف. `tool/build_native.ps1` يشغّل الآن optimizer + raster tests. بلا ABI وبلا واجهة. |
| 2026-12-10 | إكمال تصدير النواة: `pp_project_export_pdf` فعلي باحترام `enabled` (`spec_json` مسطّح + Parser يدوي، ‏placement ‏`fit`/`actual_size`، ‏`job_id` من المواصفات أو Stem المصدر) + بحث RESEARCH-002 بمقارنة Illustrator وملفات فيلم مرجعية + بروتوكول جودة ملزم لكل مرحلة (مقارنة قبل الكود وبعده، قرار مالك). selftest **133/133**، وحدات النواة **394/394**، ‏analyze نظيف، ‏`test/native` **26/26**، وفحص بنيوي للعيّنة مطابق العائلة لمرجع ZeroGirl. بلا تغيير توقيع ABI. كما عُثر على البلوبرينت الرسمي عند المالك خارج الريبو (R8 محدّث). |
| 2026-12-10 | إكمال واجهة التصدير (خطوة 3): جسر Dart ‏`exportPdf` + جلسة worker مشتركة مع الفصل + شاشة تصدير كاملة (ملخص قالب للقراءة فقط، حفظ PDF باسم مقترح، تموضع `fit`/`actual_size`، قطبية/علامات كOverrides، معاينة هندسية للصفحة، تقدّم/إلغاء، نجاح مع نسخ المسار) + بحث RESEARCH-003 بمقارنة Illustrator وPhotoshop (وضع Separations، معاينة الطباعة، Marks مستقلة). 8 اختبارات جسر تصدير + 9 ‏notifier، و`flutter test` كامل **114 passed + 2 skipped**، ‏analyze نظيف، وبناء Windows تجريبي ناجح في 86s مع الـ DLL بجواره. بلا تغيير في النواة أو الـ ABI. |
| 2026-12-10 | إصلاح تعليق جلسة الـ worker المكتشف بالتجربة اليدوية للنسخة التجريبية (فصل عند 100% للأبد): ‏`_plateWorkerMain` كان يرسل ردوده إلى `commands.sendPort` (بورت استقباله هو) بدل بورت الـ main عبر `ready`، فتُبتلع الردود بصمت بينما تصل أحداث التقدّم. العيب كامن منذ W9b/S4 (`bd8c58b`) ولم يظهر لأن الاختبارات استخدمت Fake أو الجسر المباشر والفحص البصري السابق غطى خطوة الاستيراد فقط. الإصلاح سطر واحد ×3 مواضع + اختبارا انحدار بجلسة isolate حقيقية (`native_plate_worker_test`). `flutter test` ‏**116 passed + 2 skipped**، ‏analyze نظيف. الدروس: أي مسار worker يحتاج اختبار تكامل فعلياً لا مهيئات فقط. |
| 2026-12-10 | تحكمات فصل مستوحاة من تجربة Image Trace الحقيقية (RESEARCH-004): مخطط `params_json` فعلي للفصل (`colors` ‏1–16 ووضع عتبة `L*` للون الواحد) في النواة مع رفض صارم للمجهول والخارج، وتمريره عبر الجسر والـ worker والـ Notifier (`setColorCount`)، وبطاقة ألوان فصل + منزلق عتبة في الشاشة؛ شرح ΔE في محسّن الشاشات + تحذير عند ‏`ΔE > 12` (المستخدم كان يظن الرقم عدد شبلونات)؛ بان/زوم للمعاينات (`InteractiveViewer` للفيلم وصفحة التصدير). selftest ‏**145/145**، ‏`flutter test` ‏**118 passed + 2 skipped**، ‏analyze نظيف. نسخ الـ DLL الجديد لمجلد التجربة معلّق على إغلاق النسخة التجريبية القديمة (تقفل الملف). |
| 2026-12-14 | تحديث العقد التشغيلي `AGENTS.md` (ملحق v2.1 + مساران متوازيان + بروتوكول جودة/ميزانية تصليح/تواصل مصري + قواعد سكيلز عالمية مدققة + مزامنة تيكتس إلزامية) + اعتماد v2.1 كملحق. ومزامنة تيكتس على غرار Antigravity/MADAR: ‏`tool/sync_ticket.ps1` (GitHub Issues + Notion، توكنز من إعدادات Antigravity/البيئة فقط) + مهارة عالمية `vd-ticket-sync`؛ ورجعت المزامنة الأولى: ‏FEAT-001 → ‏GitHub‎#4 مفتوح + صفحة Notion، وFEAT-002 → ‏‎#5 مقفول + تحديث صفحته. وشريحة C1 الأولى مكتملة ومثبتة: هاش قناع FNV-1a + أمر typed واحد كامل (تنفيذ/تراجع موثق بالهاش) عبر النواة والجسر والـ worker — selftest ‏**159/159**، ‏`flutter test` ‏**119 passed + 2 skipped**، ‏analyze نظيف. التوصيل بالواجهة وطبقة الكلام خطوتان تاليتان لمناقشة مع المالك. |
| 2026-12-14 | توسيع شريحة C1 وطبقة الكلام بالقواعد (C2 Layer 1) بموافقة المالك: أمران جديدان في منفذ النواة (`set_color_count`/`set_threshold`) فوق محرك فصل مشترك مستخرج من `pp_project_separate` (التراجع لإعادة الفصل يستعيد العدد السابق بدقة)، وبارزر كلمات مفتاحية عربي/إنجليزي (أرقام مشرقية وكلمات مصرية) ينتج أوامر typed، و`applySentence` في الـ Notifier، وبطاقة أوامر نصية في شاشة الفصل — RESEARCH-005. أُوقف عند نتيجة بسيطة مثبتة قبل توسيع التفاصيل (جملة تصدير/مقاسات/عناصر لاحقاً). selftest ‏**172/172**، ‏`flutter test` ‏**131 passed + 2 skipped**، ‏analyze نظيف، وبناء تجريبي محدث مع DLL متطابق بالهاش في مجلد التجربة. |
| 2026-12-15 | أدوات تنضيف الشبلونة في الواجهة (أول خطوات خطة ما بعد تحليل فيديو Illustrator وسكريبتات الوكيل): أمران جديدان في منفذ النواة (`despeckle`/`morph`) بتراجع لقطة كاملة (Restore Plateau بالهاش، موثق باختبار worker حقيقي)، وبطاقة «تنضيف الشبلونة المحددة» في شاشة الفصل بمقاس مليمتري يتحول بـ DPI القالب. كما أُجيب سؤال الموديلات: لا حاجة لموديل صور جديد (الفصل خوارزمي حتمي)؛ «تدريب الموديل» يخص طبقة الكلام (C3) بموديلات المستخدم الحالية أولاً بلا تنزيل. selftest ‏**198/198**، ‏`flutter test` ‏**141 passed + 2 skipped**، ‏analyze نظيف. |
| 2026-12-14 | عكس الألوان للتصاميم الفاتحة على الغامقة (من تجربة يدوية: النص الأبيض على خلفية سوداء كان يُفصل كخلفية 98% حبر): خيار `invert` في محرك الفصل (`invert_substrate`: شبه الأسود = فراغ) ووضع العتبة (مقارنة معكوسة) و`params_json` ومنفذ الأوامر (حفظ في معلمات الجلسة للتراجع الدقيق) والجسر والـ worker والواجهة (مفتاح في بطاقة ألوان الفصل + معاينة عتبة معكوسة حية). selftest ‏**184/184**، ‏`flutter test` ‏**137 passed + 2 skipped**، ‏analyze نظيف. أُوقف الفحص المؤقت لإصلاح محدد اختبار ودجت (مفتاح العكس صار أول Switch في الشجرة). |
| 2026-12-14 | معاينة العتبة الحية (S-4 من RESEARCH-004، بخيار المالك أ): أثناء سحب منزلق عتبة اللون الواحد تظهر معاينة فورية — تحويل نقي على بكسلات معاينة العمل (لمعة sRGB مقابل قطع ‏L*، عَيّنة ×2 للعرض الواسع) عبر `FilmPreview` مع بان/زوم، وإعادة الفصل النهائية بالدقة الكاملة عند الإفلات فقط. التقريب معلن في الواجهة. 5 اختبارات وحدة للتحويل. `flutter test` ‏**136 passed + 2 skipped**، ‏analyze نظيف. |
| 2026-12-15 | تنعيم حواف العتبة ومعاينة التصدير بالصورة: العتبة الأحادية تكبّر ‏L* ×4 وتنعّم (Gaussian) قبل التثنين مع تصغير مساحي (من ملاحظة حواف مسننة في تجربة يدوية على تصميم «127.0.0.1»)، ومعاينة صفحة التصدير ترسم العمل الفني الحقيقي داخل مستطيل التموضع بدل مستطيل فارغ. ‏selftest ‏**184/184**، ‏`flutter test` ‏**139 passed + 2 skipped**، ‏analyze نظيف. |
| 2026-12-15 | عزل الخلفية ومعاينة التصدير المركبة (من صورتَي تجربة يدوية: المعاينة كانت فارغة ثم أظهرت صورة المصدر بالخلفية): خيار `bg_tolerance` في الفصل — فيضان من الحواف بحد مسافة Lab من لون الزوايا (يحمي المناطق المغلقة بنفس اللون) في المحرك ومسار العتبة، عبر `params_json` والمنفذ والجسر والواجهة (مفتاح + منزلق سماحية)، ومعاينة عتبة حية تحترمه. ومعاينة صفحة التصدير ترسم الآن **مركّب الشبلونات المفعّلة** (الحبر فقط) بدل صورة المصدر. selftest ‏**209/209**، ‏`flutter test` ‏**145 passed + 2 skipped**، ‏analyze نظيف. |
| 2026-12-15 | فرشاة الشبلونة في الواجهة (أولوية المالك أ): تفعيل `pp_plate_apply_stroke` الحقيقي بعد أن كان Stub + ‏تراجع/إعادة/تاريخ لكل شبلونة في النواة، وجسر Dart وربط worker و`applyStroke/undoStroke/redoStroke/plateHistory` في الـ Notifier، ورسم مباشر فوق معاينة الفيلم (تحويل معاينة→دقة كاملة، حجم بالمليمتر، رسم/ممحاة، طبقة ضربة جارية). أُوقف عند نتيجة بسيطة مثبتة قبل توسيع تفاصيل الـ AI (جملة التصدير/المقاسات لاحقاً باتفاق). selftest ‏**226/226**، ‏`flutter test` ‏**148 passed + 2 skipped**، ‏analyze نظيف. |
| 2026-12-15 | قصّ خلفية ذكي (اختيار المالك أ بعد مقارنة سبايدرمان): `smart_background_mask` بحواجز حواف حادة (عتبة خطوة Lab افتراضي 12، توسعة طبقتين) + فيض من الحدود + المنطقة المغلقة هي الشخصية + فلتر مكونات (الأكبر + المحتوى داخل صندوقه) وحرّاس تسرّب. مفاتيح `smart_bg`/`bg_edge` في الفصل والأوامر والتراجع، ومفتاح واجهة «خلفية ذكية». على أصل سبايدرمان (1464×1816) أزال الخلفية الدخانية اللي عجز عنها عزل الزوايا: شبلونة زرقاء نظيفة ‎61‰ وبدلة حمراء سليمة، وبقيت بقع صغيرة تُنضَّف بالفرشاة/التنضيف. selftest ‏**238/238**، فصل ‏**61/61**، ‏`flutter test` ‏**149 passed + 2 skipped**، analyze نظيف. |
| 2026-12-15 | تحديد المنطقة قبل الفصل (طلب المالك: الكم بس أو الكم والصدر من صورة التيشيرت): قناع احتفاظ (`selection`) في المحرك + ‏`pp_project_selection_click/rect/clear` additive (فيض متدرج من البذرة بعتبة خطوة Lab، افتراضي الواجهة 9) + مفتاحا لمسة/مستطيل فوق المعاينة مع إعادة تطبيق مسجلة بعد كل فصل. تحقق ميداني على سبايدرمان: مستطيل الصدر أعطى جزء الصدر فقط في كل الشبلونات؛ اللمسة على الخطوط المموّهة تتسرّب للبدلة المتصلة (موثق كحدّ — المستطيل هو الأساسي هناك). selftest ‏**250/250**، فصل ‏**65/65**، ‏`flutter test` ‏**151 passed + 2 skipped**، analyze نظيف. |
| 2026-12-15 | المقاس المستهدف بالطول + تحذير الدقة الفعالة (DELEG-FEAT-001، أول عقد تفويض رسمي Antigravity=معماري/مراجِع وأنا=منفِّذ): مفتاح `target_height_mm` اختياري في `spec_json` بلا مساس بالـ ABI (رفض المحورين معاً)، تعميم منطق C5 على المحور المختار مع إعادة قياس، و`computeEffectiveDpi` نقي + شارة تحذير غير مانعة (<100 حرج، <150 متوسط) محسوبة من الأبعاد قبل قصّ المعاينة، و`qa_film.py --expect-height-mm`. تحقق طرف-لطرف على سبايدرمان: طول مستهدف 270mm قِيس من الـ PDF عند 300DPI بطول اتحادي **270.00mm** (خطأ 0.002mm) وصفر انحراف تسجيل. selftest ‏**257/257**، ‏`flutter test` ‏**157 passed + 2 skipped**، analyze نظيف. بانتظار مراجعة Antigravity (قسم 5). |
| 2026-12-15 | منع تسرّب الألوان وفلترة ثنائية (من تحليل سكريبتات الوكيل المرجعية، RESEARCH-006): فلتر `bilateralFilter(5,25,5)` على RGB قبل تحويل Lab في كل فصل (ألفا محفوظة)، وتصويت جزر صغير — الصياغة الأولى على مكونات المقدمة كسرت 4 فحوص قائمة فأُعيد تعريفها كامتصاص جزر نفس اللون (<50px) محاطة بأغلبية ≥75% فعادت كلها خضراء من غير تعديل توقعاتها. مجموعة الفصل 52←**55**، وإجمالي وحدات النواة **397**. |
| 2026-12-15 | حقل المقاس المستهدف في واجهة التصدير (إكمال C5 بالواجهة، خيار المالك أ): مفتاح + إدخال مليمتري في بطاقة التموضع يمرر `target_width_mm` للنواة، ومعاينة التصدير تحسب المستطيل من صندوق حبر المركّب الفعلي. وأداة فحص تطويرية `tool/qa_film.py` تقيس الـ PDF الناتج فعلياً (صندوق حبر لكل صفحة، عرض اتحادي، انحراف شرائح الهوامش) — تحقق طرف-لطرف: تصدير بمقاس مستهدف 100mm قِيس من الـ PDF بـ 100.08mm (خطأ 0.076mm) وصفر انحراف تسجيل. `flutter test` ‏**146 passed + 2 skipped**، ‏analyze نظيف. |
| 2026-12-14 | اعتماد ملحق v2.1 ‏(AGENT_HANDOFF) كإضافة على البلوبرينت v2.0 وقراءة النموذج المرجعي (`reference_prototype.zip`: كسر منطقي بـ skia-pathops، تجزئة لونية بعتبات يدوية، تتبع potracer، وصل نهايات، مقاسات فيلمين 74سم/قرد 10سم، قياس وإعادة قياس) — مرجع ذهبي فقط، حدوده موثقة (مسارات وعتبات مضبوطة لتصميم واحد، potracer بطيء، سحابة الظهر المغطاة ناقصة بانتظار الأصل). وقرار المالك: **مساران متوازيان** (يدوي افتراضي + AI اختياري، وAPI مدفوع مؤجل بالحسبان). وبحث Find-Skills لم يجد مهارات ناضجة كافية للاحتياج الدقيق (فهرس HF للتقييمات غير موجود في ريبوها الحالي)؛ ما هو مثبّت عالمياً يكفي الآن. الخطوة التالية المقترحة: طبقة الأوامر C1. |
