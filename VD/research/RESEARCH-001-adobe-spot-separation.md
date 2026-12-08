# RESEARCH-001 — فصل الألوان و Spot Channels في Adobe Illustrator 2020

> **النوع:** بحث مقارنة سلوكية (Behavioral Comparison) — **ليس** نسخاً ولا هندسة عكسية لإعادة استخدام كود.
> **الغرض:** تثبيت قرارات W9b (توسيع ABI للفصل والشبلونات) على أدلة من منتج شائع، لا على ذوق شخصي.
> **التاريخ:** 2026-12-08 · **الأدوات:** REA 7.0.0 (CLI) + Ghidra 12.2 + Temurin JDK 25 + Node 24.23.0.
> **القاعدة الحاكمة:** أي كود أو أصل من Adobe **ممنوع** يدخل المنتج. نأخذ **السلوك والمصطلحات والحدود** فقط، ثم ننفّذ clean-room.

---

## 1. لماذا هذا البحث؟

W8 أنتج فيلم PDF أحادي `DeviceGray` لكل شبلونة برأس `Job | Plate # | Ink | LPI | Angle` وتحذير `DPI/LPI < 8`.
W9b سيضيف: تعداد الشبلونات، عرض الشبلونة، خيارات الفصل، شريط الشبلونات، ومعاينة الفيلم.

السؤال الذي يحسم الـ ABI ليس "كيف يعمل Illustrator"، بل: **ما الحقول التي يحتاجها فني المطبعة فعلاً ليعتمد الفيلم؟**
Illustrator 2020 يعرض هذه الحقول صراحةً في `Print > Output > Document Ink Options`، فهو مرجع جيد لمعرفة *الحد الأدنى* من البيانات لكل شبلونة.

---

## 2. الأهداف وطريقة التحليل

| الهدف | الحجم | SHA-256 | لماذا |
|---|---|---|---|
| `Print.aip` | 589,392 | `6282B3E6…D298BC8A` | لوحة Output وخيارات الوثيقة (Ink Options) |
| `AIRes.dll` | 1,388,112 | `2125A09D…6F44D36D` | نصوص الأخطاء والتلميحات + procsets الـ PostScript |
| `IllustratorUI.aip` | 2,936,400 | `B46023CF…A2723B848` | خيارات Overprint داخل الواجهة + صياغة القطبية في البريسِتات |
| `TransformPalett.aip` | 460,368 | `25733ED5…E592BB2` | مرجع سابق (قفل النسبة) — 2,080 دالة، 972 نص |

الأوامر المستخدمة (كلها للقراءة فقط):

```powershell
rea inspect-pe-resources <dll> --json          # جرد موارد PE
rea inspect <aip> --provider ghidra --json     # فتح Ghidra + عدد الدوال/النصوص/المقاطع
rea decompile-all <aip> --output <dir> --json  # كود زائف لكل الدوال
```

**حدود بيئية مسجّلة:** دعم Ghidra على Windows x64 هو حدّ **P0 تجريبي** في REA (قراءة فقط، NTFS محلي).
كما أن `rea setup` سجّل MCP في `C:\Users\Momen\.config\opencode\opencode.jsonc` وسكيل في `C:\Users\Momen\.agents\skills\reverse-engineer-anything`.

> **إصلاحان للبيئة سُجّلا أثناء العمل (شفافية):**
> 1. حزمة `jdk25.zip` الأولى استُخرجت ناقصة (بلا `javac.exe`) فرفض REA المزوّد بوسم `runtime only`؛ أُعيد الاستخراج إلى `E:\temp\opencode\jdk25-jdk\jdk-25.0.5.1+2` وأصبح الفحص `JDK`.
> 2. استخراج Ghidra الأول كان ناقصاً فأوقف التشغيل بـ `java.io.IOException: Failed to find the 'Utility' module!`؛ أُعيد الاستخراج (`5,324` ملف داخل الأرشيف) وأصبح `rea doctor --provider ghidra` أخضر بالكامل.
>
> **ملاحظة:** جرد `TransformPalett.aip` (2,080 دالة) نجح قبل الإصلاح الثاني، أما تفكيك `Print.aip` فلم يبدأ إلا بعده.

