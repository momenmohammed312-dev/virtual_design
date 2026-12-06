# PrepressCore — النواة الأصلية (C++20)

> هذه هي النواة التي تُنفّذ كل المعالجة الثقيلة داخل العملية (In-Process).
> الواجهة تتحدث معها عبر **Dart FFI** فقط، من خلال الـ C ABI المستقر في `include/prepress_c_api.h`.

---

## 1. الحالة الحالية (W1 Scaffold)

| العنصر | الحالة |
|---|---|
| CMake + MSVC C++20 | ✅ |
| C ABI v2 (`PP_ABI_VERSION 2u`) | ✅ |
| دورة حياة المحرك (`pp_engine_create/destroy`) | ✅ |
| دورة حياة المشروع (`pp_project_create/destroy`) | ✅ |
| `prepress_cli --selftest` | ✅ |
| بقية دوال M1 | 🟡 Stubs تعيد `PP_ERR_NOT_IMPLEMENTED` |
| OpenCV / lcms2 / libharu | ⛔ لم تُضف بعد (W2 / W3 / W8) |

**مهم:** لا توجد اعتمادية خارجية في هذه المرحلة. البناء يعمل على أي جهاز به Visual Studio 2022 مع C++ workload.

---

## 2. البناء

```powershell
powershell -ExecutionPolicy Bypass -File tool/build_native.ps1
```

السكربت:
1. يبحث عن CMake في `PATH` أو داخل Visual Studio.
2. يُهيّئ `native/prepress_core/build`.
3. يبني `prepress_core.dll` و`prepress_cli.exe`.
4. يشغّل `prepress_cli --selftest`.
5. ينسخ الـ DLL بجانب تطبيق Flutter إن وُجد `build\windows\x64\runner\<Config>`.

مخرجات البناء:

```text
native/prepress_core/build/
├─ bin/Release/prepress_core.dll
├─ bin/Release/prepress_cli.exe
└─ lib/Release/prepress_core.lib   (import library)
```

> `build/` مستبعد من Git. لا ترفع أي DLL أو LIB أو PDB.

### توليد ربط Dart (ffigen)

`lib/core/native/prepress_core_bindings.dart` **مولّد آلياً** من الهيدر، ولا يُحرَّر يدوياً:

```powershell
# مرة واحدة: تنزيل libclang المحمول إلى .tooling/llvm (بدون صلاحيات مدير)
powershell -ExecutionPolicy Bypass -File tool/setup_llvm.ps1

# بعد أي تعديل على prepress_c_api.h
dart run ffigen --config ffigen.yaml
```

`.tooling/` مستبعد من Git، وحزمة `libclang` أداة بناء فقط (Apache-2.0 WITH LLVM-exception) ولا تُشحن مع المنتج.

---

## 3. الهيكل

```text
prepress_core/
├─ include/prepress_c_api.h      # العقد الثنائي الوحيد — لا C++ هنا
├─ src/
│  ├─ core/engine_internal.h     # الحالة الداخلية + guard/error helpers
│  ├─ core/engine.cpp            # الإصدار + دورة حياة المحرك + last_error
│  └─ core/project.cpp           # دورة حياة المشروع + stubs M1
├─ tools/prepress_cli.cpp        # ABI selftest (بلا اعتماديات)
├─ tests/                        # CTest (يُضاف مع الوحدات القادمة)
└─ CMakeLists.txt
```

الوحدات الثماني القادمة (طبقاً للبلوبرينت):

| # | الوحدة | المجلد |
|---|---|---|
| 1 | Core / Jobs / Node Cache | `src/core/` |
| 2 | Image I/O | `src/image/` |
| 3 | Color Management | `src/color/` |
| 4 | Separation & Classifier | `src/separation/` |
| 5 | Mask Editing | `src/mask/` |
| 6 | Raster Ops | `src/raster/` |
| 7 | Production Prepress | `src/production/` |
| 8 | PDF Export | `src/pdf/` |

---

## 4. قواعد الـ ABI

1. **لا استثناء يعبر الحدود.** كل دالة تُغلّف بـ `pp::guard` وتعيد `PPStatus`.
2. **مقابض مبهمة فقط.** لا تُعرّض `struct` داخلي أو `std::string` أو `std::vector`.
3. **أي struct جديد** يبدأ بـ `uint32_t struct_size; uint32_t abi_version;`.
4. **الأخطاء:** `pp_last_error()` لكل خيط (thread-local)، صالحة حتى الاستدعاء التالي.
5. **التغيير الكاسر** يرفع `PP_ABI_VERSION` + موافقة المالك + خطة ترحيل.
6. **الملكية:** الصور والأقنعة تبقى في C++؛ إلى Dart فقط Proxy وTiles.

---

## 5. القطبية — القاعدة المقدسة

- داخلياً في كل النواة: `Ink = 255` (أبيض) و`Empty = 0` (أسود).
- القلب إلى قطبية الفيلم (`Ink = 0`) يحدث **فقط** داخل `IPdfWriter` عند التصدير.
- أي اختبار يلمس الأقنعة يجب أن يغطي الحالتين.

```
Internal mask (Ink=255)  ──IPdfWriter──►  Film PDF (Ink=0, DeviceGray 1-bit)
```

---

## 6. الاختبارات

```powershell
# بعد البناء
native\prepress_core\build\bin\Release\prepress_cli.exe --selftest

# عبر CTest
ctest --test-dir native\prepress_core\build -C Release --output-on-failure
```

`--selftest` يتحقق من:
- تطابق `pp_abi_version` مع الهيدر.
- رفض المعاملات غير الصالحة (`nullptr`، خيوط = 0، ذاكرة < 256 MiB).
- إنشاء/تدمير المحرك والمشروع.
- أن كل stubs تعيد `PP_ERR_NOT_IMPLEMENTED` وليس انهياراً.
- أن `pp_last_error` يُملأ بعد الفشل ويُفرّغ بعد النجاح.

---

## 7. الخطوة التالية

- **W2:** Image I/O آمن (Header-first + Straight Alpha + Proxy) — يتطلب OpenCV.
- قبل إضافة OpenCV: اعتماد `vcpkg.json` أو مسار prebuilt، ومراجعة الترخيص (Apache-2.0)، وتسجيل القرار في `PROGRESS.md`.
