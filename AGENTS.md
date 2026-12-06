# AGENTS.md — Virtual Design v2 / PrepressCore

> **هذا الملف هو العقد التشغيلي لأي وكيل ذكي** (OpenCode / Antigravity / Claude / Codex / Gemini) يعمل على هذا المستودع.
> اقرأه كاملاً قبل أول تعديل، ثم اقرأ المراجع الإلزامية بالترتيب.

---

## 0. المراجع الإلزامية قبل أي مهمة

| # | الملف | لماذا |
|---|---|---|
| 1 | `planning/blueprint_v2_ar.md` | المخطط الهندسي الرسمي v2.0 AR — القرارات المقفولة، الـ ABI، الـ M1، خطة Go-Live. |
| 2 | `VD/INTEGRATION_LOCK.md` | قواعد الفروع والدمج ومن يملك حق الكتابة. |
| 3 | `VD/SOP/SOP-01-task-intake-triage.md` | كيف يُستقبل الطلب ويُصنّف ويُحوّل إلى ملف Issue. |
| 4 | `VD/SOP/SOP-02-bug-investigation.md` | كيف يُحقّق في العطل ويُثبت السبب الجذري. |
| 5 | `VD/SOP/SOP-03-native-core-change.md` | أي تعديل يمس C++ أو الـ C ABI أو ffigen. |
| 6 | `PROGRESS.md` | أين توقفنا فعلياً. |
| 7 | `CHANGELOG.md` | ماذا تغيّر ولماذا. |

> ❗ لا تبدأ بكتابة كود قبل قراءة البلوبرينت والـ PROGRESS. أي وكيل يخالف ذلك يُعتبر خارج العملية.

---

## 1. هوية المشروع ونطاقه

**Virtual Design** محطة عمل مكتبية **Offline 100%** لتجهيز ما قبل طباعة السلك سكرين:

- استيراد تصميم (PNG / JPEG / TIFF) وتحويله إلى فصل ألوان Spot + Halftone.
- تعديل الأقنعة يدوياً (فرشاة / ممحاة / Threshold / Despeckle).
- إخراج أفلام `PDF` أحادية **1-bit** بمقاس فيزيائي بالمليمتر وعلامات تسجيل Vector.
- واجهة عربية RTL أصلية + إنجليزية، بمنطق فني المطبعة لا مصمم الجرافيك العام.
- الجهاز المرجعي: `i5-6300U / 8 GB RAM / Intel iGPU / SSD / Windows / Offline`.

**خارج النطاق في M1:** DTF، التطريز، استيراد PDF عبر PDFium، التتبع المتجهي، السحابة، الترخيص المتقدم. هذه مراحل لاحقة.

---

## 2. القرارات المقفولة (لا تُعاد مناقشتها)

| المحور | القرار |
|---|---|
| **البنية** | واجهة `Flutter / Dart` + نواة `C++17/20` (`PrepressCore`) عبر **In-Process Dart FFI**. |
| **ممنوع في المنتج** | أي `Python` أو `HTTP Server` أو `Process.start` أو `Process.run` أو `Rust` داخل ما يُشحن للمستخدم. |
| **دور Python** | `python/` يبقى **Reference Oracle** فقط لمقارنة المخرجات الذهبية أثناء الترحيل. لا يُشحن ولا يُستدعى من التطبيق. |
| **حالة v1** | كود `lib/` الحالي (GetX + Python bridge) يظل يعمل أثناء الترحيل. **أي كود جديد للواجهة v2 يُكتب بـ Riverpod فقط.** |
| **إدارة الحالة** | `Riverpod 3.x` هو الخيار الرسمي للواجهة v2. ممنوع `GetX` أو `provider` أو `get_it` في الكود الجديد. |
| **قطبية الأقنعة** | داخلياً في كل النواة: **`Ink = 255` (أبيض) و`Empty = 0` (أسود)**. القلب إلى قطبية الفيلم (`Ink = 0`) في **`IPdfWriter` فقط**. |
| **الألوان** | `Little CMS 2` للتحويلات (`sRGB / CMYK / CIE Lab`) و`CIEDE2000 (ΔE₀₀)` للفارق الإدراكي. ممنوع تحويل LAB→BGR مزدوج. |
| **الـ PDF** | `libharu` خلف `IPdfWriter`: صفحة `1-bit DeviceGray` لكل شبلونة، مقاس `mm → pt`، علامات تسجيل Vector. |
| **الترخيص** | OpenCV `Apache-2.0`، Little CMS `MIT`، libharu `zlib`، VTracer `MIT` (M4 فقط). ممنوع ربط أي كود `GPL`. |
| **ترتيب المراحل** | M1 السلك سكرين (Spot + Halftone) ← M2 DTF ← M3 التطريز. |
| **الإنترنت** | المنتج النهائي يعمل **100% Offline**. لا Telemetry ولا سحابة. |

---

## 3. خريطة المستودع