---

## 3. الأدلة

نستخدم معرّفات `E-xx` للإحالة من `PROGRESS.md` أو من ملف الـ Issue.

### 3.1 لوحة Output في `Print.aip` — العقد الظاهري للشبلونة

| # | الدليل (نص حرفي) | الموقع |
|---|---|---|
| E-01 | `HeaderInk=Document Ink` | `$$$/Print/Str/HeaderInk` |
| E-02 | `HeaderAngle=Angle` | `$$$/Print/Str/HeaderAngle` |
| E-03 | `HeaderScreen=Dot Shape` | `$$$/Print/Str/HeaderScreen` |
| E-04 | `DefaultHalftone=Default Halftone` | `$$$/Print/Str/DefaultHalftone` |
| E-05 | `Inks/Print`, `Inks/Ink`, `Inks/Frequency`, `Inks/Angle`, `Inks/Screening` | `$$$/Print/Str/Summary/Output/...` |
| E-06 | `static_text(... Document Ink Options)` + `button("ResetInks", "Reset to Defaults")` + `multicolumn_tree(identifier:"InkList", height: 164)` | Adam sheet داخل `Print.aip` |
| E-07 | `numInks:3;` (القيمة الابتدائية) و `valueEmulsion: 0` | Adam sheet |
| E-08 | وضعان فقط: `Separations (Host-Based)` = 1 و `In-RIP Separations` = 2 | `$$$/Print/Str/1602` و `1603` |
| E-09 | `Convert All Spot Colors to Process` و `Overprint Black` (كلاهما checkbox في نفس اللوحة) | `$$$/Print/Options/Out/Convert` و `/OPB` |
| E-10 | `Printer Resolution:` و `Image:` و `Emulsion:` منسدلات في نفس اللوحة | `$$$/Print/Options/Out/...` |
| E-11 | `ConvertAllSpot` يُخفى عندما `numInks <= 4` أو ليس طابعة PostScript | Adam sheet |
| E-12 | زر ربط الـ Bleed يستخدم زوج الأيقونات `Unlink_Md_N` / `Link_Md_N` مع `alt=Make all settings the same` | Adam sheet |
| E-39 | جدول الحبرات **6 أعمدة** بعرض `22 · 22 · 160 · 80 · 64 · 80` px وارتفاع صف 22، وأسماء الأعمدة من `HeaderInk` و`HeaderFreq` و`HeaderAngle` و`HeaderScreen` | `0x61956f10` (بعد `decompile-all`) |
| E-40 | العمودان 0 و1 بلا اسم وبعرض 22 px فقط = خانة تفعيل + مربّع لون الحبر | نفس الدالة |

**القراءة:** الشبلونة عند Adobe صفّ في جدول من **ستة أعمدة**: عمودان أيقونيان (تفعيل الطباعة + لون/سواتش)، ثم أربعة أعمدة مسمّاة: `Document Ink` · `Frequency` · `Angle` · `Dot Shape`. القيمة الابتدائية لعدد الحبرات 3 (أي أن الجدول يُبنى من محتوى الوثيقة وقت الفتح، لا من قائمة ثابتة).

### 3.2 حدود وأخطاء الفصل في `AIRes.dll`

| # | النص | المفتاح |
|---|---|---|
| E-13 | `The pages selected to print do not contain any inks that will produce plates.` | `$$$/STR/257/288` |
| E-14 | `Cannot color separate more than 27 spot colors. Print separations with fewer spot colors, either by deselecting them in the Output panel or by converting them to process.` | `$$$/STR/257/305` |
| E-15 | نفس السقف يتكرر مع الشفافية: `more than 27 spot colors and uses transparency` | `$$$/STR/257/308` و `309` |
| E-16 | `more than 27 spot colors and overprints are being simulated` | `$$$/STR/257/310` |
| E-17 | `Overprint Preview ... more than 27 spot colors` | `$$$/STR/257/5` |
| E-18 | `The halftone angle` · `The halftone frequency` · `The output resolution` · `All ink percentages` | `$$$/STR/257/401` · `402` · `348` · `117` |

