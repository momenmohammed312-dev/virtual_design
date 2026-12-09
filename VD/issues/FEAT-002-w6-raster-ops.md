# FEAT-002 — W6: Raster Ops (Threshold / Adaptive / Despeckle / MorphOps)

> **الحالة:** done — النواة الداخلية مكتملة ومغطاة بـ 52 فحص CTest. لا ABI ولا واجهة في هذه الخطوة.
> المرجع: `VD/PLAN-M1-screen-printing.md` (W6) + `README.md` (Roadmap).

---

## 1. البيانات الأساسية

| الحقل | القيمة |
|---|---|
| **الرقم** | FEAT-002 |
| **العنوان** | W6 — عمليات الراستر على أقنعة الشبلونات |
| **النوع** | ميزة جديدة (نواة C++ داخلية) |
| **الأولوية** | P1 |
| **الحالة** | done (النواة الداخلية — ABI/UI مؤجلان بموافقة منفصلة) |
| **الطلب** | خطة M1 المعتمدة |
| **التاريخ** | 2026-12-09 |
| **الفرع** | `core/w8-pdf-export` |
| **المرحلة** | M1 |

---

## 2. القيمة والسبب

- **المشكلة:** أقنعة الفصل قد تحتوي نقاطاً معزولة أو حدوداً خشنة، ولا توجد طريقة لتنظيفها قبل الفيلم. كما لا توجد أداة لتحويل صورة رمادية إلى قناع بعتبة ثابتة أو متكيفة.
- **النتيجة:** وحدات حتمية قابلة لإعادة الاستخدام: `Threshold` (ثابت/Gaussian متكيف)، `Despeckle` (إزالة المكوّنات الصغيرة)، و`MorphOps` (Erode/Dilate/Open/Close) على أقنعة `Ink=255`.
- **لو تأجل:** تبقى W6 ناقصة في بوابة M1، ويظل الفني بلا تنظيف آلي للأقنعة.
- **بوابة M1:** ☑ نعم.

---

## 3. المتطلبات

**يجب أن يفعل (Must):**
1. `RasterOps::threshold`: عتبة ثابتة (`ink = gray <= value` افتراضياً، مع `invert`) وعتبة Gaussian متكيفة، وإخراج `{0, 255}` فقط.
2. `RasterOps::despeckle`: إزالة مكوّنات ink المتصلة (8-connectivity) التي مساحتها < `min_area_px`، وإرجاع عدد المكوّنات المحذوفة.
3. `RasterOps::morph`: Erode / Dilate / Opening / Closing بنواة Rect/Ellipse/Cross، حجم فردي و`iterations` محدودة.
4. التحقق الصارم من الأبعاد والـ spans والقيم الثنائية والخيارات، برمي `CoreError(PP_ERR_INVALID_ARG)`.
5. الحفاظ على القطبية: كل ناتج ثنائي `Ink=255` / `Empty=0` فقط.

**لا يجب أن يفعل (Out of scope):**
- أي دوال C ABI جديدة أو ربط Dart أو واجهة — تحتاج موافقة مالك منفصلة.
- Halftone أو Screen Angles أو Dot Shapes (M2).
- معالجة ألوان أو تحويل ICC.
- أي اعتمادية جديدة؛ OpenCV موجود ومثبت مسبقاً.

**قواعد عمل دقيقة:**
- `BORDER_CONSTANT` مع 255 في Erode و0 في Dilate حتى لا تتآكل/تتمدّد الحواف خارج الصفحة.
- `Opening` = Erode ثم Dilate، و`Closing` = Dilate ثم Erode، بنفس قيم الحدود أعلاه.
- `Despeckle` لا يملأ الفتحات؛ يزيل مكوّنات ink الصغيرة فقط.
- حد أقصى `250,000,000` بكسل للعملية الواحدة (`PP_ERR_LIMIT_EXCEEDED`).

---

## 4. معايير القبول

