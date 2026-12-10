# RESEARCH-002 — تصدير PDF الفيلم في Adobe Illustrator 2020 (مقارنة بنيوية وسلوكية)

> **النوع:** بحث مقارنة سلوكية وبنيوية (Behavioral/Structural Comparison) — **ليس** نسخاً ولا إعادة استخدام كود أو أصول.
> **الغرض:** تثبيت قرارات تنفيذ `pp_project_export_pdf` (نواة التصدير في PrepressCore) على أدلة من منتج شائع ومن ملفات فيلم حقيقية، لا على ذوق شخصي.
> **التاريخ:** 2026-12-10 · **الأدوات:** REA 7.0.0 (MCP، فتح `PDFFormatUI.aip` وبحث النصوص) + استخراج نصوص واجهة للقراءة فقط + تحليل بنيوي بـ `pypdf` (تحليل فقط، لا يدخل المنتج).
> **القاعدة الحاكمة:** أي كود أو أصل من Adobe **ممنوع** يدخل المنتج. نأخذ **السلوك والمصطلحات والحدود** فقط، ثم ننفّذ clean-room.

---

## 1. لماذا هذا البحث؟

W8 أنتج `LibHaruWriter` (كاتب PDF داخلي: `DeviceGray` 1-bit، علامات تسجيل Vector، ترويسة `Job | Plate # | Ink | LPI | Angle`)، لكن `pp_project_export_pdf` ظلّ Stub. هذه المرحلة توصّل الـ Stub بالمشروع الحقيقي: شبلونات مفعّلة من `PlateStore` + مواصفات صفحة من الواجهة.

الأسئلة التي يحسمها هذا البحث:

1. ما **حقول المواصفات** التي يحتاجها فني المطبعة فعلاً عند التصدير/الطباعة الانفصالية؟
2. هل **وضع العمل الفني** على الصفحة «ملاءمة للصفحة» (Fit) أم «حجم فعلي 1:1»؟
3. ما **بنية ملف الفيلم** المثالية لكل شبلونة (صفحة لكل حبر؟ صفحة = مقاس الشيت أم الأرت بورد؟ ضغط أحادي؟ قطبية؟)
4. أين تقع **القطبية** (Positive/Negative) في واجهة Adobe، لتطابق قيمها قيم `FilmPolarity` عندنا؟

---

## 2. الأهداف وطريقة التحليل

| الهدف | لماذا |
|---|---|
| `Print.aip` (Illustrator 2020) | لوحة Print > Output: الوضع (Mode)، القطبية (Image)، الانبعاث (Emulsion)، علامات الطباعة (Marks)، وجدول Document Ink Options |
| `PDFFormatUI.aip` (Illustrator 2020) | خيارات حفظ PDF: ضغط الصور الأحادية (Monochrome)، دقة الـ Mono، وOutput Intent |
| `AZMA_ZeroGirl_films_600dpi.pdf` | فيلم حقيقي بضغط CCITT Group 4 — 2 صفحة، صورة 1-bit لكل صفحة |
| `AZMA_ZeroCtrl_films_600dpi.pdf` | فيلم حقيقي بضغط Flate + ICCBased — مرجع ثانوي للمقارنة البنيوية |
| `python/core/vector_exporter.py` (Oracle) | سلوك الترحيل الحالي: أوضاع `fit_to_page / actual_size / custom_scale` وغيرها |

الأوامر المستخدمة (كلها للقراءة فقط):

```powershell
# نصوص واجهة Adobe (بحث حرفي عن مفاتيح الحقول)
python extract_strings.py PDFFormatUI.aip "CCITT" "ZIP" "MonoPPI" ...
python extract_strings.py Print.aip "Positive" "Negative" "Emulsion" "Registration" ...
# تحليل بنيوي لملفات الفيلم المرجعية
python analyze_pdfs.py AZMA_ZeroGirl_films_600dpi.pdf AZMA_ZeroCtrl_films_600dpi.pdf
python analyze_boxes.py  AZMA_ZeroGirl_films_600dpi.pdf
```