**القراءة:** سقف **27** حبراً Spot ناتج عن بنية طباعة الـ PostScript (مساحة أسماء الانفصالات)، وليس عن ذاكرة. وهو سقف **يُبلَّغ للمستخدم قبل الطباعة** بنص واضح، لا بانهيار.

### 3.3 نموذج الفصل الفعلي — procsets مدمجة في `AIRes.dll`

Adobe Illustrator يصدّر إلى PostScript ويترك الفصل للـ RIP في وضع Host-Based. الأدلة من الـ procsets المضمّنة:

| # | الدليل | المعنى |
|---|---|---|
| E-19 | `/Adobe_separate 34 dict` + `Adobe_separate_vars 22 dict` مع `separation` افتراضياً `/proof` | حالة الفصل تُدار كـ graphics-state property |
| E-20 | `setprocessseparate → processseparationset` و `setcustomseparate → customseparationset`، وكل منهما قاموس بـ 6 مداخل فيها `proof` و `processcyan` و `processmagenta` و `processyellow` | لكل "حبر" دالة معالجة: تُمرَّر قيمة اللون فتُخرج رمادياً للفيلم |
| E-21 | `findcmykcustomcolor` يبني `5 packedarray` والاسم عند الفهرس **4**، و `customcolors` قاموس مفهرس **بالاسم** | هوية الحبر = اسمه، لا رقمه |
| E-22 | `setcmykcolor` مع `customcolor` ينفّذ `._setcmykcolor currentgray 1 exch sub .setcustomseparate` | الشبلونة الـ Spot تُشتق كـ **1 − gray** (أي قطبية "حبر = أسود" في الفيلم) |
| E-23 | `processblack` يضبط `nulldevice` عندما يكون التغطية 0 و `overprint` مفعّلاً | الأوفربرنت يُدار كحالة جهاز، لا كدمج بكسلات |
| E-24 | `setAIseparationgray` يستخدم `[/Separation (All) /DeviceCMYK {dup dup dup}]` كخطة بديلة | يوجد انفصال "All" إضافي بجانب الحبرات |
| E-25 | `Adobe_screens_AI5`: إذا `deviceDPI > 600` أو الطباعة composite → `screenid = -1` (بلا شاشة مخصّصة) | الشاشات المخصّصة تُطبَّق فقط على مخرجات منفصلة وبقطة ≤ 600 DPI |
| E-26 | وإلا: `deviceDPI currentScreenFreq dup dup 60 ge exch 150 le and deviceDPI 300 le and {pop 60} if div 1.41421 div 0.5 add cvi` | إن كان التردد داخل 60–150 وكانت البقطة ≤300 DPI **يُستبدل بـ 60**، ثم يُقسم DPI على التردد، ويُقسم على **√2** (45°)، ويُقرَّب — أي أن حجم خلية الشاشة يُحسب حسابياً، لا يُقرأ من جدول |
| E-27 | `screenid` 2..8 → `customsize` = 16, 24, 16, 20, 24, 28, 16 مع `customdata2..8` (مصفوفات عتبة hex) ثم `setscreen` | "Dot Shape" في الواجهة = **مصفوفة عتبة** (Spot/Ellipse/Line…) لا معادلة رياضية |
| E-28 | `level2ScreenFreq`: `HalftoneType 1 → Frequency`، `2 → GrayFrequency`، `5 → Default` | دعم ثلاث بنى شاشة PostScript مختلفة |

**القراءة:** Illustrator **لا يفصل بنفسه** في هذا الوضع — يبني تدفّقاً يصف لكل حبر كيف يُحوَّل إلى رمادي، ويترك الـ RIP يولّد الشاشة. وبالتالي:
- ما نراه في الواجهة (LPI/Angle/Dot Shape) هو **بيانات وصفية تُرسَل**، لا نتيجة معالجة محلية.
- حدود 60–150 LPI و √2 أعلاه هي **منطق توليد شاشة داخل Illustrator** للطابعات غير الـ PostScript-3 فقط (legacy procsets)، وليست قاعدة عامة.

