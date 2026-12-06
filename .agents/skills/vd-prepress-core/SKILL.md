---
name: vd-prepress-core
description: Enforces Virtual Design's PrepressCore contract for C++20, the stable C ABI v2, Dart FFI, canonical Ink=255 mask polarity, 3-thread worker pool, 256x256 brush tiles, and libharu PDF export. Use when editing native/prepress_core, prepress_c_api.h, ffigen.yaml, lib/core/native, mask operations, color separation, or PDF film export.
---

# VD PrepressCore — C++ / FFI Contract

## اقرأ أولاً
1. `AGENTS.md` (القسمان 5 و7).
2. `planning/blueprint_v2_ar.md` — الأقسام 3، 4، 5، 6، 10.
3. `VD/SOP/SOP-03-native-core-change.md`.
4. `native/prepress_core/include/prepress_c_api.h`.

## قواعد لا تُكسر

- **C ABI فقط** عند الحدود: `extern "C"`، رموز `PP_*`، مقابض مبهمة.
- **لا استثناء يعبر الحدود**: كل دالة `PP_API` تلتقط `...` وتعيد `PPStatus`.
- **قطبية الأقنعة**: داخلياً `Ink = 255` و`Empty = 0` في كل الوحدات. القلب إلى `Ink = 0` في `IPdfWriter` **فقط**.
- **ملكية الذاكرة**: الصور والأقنعة عالية الدقة في C++. إلى Dart فقط Proxy `RGBA8` (1024–1500 px) وبلاطات `256×256`.
- **الخيوط**: `max(1, logical_cores - 1)` (3 على i5-6300U)، و`cv::setNumThreads(1)` داخل كل عامل.
- **الإلغاء**: كل عملية طويلة تقبل `PPJobHandle` وتتحقق من `std::atomic<bool>`.
- **لا تحويل LAB→BGR مزدوج**، ولا مصفوفة `(N, K, 3) float32` كاملة.
- **لا اعتمادية GPL**. OpenCV / lcms2 / libharu فقط.

## خريطة الوحدات الثماني

| # | الوحدة | المجلد المقترح |
|---|---|---|
| 1 | Core / Jobs / Node Cache | `src/core/` |
| 2 | Image I/O | `src/image/` |
| 3 | Color Management | `src/color/` |
| 4 | Separation & Classifier | `src/separation/` |
| 5 | Mask Editing | `src/mask/` |
| 6 | Raster Ops | `src/raster/` |
| 7 | Production Prepress | `src/production/` |
| 8 | PDF Export (`IPdfWriter`) | `src/pdf/` |

## الأوامر

```powershell
powershell -ExecutionPolicy Bypass -File tool/build_native.ps1
native\prepress_core\build\bin\Release\prepress_cli.exe --selftest
flutter test test/native/prepress_core_smoke_test.dart
dart run ffigen --config ffigen.yaml   # يتطلب libclang
```

## تغيير الـ ABI

- **Additive** (دالة/حقل جديد في النهاية) → لا ترفع النسخة، وثّق.
- **Breaking** (حذف/تغيير توقيع/ترتيب) → ارفع `PP_ABI_VERSION` + موافقة + ترحيل.
- أي struct جديد يبدأ بـ `struct_size` و`abi_version`.
- لا تعدّل ملف ffigen المولّد يدوياً.

## Definition of Done

- [ ] الهيدر C-compatible وموثّق.
- [ ] `tool/build_native.ps1` + `prepress_cli --selftest` نجحا.
- [ ] CTest/اختبار الوحدة الجديد نجح.
- [ ] FFI smoke test نجح.
- [ ] اختبار قطبية/PDF إن انطبق.
- [ ] `PROGRESS.md` و`CHANGELOG.md` محدّثان.

## أخطاء شائعة يجب رفضها

- إرجاع `std::string` أو `std::vector` من دالة C ABI.
- تخزين مؤشر إلى ذاكرة محلية في مقبض.
- قلب القناع في أكثر من مكان.
- `new`/`delete` عاريان عبر الحدود.
- بناء Release فقط عند مسّ الذاكرة (استخدم Debug/ASan أيضاً).