> **حدود مسجّلة:** البحث نصّي وسلوكي فقط. عناوين عناصر التحكم وقيم القوائم المنسدلة تُقرأ كنصوص واجهة؛ لم تُفكَّك خوارزمية التوليد الداخلية، ولم تُنسخ أي صياغة كود.

---

## 3. الأدلة

نستخدم معرّفات `F-xx` للإحالة من `PROGRESS.md` أو ملف الـ Issue.

### 3.1 لوحة Output في `Print.aip` — عقد القطبية والانبعاث والوضع

| # | الدليل (نص حرفي) | الموقع |
|---|---|---|
| F-01 | `iMode: Composite = 0` · `Separations (Host-Based) = 1` · `In-RIP Separations = 2` | `$$$/Print/Str/1601..1603` |
| F-02 | `iImageOptions: Positive = 0` · `Negative = 1` | `$$$/Print/Str/1801` و`1802` |
| F-03 | `iEmulsion: Up (Right Reading) = 0` · `Down (Right Reading) = 1` | `$$$/Print/Str/1701` و`1702` |
| F-04 | `valueImage` يُجبر على `0` ما لم يكن وضع الانفصالات + طابعة PostScript | Adam sheet: `unlink valueImage: 0 <== DeviceIndependent \|\| valueMode == 0 \|\| !isPSPrinter ? 0 : valueImage` |
| F-05 | `popup(identifier:"ModePopup", name:"Mode:")` + `popup(identifier:"ImgOption", name:"Image:")` + `popup(identifier:"Emul", name:"Emulsion:")` في لوحة Output واحدة | Adam sheet |
| F-06 | `Printer Resolution:` و`Document Ink Options` (جدول الحبرات) في اللوحة نفسها | `$$$/Print/Options/Out/...` (انظر RESEARCH-001 §3.1) |

**القراءة:** القطبية عند Adobe خيار **ثنائي فقط**: `Positive = 0` و`Negative = 1` — وهو التطابق العددي نفسه في `pp::FilmPolarity { positive = 0, negative = 1 }` عندنا (الذي التزمناه منذ W8). كما أن Adobe يقيّد القطبية بوضع الانفصالات، لأنها بلا معنى في Composite — وهو منطقنا: `polarity` في مواصفات الفيلم فقط، لا تعبر أبداً إلى الفصل أو القناع (عقد القطبية المقدسة).

الانبعاث (Emulsion: Up/Down Right Reading) هو اختيار **اتجاه عرض الفيلم** للمطبعة، لا علاقة له بقلب البكسلات؛ لذلك هو **خارج** `spec_json` في M1 (انظر §5 القرارات وما لم يُثبت).

### 3.2 علامات الطباعة (Marks & Bleeds) في `Print.aip`

| # | الدليل (نص حرفي) | الموقع |
|---|---|---|
| F-07 | `checkbox(identifier:"TrimMarks", name:"Trim Marks")` | Adam sheet |
| F-08 | `checkbox(identifier:"RegistrationMarks", name:"Registration Marks")` | Adam sheet |
| F-09 | `popup(identifier:"MarkType", name:"Printer Mark Type:")` | Adam sheet |
| F-10 | `popup(identifier:"MarkWeight", name:"Trim Mark Weight:")` | Adam sheet |
| F-11 | `edit_number(identifier:"MarkOffset", name:"Offset:", unit:"CurrentDocumentUnit", stepper:true)` | Adam sheet |
| F-12 | ملخص MarksBleeds يعرض: `Trim Marks` · `Registration Marks` · `Color Bars` · `Page Information` · `Mark Weight` · `Mark Offset` · `Bleed Left/Top/Right/Bottom` | `$$$/Print/Str/Summary/MarksBleeds/...` |

**القراءة:** علامات التسجيل عند Adobe **checkbox مستقل** عن Trim Marks وعن Color Bars وعن Page Information — أي أربعة مفاتيح مستقلة لا مفتاح واحد «العلامات». في M1 عندنا يوجد نوع واحد فقط (Registration عبر `PrintGeometry`)، لذلك يكفي مفتاح منطقي واحد `registration_marks` الآن، مع بقاء أنواع Adobe الأخرى خارج النطاق صراحةً (قرار D-04).