### 3.4 القطبية والـ Overprint في `IllustratorUI.aip`

| # | النص | الدلالة |
|---|---|---|
| E-29 | `…350% total area of ink coverage, positive plate, bright white coated stock` / `…negative plate…` | مصطلحات البريسِتات تفصل **positive** عن **negative** صراحةً، وتقرنها بورق وطلاء |
| E-30 | `enableSimulateBlackinkCheckbox` · `simulateBlackinkCheckbox` · `OverprintsPopupVal` · `documentHasOverprints` | محاكاة الحبر الأسود وقائمة الأوفربرنت خيارات مستقلة عن الطباعة |
| E-31 | `AI11 EPS Overprints` · `AI12 AI Overprints` | توافق الأوفربرنت مُرقَّم بإصدار الصيغة (حقول توافق لا سلوك افتراضي) |
| E-32 | `$$$/_AttributePalette/Str/16001=&Show Overprint Only` و `overPrintFill` / `overPrintStroke` | الأوفربرنت صفة **كائن** (تعبئة/حد)، لا صفة شبلونة |

### 3.5 Photoshop 2021 — نموذج Spot Channel (المقابل الأقرب لشغلنا)

Illustrator وصفّي (Vector + PostScript). أما Virtual Design فيبدأ من **صورة نقطية**، فالمقابل الأقرب هو قنوات الحبر في Photoshop، لأنها أيضاً «صورة لكل حبر».

| # | الدليل | الموقع في `Photoshop.exe` |
|---|---|---|
| E-33 | `New Spot Channel...` · `Merge Spot Channel...` · `Delete Channel` | `$$$/Menu/Channels/NewSpotChannel` · `$$$/Menu/Image/MergeSpot` |
| E-34 | نافذة القناة: `Solidity:` · `Opacity:` · `Color Picker (Channel Color)` | `$$$/AlphaOptions/Solidity` · `$$$/AlphaOptions/Opacity` · `$$$/Channel/SelectChannelColor` |
| E-35 | أخطاء صريحة: `because it does not work with spot channels` و `has extra alpha or spot color channels` | `$$$/ErrorStrings/NotWithSpotChannels` · `$$$/private/AlphaChannelsRemove` |
| E-36 | واجهة AGM لمساحة لون الانفصال: `GetInkSolidity` · `GetSeparationIsSpotColor` · `GetTintTransform` · `GetAltColors` · `GetDeviceNColorant` | جدول دوال AGM |
| E-37 | `NumProcessComponents` · `NumSpotComponents` · `HasFullSetOfProcessComponents` · `WillBehaveAsNChannel` · `GetSubSpaceChannels` | جدول دوال AGM |
| E-38 | Duotone: `All ink names must be specified` | `$$$/UDuotone/IsHierarchyValid/NeedAllNames` |

**القراءة (مهمة لـ W9b):**
- النموذج الحقيقي عند Adobe = **مكوّنات عملية (Process) + مكوّنات Spot** في نفس مساحة اللون، ولكل مكوّن Spot: اسم، لون بديل، دالة Tint، و**Solidity**.
- `Solidity` و`Opacity` مفيدان في صورة **8-bit** تُعرض على الشاشة؛ وفي فيلم **1-bit** لا وجود لهما — الشبلونة إما حبر أو فراغ. لذلك **لا نضعهما في `PPPlateInfo`**، ونذكر ذلك صراحةً في التوثيق.
- `TintTransform` هو ما يقابل عندنا: تغطية الحبر (coverage) → عتبة 1-bit.
- دعم Photoshop لـ **أكثر من 4 قنوات Spot** مفتوح (Multichannel/DeviceN)، لا سقف 27 — لأن السقف عند Illustrator جاء من PostScript لا من نموذج البيانات.

---

## 4. جدول المقارنة مع Virtual Design

