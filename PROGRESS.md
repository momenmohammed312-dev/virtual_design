# PROGRESS — Virtual Design v2

> **مصدر الحقيقة لحالة التنفيذ.** يُحدّث بعد كل مهمة أو مرحلة، وليس بعد "اكتمال المشروع".
> آخر تحديث: **2026-12-07** · الفرع: `main` · خط الأساس: `f4b5807`.

---

## 1. الحالة العامة

| المحور | الحالة | الدليل / الملاحظة |
|---|---|---|
| **البلوبرينت v2** | ✅ مقروء ومُعتمد | `planning/blueprint_v2_ar.md` (456 سطر) |
| **نظام تشغيل المشروع** | ✅ مُنشأ | `AGENTS.md` + `VD/` + هذا الملف + `CHANGELOG.md` |
| **تنظيف Git** | ✅ تم | إزالة تتبع `venv/` (362) و`python/output_*` (13) و`.agents/skills` (4,468) |
| **السكيلز** | ✅ مختارة ومثبتة | 24 سكيل عالمي مختار + 5 سكيلز محلية (بدون مكتبة ضخمة) |
| **سقالة C++ / CMake** | ✅ W1 مكتمل | DLL + CLI + CTest — بلا اعتماديات خارجية |
| **جسر Dart FFI** | ✅ W1 مكتمل | Bindings مولّدة بـ ffigen 13 + libclang 18.1.3.2 — 6/6 FFI smoke tests |
| **بوابات W1** | ✅ خضراء | `analyze` نظيف · 25 اختبار ناجح · 2 v1 مؤجلة · selftest 20/20 |
| **الاعتماديات الأصلية** | ⛔ غير مثبتة | OpenCV / lcms2 / libharu / vcpkg غير موجودة على الجهاز |
| **واجهة v1** | ✅ تعمل كما هي | GetX + Python bridge — لا تُمس أثناء التأسيس |
| **واجهة v2 (Riverpod)** | ⛔ لم تبدأ | تنتظر اكتمال نواة M1 |
| **ميزات M1** | ⛔ لم تبدأ | استيراد، فصل، أقنعة، PDF |
| **بوابة M1** | ⛔ لم تبدأ | 10 تصاميم + 3 مطابع |

**الخلاصة الصادقة:** نحن في **نهاية التأسيس / بداية M1**، وليس في مرحلة "المنتج جاهز". لا توجد أي أرقام أداء حقيقية بعد.

---

## 2. المراحل

| المرحلة | الوصف | الحالة |
|---|---|---|
| **M0 — التأسيس** | تنظيف المستودع، نظام التشغيل، السكيلز، سقالة النواة والـ ABI | ✅ مكتمل (W1) |
| **M1 — الشريحة الرأسية** | استيراد آمن، مصنّف C++، K-Means Lab، Proxy، Threshold / Ignore White / Fabric Knockout، فرشاة 256×256 + Undo/Redo، PDF 1-bit، UI RTL | ⛔ لم تبدأ |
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
| W2 | Image I/O آمن (Header-first + حدود + Straight Alpha + Proxy) | ⛔ | يحتاج OpenCV `imgcodecs` |
| W3 | Color Management (ICC → Linear sRGB / Lab + ΔE₀₀) | ⛔ | يحتاج lcms2 |
| W4 | ArtworkClassifier + K-Means++ حتمي في Lab + Ignore White + Fabric Knockout | ⛔ | نواة C++ |
| W5 | PlateStore + DeltaMask 256×256 + Brush/Eraser + Undo/Redo | ⛔ | نواة C++ |
| W6 | Threshold / Adaptive / Despeckle / MorphOps | ⛔ | OpenCV `imgproc` |
| W7 | PrintGeometry (mm/DPI) + Registration Marks | ⛔ | نواة C++ |
| W8 | IPdfWriter + LibHaruWriter + 1-bit + Preflight | ⛔ | يحتاج libharu |
| W9 | UI v2 RTL + Film View + Film Positive + Layers + Screen Optimizer | ⛔ | Riverpod 3.x |
| W10 | prepress_bench + Golden Tests + قياس i5-6300U | ⛔ | بعد W2–W8 |

---

## 4. قرارات معمارية جديدة (تحتاج تثبيتاً)

| القرار | الحالة | السبب |
|---|---|---|
| إضافة `pp_project_create` / `pp_project_destroy` إلى الـ ABI | ✅ منفّذ في v2 | البلوبرينت يعلن `pp_project_import(PPProjectHandle)` دون طريقة لإنشاء المقبض |
| استخدام `PP_ERR_NOT_IMPLEMENTED = 7` مؤقتاً | ✅ منفّذ في v2 | تمييز الـ stubs عن الأخطاء الحقيقية أثناء السقالة |
| ربط Dart المولّد بـ ffigen | ✅ منفّذ | `libclang` محمول في `.tooling/` عبر `tool/setup_llvm.ps1`؛ Bindings مولّدة من الهيدر |
| إدارة الاعتماديات عبر `vcpkg` manifest | 🟡 مقترح | OpenCV/lcms2/libharu غير موجودة؛ يلزم قرار قبل التنزيل |