```text
virtual_design/
├─ lib/                          # Flutter v1 (GetX) — يُرحّل تدريجياً إلى v2
│  └─ core/native/               # جسر Dart FFI الجديد (v2)
├─ native/prepress_core/         # نواة C++ (CMake) — المصدر الوحيد للحقيقة للـ ABI
│  ├─ include/prepress_c_api.h   # C ABI المستقر (ABI v2)
│  ├─ src/                       # 8 وحدات PrepressCore
│  └─ tests/                     # اختبارات C++ / CTest
├─ python/                       # Reference Oracle فقط — لا يُشحن
├─ test/                         # اختبارات Flutter/Dart
├─ tool/                         # سكربتات البناء والتحقق
├─ planning/                     # البلوبرينت الرسمي
├─ docs/                         # وثائق v1 التاريخية
├─ VD/                           # نظام تشغيل المشروع (SOPs / Issues / Delegation)
├─ .agents/skills/               # سكيلز محلية مختارة بعناية (وليست مكتبة ضخمة)
├─ AGENTS.md
├─ PROGRESS.md
└─ CHANGELOG.md
```

> `.agents/skills/` مخصص للسكيلز **الخاصة بالمشروع فقط**. السكيلز العامة تُثبّت عالمياً عبر `npx skills add -g`. ممنوع استيراد مكتبات سكيلز بالجملة.

---

## 4. أوامر العمل الأساسية

```powershell
# Flutter / Dart
flutter pub get
flutter analyze
flutter test

# بناء النواة (يبحث تلقائياً عن CMake المرفق بـ Visual Studio 2022)
powershell -ExecutionPolicy Bypass -File tool/build_native.ps1

# اختبار الـ ABI بعد البناء
native\prepress_core\build\bin\Release\prepress_cli.exe --selftest

# توليد ربط Dart من الهيدر (يتطلب libclang)
dart run ffigen --config ffigen.yaml

# تشغيل الواجهة على Windows
flutter run -d windows
```

**قاعدة:** لا تُعلن نجاح أي أمر إلا بمخرجه الفعلي. ممنوع كتابة "تم الاختبار" بدون لصق أو وصف دقيق للنتيجة.

---

## 5. قواعد C++ / PrepressCore

1. **C ABI فقط** عند الحدود: `extern "C"`, رموز `PP_*`, مقابض مبهمة (`Opaque Handles`).
2. **لا تعبر الاستثناءات الحدود أبداً**: كل دالة `PP_API` تلتقط `...` وتعيد `PPStatus`.
3. كل `struct` عابر للحدود يبدأ بـ `struct_size` و`abi_version`.
4. **ملكية الذاكرة**: الصور والأقنعة عالية الدقة تبقى في C++. لا يُرسل إلى Dart إلا معاينة `RGBA8` (1024–1500 px) وبلاطات الفرشاة `256×256`.
5. **الخيوط**: تجمع العمال = `max(1, logical_cores - 1)` (3 على الجهاز المرجعي). `cv::setNumThreads(1)` داخل الحلقات المتوازية.
6. **الإلغاء التعاوني**: كل عملية طويلة تقبل `PPJobHandle` وتتحقق من `std::atomic<bool>`.
7. **لا `new` / `delete` عاريين** خارج حدود الملكية الموثقة؛ استخدم `std::unique_ptr` و RAII.
8. **C++20** مع `/W4 /permissive- /EHsc /utf-8` على MSVC، و`-Wall -Wextra -Wpedantic` على غير MSVC.
9. **صفر تحذيرات جديدة**. التحذير ليس "ملاحظة".
10. **لا تُضف اعتمادية جديدة** إلا بمراجعة ترخيص + مبرر في `PROGRESS.md` أو ADR.

---

## 6. قواعد Flutter / UI v2

1. **Riverpod 3.x فقط** للكود الجديد: `Notifier` / `AsyncNotifier` / `StreamNotifier`، و`ref.watch` للعرض، `ref.read(...notifier)` في الـ callbacks، `ref.listen` للآثار الجانبية.
2. **Feature-first MVVM**: View غبي + ViewModel واحد لكل feature + Repository كمصدر وحيد للكتابة.
3. **RTL أولاً**: استخدم `EdgeInsetsDirectional` / `AlignmentDirectional` / `TextAlign.start`، واختبر العربية قبل الإنجليزية.
4. **لا نصوص مكتوبة داخل الـ widgets**: كل نص عبر `AppLocalizations` و`app_ar.arb` / `app_en.arb`.
5. **لا `DateTime.now()` في منطق الحالة**: مرّر `Clock` عبر provider.
6. **لا استدعاء مباشر لـ `Process` أو `http` أو `Python`** من الواجهة الجديدة.
7. **الأداء**: استخدم `const`، `ref.watch(select)`، `ListView.builder`، `cacheWidth`، و`RepaintBoundary` عند الحاجة فقط. قِس في profile mode.
8. **الرسام**: افصل `View / Painter / Scene`، واجعل `shouldRepaint` مقارنة قيمة واحدة.
9. **لا تكسر واجهة v1 أثناء الترحيل**: أي شاشة جديدة تُبنى خلف مسار مستقل حتى تُعتمد.

---

## 7. قواعد الأقنعة والألوان والـ PDF