| البُعد | Adobe Illustrator 2020 | Virtual Design (الحالي + خطة W9b) | القرار |
|---|---|---|---|
| نموذج الفصل | Host-based: يصف الحبر ويترك الفصل للـ RIP (E-20…E-24) | فصل داخلي حقيقي إلى أقنعة `Ink=255`، ثم فيلم 1-bit لكل شبلونة | **نبقى داخليين** — لا RIP في بيئة المطابع الصغيرة، وهذا تميّزنا |
| هوية الحبر | الاسم (مفتاح قاموس) (E-21) | `Ink` نص في ترويسة الفيلم | ✅ مطابق؛ نضيف `plate_id` ثابتاً بجانبه |
| حد الحبرات | 27 Spot كحد معلن ومفحوص (E-14…E-17) | غير موثّق | **قرار W9b:** سقف صريح + `PP_ERR_LIMIT_EXCEEDED` + رسالة ARB، لا انهيار |
| نموذج البيانات | Process + Spot في نفس مساحة اللون (`NumProcessComponents`/`NumSpotComponents`) (E-37) | شبلونات مرقّمة بلا نوع صريح | نضيف `ink_kind` (process/spot) |
| Solidity / Opacity | خصائص قناة 8-bit (E-34) | لا معنى لها في 1-bit | **مستبعدة صراحةً** من `PPPlateInfo` |
| Tint | دالة Tint لكل حبر (E-36) | عتبة على التغطية | نطابق السلوك لا التسمية |
| تسمية الحبر | مفتاح قاموس = الاسم، والـ Duotone يرفض اسماً فارغاً (E-21, E-38) | `Ink` نص + تحذير `INK_LABEL_EMPTY` | **نُبقيه تحذيراً** لا خطأً — الفيلم صالح فيزيائياً (مخالفة معلنة لـ Adobe) |
| بيانات الشبلونة | Ink · Print · Frequency · Angle · Dot Shape (E-01…E-05) | `Ink` · `LPI` · `Angle` فقط | **نضيف** `enabled` و `dot_shape` (Dot shape يُنفَّذ في M2، يُخزَّن الآن) |
| القطبية | positive/negative plate (E-29) | `FilmPolarity.positive/negative` + قلب واحد في `IPdfWriter` | ✅ مطابق |
| الأوفربرنت | صفة كائن + Overprint Black + محاكاة (E-09, E-30, E-32) | خارج نطاق M1 | **نسجّله كخارج نطاق** ولا ندّعي تغطيته |
| Host vs In-RIP | وضعان (E-08) | Host فقط | ✅ مقصود |
| Emulsion / Printer Resolution | منسدلات RIP (E-10) | لا معنى لها بلا RIP | نتجاهلها صراحةً |
| حدود الشاشة | شاشة مخصّصة فقط عند ≤600 DPI وغير composite، واستبدال التردد بـ60 عند ≤300 DPI، وعامل √2 (E-25…E-27) | تحذير `DPI/LPI < 8` بلا حصر | **نُبقي التحذير** (المستخدم حرّ)، ونوثّق أن الحصر Adobe-legacy خاص بـ PS |
| قفل قيم متعددة | زر Link/Unlink بأيقونتين (E-12) | قفل نسبة العرض/الارتفاع (W9a) | ✅ نفس العُرف البصري |

---

## 5. قرارات W9b المقترحة (مبنية على الأدلة أعلاه)

1. **`PPPlateInfo` (additive, `struct_size` + `abi_version`)** بالحقول:
   `plate_id`, `ink_name[64]` (UTF-8), `ink_kind` (process/spot), `ink_rgb` (0xRRGGBB للعرض فقط), `enabled`, `lpi`, `angle_deg`, `dot_shape`, `coverage_permille`.
   — يغطي عمودَي Adobe الأيقونيين والمسمّاة (E-01…E-05, E-40) دون أي اعتماد على PostScript، و`ink_rgb` للعرض في الواجهة فقط لا للفيلم.