- [x] AC1: العتبة الثابتة تعطي `{0,255}` وتطابق `ink = gray <= value`، و`invert` يعكس القطبية.
- [x] AC2: العتبة المتكيفة حتمية (نفس المدخل → نفس البايتات) وترفض `block_size` زوجياً/خارج `[3,255]` أو `c` غير منتهٍ.
- [x] AC3: `despeckle` يحذف النقطة المعزولة ويبقي الكتلة الأكبر، ويعيد عدد المكوّنات المحذوفة.
- [x] AC4: `morph` يحقق Erode/Dilate/Open/Close المتوقعة، ويحترم الحدود والحجم الفردي و`iterations`.
- [x] AC5: كل ناتج ثنائي لا يحتوي إلا `0/255`، والقطبية الداخلية `Ink=255`.
- [x] AC6: رفض المدخلات غير الصالحة (أبعاد صفرية، span خاطئ، قناع غير ثنائي، خيارات خارج الحدود) بـ `PP_ERR_INVALID_ARG`.
- [x] AC7: لا Python / HTTP / `Process` في مسار المنتج، ولا اعتمادية GPL.
- [x] AC8: `flutter analyze` نظيف و`flutter test` ينجح، وبناء النواة + selftest + CTest ينجح.

---

## 5. الأثر التقني

| البُعد | التقييم |
|---|---|
| **الطبقات المتأثرة** | C++ · Build · Tests |
| **وحدات PrepressCore** | 6 Raster |
| **يمس الـ ABI؟** | ☑ لا — النواة داخلية فقط |
| **يمس قطبية الأقنعة؟** | ☑ لا تغيير؛ اختبار ثنائية `{0,255}` إلزامي |
| **اعتمادية/ترخيص جديد؟** | ☑ لا — OpenCV Apache-2.0 مستخدم مسبقاً |
| **الذاكرة** | لا تُنسخ الصورة أكثر من نسخة عمل واحدة؛ سقف 250M بكسل |
| **الخيوط** | دوال متزامنة على الـ isolate المستدعي؛ لا worker pool داخلي |
| **التراجع** | حذف `prepress_raster` من CMake يعيد الحالة السابقة |

---

## 6. خطة التنفيذ والاختبار

1. `src/raster/raster_ops.h/.cpp` + `prepress_raster` static library.
2. `tests/raster_tests.cpp` + CTest target.
3. تحديث `tool/build_native.ps1` لتشغيل `prepress_raster_tests` و`prepress_optimizer_tests` (الأخير كان ناقصاً).
4. البوابات + التوثيق.

**اختبارات مطلوبة:**

| النوع | الملف | ماذا يغطي |
|---|---|---|
| C++ (CTest) | `native/prepress_core/tests/raster_tests.cpp` | ✅ 52 فحصاً: العتبات، الحتمية، despeckle، morph، الحدود، والأخطاء |
| ABI selftest | بلا تغيير | لا ABI جديد |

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
| ما هو داخل الاتفاق الحالي؟ | W6 ضمن M1 |
| ما يحتاج إضافة مدفوعة؟ | لا شيء |
| تقدير الجهد/الجدول | جلسة واحدة للنواة، ثم مراجعة |
| **موافقة المالك** | ☐ تُطلب قبل أي ABI/واجهة لاحقة |

---

## 8. سجل الحالة

| التاريخ | من | التغيير |
|---|---|---|
| 2026-12-09 | وكيل | إنشاء الطلب وبدء النواة الداخلية (لا ABI). |
| 2026-12-09 | وكيل | اكتمال W6: `RasterOps` (Threshold ثابت/Gaussian متكيف + Despeckle بمكوّنات 8-connectivity + Erode/Dilate/Open/Close بنوى Rect/Ellipse/Cross)، تحقق صارم، حدود 250M بكسل، و52/52 CTest. `tool/build_native.ps1` يشغّل الآن `prepress_optimizer_tests` و`prepress_raster_tests`. analyze نظيف · Flutter 97 + 2 skipped · selftest 117/117 · إجمالي وحدات النواة 394/394. بلا ABI وبلا واجهة. |
