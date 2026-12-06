# SOP-03 — تعديل النواة الأصلية (C++ / C ABI / ffigen)

> **يُستخدم عند أي تغيير في** `native/prepress_core/` أو `prepress_c_api.h` أو `ffigen.yaml` أو ربط Dart FFI.
> **القاعدة:** الـ C ABI عقد ثنائي. تغييره بلا مبرر يكسر كل شيء.

---

## A. قبل التعديل — 6 أسئلة

1. هل التغيير **إضافي (Additive)** أم **كاسر (Breaking)**؟
2. هل يحتاج رفع `PP_ABI_VERSION`؟
3. هل يغيّر ملكية ذاكرة أو دورة حياة مقبض؟
4. هل يضيف اعتمادية أصلية أو ترخيصاً؟
5. هل يؤثر على الأداء أو الخيوط أو الإلغاء؟
6. هل يحتاج تحديث `prepress_cli` أو اختبارات CTest أو ربط Dart؟

---

## B. سياسة إصدار الـ ABI

| نوع التغيير | مثال | الإجراء |
|---|---|---|
| **Additive** | إضافة دالة جديدة، إضافة حقل في نهاية struct مع `struct_size` | لا ترفع ABI؛ وثّق في `CHANGELOG.md` |
| **Breaking** | حذف/تغيير توقيع دالة، تغيير ترتيب/نوع حقل، تغيير معنى `PPStatus` | **ارفع `PP_ABI_VERSION`** + خطة ترحيل + موافقة المالك |
| **Semantic** | نفس التوقيع لكن سلوك مختلف | وثّق بوضوح + اختبارات + موافقة إن كان مؤثراً |

**قواعد ثابتة:**
- لا تُغيّر ترتيب أعضاء struct موجود.
- أي struct جديد يبدأ بـ `uint32_t struct_size; uint32_t abi_version;`.
- لا تُعيد استخدام قيمة `PPStatus` لمعنى مختلف.
- `pp_engine_create` يجب أن يتحقق من `out != nullptr` ويعيد `PP_ERR_INVALID_ARG`.
- لا تعبر الاستثناءات الحدود؛ التقط `...` وأعد `PP_ERR_INTERNAL`.

---

## C. خطوات التنفيذ

### 1. الهيدر أولاً
- عدّل `include/prepress_c_api.h`.
- أضف تعليق Doxygen قصير لكل دالة.
- تأكد أن الهيدر يبقى C-compatible (`extern "C"`, no classes).

### 2. التنفيذ
- عدّل/أضف في `src/`.
- استخدم RAII وملكية واضحة.
- لا تُضف `using namespace` في الهيدر.
- عند الحاجة لاعتمادية: أضف `find_package` اختياري + `PP_HAVE_*`، ولا تكسر البناء عند غيابها.

### 3. اختبارات C++
- أضف/حدّث `tests/*.cpp`.
- شغّل:
  ```powershell
  powershell -ExecutionPolicy Bypass -File tool/build_native.ps1
  native\prepress_core\build\bin\Release\prepress_cli.exe --selftest
  ```
- أضف `add_test` في `CMakeLists.txt` عند الحاجة.

### 4. توليد الربط (ffigen)
- يتطلب `libclang` (LLVM). إن لم يكن مثبتاً:
  - استخدم الربط اليدوي المؤقت في `lib/core/native/`.
  - سجّل ذلك في `PROGRESS.md`.
- عند توفره:
  ```powershell
  dart run ffigen --config ffigen.yaml
  ```
- راجع الـ diff: لا تعدّل الملف المولّد يدوياً.

### 5. ربط Dart
- حدّث `lib/core/native/prepress_core.dart` (الغلاف الآمن).
- تحقق من `pp_abi_version()` عند التحميل.
- لا تُعرّض `Pointer` خام للواجهة؛ غلّفه في class يدير الحياة.
- أضف اختبار FFI:
  ```powershell
  flutter test test/native/prepress_core_smoke_test.dart
  ```

### 6. التغليف
- `tool/build_native.ps1` ينسخ `prepress_core.dll` بجانب `virtual_design.exe`.
- تأكد أن كل DLLs التابعة (`opencv_*`, `lcms2`, `hpdf`) تُنسخ أيضاً عند تفعيلها.
- لا تعتمد على `PATH`.

### 7. التوثيق
- حدّث `PROGRESS.md` (ما تم + ما تبقى).
- حدّث `CHANGELOG.md` تحت `Unreleased`.
- إن كان قراراً معمارياً: أضف سطراً في `VD/README.md` أو ADR قصير.

---

## D. قائمة تحقق قبل الدمج

- [ ] الهيدر C-compatible وموثّق.
- [ ] ABI version صحيح (لم تُرفع بلا كسر).
- [ ] لا استثناءات تعبر الحدود.
- [ ] `tool/build_native.ps1` نجح.
- [ ] `prepress_cli --selftest` نجح.
- [ ] CTest/الاختبارات الجديدة نجحت.
- [ ] ffigen أُعيد توليده (أو السبب موثّق).
- [ ] `flutter analyze` و`flutter test` نظيفان.
- [ ] اختبار Golden/مقارنة Oracle عند مسّ المعالجة.
- [ ] DLLs منسوخة بجانب التطبيق.
- [ ] `PROGRESS.md` و`CHANGELOG.md` محدّثان.

---

## E. ممنوعات

- ❌ تعديل ملف ffigen المولّد يدوياً.
- ❌ إضافة `#include <opencv2/...>` في هيدر C عام.
- ❌ تسريب `std::string` أو `std::vector` عبر الحدود.
- ❌ إرجاع مؤشر إلى ذاكرة محلية من دالة C ABI.
- ❌ تغيير ABI دون رفع النسخة وموافقة.
- ❌ بناء Release فقط دون اختبار Debug/ASan عند مسّ الذاكرة.
