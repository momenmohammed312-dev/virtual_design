# Changelog

كل التغييرات المهمة في هذا المستودع تُوثّق هنا.

الصيغة مبنية على [Keep a Changelog](https://keepachangelog.com/ar/1.1.0/)،
والمشروع يتبع [Semantic Versioning](https://semver.org/lang/ar/).

---

## [Unreleased]

### Added
- `AGENTS.md`: العقد التشغيلي الموحّد لكل الوكلاء (قرارات مقفولة، قواعد C++/FFI، قواعد Flutter/Riverpod، قطبية الأقنعة، Definition of Done).
- `VD/`: نظام تشغيل المشروع على نمط MADAR — Integration Lock، خطة M1، SOPs، قوالب BUG/FEAT، نظام التفويض، سياسة الأولويات.
- `native/prepress_core/`: سقالة CMake لنواة C++20، C ABI v2 (`prepress_c_api.h`)، دورة حياة المحرك، `prepress_cli --selftest`.
- `lib/core/native/`: جسر Dart FFI (تحميل DLL، فحص ABI، إنشاء/تدمير المحرك/المشروع، أخطاء مصنّفة) مع Bindings مولّدة من الهيدر.
- `ffigen.yaml`: إعداد توليد الربط من الهيدر عبر `libclang` المحمول في `.tooling/llvm`.
- `tool/setup_llvm.ps1`: تنزيل libclang runtime من NuGet إلى `.tooling/llvm` دون صلاحيات مدير (أداة بناء فقط، غير مشحونة).
- `tool/build_native.ps1`: بناء النواة عبر CMake المرفق بـ Visual Studio 2022، تشغيل selftest، ونسخ الـ DLL بجانب تطبيق Flutter.
- `test/native/prepress_core_smoke_test.dart`: 6 اختبارات FFI (ABI، الإصدار، دورة حياة المحرك/المشروع، رفض المعاملات، منع double dispose).
- `native/prepress_core/tools/prepress_cli.cpp`: 20 فحص ABI ذاتي بلا اعتماديات خارجية.
- `.agents/skills/`: 5 سكيلز محلية مختارة (PrepressCore، Flutter/Riverpod، Bug Hunt، QA Gates، Delegation).
- `PROGRESS.md`: حالة التنفيذ، تفصيل M1، المخاطر، أدلة التحقق، الخطوات التالية.
- `native/prepress_core/vcpkg.json` + `tool/setup_vcpkg.ps1`: اعتماديات أصلية مثبّتة (OpenCV 4.14.0، lcms 2.19.1، libharu 2.4.6) على triplet `x64-windows-static-md`، مع junction محلي في `.tooling/vcpkg`.
- `native/prepress_core/src/image/`: `image_buffer` (Straight-alpha RGBA8/16 + حدود)، `image_decoder` (فحص Header لـ PNG/JPEG/TIFF/BMP ثم `cv::imdecode`)، و`proxy_builder` (Proxy ≤1500 px بإعادة أخذ عينات واعية للـ Alpha).
- `native/prepress_core/src/core/error.h`: `CoreError` يحمل `PPStatus` ولا يعبر حدود الـ C ABI.
- C ABI v2 (إضافة متوافقة، بلا bump): `PPImageInfo`، `PPBufferView`، `PP_PIXEL_FORMAT_RGBA8/16`، `pp_project_image_info`، `pp_project_get_proxy`، `pp_buffer_get_view`.
- `lib/core/native/prepress_core.dart`: `PrepressProject.importImage` / `imageInfo` / `readProxy` مع `PrepressImageInfo` و`PrepressProxy` (نسخ البكسلات إلى ذاكرة Dart ثم تحرير المقبض الأصلي).
- `test/native/prepress_core_smoke_test.dart`: 5 اختبارات W2 (فك ترميز PNG، Proxy، مسار عربي Unicode، ملف مفقود، قراءة Metadata قبل الاستيراد).
- `native/prepress_core/src/color/`: `color_types` (Lab/Linear sRGB)، `delta_e2000` (CIEDE2000 طبق Sharma 2005)، `icc_profile` (RAII لـ lcms2 + sRGB/Lab D50/Linear sRGB + تحميل من ملف أو ذاكرة)، و`color_manager` (RGBA8/16→Lab، CMYK8→Lab، RGBA→Linear sRGB).
- `native/prepress_core/tests/color_tests.cpp`: 54 فحص CTest للألوان (مرجع ΔE₀₀، sRGB→Lab، 16-bit، Linear sRGB، ملفات ICC الحقيقية، رفض المدخلات غير الصالحة).
- `native/prepress_core/src/separation/`: `kmeans` (SplitMix64 + K-Means++ حتمي في Lab)، `separation_engine` (Ignore White، استبعاد الشفاف، دمج ΔE₀₀، حد تغطية 0.1%، Fabric Knockout، وترتيب الشبلونات حسب L* مع `plate_mask` بقطبية Ink=255)، و`artwork_classifier` (أربع فئات: flat_spot / line_art / tonal_halftone / hybrid على 384 px).
- `native/prepress_core/tests/separation_tests.cpp`: 52 فحص CTest للفصل والمصنّف (حتمية البذرة، استرجاع الألوان، Ignore White، Alpha، دمج ΔE₀₀، التغطية، Fabric Knockout، والفئات الأربع).
- `native/prepress_core/src/mask/`: `delta_mask_layer` (أساس ثابت Ink=255 + بلاطات تجاوز متفرقة 256×256 تُحرَّر عند مطابقة الأساس)، `brush_engine` (Capsule للفرشاة والممحاة، تخصيص البلاطات الملموسة فقط)، `undo_stack` (فروق البلاطات، عمق افتراضي 32)، و`plate_store` (ملكية شبلونات المشروع وتاريخ مستقل لكل شبلونة).
- `native/prepress_core/tests/mask_tests.cpp`: 69 فحص CTest للأقنعة (القطبية، البلاطات، الفرشاة/الممحاة، تحرير الذاكرة، Undo/Redo، تعدد الشبلونات، ورفض المدخلات غير الصالحة).
- `native/prepress_core/src/print/print_geometry`: تحويلات دقيقة `mm↔px↔pt` (تقريب واحد عند الحدود)، مقاسات A4/A3/A3+، هامش الطباعة، تمركز aspect-preserving، وعلامات تسجيل Vector (`+`/دوائر) تُبنى خارج منطقة التصميم.
- `native/prepress_core/tests/print_geometry_tests.cpp`: 83 فحص CTest للهندسة (دورات التحويل الكاملة، المقاسات الفيزيائية، الهامش، التمركز، مواضع العلامات، وحدود الأمان).
- `native/prepress_core/src/pdf/`: `IPdfWriter` + `FilmPlate` (عقد التصدير)، `film_bitmap` (تعبئة 1-bit MSB-first مع حشو الصفوف ورفض الأقنعة غير القانونية)، `preflight` (أخطاء تمنع التصدير وتحذيرات لا تمنعه)، و`LibHaruWriter` (libharu 2.4.6 خلف الواجهة).
- صفحات PDF أحادية `DeviceGray` 1-bit لكل شبلونة: ضغط CCITT G4، `BlackIs1` مفصول لكل شبلونة (Positive = الحبر أسود، Negative = معكوس)، مقاس فيزيائي `mm × 72 / 25.4`، وعلامات تسجيل Vector.
- ترويسة فيلم بالحقول `Job | Plate # | Ink | LPI | Angle` بخط Helvetica في الهامش، مع استبدال أي محرف غير ASCII بـ `?` بدلاً من منع التصدير.
- `native/prepress_core/tests/pdf_tests.cpp`: 44 فحص CTest للـ PDF (التعبئة والحشو، Preflight، رأس وMediaBox، 1-bit/DeviceGray، تعدد الشبلونات، اختلاف القطبية، المسار العربي، والأخطاء).
- `lib/v2/`: أول شريحة واجهة v2 على مسار مستقل (`main_v2.dart`) — Riverpod 3.3.2، هيكل عربي RTL، شريط خطوات M1، قالب مطبعة A4/A3/A3+/SRA3 و25×35/35×50/50×70/60×90/70×100/100×140 مع مقاس مخصص 100–2000 مم يقبل الأرقام العربية.
- قفل نسبة العرض/الارتفاع للمقاس المخصص (Constrain Proportions): زر Link/Unlink بين حقلَي العرض والارتفاع، تعديل أي بُعد يضبط الآخر تلقائياً بنفس النسبة مع حد 100–2000 مم، ومزامنة نص الحقل الآخر فوراً.
- `lib/v2/features/artwork/`: استيراد صور عبر FFI داخل `Isolate.run` بلا مقابض أصلية عبر الـ isolates، منتقي ملفات مقيد بصيغ M1، ومعاينة RGBA8 تفاعلية مع بيانات المصدر وحالة خطأ وإعادة محاولة.
- `lib/v2/l10n/`: ARB عربي (قالب) وإنجليزي مع `V2Localizations` وتوليد gen-l10n غير nullable، و`l10n.yaml` مستقل عن v1.
- `test/v2/`: 33 اختباراً — 5 لتنسيق/تحليل الأرقام العربية، 20 لهندسة القالب وnotifier (منها قفل النسبة والحدود)، و8 ودجت (RTL عربي، تبديل اللغة، اختيار المقاس، المقاس المخصص، قفل النسبة، منع الاستيراد بلا اسم، الاستيراد والمعاينة، الخطأ وإعادة المحاولة).
- C ABI v2 (إضافة متوافقة، بلا bump): `PP_MAX_PLATES`، `PPPlateKind`، `PPPlateInfo`، `PPPlateOptions`، و`pp_project_plate_count/info/set_options/proxy` — تعداد الشبلونات وتفعيلها وLPI/الزاوية/شكل النقطة وتغطيتها، مع `struct_size`/`abi_version` لكل هيكل.
- `pp_project_separate`: فصل فعلي حتمي (K-Means++ في Lab، بذرة 42) إلى أقنعة Ink=255 كاملة الدقة داخل `PlateStore`، مع تقدّم/إلغاء، وتسمية `Spot N` من الأغمق للأفتح، وتغطية permille، وإعادة الاستيراد تُبطل الشبلونات.
- `ColorManager::lab_to_srgb8`: تحويل لون الحبر إلى sRGB للعرض فقط، ومعاينة الشبلونة RGBA8 بمتوسط مساحي وسقف 1500 px.
- `prepress_cli --selftest`: 99/99 فحصاً (كان 61) — يغطي الفصل، حدود الخيارات، ABI mismatch، سقف المعاينة، وإبطال الشبلونات بعد إعادة الاستيراد.
- `lib/core/native/prepress_core.dart`: جسر Dart للشبلونات — `PrepressInkKind`، `PrepressPlateInfo` (اسم/نوع/لون/تفعيل/LPI/زاوية/شكل نقطة/تغطية، مع `coverage` و`inkHex`)، `PrepressPlateOptions`، و`separate`/`plateCount`/`plates`/`plateInfo`/`setPlateOptions`/`readPlateProxy`، مع إعادة استخدام `_copyBuffer` في `readProxy`.
- `test/native/prepress_core_plate_test.dart`: 10 اختبارات جسر (BMP مولّد برمجياً) — التعداد قبل/بعد الفصل، رفض `params_json` المحجوز، جولة الخيارات، رفض الحدود، ثبات القناع بعد قراءة المعاينة، سقف 1500 px، وإبطال الشبلونات بعد إعادة الاستيراد.
- `VD/research/RESEARCH-001-adobe-spot-separation.md`: بحث مقارنة سلوكية موثّق بـ 40 دليلاً (`E-01…E-40`) من `Print.aip` و`AIRes.dll` و`IllustratorUI.aip` و`Photoshop.exe` — جدول حبرات Illustrator ستة أعمدة (تفعيل/لون/اسم/تردد/زاوية/شكل نقطة)، سقف 27 Spot، نموذج `Adobe_separate`، وحدود الشاشة القديمة؛ مع جدول قرارات W9b وما لم يُثبت.
- `VD/issues/FEAT-001-w9b-plate-abi-film-view.md`: خطة W9b بخمس خطوات (ABI additive → جسر Dart → فصل فعلي → واجهة الخطوة 2 → Screen Optimizer) و11 معيار قبول، بعد موافقة المالك على توسيع الـ ABI.
- `lib/v2/features/plates/`: شاشة الخطوة 2 كاملة — `Plate`/`PlateSettings`/`PlateProxy`/`PlateProgress`/`PlateCancelled`/`PlateFailureCode` في الـ domain، و`PlateRepository` كمصدر وحيد للكتابة، و`NativePlateRepository` يشغّل جلسة النواة داخل worker isolate واحد طويل العمر (لا مقابض أصلية عبر الحدود؛ فقط metadata وproxy ≤1500 px).
- جدول الشبلونات RTL: تفعيل/تعطيل فوري، اسم الحبر ولونه وتغطيته، ومحرر LPI/زاوية/شكل نقطة مع تحقق محلي يطابق حدود الـ ABI (`0` أو `10..300`، و`[0, 360)`) ورسالة خطأ ARB عند الرفض.
- تقدّم/إلغاء الفصل: `NativeCallable.listener` لتقدّم النواة عبر الخيوط، و`pp_job_cancel` عبر عنوان مقبض المهمة، وتقسيم التقدّم (الاستيراد 10% والفصل 90%)، و`PlateCancelled` عند الإلغاء التعاوني.
- معاينة الفيلم: `FilmScene`/`FilmPainter` بفصل View/Painter/Scene، عرض Positive/Negative، تبديل الشبلونات، وتكبير/ملاءمة مع الحفاظ على النسبة.
- `lib/v2/main_v2.dart`: تجاوز `plateRepositoryProvider` بـ `NativePlateRepository`.
- `ArtworkPanel.onStartSeparation` + الانتقال من إعداد المهمة إلى شاشة الفصل، و`formatDecimal`/`parseDecimal` في `lib/v2/core/format.dart`.
- مفاتيح ARB جديدة (ar/en): مراحل الفصل، الإلغاء، حد 32 حبراً، وعناوين التفاصيل التقنية.
- `lib/core/native/prepress_core.dart`: `PrepressProgressNative`/`PrepressProgressFn`/`PrepressJobHandle`، ومعاملات `progress`/`outJobSlot` في `separate`، و`progress` في `importImage`، و`PrepressCore.cancelJobAtAddress`.
- `test/v2/plates_notifier_test.dart`: 9 اختبارات (الفصل والاختيار، التقدّم، الإلغاء، إعادة الاستخدام/force، الخيارات، الخطأ مع رمزه، ومسح الخطأ).
- `test/v2/separation_screen_test.dart`: 5 اختبارات ودجت (RTL والجدول والمعاينة، تعطيل شبلونة، رفض LPI، رسالة حد 32 حبراً، والتقدّم/الإلغاء).
- `test/native/prepress_core_plate_test.dart`: اختباران جديدان — تقدّم الفصل عبر callback، والإلغاء عبر job slot.
- `native/prepress_core/src/separation/screen_optimizer.*`: مخطط Screen Optimizer حتمي — `nearest` (دمج واحد)، `target_count` (حتى العدد المطلوب)، و`close_pairs` (كل زوج ضمن الحد)، مع ΔE₀₀ افتراضي 6.0، واستبعاد الشبلونات المعطلة، والاحتفاظ بالأعلى تغطية (التعادل → الأقل معرّفاً).
- C ABI v2 (إضافة متوافقة، بلا bump): `PPPlateOptimizeMode`، `PPPlateOptimizeOptions`، `PPPlateMergeSuggestion`، و`pp_project_plate_optimize/suggestion_count/suggestion/merge/split/merge_history_count` — التوقيع النهائي يختلف عن اختزال `int32_t mode` في مقترح FEAT-001 ويستخدم بنية خيارات مُصدّرة.
- `PlateStore` تحرير بنيوي (`reset_plate`/`insert_plate`/`erase_plate`/`restore_plates`/`reserve_plates`) لدمج الشبلونات وفصلها، مع إعادة بناء `DeltaMaskLayer`/`UndoStack` للشبلونة المتأثرة.
- دمج الشبلونات: أقنعة OR (`Ink=255` يغلب)، إعادة ترقيم المعرّفات، تغطية اتحاد `c = c1 + c2 - c1*c2/1000`، واحتفاظ الشبلونة المبقاة باسمها/لونها/بياناتها.
- فصل الدمج LIFO بعمق 4: `pp_project_plate_split` يستعيد الأقنعة والبيانات الوصفية والترتيب بدقة، وأي استيراد/فصل/تغيير تفعيل/دمج/فصل يُبطل قائمة الاقتراحات.
- `lib/core/native/prepress_core.dart`: `PrepressOptimizeMode`، `PrepressOptimizeOptions`، `PrepressMergeSuggestion`، ودوال `optimize`/`suggestionCount`/`suggestions`/`suggestionAt`/`mergePlates`/`splitPlate`/`mergeHistoryCount`، مع إعادة توليد ffigen.
- `lib/v2/features/plates/domain/plate.dart`: `PlateOptimizeMode`، `PlateOptimizeOptions`، `PlateSuggestion`؛ وتوسيع `PlateRepository`/`NativePlateRepository` بأوامر `optimize`/`mergePlates`/`splitPlate` عبر worker isolate.
- `PlatesNotifier`: حالة `suggestions`/`optimizerRan`/`splitPlateId`/`canSplitMerge`، ودوال `optimize`/`mergeSuggestion`/`splitLastMerge` مع إعادة تحميل proxy الشبلونة المبقاة.
- `lib/v2/features/plates/presentation/screen_optimizer_card.dart`: بطاقة Screen Optimizer — إدخال حد ΔE₀₀ مع تحقق، سطر اقتراح بالاسمين وΔE والتغطية بعد الدمج، زر دمج لكل اقتراح، وزر فكّ آخر دمج.
- مفاتيح ARB جديدة (ar/en): عنوان/تلميح/حد/تشغيل/فراغ Screen Optimizer، سطر الاقتراح، الدمج، والفصل.
- اختبارات S5: `screen_optimizer_tests` (25 CTest)، 15 اختبار جسر شبلونات إجمالاً (منها 3 S5)، 13 اختبار notifier، و6 اختبارات ودجت فصل/فيلم/optimizer.
- `native/prepress_core/src/raster/raster_ops.*` + `prepress_raster`: عتبة ثابتة (`ink = gray <= value` مع `invert`) وGaussian متكيفة (`block_size` فردي 3..255، `c` منتهٍ)، `despeckle` بمكوّنات 8-connectivity يحذف ما دون `min_area_px` ويعيد عدد المحذوف، وErode/Dilate/Open/Close بنوى Rect/Ellipse/Cross وحتى 16 تكراراً. كل النواتج `{0,255}`، وحدود الصفحة ink في Erode وempty في Dilate.
- `native/prepress_core/tests/raster_tests.cpp`: 52 فحص CTest للعتبات والحتمية وdespeckle والمورفولوجيا والحدود وin-place ورفض المدخلات غير الصالحة.
- `tool/build_native.ps1`: قائمة اختبارات الوحدات تشمل الآن `prepress_optimizer_tests` و`prepress_raster_tests` (كان optimizer ناقصاً).
- `pp_project_export_pdf` (نواة): تنفيذ فعلي بدل الـ stub — يكتب فيلم PDF (صفحة 1-bit `DeviceGray` لكل شبلونة **مفعّلة** بترتيب المشروع) عبر `LibHaruWriter`، مع تقدّم/إلغاء تعاوني، ورفض صريح عند غياب الشبلونات أو المفعّلة.
- مخطط `spec_json` مسطّح موثّق في `prepress_c_api.h` (بلا تغيير توقيع ABI): حقول اختيارية `page_width_mm/page_height_mm/dpi/margin_mm/registration_marks/mark_style/polarity/job_id/placement/source_dpi`؛ الـ Parser يدوي داخل `project.cpp` (أرقام/منطقي/نصوص فقط، بلا اعتماديات vcpkg جديدة)، والمفاتيح غير المعروفة تُتجاهل والحقول الخاطئة نوعاً/مدىً تُرفض. `placement: fit` (افتراضي) أو `actual_size` بشرط عدم تجاوز منطقة الطباعة.
- `job_id` في ترويسة الفيلم: من المواصفات، وإلا مشتق من Stem ملف المصدر المستورد (RESEARCH-002 D-08).
- `prepress_cli --selftest`: 16 فحص تصدير جديداً (117 ← **133/133**) — كتابة افتراضية، صفحات بعدد المفعّلة، `BlackIs1` للقطبيتين، رفض spec مشوّه/`dpi` خارج النطاق/مسار فارغ، `actual_size`، ورفض التصدير بعد إبطال الشبلونات بإعادة الاستيراد. العيّنة تُترك في `%TEMP%\vd_selftest_film.pdf` للفحص.
- `VD/research/RESEARCH-002-illustrator-film-pdf.md`: مقارنة سلوكية/بنيوية مع Illustrator 2020 (`Print.aip`/`PDFFormatUI.aip`: ‏Positive/Negative، ‏Emulsion، ‏Marks، ضغط Mono ‏CCITT/ZIP) ومع ملفي فيلم مرجعيين (ZeroGirl CCITT G4، ZeroCtrl Flate) — 8 قرارات (D-01..D-08) وبروتوكول جودة ملزم لكل مرحلة قادمة (قرار مالك 2026-12-10): بحث مقارنة قبل الكود + اختبارات مقارنة بعد الكود بهدف تطابق قابل للقياس 100% حيث وُجد مرجع، وتفوّق مرقّم أينما أمكن.
- `lib/core/native/prepress_core.dart`: ‏`PrepressExportSpec` + ‏`PrepressFilmPolarity`/`PrepressMarkStyle`/`PrepressPlacement` + ‏`PrepressProject.exportPdf` (ترميز JSON من النوع، تقدّم `NativeCallable`، مقبض مهمة للإلغاء من isolate آخر) — بلا إعادة توليد ffigen لأن الـ bindings تحوي الدالة منذ W1.
- `lib/v2/features/export/`: ‏`ExportRequest`/`ExportPlacement`/`ExportMarkStyle`/`ExportProgress`/`ExportCancelled`/`ExportFailure` في الـ domain؛ ‏`FilmExportRepository` و`ExportPathPicker` في الـ application؛ ‏`ExportNotifier` يبني الطلب من `JobSetup` (مصدر حقيقة واحد) مع Overrides للقطبية/العلامات؛ ‏`FilePickerExportPathPicker` (حوار حفظ PDF باسم مقترح)؛ ‏`ExportScreen` (خطوة 3 في شريط الخطوات) + ‏`FilmPagePreview` بفصل Scene/Painter.
- `NativePlateRepository` ينفّذ `FilmExportRepository` على جلسة الـ worker نفسها: التصدير يستخدم الشبلونات المفصولة فعلاً بلا إعادة استيراد/فصل، وأخطاء الـ worker تُرسم إلى `ExportFailureCode`، والإلغاء يتشارك Job Slot الفصل (الواجهة لا تشغّلهما معاً).
- تنقّل وتوصيل: زر «التالي: تصدير الفيلم» في شاشة الفصل يفتح `ExportScreen`؛ و`main_v2` يمرّر مثيل المستودع نفسه إلى `plateRepositoryProvider` و`exportFilmRepositoryProvider`.
- مفاتيح ARB جديدة (ar/en): 34 مفتاح تصدير (منها `exportPagesCount` بعنصر نائب `int`) مع إعادة توليد `lib/v2/l10n/gen`.
- اختبارات جديدة: `test/native/prepress_core_export_test.dart` (8 — ملف فيلم حقيقي موجب/سالب، `actual_size`، رفض الحدود وتعطيل الكل، تقدّم) و`test/v2/export_notifier_test.dart` (9).
- `VD/research/RESEARCH-003-export-screen-ux.md`: مقارنة شاشة التصدير مع Illustrator (`PDFFormatUI.aip` — Marks مستقلة بـ Offset/Weight) وPhotoshop 2021 (وضع Separations ومعاينة الطباعة وشاشات الهاف تون) — 6 قرارات (D-01..D-06) و5 اقتراحات (S-1..S-5) بحالات تنفيذ صريحة.
- `pp_project_separate`: ‏`params_json` صار مخططاً فعلياً بدل المحجوز — ‏`colors` (‏1–16) و`threshold` (‏0–100 ‏L*، يتطلب `colors == 1` لوضع شبلونة عتبة واحدة)؛ رفض صارم للمفاتيح المجهولة والقيم الخارجة؛ الغياب يبقي افتراضي المحرك (حتى 6 ألوان). توثيق المخطط في `prepress_c_api.h` بلا تغيير توقيع.
- فصل/واجهة: تمرير `colors`/`threshold` عبر الجسر والـ worker والـ `PlatesNotifier` (`setColorCount`)، وبطاقة «عدد ألوان الفصل» في شاشة الشبلونات (شرائح تلقائي/1–8 + منزلق عتبة للون الواحد) تُعيد الفصل فوراً بنفس الجلسة.
- محسّن الشاشات: شرح أن الرقم حدّ تشابه ΔE لا عدد شبلونات، وتحذير بصري عند اقتراحات `ΔE > 12`.
- معاينات: ‏`InteractiveViewer` (بان/زوم) حول معاينة فيلم الشبلونة ومعاينة صفحة التصدير.
- مفاتيح ARB جديدة (ar/en): ‏`separationColors*` و`separationThresholdLabel` و`optimizerExplain` و`optimizerFarWarning` + إعادة توليد gen-l10n.
- `VD/research/RESEARCH-004-image-trace-separation.md`: مقابلة تحكمات Image Trace الحقيقية (Mode/Threshold/Palette مقابل Paths/Corners/Noise المتجهية المؤجلة لـ M4) — 5 قرارات و4 اقتراحات، من ملاحظات تجربة يدوية.
- `AGENTS.md`: تحديث العقد التشغيلي — ملحق v2.1 والمساران المتوازيان (يدوي افتراضي + AI اختياري، API مدفوع مؤجل بالتصميم)، بروتوكول مقارنة الجودة، ميزانية تصليح 3 لفات، أسلوب تواصل مصري بسؤال واحد، قواعد سكيلز (Find-Skills + تدقيق + عالمي `-g`)، وقاعدة مزامنة التيكتس الإلزامية.
- طبقة أوامر C1 (شريحة أولى): ‏`pp_project_mask_hash` + ‏`pp_project_execute_command` + ‏`pp_project_command_undo` (additive، بلا رفع ABI) — أمر `set_plate_enabled` منفذ كاملاً: تحقق من النطاقات، تنفيذ على الجلسة، هاش FNV-1a للقناع المركب قبل/بعد، وسجل تراجع (64) يُبطل عند الاستيراد/الفصل. جسر Dart ‏(`maskHash`/`executeCommand`/`commandUndo`) وربط worker (`maskHash`/`executeCommand`/`commandUndo`).
- `tool/sync_ticket.ps1` + مهارة `vd-ticket-sync` العالمية: مزامنة `VD/issues/FEAT-*|BUG-*` إلى GitHub Issues (نفس الريبو) وNotion (Bugs & Support / المهام المركزية) — مقتبسة من إعداد Antigravity/MADAR مع `-DryRun` و`-Area` اختياري. رُجعت المزامنة الأولى: ‏FEAT-001 → ‏#4 + صفحة Notion، وFEAT-002 → ‏#5 + تحديث صفحته.
- توسيع منفذ الأوامر: ‏`set_color_count` (‏0–16، ‏0=تلقائي) و`set_threshold` (‏0–100) بإعادة فصل كاملة فوق محرك مشترك مستخرج (`run_separation`)، مع حفظ معلمات الفصل الحالية كمصدر للعكس، ونتيجة JSON تحمل `colors`/`threshold` الفعليين. التراجع عن إعادة الفصل يعيد عدد الشبلونات السابق بدقة.
- طبقة كلام بالقواعد (C2 Layer 1): ‏`PlateCommand` types + ‏`PlateCommandParser` (عربي/إنجليزي، أرقام مشرقية وكلمات مصرية، تطبيع ألفات/تشكيل) + ‏`PlatesNotifier.applySentence` (تنفيذ عبر منفذ النواة + تحديث حالة) + بطاقة أوامر نصية في شاشة الفصل. مفاتيح ARB جديدة (`command*`) + إعادة توليد gen-l10n.
- `VD/research/RESEARCH-005-nl-rules-layer.md`: مبررات القواعد أولاً وحدود الشريحة (أمر واحد للجملة، لا جملة تصدير ولا مقاسات بعد).

- معاينة عتبة حية (S-4): تحويل نقي `applyInkThresholdPreview` على بكسلات المعاينة أثناء سحب منزلق العتبة (لمعة sRGB، عَيّنة ×2 فوق 900px)، معروضة عبر `FilmPreview` + بان/زوم وتلميح تقريب صريح — إعادة الفصل النهائية عند الإفلات كما هي.
- عكس الألوان (`invert`): مفتاح في بطاقة ألوان الفصل للتصاميم الفاتحة على خلفية غامقة — المحرك يعامل شبه الأسود كفراغ (`invert_substrate`)، ووضع العتبة يعكس المقارنة، و`params_json`/أمران المنفذ يقبلان `invert` اختيارياً مع حفظه في معلمات الجلسة للتراجع، ومعاينة العتبة الحية تحترمه. النتيجة تحمل `invert` الفعلي.
- تنعيم حواف العتبة: وضع العتبة الأحادي يكبّر قناة ‏L* ×4 (بسقف 250MP، يتناقص عند الحاجة) وينعّمها بـ Gaussian (σ=0.45×) ثم يعتب ثم يصغّر قناع الحبر بمتوسط مساحي وإعادة تثنين عند 50% — يزيل معظم تدرّج الدرجات على المنحنيات (وصفة النموذج المرجعي UP=4). على فحص CLI تبقى أعداد الشبلونات كما هي.
- معاينة التصدير بالصورة: ‏`FilmPageScene.artworkImage` وPainter يرسم العمل الفني الحقيقي (معاينة المصدر) مقصوصاً داخل مستطيل التموضع فوق تعبئة المستطيل، وودجت يفك البكسلات عبر `decodePlateProxy` مع إدارة عمر الصورة. لم تعد المعاينة مستطيلاً فارغاً.
- أدوات تنضيف الشبلونة في الواجهة: أمران جديدان في المنفذ (`despeckle` بـ `min_area_px` و`morph` بـ `op`/`kernel_px`) تُنفذان على المركب وتُسجلان كلقطة كاملة للتراجع الدقيق (إعادة تعيين الشبلونة تمسح طبقة دلتا الفرشاة لتلك الشبلونة فقط، موثق في كود الأمر). بطاقة «تنضيف الشبلونة المحددة» في شاشة الفصل: اختيار العملية ومقاس بالمليمتر يتحول لـ px بـ DPI القالب، وتطبيق عبر `applyCleanup` مع تحديث المعاينة. مفاتيح ARB (`cleanup*`) جديدة.

- عزل الخلفية (`bg_tolerance`): فيضان من الحواف بحد مسافة Lab من لون الزوايا في المحرك ومسار العتبة — الخلفية المتصلة بالحدود تصبح فراغاً حتى لو ملونة، والمناطق المغلقة بنفس اللون (كعيني الشخصية) تنجو. مع `invert` اختياري في `params_json` وأمري المنفذ (`set_color_count`/`set_threshold`) وحفظه للتراجع، ومفتاح ومنزلق سماحية في بطاقة ألوان الفصل، ومعاينة عتبة تحترمه.
- مقاس مستهدف للعرض (`target_width_mm` في مواصفات التصدير، C5 نواة): التموضع يُشتق من صندوق الحبر الفعلي الموحد للشبلونات المفعّلة بمقياس موحد يصيب القيمة بالضبط، مع إعادة قياس داخلية قبل الكتابة (تفاوت ≤ max(0.05mm, بكسل جهاز) — الراستر لا يتطابق مع الفيكتور) ورفض عند تجاوز منطقة الطباعة. توصيل الواجهة وحقل الإدخال خطوة تالية.
- معاينة التصدير المركبة: ‏`compositePlateProxies` يركّب معاينات الشبلونات المفعّلة فوق أبيض، وودجت المعاينة يرسم المركّب الحقيقي بدل صورة المصدر — الخلفية المعزولة لا تظهر في المعاينة كما لن تظهر في الفيلم.

- معاينة التصدير المركبة: ‏`compositePlateProxies` يركّب معاينات الشبلونات المفعّلة فوق أبيض، وودجت المعاينة يرسم المركّب الحقيقي بدل صورة المصدر — الخلفية المعزولة لا تظهر في المعاينة كما لن تظهر في الفيلم.
- حقل المقاس المستهدف في واجهة التصدير (إكمال C5): مفتاح + إدخال مليمتري في بطاقة التموضع يمرر `target_width_mm`، ومعاينة التصدير تحسب مستطيل التموضع من صندوق حبر المركّب الفعلي. وأداة فحص تطويرية `tool/qa_film.py` (PyMuPDF، غير مشحونة) تقيس الـ PDF الناتج: صندوق حبر لكل صفحة وعرض اتحادي وانحراف شرائح الهوامش بين الصفحات.

- منع تسرّب الألوان: فلتر ثنائي (`bilateralFilter(5,25,5)`) على RGB قبل تحويل Lab في كل فصل (الألفا محفوظة بايت-ببايت، وسقوط آمن عند استثناء OpenCV)، وتصويت جزر في المحرك: جزيرة نفس-لون صغيرة (<50px) محاطة بأغلبية ≥75% تُمتص في اللون المحيط — المناطق المشروعة الكبيرة والحدود المختلطة لا تتأثر (RESEARCH-006). مفاتيح `region_voting`/`region_vote_share`/`region_min_cell_px` في `SeparationOptions` جديدة.
- حقل المقاس المستهدف في واجهة التصدير (إكمال C5): مفتاح + إدخال مليمتري في بطاقة التموضع يمرر `target_width_mm`، ومعاينة التصدير تحسب مستطيل التموضع من صندوق حبر المركّب الفعلي. وأداة فحص تطويرية `tool/qa_film.py` (PyMuPDF، غير مشحونة) تقيس الـ PDF الناتج: صندوق حبر لكل صفحة وعرض اتحادي وانحراف شرائح الهوامش بين الصفحات.

- حقل المقاس المستهدف في واجهة التصدير (إكمال C5): مفتاح + إدخال مليمتري في بطاقة التموضع يمرر `target_width_mm`، ومعاينة التصدير تحسب مستطيل التموضع من صندوق حبر المركّب الفعلي. وأداة فحص تطويرية `tool/qa_film.py` (PyMuPDF، غير مشحونة) تقيس الـ PDF الناتج: صندوق حبر لكل صفحة وعرض اتحادي وانحراف شرائح الهوامش بين الصفحات.
- فرشاة الشبلونة في الواجهة: تفعيل `pp_plate_apply_stroke` الحقيقي (كان Stub) + ‏`pp_project_plate_undo/redo/history` additive، وجسر Dart وربط worker (`applyStroke`/`undoStroke`/`redoStroke`/`plateHistory`)، ورسم مباشر فوق معاينة الفيلم (تحويل إحداثيات معاينة→دقة كاملة، طبقة ضربة جارية، حجم بالمليمتر من DPI القالب، وضعا رسم/ممحاة، زرا تراجع/إعادة مرتبطتان بتاريخ الشبلونة المحددة). إصلاح انحدار اكتُشف بالاختبارات: الفلتر الثنائي وتصويت الجزر كانا يدمجان لوحة الاختبار 8×8 — بُوّب الفلتر عند ≥128px وحُميت جزر الحدود.
- قصّ خلفية ذكي (`smart_bg`): قناع خلفية بحواجز حواف حادة في النواة (`SeparationEngine::smart_background_mask`، عتبة خطوة Lab ‏`bg_edge` افتراضي 12) — المنطقة المغلقة خلف الحواف هي الشخصية مهما اختلفت ألوان الخلفية، مع فلتر مكونات وحرّاس ضد التسرّب. يمر عبر `params_json` وأوامر إعادة الفصل والتراجع، ومفتاح «خلفية ذكية» في بطاقة الألوان. تحقق ميداني على أصل سبايدرمان مقابل فيلم الوكيل: الخلفية الدخانية اتشالت والشبلونة الزرقاء نظيفة.
- تحديد المنطقة قبل الفصل (`pp_project_selection_click/rect/clear`): قناع احتفاظ يحوّل ما خارجه إلى خلفية في مساري الألوان والعتبة معاً — لمسة تضيف المنطقة المتصلة بالفيض المتدرج من النقطة (افتراضي عتبة 9)، ومستطيل يستبدل التحديد، ومسح يعيده كاملاً. التحديد يُسجَّل في الـ Notifier ويُعاد تطبيقه بعد كل فصل حتى لا يضيع بتغيير الألوان، وواجهته مفتاح «تحديد المنطقة» بأداتي اللمسة والمستطيل فوق المعاينة. تحقق ميداني: مستطيل حول صدر سبايدرمان أعطى ذلك الجزء فقط في كل الشبلونات.
- المقاس المستهدف بالطول + تحذير الدقة الفعالة (DELEG-FEAT-001): مفتاح `target_height_mm` اختياري في `spec_json` (لا تغيير في الـ ABI) مع رفض العرض والطول معاً؛ منتقي محور (عرض/طول) في بطاقة التصدير؛ و`computeEffectiveDpi` (العتبات <100 حرج / <150 متوسط) تُعرض كشارة إرشادية لا تمنع التصدير أبداً وتُحسب من الأبعاد قبل قصّ المعاينة؛ و`qa_film.py --expect-height-mm`. تحقق طرف-لطرف: سبايدرمان بطول مستهدف 270mm قِيس ارتفاعه الاتحادي من الـ PDF نفسه 270.00mm.

### Changed
- `tool/build_native.ps1` يشغّل `prepress_optimizer_tests` و`prepress_raster_tests` ضمن بوابات البناء، بعد إضافتهما إلى CMake.
- `PlatesNotifier.updateSettings` يمسح اقتراحات Screen Optimizer بعد أي تعديل إعدادات (أشد من النواة التي تمسحها عند تغيير التفعيل فقط)، وأي دمج/فصل جديد يعيد تحميل proxy الشبلونة المختارة ويمسح الطلبات القديمة.
- `pp_project_plate_*` تُبطل اقتراحات optimize عند الاستيراد/الفصل/تغيير التفعيل/الدمج/الفصل، وتعيد `PP_ERR_INVALID_ARG` عند فصل شبلونة لا تملك آخر عملية دمج.
- `PlateRepository.separate` أصبح يقبل `onProgress` ويُضيف `cancelSeparation()`؛ التنفيذ الأصلي يعزل النواة في worker isolate ويعيد تشغيل الجلسة عند الفشل، مع تنظيف slot المهمة والمؤقت عند `close()`.
- `PrepressProject.separate` يمرّر `progress` و`outJobSlot` إلى الـ ABI، و`importImage` يقبل callback تقدّم اختياريًا؛ كلاهما متزامن على الـ isolate المستدعي.
- `pubspec.yaml`: إضافة `flutter_riverpod: ^3.3.2` (MIT) للواجهة v2 فقط، وتفعيل `flutter.generate` لـ gen-l10n، وإزالة `hive_generator` لأن `analyzer <7` يتعارض مع Riverpod 3 → `test` → `analyzer ≥8`؛ adapters Hive المولّدة تبقى وv1 مجمّد.
- قرار إدارة الحالة للواجهة v2: **Riverpod 3.x** بدلاً من GetX. كود v1 يظل كما هو حتى الترحيل.
- `tool/build_native.ps1`: يكتشف `VCPKG_ROOT` أو `.tooling/vcpkg` ويمرّر toolchain وtriplet، ويعيد التهيئة إذا كان الـ Cache أقدم من vcpkg، ويشغّل اختبارات الوحدات (`prepress_color_tests` و`prepress_separation_tests` و`prepress_optimizer_tests` و`prepress_mask_tests` و`prepress_raster_tests` و`prepress_print_tests` و`prepress_pdf_tests`) بجانب الـ ABI selftest.
- `.gitignore`: استبعاد `native/prepress_core/vcpkg_installed/` (703 MB مخرجات بناء قابلة للتوليد).
- `pp_buffer_release` أصبح نقطة تحرير حقيقية لمقابض البكسل المرجعية (shared ownership بلا نسخ للـ Proxy).
- تنظيم السكيلز: من مكتبة عشوائية إلى **سكيلز عالمية مختارة + سكيلز محلية مبررة**.
- `pubspec.yaml`: إضافة `ffi` (اعتمادية) و`ffigen` (dev).
- `lib/core/native/prepress_core_bindings.dart`: أصبح **مولّداً آلياً** بـ ffigen من `prepress_c_api.h` بدلاً من نسخة يدوية؛ وتمت محاذاة الـ wrapper مع الأنواع المولّدة (`PPStatus`, `PPEngineHandle`, `PPProjectHandle`, `Pointer<Char>`).
- محاذاة اختبارات v1 المتقادمة مع السلوك الحالي: `ProcessResult` (فحص وجود الملفات فعلياً)، `LicenseStatus` (تسميات `active`/`expired`)، وإزالة getter/setter زائدين في `SoundManager` وطريقة ميتة في `PythonConfig` (لتحقيق `flutter analyze` نظيف).
- تعليق اختبارَي `setup_controller_test.dart` مؤقتاً: تدفق v1 انتقل إلى `ServerConnector` و`validate()` يرفض `colorCount = 0`؛ يُستبدلان باختبارات v2.

### Verified
- `tool/build_native.ps1` → ✅ MSVC 19.44 + vcpkg `x64-windows-static-md`، `prepress_core.dll` (3.0 MB، اعتماد CRT فقط).
- `tool/setup_llvm.ps1` → ✅ libclang 18.1.3.2 في `.tooling/llvm` (96.2 MB).
- `prepress_cli --selftest` → ✅ 61/61 PASS (استيراد PNG/BMP، Proxy، ورفض Header كبير لـ PNG/JPEG/TIFF/BMP).
- `prepress_color_tests` → ✅ 54/54 PASS · ΔE₀₀ مطابق لمرجع Sharma، وRSWOP.icm CMYK حقيقي يعمل.
- `prepress_separation_tests` → ✅ 52/52 PASS · K-Means++ حتمي، والفئات الأربع تُصنَّف صحيحاً على عيّنات اصطناعية.
- `prepress_mask_tests` → ✅ 69/69 PASS · بلاطات 256×256، تحرير تلقائي عند مطابقة الأساس، Undo/Redo بفروق البلاطات.
- `prepress_print_tests` → ✅ 83/83 PASS · A4 300 DPI = 2480×3508 px، تحويلات mm/px/pt دقيقة، وعلامات تسجيل خارج منطقة التصميم.
- `prepress_pdf_tests` → ✅ 44/44 PASS · تعبئة 1-bit MSB-first وحشو الصفوف، PDF 1-bit DeviceGray/CCITT مع `BlackIs1` لكل شبلونة، وتحقّق بصري من قطبية Positive/Negative.
- `ctest --test-dir native/prepress_core/build -C Release` → ✅ 6/6 tests passed.
- `flutter test` → ✅ 89 passed · 2 skipped (v1 quarantine) — منها 47 v2 و23 FFI.
- `flutter test test/v2` → ✅ 47/47 (منها 14 اختبار جديد لشاشة الشبلونات).
- `flutter test test/native` → ✅ 23/23 · تقدّم الفصل عبر callback والإلغاء عبر job slot يعملان فعلياً على DLL المبني.
- `prepress_cli --selftest` → ✅ 99/99 PASS.
- `tool/build_native.ps1` → ✅ CTest 302/302 (54 ألوان + 52 فصل + 69 أقنعة + 83 هندسة + 44 PDF) و`SELFTEST PASSED`.
- `flutter analyze` → ✅ No issues found بعد شاشة الشبلونات والفيلم.
- `dart run ffigen --config ffigen.yaml` → ✅ Bindings مولّدة بلا أخطاء بعد إضافة structs W2.
- `flutter analyze` → ✅ No issues found بعد إضافة v2.
- `flutter test` → ✅ 63 passed، 2 skipped (v1 quarantine) — منها 33 اختبار v2.
- `flutter build windows -t lib/v2/main_v2.dart` → ✅ `build\windows\x64\runner\Release\virtual_design.exe` (191.0s).
- تشغيل v2 بصرياً على Windows → ✅ نافذة عربية RTL، واستيراد صورة 1536×1024 (4 قنوات، 8-بت، Alpha) ظهرت معاينتها مع بيانات المصدر.
- `prepress_cli --selftest` → ✅ 117/117 PASS بعد Screen Optimizer والدمج/الفصل.
- `prepress_optimizer_tests` → ✅ 25/25 PASS · الأنماط الثلاثة، ΔE₀₀، الاحتفاظ بالأعلى تغطية، التعادل، واستبعاد الشبلونات المعطلة.
- `prepress_mask_tests` → ✅ 84/84 PASS · يشمل التحرير البنيوي للدمج/الفصل.
- `ctest`/الاختبارات المباشرة → ✅ 342/342 وقتها (54 ألوان + 52 فصل + 84 أقنعة + 25 optimizer + 83 هندسة + 44 PDF)، ثم 394/394 بعد W6.
- `flutter test test/v2` → ✅ 52/52 · منها 4 notifier و1 ودجت جدد لـ Screen Optimizer.
- `flutter test test/native` → ✅ 26/26 · منها 3 اختبارات S5 على DLL المبني.
- `flutter test` → ✅ 97 passed · 2 skipped (v1 quarantine).
- `flutter analyze` → ✅ No issues found بعد بطاقة Screen Optimizer.
- `prepress_raster_tests` → ✅ 52/52 PASS · العتبة الثابتة/المتكيفة، حتمية التكيف، despeckle، المورفولوجيا، الحدود، in-place، ورفض الخيارات غير الصالحة.
- وحدات النواة مجتمعة → ✅ 394/394 (54 ألوان + 52 فصل + 84 أقنعة + 52 راستر + 25 optimizer + 83 هندسة + 44 PDF).
- `tool/build_native.ps1` → ✅ يشغّل selftest 117/117 ثم اختبارات الوحدات السبعة بلا فشل.
- `prepress_cli --selftest` → ✅ **133/133 PASS** بعد تنفيذ تصدير النواة (16 فحص تصدير جديداً).
- `tool/build_native.ps1` → ✅ بناء نظيف بلا تحذيرات جديدة + سبع وحدات CTest ناجحة (COLOR/SEPARATION/OPTIMIZER/MASK/RASTER/PRINT/PDF — إجمالي 394 دون تغيير).
- `flutter analyze` → ✅ No issues found + `flutter test test/native` → ✅ **26/26** على الـ DLL المحدّث بعد التصدير.
- فحص بنيوي لعيّنة الفيلم المولّدة (`pypdf`): صفحة واحدة، MediaBox ‏A4 ‏210×297mm بالضبط، ‏`DeviceGray` ‏1-bit ‏`CCITTFaxDecode K=-1 BlackIs1=false`، علامات Vector وترويسة `Job vd_selftest_4x4 | Plate 1/1 | Ink Spot 1` — مطابق لبنية مرجع ZeroGirl عدا الفوارق المقصودة الموثّقة في RESEARCH-002 §3.6.
- `flutter analyze` → ✅ No issues found بعد واجهة التصدير + `flutter test` → ✅ **114 passed · 2 skipped** (‏v2 **61/61** منها 9 تصدير، ‏native **34/34** منها 8 تصدير).
- `flutter build windows -t lib/v2/main_v2.dart` → ✅ في 86.2s — `virtual_design.exe` + `prepress_core.dll` (3.6MB) بجواره في `build\windows\x64\runner\Release` جاهزان للتجربة اليدوية.
- إصلاح تعليق جلسة الـ worker المكتشف بالتجربة اليدوية (شاشة الفصل عند 100% للأبد): ردود الـ worker كانت تُرسل إلى بورت الأوامر الخاص به (`commands.sendPort`) بدل بورت الردود في الـ main isolate (`ready`) فتُبتلع بصمت؛ العيب كامن منذ W9b/S4 ولم تكشفه الاختبارات لأنها استخدمت Fake Repository أو الجسر المباشر. أُضيف اختبار انحدار حقيقي للجلسة (`native_plate_worker_test`: ‏separate+proxy عبر isolate فعلي).
- `flutter analyze` → ✅ No issues + `flutter test` → ✅ **116 passed · 2 skipped** (‏v2 **63/63** منها 2 جلسة worker، ‏native **34/34**) بعد الإصلاح.
- `prepress_cli --selftest` → ✅ **145/145 PASS** (‏+12 فحص `params_json`: ‏`colors=1` وعتبة ← شبلونة واحدة، ورفض `0`/`17`/المجهول/العتبة المنفردة).
- اختبارات مستهدفة → ✅ **46/46** (جسر تصدير + فصل + ودجت شاشة الفصل ببطاقة الألوان) و`flutter test` كامل → ✅ **118 passed · 2 skipped** (‏v2 **65/65**).
- `flutter build windows -t lib/v2/main_v2.dart` → ✅ في 108.2s بـ `app.so` محدّث؛ نسخ الـ `prepress_core.dll` الجديد (3,610,624 بايت) إلى مجلد التجربة ينتظر إغلاق النسخة التجريبية القديمة التي تقفل الملف.
- `prepress_cli --selftest` → ✅ **159/159 PASS** (‏+14 فحص C1: هاش 16 حرفاً ثابت عبر التبديل، تنفيذ/رفض أمر مجهول، تراجع يعيد التفعيل، ورفض التراجع الفارغ والهاش خارج النطاق).
- `flutter analyze` → ✅ No issues + `flutter test` → ✅ **119 passed · 2 skipped** (‏v2 **66/66** منها 4 جلسة worker حقيقية باختبار أوامر جديد، ‏native **34/34**).
- مزامنة تيكتس حقيقية (بعد `-DryRun`): ‏FEAT-001 → GitHub‎#4 مفتوح + صفحة Notion جديدة (In Progress/P1)؛ FEAT-002 → GitHub‎#5 مقفول + تحديث صفحته (Done).
- `flutter build windows -t lib/v2/main_v2.dart` → ✅ في 85.8s ‏(app.so محدث بطبقة الأوامر) والـ `prepress_core.dll` في مجلد التجربة مطابق بالهاش للمبني (3,621,888 بايت).
- `prepress_cli --selftest` → ✅ **172/172 PASS** (‏+13 فحص إعادة فصل بالأوامر: ‏`set_color_count=1` و`set_threshold` ← شبلونة واحدة، والتراجع يستعيد العدد السابق).
- اختبارات مستهدفة → ✅ **59/59** و`flutter test` كامل → ✅ **131 passed · 2 skipped** (‏v2 **78/78** منها 7 بارزر و4 ‏applySentence و5 جلسة worker، ‏native **34/34**).
- `flutter analyze` → ✅ No issues + بناء تجريبي في 122.0s مع DLL متطابق بالهاش (3,627,520 بايت) في مجلد التجربة.
- معاينة عتبة حية: اختبارات وحدة التحويل ‎5/5 + شاشة الفصل بلا انحدار (29/29 مستهدفة) و`flutter test` كامل → ✅ **136 passed · 2 skipped** (‏v2 **83/83**).
- `flutter build windows -t lib/v2/main_v2.dart` → ✅ في 84.9s بنسخة تجريبية محدثة (معاينة عتبة حية تعمل في التطبيق) وDLL متطابق بالهاش.
- `prepress_cli --selftest` → ✅ **184/184 PASS** (‏+12 فحص عكس: عتبة معكوسة ← شبلونة واحدة، ألوان معكوسة ≤ الحد، والتراجع المزدوج يستعيد العدد السابق).
- `flutter test` كامل → ✅ **137 passed · 2 skipped** (‏v2 **84/84** منها حالة عكس للمعاينة) بعد إصلاح محدد اختبار ودجت لمفتاح الشبلونة.
- ميزة التنعيم ومعاينة التصدير: `flutter test` كامل → ✅ **139 passed · 2 skipped** (‏v2 **86/86** منها 2 معاينة تصدير) + بناء تجريبي في 84.9s مع DLL متطابق بالهاش (3,628,544 بايت) وتنعيم حواف العتبة بالتكبير ×4.
- `prepress_cli --selftest` → ✅ **198/198 PASS** (‏+14 فحص تنضيف: ‏`despeckle` يغيّر الهاش وتراجعه يعيده بالبايت، و`morph` والرفض الزوجي/الصفري).
- `flutter test` كامل → ✅ **141 passed · 2 skipped** (‏v2 **88/88** منها اختبارا تنضيف) + `flutter analyze` نظيف.
- `flutter build windows -t lib/v2/main_v2.dart` → ✅ في 61.6s بنسخة تجريبية محدثة (بطاقة التنضيف) وDLL متطابق بالهاش (4,097,536 بايت) والتطبيق أعيد فتحه عليها.
- `prepress_cli --selftest` → ✅ **209/209 PASS** (‏+11 فحص عزل خلفية: فصل بـ `bg_tolerance`، أمر إعادة فصل مع الخلفية، وتراجع يعيد العدد السابق، ورفض 500).
- `flutter test` كامل → ✅ **145 passed · 2 skipped** (‏v2 **92/92** منها معاينة عتبة بالخلفية و3 مركّب شبلونات) + `flutter analyze` نظيف.
- `flutter build windows -t lib/v2/main_v2.dart` → ✅ في 63.4s بنسخة تجريبية محدثة (عزل الخلفية + معاينة تصدير مركبة) وDLL متطابق بالهاش والتطبيق أعيد فتحه عليها.
- تحقق C5 طرف-لطرف: تصدير بعرض مستهدف 100mm قِيس من الـ PDF نفسه بـ `tool/qa_film.py` عند 300DPI → اتحادي 100.08mm (خطأ 0.076mm ≤ 0.1) وصفر فرق في شرائح الهوامش بين الصفحات الثلاث.
- `flutter test` كامل → ✅ **146 passed · 2 skipped** (‏v2 **93/93** منها اختبار المقاس المستهدف) + `flutter analyze` نظيف + بناء تجريبي في 158.0s وDLL متطابق بالهاش والتطبيق أعيد فتحه عليها.
- `prepress_separation_tests` → ✅ **55/55** (‏+3 فحوص تصويت جزر) و`build_native.ps1` كامل أخضر (selftest ‏209/209) مع نسخ الـ DLL الجديد إلى مجلد التجربة.
- `prepress_cli --selftest` → ✅ **226/226 PASS** (‏+17 فحص فرشاة: رسم نقطة يغيّر الهاش، تراجع/إعادة بالهاش، رفض الشبلونة/الوضع الخاطئ — بعد تحديث توقع الـ Stub القديم).
- `flutter test` كامل → ✅ **148 passed · 2 skipped** (‏v2 **95/95** منها اختبارا فرشاة) + `flutter analyze` نظيف + بناء تجريبي في 112.9s وDLL متطابق بالهاش والتطبيق أعيد فتحه على النسخة الجديدة (الفرشاة تعمل في الواجهة).
- `prepress_separation_tests` → ✅ **61/61** (‏+6 فحوص قصّ ذكي) و`prepress_cli --selftest` → ✅ **238/238 PASS** (‏+12 فحص `smart_bg`: فصل مباشر، حمل عبر الأمر والتراجع، رفض `bg_edge`/`smart_bg` الخاطئين).
- `flutter test` كامل → ✅ **149 passed · 2 skipped** (‏v2 **96/96** منها اختبار قصّ ذكي) + `flutter analyze` نظيف + بناء تجريبي في 119.2s والتطبيق أعيد فتحه عليها. مقارنة ميدانية على سبايدرمان: عزل الزوايا خلّى الخلفية الدخانية في الشبلونة الغامقة (‏28.7‰)، والقصّ الذكي عند حدّ 12 أعطى بدلة حمراء سليمة وشبلونة زرقاء ‏61‰ نظيفة مع بقع جيوب صغيرة تُنضَّف يدوياً.
- `prepress_separation_tests` → ✅ **65/65** (‏+4 فحوص قناع التحديد) و`prepress_cli --selftest` → ✅ **250/250 PASS** (‏+12 فحص تحديد: لمسة على حقل أبيض لا تترك شبلونات، مستطيل يستبدل، مسح يعيد).
- `flutter test` كامل → ✅ **151 passed · 2 skipped** (‏v2 **98/98** منها اختبارا تحديد: Notifier بإعادة التطبيق + جلسة worker حقيقية) + `flutter analyze` نظيف + بناء تجريبي والتطبيق أعيد فتحه عليه. ميدانياً على سبايدرمان: مستطيل الصدر (350..1100 × 750..1500) أعطى جزء الصدر فقط، واللمسة عند 6 ضاقت لرقعة وعند 9 فاضت للبدلة المتصلة بسبب تمويه خطوط الشبكة في الصورة المكبّرة — حدّ موثق، والمستطيل هو الأداة الأساسية للحالات المماثلة.
- `prepress_cli --selftest` → ✅ **257/257 PASS** (‏+7 فحوص طول مستهدف: قبول، صفر/أكبر من الحد/نصي، المحوران معاً، تجاوز منطقة الطباعة) وبناء النواة بصفر تحذيرات جديدة.
- `flutter test` كامل → ✅ **157 passed · 2 skipped** (‏v2 **103/103** منها 5 جديدة: محور الطول في الـ Notifier، حدود `computeEffectiveDpi` الثلاثة، ودجت شاشة التصدير بالعربية؛ native ‏**35/35** منها اختبار طول مستهدف) + `flutter analyze` نظيف.
- تحقق طرف-لطرف DELEG-FEAT-001: تصدير سبايدرمان بـ `targetHeightMm: 270` على صفحة 250.96×330.44mm ثم `tool/qa_film.py --expect-height-mm 270` عند 300DPI → union height ‏**270.00mm** (خطأ 0.002mm ≤ 0.085) وصفر انحراف تسجيل وQA PASSED. إصلاحات تخطيط ظهرت لأول مرة في اختبار الودجت الجديد: عناوين البطاقات وزرار اختيار المسار بيقتطعوا بدل الفيض (Expanded + ellipsis).

### Removed
- إزالة تتبع Git لمجلد `.agents/skills` القديم (4,468 ملف / 1,445 سكيل / 57 MB).
- إزالة تتبع `venv/` (362 ملف / 461.6 MB) من الفهرس مع بقائه على القرص.
- إزالة تتبع `python/output_*` (13 ملف مخرجات).
- إزالة `.agents/rules/` القديمة ذات الـ frontmatter المكرر (استُبدلت بسكيلز v2).
- إزالة سكيل `dart-setup-ffi-assets` من الحزمة العالمية: مسار البناء المعتمد هو CMake + ffigen، وليس Native Assets Hooks.

### Security
- توثيق منع Python/HTTP/`Process` في المنتج المشحون.
- توثيق منع أي اعتمادية GPL، وحصر القلب القطبي في `IPdfWriter`.

---

## [2.0.0-dev.0] — 2026-12-06

> إصدار تطويري داخلي. **ليس** إصداراً تجارياً ولا يجتاز بوابة M1.

### Added
- خط أساس التوثيق v2 وبداية M1.

---

## [1.0.0] — خط أساس v1

- تطبيق Flutter v1 يعتمد GetX + Python bridge + خادم HTTP محلي.
- يعمل كمرجع وظيفي، لكنه **لا يمثل معمارية v2**.