ملاحظة: `MarkOffset` عند Adobe هو **إزاحة العلامة عن حافة الـ Artboard**، ويُحرَّر بوحدة الوثيقة. عندنا يقوم الهامش الموحّد `margin_mm` بالدورين معاً (منطقة العلامات + حارس منطقة التصميم) — تبسيط M1 مقصود وموثّق في `PrintSpec`.

### 3.3 ضغط الصور الأحادية في `PDFFormatUI.aip`

| # | الدليل (نص حرفي) | الموقع |
|---|---|---|
| F-13 | قائمة ضغط Monochrome: `CCITT Group 3 = 2` · `CCITT Group 4 = 3` · `ZIP = 4` | `$$$/PDFFormat/Menus/16901/Item2..4` |
| F-14 | قائمة ضغط الصور الملونة: `Automatic (JPEG) = 2` · `Automatic (JPEG2000) = 3` · `JPEG = 4` · `JPEG2000 = 5` · `ZIP = 6` — **لا JPEG في قائمة الأحادي** | `$$$/PDFFormat/Menus/16900/Item2..6` |
| F-15 | حقول `MonoPPIEditNumber` و`MonoPPIToleranceEditNumber` و`MonoSamplingOption` مع نص `ppi for images above` | Adam sheet (`Monochrome Bitmap Images`) |
| F-16 | نصوص Output Intent Profile Name / URL (`desc13`/`desc14`) | `$$$/PDFFileFormat/Str/desc13..14` |

**القراءة:** للصور الأحادية 1-bit، خيارات Adobe هي **CCITT G3 / CCITT G4 / ZIP** فقط — JPEG مستبعد بنيوياً لأنه مدمّر (Lossy) ويشوّه حواف البكسل المفرد. وهذا يطابق اختيار `LibHaruWriter` الحالي (CCITT عبر libharu مع `HPDF_COMP_ALL`، ومثبّت باختبارات `pdf_tests` في W8). لذلك **لا حقل ضغط** في `spec_json` لـ M1: القرار محسوبٌ مسبقاً لصالح CCITT G4 كنوع افتراضي للفيلم الأحادي (قرار D-02).

حقول Mono PPI عند Adobe تتحكم في **إعادة أخذ عينات** الصور المضمّنة عند الحفظ (Downsampling فوق دقة معيّنة). عندنا لا توجد إعادة عيّنة: القناع يُكتب بدقته الكاملة كما هو، والدقة الفيزيائية تُضبط من `dpi` الصفحة — تبسيط موثّق، والفارق عن Adobe مسجّل في §5.

### 3.4 البنية الفعلية لملفات الفيلم المرجعية (تحليل `pypdf`)

**`AZMA_ZeroGirl_films_600dpi.pdf`** (المرجع الأساسي):

| البند | القيمة |
|---|---|
| إصدار PDF / جذره | `%PDF-1.4` — الجذر فيه `/Type` و`/Pages` فقط |
| الصفحات | **2** صفحة (شبلونة لكل صفحة) |
| MediaBox | `1145.16 × 1034.64 pt` = **403.99 × 364.99 mm** |
| صورة كل صفحة | `/image`: 9543×8622 بكسل، **1-bit**، `/DeviceGray`، `/CCITTFaxDecode` بـ `K=-1` و`BlackIs1=true` و`Columns=9543` |
| الدقة الفعلية | 9543px ÷ (403.99mm ÷ 25.4) = **600 DPI** بالضبط |
| محتوى الصفحة | سطر واحد: `q 1145.16 0 0 1034.64 0 0 cm /image Do Q` (الصورة ممدودة على الصفحة كلها) |
| البيانات الوصفية | `Title` + `CreationDate` + `ModDate` فقط |

**`AZMA_ZeroCtrl_films_600dpi.pdf`** (مرجع ثانوي):