- **قاعدة القطبية المقدسة:** `Ink = 255` داخلياً في كل خطوة (فصل، مورفولوجيا، فرشاة، Underbase، Trapping، Halftone). القلب الوحيد المسموح في `IPdfWriter` عند التصدير.
- أي اختبار يلمس القطبية يجب أن يغطي الحالتين: قناع داخلي (`Ink=255`) وفيلم نهائي (`Ink=0`).
- **الفيزياء**: `px = round(mm × DPI / 25.4)` و`pt = mm × 72 / 25.4`. لا تقريب مبكر.
- **1-bit**: كل شبلونة صفحة `DeviceGray` أحادية، بعلامات تسجيل Vector وبيانات الشبلونة (`Job | Plate # | Ink | LPI | Angle`).
- **الـ Halftone** (M2): تحكم مستقل في `LPI` والزاوية وشكل النقطة و`Dot-Gain LUT`. حذّر إذا `DPI / LPI < 8`.
- **ممنوع** تكرار القلب العشوائي (`cv2.bitwise_not`) أو بناء مصفوفة `(N, K, 3) float32` كاملة.

---

## 8. Git والنظافة

- **ممنوع تتبع**: `venv/`، `python/output_*/`، `native/prepress_core/build/`، أي `*.dll / *.lib / *.pdb` مولّد، أو مجلدات سكيلز ضخمة.
- `.agents/skills/` الحالي **مختار يدوياً**؛ أي إضافة должна تُبرّر في PR/Issue.
- **ممنوع** رفع أسرار أو مفاتيح أو ملفات ترخيص خاصة.
- **الفروع**: `main` محمي بـ `VD/INTEGRATION_LOCK.md`. العمل على `feat/*` أو `fix/*` أو `core/*`، والدمج بعد مراجعة.
- **Commit message**: `type(scope): وصف مختصر` — مثال: `feat(prepress-core): add engine lifecycle ABI`.
- لا تُعيد كتابة تاريخ Git أو تحذف ملفات دون موافقة صريحة.

---

## 9. سير العمل الإلزامي

```text
طلب → SOP-01 (تصنيف + أولوية) → ملف Issue من VD/issues/_template-*.md
     → خطة صغيرة قابلة للمراجعة → موافقة عند الحاجة
     → تنفيذ + اختبارات → مراجعة Diff
     → تحديث PROGRESS.md + CHANGELOG.md → دمج
```

- **مرحلة واحدة في المرة.** لا تفتح M2 قبل إغلاق M1.
- أي تغيير يمس **الـ ABI** أو **قطبية الأقنعة** أو **مخرجات PDF** يحتاج موافقة صريحة + اختبار ذهبي + تحديث `VD/INTEGRATION_LOCK.md` إن لزم.
- أي عطل في فيلم مطبوع فعلي = **P0**. أوقف الميزات الجديدة وأصلحه أولاً.

---

## 10. تعريف "تم" (Definition of Done)

- [ ] معايير القبول (AC) في ملف الـ Issue محققة وموثقة.
- [ ] `flutter analyze` نظيف (أو التحذيرات مبررة ومسجلة).
- [ ] `flutter test` ينجح، واختبار انحدار مضاف لأي إصلاح.
- [ ] `tool/build_native.ps1` ينجح، و`prepress_cli --selftest` ينجح.
- [ ] عند مسّ المعالجة: مقارنة Golden مع Python Oracle (أو مبرر لغيابها).
- [ ] عند مسّ الأداء: قياس فعلي على الجهاز المرجعي، لا أرقام نظرية.
- [ ] `PROGRESS.md` و`CHANGELOG.md` محدّثان.
- [ ] لا Python/HTTP/Process في مسار المنتج، ولا اعتمادية GPL.

---

## 11. ممنوعات سريعة

| ممنوع | البديل |
|---|---|
| `Process.start` / `Process.run` لتشغيل Python | استدعاء C ABI عبر FFI |
| `http` / `localhost` / `192.168.x.x` | معالجة داخل العملية |
| GetX / `provider` / `get_it` في الكود الجديد | Riverpod 3.x |
| قلب القناع في أكثر من مكان | القلب في `IPdfWriter` فقط |
| `Random()` أو `DateTime.now()` في خط المعالجة | بذرة ثابتة + `Clock` محقون |
| نسخ كود من GPL / Adobe / Corel | Clean-room + مواصفات + أوراق علمية |
| "اختبرته وشغال" بدون مخرج | لصق المخرج أو وصفه بدقة |
| إضافة سكيلز بالجملة إلى `.agents` | سكيل محلي مبرر أو تثبيت عالمي |

---

## 12. عند الغموض

اسأل صاحب المشروع قبل:
- تغيير قرار مقفول في البلوبرينت.
- حذف ملفات أو تاريخ Git.
- إضافة مكتبة/ترخيص جديد.
- كسر الـ ABI أو تغيير صيغة `.vdproj`.
- ادعاء نجاح بوابة M1 أو الأداء.

**الأفضل:** خطة صغيرة + سؤال واحد واضح، بدلاً من تنفيذ كبير على افتراض خاطئ.