> أي قرار منها يصبح ملزماً بعد تسجيله في `CHANGELOG.md` أو ADR.

---

## 5. الموانع والمخاطر الحالية

| # | الخطر | الأثر | التخفيف |
|---|---|---|---|
| R1 | `libclang` غير موجود على PATH | — | ✅ حُلّ: `tool/setup_llvm.ps1` ينزّله إلى `.tooling/llvm` (بدون مدير) |
| R2 | لا يوجد OpenCV / lcms2 / libharu | W2–W8 متوقفة | `vcpkg.json` + قرار تنزيل/بناء |
| R3 | CMake غير موجود في PATH | — | ✅ حُلّ: السكربت يجد CMake المرفق بـ VS2022 تلقائياً |
| R4 | v1 GetX + Python ما زالت في `lib/` | خطر خلط الأنماط | أي كود v2 في مسار مستقل + Riverpod فقط |
| R5 | لا توجد Golden Baselines من Python بعد | لا يمكن إثبات التطابق | إنشاء `test/golden/` ومقارنة تدريجية |
| R6 | الأداء غير مقاس | لا ادعاءات | `prepress_bench` على الجهاز المرجعي فقط |
| R7 | اختباران v1 مؤجلان في `setup_controller_test.dart` | تغطية v1 ناقصة مؤقتاً | يُستبدلان باختبارات v2 في W9؛ السبب موثّق في الملف |

---

## 6. الأرقام المقاسة فعلياً

| المقياس | القيمة | الجهاز / التاريخ |
|---|---|---|
| زمن استيراد صورة | — | لم يُقس |
| زمن فصل A3 @ 300 DPI | — | لم يُقس |
| زمن استجابة الفرشاة | — | لم يُقس |
| ذروة RAM | — | لم يُقس |

> ❗ لا تُملأ هذا الجدول بأرقام من البلوبرينت (`ESTIMATE`). يُملأ فقط بقياس فعلي من `prepress_bench`.

### 6.1 أدلة التحقق الفعلية (W1)

| البوابة | الأمر | النتيجة الفعلية |
|---|---|---|
| بناء النواة | `tool/build_native.ps1` | ✅ CMake + MSVC 19.44 · `build/bin/Release/prepress_core.dll` + `prepress_cli.exe` |
| ABI selftest | `prepress_cli --selftest` | ✅ 20/20 PASS · `SELFTEST PASSED` |
| FFI smoke | `flutter test test/native/prepress_core_smoke_test.dart` | ✅ 6/6 passed |
| توليد الربط | `dart run ffigen --config ffigen.yaml` | ✅ Bindings مولّدة من الهيدر (ffigen 13 + libclang 18.1.3.2) |
| التحليل | `flutter analyze` | ✅ `No issues found!` |
| الاختبارات | `flutter test` | ✅ 25 passed · 2 skipped (v1 quarantine) |

---

## 7. الخطوات الخمس التالية

1. ✅ تثبيت `libclang` وتوليد الربط بـ ffigen — انتهى.
2. اعتماد `vcpkg.json` وتثبيت OpenCV + lcms2 + libharu (أو بديل prebuilt) وبناء أول `prepress_core.dll` كامل.
3. تنفيذ W2 (Image I/O آمن) + W8 الهيكل الأول لـ `IPdfWriter` مع صفحة 1-bit تجريبية.
4. إنشاء Golden Baselines من Python Oracle لـ TC-01 وTC-10.
5. بدء W9: هيكل واجهة v2 (Riverpod + RTL) مع Film View فقط، خلف مسار مستقل — واستبدال اختبارات v1 المؤجلة.

---

## 8. سجل التحديثات

| التاريخ | التغيير |
|---|---|
| 2026-12-06 | إنشاء الملف. تنظيف Git (venv / outputs / 4,468 سكيل). تثبيت 24 سكيل عالمي. إنشاء `AGENTS.md` و`VD/`. بدء سقالة `native/prepress_core`. |
| 2026-12-06 | إكمال W1: بناء `prepress_core.dll` + CLI، نجاح selftest 20/20، ربط Dart FFI يدوي ونجاح 6/6، `flutter analyze` نظيف، `flutter test` 25 passed / 2 skipped. تحديث اختبارات v1 المتقادمة وعزل اختبارين بسبب تدفق `ServerConnector`. |
| 2026-12-07 | تثبيت `libclang` محمولاً (18.1.3.2) عبر `tool/setup_llvm.ps1`، توليد `prepress_core_bindings.dart` بـ ffigen، محاذاة الـ wrapper مع الأنواع المولّدة، وإعادة نجاح البوابات: analyze نظيف + 6/6 FFI + 25 passed / 2 skipped. |