| البند | القيمة |
|---|---|
| الصفحات | **2** صفحة |
| MediaBox | `1145.1969 × 1034.6456 pt` (≈ 404.00 × 365.00 mm) |
| صورة كل صفحة | `/fzImg0`: 9543×8622، **1-bit**، **ICCBased**، `/FlateDecode` |
| محتوى الصفحة | `q 1145.16 0 0 1034.64 .01532 0 cm /fzImg0 Do Q` |
| البيانات الوصفية | لا شيء (`metadata = None`) |

> **استنتاج مُعلَّم كاحتمال لا كحقيقة:** أسماء الكائنات `/fzImg0` و`/fzFrm0` في كلا الملفين توحي بأن التوليد تمّ بأداة خارجية بطابع MuPDF (`fz` = Fitz)، وليس بإخراج Illustrator المباشر. لذلك نتعامل مع الملفين كـ **مرجع بنيوي للفيلم** (صفحة لكل حبر، 1-bit، مقاس فيزيائي)، لا كدليل على سلوك Illustrator الداخلي.

**القراءة المشتركة:**

1. **صفحة لكل شبلونة** في الملفين معاً — يطابق عقدنا (`IPdfWriter` يكتب وثيقة واحدة متعددة الصفحات، صفحة لكل `FilmPlate`).
2. **MediaBox = مقاس الشيت الفيزيائي**، والصورة ممدودة على الصفحة كلها عبر `cm` — أي أن «الصفحة» هناك هي مساحة العمل نفسها، لا شيتاً بهوامش وعلامات. عندنا التصميم مختلف عمداً: الصفحة شيت مطبعة بهامش وعلامات تسجيل وترويسة، والعمل الفني داخل منطقة الطباعة (`printable`) — لأن منتجنا يصدّر «فيلم مطبعة» لا «أرت بورد». الفارق موثّق ولا يُخفى.
3. **1-bit + DeviceGray + CCITT G4** هو الشكل المشترك الأقوى (ZeroGirl)، والـ Flate/ICCBased في ZeroCtrl بديل توليدي لا معيار فيلم (ICC لصورة أحادية لا يضيف شيئاً للـ RIP).
4. لا علامات تسجيل ولا ترويسة داخل هذين الملفين (المحتوى سطر واحد فقط) — أي أن ملفات الإنتاج هذه اعتمدت على قصّ خارجي. عندنا العلامات والترويسة جزء من الملف (قرار منتج موثّق منذ W8، ويبقى).

### 3.5 سلوك Python Oracle في التموضع (`vector_exporter.py`)

| # | الدليل | المعنى |
|---|---|---|
| F-17 | `ScaleMode = ["fit_to_page", "actual_size", "custom_scale"]` | ثلاثة أوضاع تموضع معرّفة في الـ Oracle |
| F-18 | أوضاع إضافية في التنفيذ الفعلي: `fit_to_paper_width` · `fit_to_paper_height` · `fill_paper` · `specific_width` (هدف بالملم) | الـ Oracle أوسع من الـ Literal المعلن |
| F-19 | `actual_size` ⇒ `scale_factor = 1.0` باعتماد `effective_dpi` مشتق من نسبة تصغير القناع عن الأصل | الحجم الفعلي يحتاج **مرجع DPI للمصدر**، لا DPI الإخراج وحده |
| F-20 | `fit_to_page` (الافتراضي) ⇒ `min(printable_w/src_w, printable_h/src_h)` مع سقف تكبير آلي | الملاءمة الآمنة هي الافتراضي السلوكي |

**القراءة:** الـ Oracle نفسه يقرّ بأن «الحجم الفعلي» بلا `source_dpi` سليم مضلّل (F-19: الدقة الفعالة تُشتق من تاريخ القناع). لذلك يدخل `source_dpi` في مخططنا كحقل صريح لوضع `actual_size`، ويكون `fit` هو الافتراضي (F-20)، مع رفض صريح — لا قصّ صامت — إذا تجاوز الحجم الفعلي منطقة الطباعة.

### 3.6 مقارنتنا الحالية (W8 `LibHaruWriter`) مقابل المرجع

