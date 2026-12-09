# PLAN — M1 Screen Printing Vertical Slice

> **المرجع:** `planning/blueprint_v2_ar.md` — الأقسام 2.2، 3، 4، 5، 6، 10، 12، 16، وملاحق C/D.
> **الهدف:** أول شريحة رأسية قابلة للاستخدام الفعلي في مطبعة سلك سكرين: استيراد تصميم → فصل ألوان Spot → تعديل أقنعة → تصدير فيلم PDF 1-bit بمقاس صحيح — **Offline وبدون Python**.

---

## 1. النطاق

### داخل M1
- استيراد `PNG / JPEG / TIFF` بأمان (Header-first + حدود + Straight Alpha).
- معاينة Proxy (`1024–1500 px`) لتفاعل سريع.
- فصل ألوان **Spot** حتمي (`K-Means++` في `CIE Lab`) + `Ignore White` + `Fabric Knockout`.
- `Threshold` ثابت/متكيف، `Despeckle`، عمليات مورفولوجية.
- `PlateStore` + فرشاة/ممحاة ببلاطات `256×256` + `Undo/Redo`.
- `Screen Optimizer` (تغطية الحبر + اقتراح دمج بـ `ΔE₀₀`).
- هندسة فيزيائية `mm/DPI` + علامات تسجيل Vector.
- تصدير `PDF` أفلام **1-bit** لكل شبلونة عبر `libharu` خلف `IPdfWriter`.
- واجهة عربية RTL + إنجليزية: Film View / Film Positive View / لوحة الشبلونات.
- قياس أداء فعلي على `i5-6300U`.

### خارج M1 (لا يبدأ قبل بوابة M1)
- `Halftone` الكامل و`White Underbase` و`Choke/Trapping` (M2).
- `Magic Wand` / `Lasso` / `Feathering` (M3).
- التتبع المتجهي `VTracer` / استيراد PDF عبر PDFium (M4).
- الترخيص `Ed25519` والمثبّت الموقّع (M5).
- DTF / التطريز.

---

## 2. المعمارية الملزمة

```text
Flutter/Dart UI (Riverpod 3.x, RTL)
        │  In-Process Dart FFI (Stable C ABI v2)
        ▼
PrepressCore C++20 (8 وحدات)
        │
        ├─ OpenCV (core/imgproc/imgcodecs)  Apache-2.0
        ├─ Little CMS 2                     MIT
        └─ libharu                          zlib
```

**قواعد:**
- لا `Python` / `HTTP` / `Process` في المنتج.
- الصور عالية الدقة تبقى في C++؛ إلى Dart فقط Proxy + Tiles.
- `Ink = 255` داخلياً؛ القلب في `IPdfWriter` فقط.
- Worker pool = 3 خيوط على الجهاز المرجعي؛ `cv::setNumThreads(1)` داخل العمال.
- كل عملية طويلة قابلة للإلغاء وتعرض التقدم عبر `NativeCallable.listener`.

---

## 3. حزم العمل (Work Packages)

| # | الحزمة | المخرج | الاعتماد |
|---|---|---|---|
| **W1** | Scaffold + ABI | `prepress_core.dll` + `prepress_c_api.h` + `prepress_cli --selftest` + Dart loader | CMake / MSVC |
| **W2** | Image I/O | `ImageDecoder` + `ImageBuffer` + `ProxyBuilder` + حدود أمان | OpenCV imgcodecs |
| **W3** | Color | `ColorManager` + `IccTransform` + `DeltaE2000` | lcms2 |
| **W4** | Separation | `ArtworkClassifier` + `SeparationEngine` (K-Means++ Lab) + `PaletteOptimizer` | W2/W3 |
| **W5** | Mask Editing | `PlateStore` + `DeltaMaskLayer` + `BrushEngine` + `UndoStack` | W4 |
| **W6** | Raster Ops | `Threshold` + `Despeckle` + `MorphOps` | OpenCV imgproc |
| **W7** | Production | `PrintGeometry` + `RegMarkBuilder` | W5 |
| **W8** | PDF | `IPdfWriter` + `LibHaruWriter` + `PreflightValidator` + 1-bit | libharu / W7 |
| **W9** | UI v2 | Film View + Film Positive + Layers + Screen Optimizer + RTL | Riverpod / W1–W8 |
| **W10** | Bench/Gate | `prepress_bench` + Golden Tests + قياس i5-6300U | W2–W8 |

**ترتيب التنفيذ:** W1 → W2 → W3 → W4 → W6 → W5 → W7 → W8 → W9 → W10.

> W3 وW2 يمكن أن يتوازيا فقط إذا كان العقد واضحاً. لا تبدأ W5 قبل ثبات W4.

---

## 4. معايير القبول (M1 Gate)

### وظيفية
- [ ] استيراد `PNG/JPEG/TIFF` صحيح مع Straight Alpha.
- [ ] فصل تصميم A3 بـ 4 ألوان Offline بالكامل.
- [ ] `Ignore White` يزيل الخلفية البيضاء دون ثقوب في التصميم.
- [ ] `Fabric Knockout` يحذف لون القماش المحدد.
- [x] دمج/فصل طبقتين + `Screen Optimizer` يعرض التغطية ويقترح دمجاً (S5 — 2026-12-09).
- [ ] فرشاة/ممحاة تستجيب < 50 ms للبلاطة على Proxy.
- [ ] `Undo/Redo` يعيد فروق البلاطات فقط.
- [ ] PDF: صفحة 1-bit لكل شبلونة، `mm→pt` صحيح، علامات تسجيل Vector، انحراف `0.0 px`.
- [ ] PDF: القطبية النهائية `Ink=0` (أسود معتم على أبيض) — والاختبار الداخلي `Ink=255`.
- [ ] واجهة عربية RTL كاملة + الإنجليزية.