2. **سقف صريح للحبرات** (`PP_MAX_PLATES = 32` مبدئياً) مع رفض واضح، استلهاماً من E-14 لا نسخاً للرقم 27.
3. **`pp_project_plate_proxy(project, plate_id, buffer)`**: معاينة RGBA8 لكل شبلونة بنفس حد الـ 1500 px المستخدم للمصدر.
4. **`pp_project_plate_set_options(...)`**: تفعيل/تعطيل، LPI، Angle، DotShape — بلا إعادة فصل.
5. **القطبية تبقى في `IPdfWriter` فقط**؛ `PPPlateInfo` لا يحمل قطبية أبداً (E-22 يوضّح أن Adobe يقلب عند الإخراج أيضاً).
6. **الترتيب**: Process أولاً بترتيب CMYK ثم Spot بترتيب أول ظهور في الصورة — قابل للاختبار حتمياً.
7. **اسم الحبر الفارغ**: يُبقى **تحذيراً** (موجود أصلاً: `INK_LABEL_EMPTY` في `preflight.cpp`) لا خطأً — الفيلم صالح فيزيائياً، والمشكلة تسمية فقط. (Adobe يرفضه في Duotone، E-38، ونحن نختلف عنه بقرار معلن.)
8. **Solidity/Opacity مستبعدان** من الـ ABI لأن الفيلم 1-bit (E-34) — يُذكر السبب في التوثيق حتى لا يُعاد طرحهما.

---

## 6. ما لم نثبته (حدود صادقة)

- **لم نحلّل** `Illustrator.exe` (28.5 MB) ولا `AILib.dll` (17.5 MB): لا دليل على خوارزمية توزيع **الزوايا الافتراضية** للحبرات الـ Spot، ولا على قيم LPI الافتراضية.
- `Photoshop.exe` (211.5 MB) لم يُفكَّك بالـ Ghidra؛ أدلة Photoshop أعلاه **نصوص وموارد فقط**، لا كود.
- `Print.aip` فُكِّك: **2,502 دالة مختارة، 1,811 مكتوبة، 691 خارجية، 0 فشل** (8.2 دقيقة). لكن جدول `InkList` أعلاه هو **بناء الواجهة**؛ لم نستخرج قيم الزوايا/الترددات الافتراضية من بنية بيانات الحبر، فلا نستنتج أرقاماً.
- لم نجد في الكود المفكَّك أي لاحقة وحدة للتردد أو الزاوية (`lpi`/`deg`)؛ الوحدة ضمنية في الواجهة — وهذا **غياب دليل** لا دليل على الغياب.
- ثغرة معروفة في المزوّد (`ghidra-9996`): Ghidra 12.2 قد يحذف مراجع jump-table ويخرج كوداً زائفاً خاطئاً في switch مُترجَم بـ clang -O0؛ `Print.aip` مبني بـ MSVC فالتأثير غير مؤكد، لكنه مسجّل كحد.
- الـ procsets في `AIRes.dll` تعود لعصر AI5 وتُحفظ للتوافق؛ **ليست** وصفاً لمحرك RIP حديث.
- Ghidra على Windows حدّ P0 تجريبي: الأعداد (دوال/نصوص) **جرد مزوّد** لا إثبات اكتمال.
- نسخة Adobe المثبتة لدينا تحتوي مكوّنات تحميل مشبوهة (`Torq`, `dynamic-torqnative.dll`) — **لم تُحلَّل ولم يُعتمد عليها**.

---

## 7. المراجع

- `VD/research/RESEARCH-001-adobe-spot-separation.md` (هذا الملف).
- `native/prepress_core/include/prepress_c_api.h` — الـ ABI الحالي (v2) قبل توسيع W9b.
- `native/prepress_core/src/core/project.cpp` — `pp_project_separate` و `pp_project_export_pdf` ما زالت `PP_ERR_NOT_IMPLEMENTED`.
- البلوبرينت الرسمي — `planning/blueprint_v2_ar.md` كما تشير إليه `AGENTS.md`؛ الملف الفعلي حالياً **خارج المستودع** في `G:\Designs\design app\planning\blueprint_v2_ar.md` (فرق مسجّل بانتظار قرار المالك: نقل أم إصلاح الإشارة).
- أدلة خام محفوظة خارج المستودع في `E:\temp\opencode\` (`print-strings.txt`, `aires-strings.txt`, `illustratorui-strings.txt`, `decomp/print/`).