| محور | Illustrator / ملفات مرجعية | عندنا (W8، قبل هذه المرحلة) | الحكم |
|---|---|---|---|
| صفحات الوثيقة | صفحة لكل حبر (F-§3.4) | صفحة لكل `FilmPlate` | ✅ مطابق |
| لون/عمق الصورة | 1-bit DeviceGray | 1-bit DeviceGray | ✅ مطابق |
| الضغط الأحادي | CCITT G4 / G3 / ZIP (F-13) | CCITT عبر libharu | ✅ مطابق (G4) |
| القطبية | Positive=0 / Negative=1 (F-02) | `FilmPolarity` بالقيم نفسها عبر `BlackIs1` | ✅ مطابق عددياً |
| مقاس الصفحة | MediaBox = الأرت بورد/الشيت (F-§3.4) | MediaBox = شيت المطبعة بـ `mm × 72/25.4` | ⚠️ فارق مقصود (شيت بهوامش) |
| علامات التسجيل | اختيارية مستقلة (F-08) | Vector دائماً عند التفعيل، خارج منطقة الطباعة | ✅ سلوك مطابق، أقل تنوعاً |
| ترويسة الشبلونة | Page Information (F-12) | `Job \| Plate # \| Ink \| LPI \| Angle` | ✅ قريب وظيفياً |
| تموضع العمل | Page Scaling في Print (وجود القيمة فقط) | `fit_centered` فقط (بلا وضع فعلي بعد) | ❌ ناقص → تُغلقه هذه المرحلة |
| بيانات وصفية | Title/Dates (+ Output Intent اختيارياً F-16) | Creator/Title فقط | ⚠️ مقبول لـ M1 (لا PDF/X) |

---

## 4. القرارات المستخرجة (معلّقة بالأدلة)

| # | القرار | العقد | الدليل |
|---|---|---|---|
| D-01 | `spec_json` مخطط مسطّح (Flat Object) بحقول اختيارية: `page_width_mm` · `page_height_mm` · `dpi` · `margin_mm` · `registration_marks` · `mark_style` · `polarity` · `job_id` · `placement` · `source_dpi`؛ الغائب يأخذ قيمة `PrintSpec` الافتراضية، وغير المعروف يُتجاهل (توافق مستقبلي)، والخاطئ نوعاً/مدىً يُرفض بـ `PP_ERR_INVALID_ARG` | `parse_export_spec` في `project.cpp` | F-01..F-12 (حقول لوحة Output) |
| D-02 | **لا حقل ضغط** في M1: CCITT G4 ثابت كما في W8 | `LibHaruWriter` كما هو | F-13، F-14، ZeroGirl |
| D-03 | `placement: "fit"` **الافتراضي** (ملاءمة داخل منطقة الطباعة مع الحفاظ على النسبة)، و`"actual_size"` وضع ثانٍ يتطلب فهم `source_dpi` ويُرفض إذا تجاوز العمل منطقة الطباعة (لا قصّ صامت) | `fit_centered` / تمركز يدوي | F-19، F-20 |
| D-04 | `registration_marks` مفتاح منطقي واحد في M1 (Registration فقط)؛ Trim/ColorBars/PageInformation خارج النطاق | `PrintSpec.registration_marks` | F-07، F-08، F-12 |
| D-05 | `polarity` يقبل `"positive"/"negative"` **أو** `0/1` رقمياً، والقيمة منطوقة على `FilmPlate` فقط — القلب يبقى في `LibHaruWriter` وحده (`BlackIs1`) | عقد القطبية المقدسة (AGENTS §7) | F-02 |
| D-06 | `mark_style` يقبل `"cross"/"circle"/"crossed_circle"` أو `0/1/2` | `pp::MarkStyle` | F-09 (Mark Type) |
| D-07 | التصدير يمرّر **الشبلونات المفعّلة فقط**، بترتيب المشروع، وترقيم صفحات متسلسل `1..N` على المفعّل فحسب؛ وانعدام المفعّلة خطأ صريح لا ملف فارغ | حلقة التصدير في `pp_project_export_pdf` | F-01 (وضع Separations) + قاعدة منتجنا |
| D-08 | `job_id` الغائب يُشتق من اسم ملف المصدر المستورَد (Stem)، وإلا فرغٌ يُسمح به كتحذير Preflight لا كخطأ | ترويسة الفيلم (W8) | F-12 (Page Information) |