### غير وظيفية
- [ ] لا `Python` / `HTTP` / `Process` في مسار التطبيق.
- [ ] لا اعتمادية GPL في الحزمة.
- [ ] ذروة RAM < 2 GB على TC-09.
- [ ] رفض آمن للملفات التالفة/الضخمة (`PPStatus` واضح، بلا Crash).
- [ ] `flutter analyze` نظيف + `flutter test` ينجح.
- [ ] `tool/build_native.ps1` + `prepress_cli --selftest` ينجحان.

### بوابة M1 الميدانية
- [ ] 10 تصاميم مرجعية (TC-01…TC-10) على i5-6300U.
- [ ] 3 مطابع سلك سكرين تجرب فعلياً.
- [ ] مطبعتان على الأقل تؤكدان توفير ≥ 40% من الوقت مقابل Photoshop/Illustrator.
- [ ] صفر أخطاء تطابق أو قطبية عند طباعة الفيلم الفعلي.

---

## 5. مصفوفة الاختبار المرجعية (مختصر)

| الكود | الفئة | ما نتحقق منه |
|---|---|---|
| TC-01 | شعار مسطح 3–4 ألوان | صفر هالات Anti-aliasing، `Ignore White`، تطابق 0.0 px |
| TC-02 | JPEG واتساب منخفض الدقة | إزالة تشويش دون كسر الحدود |
| TC-03 | خط عربي دقيق + تشكيل | حدة الزوايا والتشكيل |
| TC-04 | شارة 4 ألوان بحدود مشتركة | صفر فجوات (M2/M4 للتحقق النهائي) |
| TC-05 | تدرج ناعم | تحضير M2 Halftone |
| TC-06 | Vintage / Distressed | ثبات الفرشاة والمعاينة |
| TC-07 | قماش غامق + أساس أبيض | `Fabric Knockout` (M2 للـ Underbase) |
| TC-08 | صورة واقعية 6–8 أحبار | تحضير M2 |
| TC-09 | 400×500 mm @ 600 DPI CMYK/16-bit | أمان الذاكرة < 2 GB + إلغاء نظيف |
| TC-10 | ملفات تالفة/ضخمة/شفافة 100% | رفض آمن برسالة واضحة |

> M1 يركز على TC-01، TC-02، TC-03، TC-06، TC-09، TC-10. الباقي يُجهّز ويُقاس تدريجياً.

---

## 6. ميزانية الأداء (تُقاس ولا تُدّعى)

| المقياس | المستهدف `[ESTIMATE]` | الحالة |
|---|---|---|
| استجابة منزلق المعاينة (Proxy) | < 150 ms | لم يُقس |
| استجابة الفرشاة (256×256) | < 50 ms | لم يُقس |
| فصل A3 @ 300 DPI (4–6 ألوان) | < 4 s | لم يُقس |
| ذروة RAM | < 1.0 GB معتاد / 2.0 GB سقف | لم يُقس |

**قاعدة:** أي رقم في هذه الجدول يبقى `ESTIMATE` حتى يُقاس بـ `prepress_bench` على الجهاز المرجعي ويُسجل في `PROGRESS.md`.

---

## 7. المخاطر وخطط التخفيف

| الخطر | التخفيف |
|---|---|
| غياب OpenCV/lcms2/libharu | `vcpkg.json` + بناء مرة واحدة؛ لا `FetchContent` في وقت التشغيل |
| غياب libclang | ربط Dart يدوي مؤقت + تثبيت LLVM قبل التوسع |
| بطء K-Means على 8 GB | Proxy أولاً + K-Means على عينة/Proxy ثم الدقة الكاملة عند التصدير |
| انفجار الذاكرة في الصور الكبيرة | حدود Header-first + تدفق شبلونة واحدة عند التصدير |
| انحراف القطبية | عقد واحد + اختباران (داخلي/فيلم) + مراجعة إلزامية |
| تداخل v1/v2 | مسار UI مستقل + Riverpod فقط + عدم لمس v1 حتى الاعتماد |
| ادعاء أداء بلا قياس | `PROGRESS.md` يرفض أي رقم غير مقاس |

---

## 8. تسلسل التسليم المقترح

| الأسبوع (تقديري) | التركيز |
|---|---|
| 1 | W1 + W2 (Scaffold + Image I/O) |
| 2 | W3 + W6 (Color + Raster Ops) |
| 3 | W4 (Separation) |
| 4 | W5 + W7 (Masks + Geometry) |
| 5 | W8 (PDF 1-bit) |
| 6 | W9 (UI RTL) + W10 (Bench/Golden) |

> المدد `[ESTIMATE]` لمطور منفرد. لا تُحوّل لتواريخ تقويمية ملزمة قبل القياس.

---

## 9. شروط الخروج من M1

1. كل معايير القبول الوظيفية وغير الوظيفية محققة.
2. بوابة M1 الميدانية (10 تصاميم + 3 مطابع) تعطي **GO**.
3. `PROGRESS.md` و`CHANGELOG.md` محدّثان بأدلة.
4. قرار المالك بالانتقال إلى M2 مسجل في `VD/INTEGRATION_LOCK.md` أو Issue.

**إذا فشلت البوابة:** لا نبدأ M2. نُصلح فجوات M1 أولاً.