### مخطط `spec_json` المعتمد (يُوثَّق أيضاً في `prepress_c_api.h`)

```jsonc
{
  "page_width_mm": 297.0,          // (0, 2000] — افتراضي PrintSpec: A4
  "page_height_mm": 420.0,         // (0, 2000]
  "dpi": 600,                      // عدد صحيح [72, 1200]
  "margin_mm": 10.0,               // >= 0 (الهامش الموحّد)
  "registration_marks": true,      // منطقي
  "mark_style": "cross",          // cross|circle|crossed_circle أو 0|1|2
  "polarity": "positive",          // positive|negative أو 0|1
  "job_id": "AZMA_ZeroGirl",       // نص (ASCII يُفضَّل؛ غيره يُستبدل ? في الترويسة)
  "placement": "fit",              // fit|actual_size
  "source_dpi": 300                // [72,1200] — مطلوب المعنى فقط مع actual_size
}
```

---

## 5. ما لم يُثبت / خارج النطاق صراحةً

- **Emulsion (Up/Down Right Reading):** وجوده في اللوحة مثبت (F-03)، لكنه اختيار اتجاه عرض فيزيائي للفيلم على طاولة الإضاءة؛ لا يغيّر بكسلات ولا يقلبها. **خارج M1**، ويُعاد النظر فيه في مرحلة واجهة التصدير.
- **Trim Marks / Color Bars:** مثبتان كخيارات مستقلة (F-07، F-12) لكن `PrintGeometry` لا يبنيانهما؛ لا حقول لهما في المخطط.
- **أحجام Page Scaling الخمسة:** وُجدت قيمة `valuePageScaling` (بقيم 1..5 في منطق الشروط) لكن **عناوينها النصية لم تُستخرج** في هذا البحث؛ لذلك لم نبنِ عليها قراراً سوى وجود مفهوم التموضع (F-§3.6). لا ادعاء بمطابقة قيمها.
- **Mono PPI / Downsampling:** حقول Adobe مثبتة (F-15) لكننا لا نعيد عيّنة القناع أبداً عند التصدير؛ الفارق مقصود (دقة كاملة دائماً) ومسجّل هنا حتى لا يُعتقد أنه سهو.
- **PDF/X وOutput Intent:** نصوصه مثبتة (F-16) لكن منتج M1 ليس PDF/X؛ يبقى `Creator/Title` فقط كما في W8.
- **مصدر توليد الملفين المرجعيين:** احتمال MuPDF (من أسماء `/fz...`) موسوم كاحتمال (§3.4)، ولا يُبنى عليه أي قرار.
- **صور PNG/JPEG مضمّنة بسقوف DPI:** لا تنطبق على قناع 1-bit يولّده المنتج نفسه.

---

## 6. التحقق الميداني (نتائج فعلية — 2026-12-10)

| البوابة | الأمر | النتيجة الفعلية |
|---|---|---|
| بناء النواة | `tool/build_native.ps1` | ✅ نجح، صفر تحذيرات جديدة (أُصلح خطأ `u8string` ‏C2679 وتحذير ‏C4456 أثناء العمل) |
| ABI selftest | `prepress_cli --selftest` | ✅ **133/133 PASS** ‏(117 خط أساس + 16 فحص تصدير جديد: كتابة فيلمافتراضي، مقبض مهمة، تقدّم حتى `done`، رأس `%PDF-`، ‏`DeviceGray`، عدد صفحات = الشبلونات المفعّلة، `BlackIs1` للقطبيتين، رفض JSON مشوّه و`dpi=0` ومسار فارغ، وضع `actual_size`، إعادة كتابة الفيلم الافتراضي، ورفض التصدير بلا شبلونات بعد إعادة الاستيراد) |
| وحدات النواة | ‏`build_native.ps1` (CTest داخلي) | ✅ ‏`COLOUR`‏/‏`SEPARATION`‏/‏`SCREEN OPTIMIZER`‏/‏`MASK`‏/‏`RASTER`‏/‏`PRINT GEOMETRY`‏/‏`FILM PDF TESTS PASSED` — إجمالي 394 فحصاً بلا أي تغيير في هذه الوحدات |
| عيّنة فيلم مولّدة | تحليل `pypdf` لـ `vd_selftest_film.pdf` | ✅ صفحة واحدة (شبلونة مفعّلة واحدة)، ‏MediaBox ‏`595.276×841.890pt` = ‏A4 ‏210×297mm بالضبط، صورة ‏4×4 ‏1-bit ‏`DeviceGray` ‏`/CCITTFaxDecode` بـ `K=-1` و`BlackIs1=false` (Positive)، علامات تسجيل Vector في المحتوى، وترويسة `(Job vd_selftest_4x4 \| Plate 1/1 \| Ink Spot 1)` — أي إن اشتقاق `job_id` من اسم الملف يعمل |
| بوابات Flutter | `flutter analyze` + `flutter test test/native` على الـ DLL الجديد | ✅ `No issues found` · **26/26 passed** — الجسر الحالي يعمل على الـ DLL المحدّث بلا كسر ABI |

**المقارنة البنيوية بالمرجع ZeroGirl:** نفس عائلة الضغط (`CCITTFaxDecode K=-1`)، نفس العمق والفضاء (1-bit ‏`DeviceGray`)، ونفس قاعدة «صفحة لكل حبر». الفوارق المقصودة الموثّقة في §3.6: صفحتنا شيت مطبعة بهامش وعلامات وترويسة، وصفحتهم صورة ممدودة على الأرت بورد كله؛ واختيار القطبية يظهر في `BlackIs1` (عندنا `false` للـ Positive افتراضياً). التطابق العددي الكامل في البكسلات للملفات المرجعية يُثبت عند توفر الأقنعة المصدر الأصلية لتلك الملفات (غير متاحة كنواة في المستودع) — لذلك لا ندّعيه هنا، ويُسجَّل كعمل W10 ‏(Golden Baselines).

### بروتوكول مقارنة الجودة لكل مرحلة قادمة (قرار مالك — 2026-12-10)

من الآن، كل مرحلة تمرّين بهذا التسلسل الإلزامي قبل اعتبارها مكتملة:

1. **بحث مقارنة سلوكية (قبل الكود):** ‏`VD/research/RESEARCH-XXX-*.md` يقارن سلوك Illustrator (الفصل/الطباعة/التصدير) وPhotoshop (القنوات/العتبات/الهاف تون/الفرشاة) حيثما يوجد سلوك مناظر، بأدلة مرقّمة ‏`E-xx`/`F-xx`، ومنه تُشتق قرارات المخطط والحدود — ‏clean-room: سلوك ومصطلحات فقط، لا كود ولا أصول.
2. **مواصفات قابلة للقياس:** كل قرار يُترجم لرقم يُختبر (أبعاد مم، عدد صفحات، قيم `BlackIs1`، انحراف علامات = ‏0.0px، تساوي بكسل بعد فك الضغط، عتبة ΔE₀₀).
3. **اختبارات مقارنة (بعد الكود):** توليد عيّنات من منتجنا ومقارنتها بنيوياً/عددياً بالمخرجات المرجعية (ملفات فيلم حقيقية، ‏Golden من Python Oracle)، وتُسجَّل النتائج في قسم التحقق الميداني بهذا النمط.
4. **هدف الجودة صريح:** تطابق **100%** في كل ما هو قابل للقياس ‏(بنية الملف، الهندسة، القطبية، قيم البكسل) أينما وُجد مرجع؛ و**تفوّق مثبت** أينما أمكن ‏(حتمية النتائج ببذرة ثابتة، زمن وأداء مقاس على i5-6300U، دعم عربي، صفر خوادم) — وكل تفوّق يُرقَّم ولا يُدَّعى.
5. **حدود الصدق:** لا يُدَّعى تطابق مطبوع فعلي مع RIP/طابعة إلا في بوابة M1 ‏(طباعة فعلية على 3 مطابع)؛ ولا تُستعار ادعاءات من البلوبرينت كأرقام مقاسة.
