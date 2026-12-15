// ignore: unused_import
import 'package:intl/intl.dart' as intl;
import 'v2_localizations.dart';

// ignore_for_file: type=lint

/// The translations for Arabic (`ar`).
class V2LocalizationsAr extends V2Localizations {
  V2LocalizationsAr([String locale = 'ar']) : super(locale);

  @override
  String get appTitle => 'Virtual Design';

  @override
  String get appSubtitle => 'استوديو تجهيز السلك سكرين';

  @override
  String get switchLanguage => 'English';

  @override
  String get stepSetup => 'الإعداد وقالب المطبعة';

  @override
  String get stepSeparation => 'الفصل';

  @override
  String get stepMasks => 'التنظيف والأقنعة';

  @override
  String get stepUnderbase => 'الأساس والتقاطع';

  @override
  String get stepHalftone => 'الشبلونة النصفية';

  @override
  String get stepExport => 'تصدير فيلم PDF';

  @override
  String get jobDetailsTitle => 'بيانات المهمة';

  @override
  String get jobDetailsSubtitle =>
      'حدّد مقاس الورق والدقة قبل استيراد التصميم.';

  @override
  String get jobNameLabel => 'اسم المهمة';

  @override
  String get jobNameHint => 'مثال: شعار مطعم النيل';

  @override
  String get paperSizeLabel => 'مقاس ورق الطباعة';

  @override
  String get dpiLabel => 'دقة الإخراج';

  @override
  String get marginLabel => 'هامش الأمان';

  @override
  String get registrationMarksLabel => 'علامات التسجيل';

  @override
  String get filmPolarityLabel => 'قطبية الفيلم';

  @override
  String get polarityPositive => 'موجب';

  @override
  String get polarityNegative => 'سالب';

  @override
  String get polarityPositiveHint => 'الحبر أسود على فيلم شفاف.';

  @override
  String get polarityNegativeHint => 'الفيلم معكوس للطباعة السلبية.';

  @override
  String get summaryTitle => 'ملخص القالب';

  @override
  String get summaryPaper => 'الورق';

  @override
  String get summaryPixels => 'بكسل الإخراج';

  @override
  String get summaryDesignArea => 'منطقة التصميم';

  @override
  String get summaryMargin => 'الهامش';

  @override
  String get summaryMarks => 'العلامات';

  @override
  String get summaryPolarity => 'القطبية';

  @override
  String get marksOn => 'مفعّلة';

  @override
  String get marksOff => 'متوقفة';

  @override
  String get startImport => 'استيراد تصميم';

  @override
  String get importFormats => 'PNG · JPEG · TIFF · BMP';

  @override
  String get changeImage => 'تغيير التصميم';

  @override
  String get previewTitle => 'معاينة التصميم';

  @override
  String get previewEmptyTitle => 'لا يوجد تصميم بعد';

  @override
  String get previewEmptyBody => 'استورد ملف تصميم لعرضه هنا قبل الفصل.';

  @override
  String get previewZoomHint => 'اسحب للتحريك، واستخدم عجلة الفأرة للتكبير.';

  @override
  String get previewDecodeFailed => 'تعذّر عرض المعاينة.';

  @override
  String get imageInfoTitle => 'بيانات الصورة';

  @override
  String get imageDimensions => 'الأبعاد';

  @override
  String get imageChannels => 'قنوات المصدر';

  @override
  String get imageBitDepth => 'عمق اللون';

  @override
  String get imageAlpha => 'قناة الشفافية';

  @override
  String channelValue(String count) {
    return '$count قناة';
  }

  @override
  String bitDepthValue(String bits) {
    return '$bits بت';
  }

  @override
  String get yes => 'نعم';

  @override
  String get no => 'لا';

  @override
  String get effectiveDpi => 'الدقة الفعلية';

  @override
  String get importFailedTitle => 'تعذّر استيراد التصميم';

  @override
  String get importFailedBody => 'تأكد أن الملف صورة سليمة بصيغة مدعومة.';

  @override
  String get technicalDetails => 'التفاصيل التقنية';

  @override
  String get retry => 'إعادة المحاولة';

  @override
  String get statusReady => 'جاهز';

  @override
  String get statusImporting => 'جارٍ الاستيراد…';

  @override
  String get validationJobName => 'اكتب اسم المهمة.';

  @override
  String get unsupportedFormat =>
      'الصيغة غير مدعومة. استخدم PNG أو JPEG أو TIFF أو BMP.';

  @override
  String get paper25x35 => '25 × 35 سم — 250 × 350 مم';

  @override
  String get paper35x50 => '35 × 50 سم — 350 × 500 مم';

  @override
  String get paperA4 => 'A4 — 210 × 297 مم';

  @override
  String get paperA3 => 'A3 — 297 × 420 مم';

  @override
  String get paperA3Plus => 'A3+ — 329 × 483 مم';

  @override
  String get paperSra3 => 'SRA3 — 320 × 450 مم';

  @override
  String get paper50x70 => '50 × 70 سم — 500 × 700 مم';

  @override
  String get paper60x90 => '60 × 90 سم — 600 × 900 مم';

  @override
  String get paper70x100 => '70 × 100 سم — 700 × 1000 مم';

  @override
  String get paper100x140 => '100 × 140 سم — 1000 × 1400 مم';

  @override
  String get paperCustom => 'مقاس مخصص';

  @override
  String get customWidthLabel => 'العرض (مم)';

  @override
  String get customHeightLabel => 'الارتفاع (مم)';

  @override
  String get mmUnit => 'مم';

  @override
  String get validationCustomSize => 'أدخل مقاساً بين 100 و 2000 مم.';

  @override
  String get linkAspectRatio => 'قفل نسبة العرض والارتفاع';

  @override
  String get unlinkAspectRatio => 'إلغاء قفل نسبة العرض والارتفاع';

  @override
  String get aspectRatioLockedHint =>
      'النسبة مقفولة — تعديل العرض أو الارتفاع يضبط البُعد الآخر تلقائياً.';

  @override
  String pixelValue(String width, String height) {
    return '$width × $height بكسل';
  }

  @override
  String areaValue(String width, String height) {
    return '$width × $height مم';
  }

  @override
  String mmValue(String value) {
    return '$value مم';
  }

  @override
  String dpiValue(String value) {
    return '$value DPI';
  }

  @override
  String fileSummary(String name, String width, String height) {
    return '$name — $width × $height بكسل';
  }

  @override
  String get startSeparation => 'ابدأ الفصل';

  @override
  String get separationTitle => 'فصل الألوان';

  @override
  String get separationRunning => 'جارٍ فصل الألوان…';

  @override
  String get separationEmpty =>
      'لم يُعثر على ألوان قابلة للفصل في هذا التصميم.';

  @override
  String get separationEmptyBody => 'جرّب تصميمًا يحتوي على ألوان غير بيضاء.';

  @override
  String get separationFailedTitle => 'تعذّر فصل الألوان';

  @override
  String get separationFailedBody => 'راجع التفاصيل التقنية ثم أعد المحاولة.';

  @override
  String get separationLimitExceededTitle => 'عدد الألوان يتجاوز الحد';

  @override
  String get separationLimitExceededBody =>
      'الحد الأقصى 32 حبراً للتصميم الواحد. قلّل عدد الألوان أو بسّط التصميم ثم أعد المحاولة.';

  @override
  String get separationStagePreparing => 'تجهيز الصورة…';

  @override
  String get separationStageLab => 'تحليل الألوان في Lab…';

  @override
  String get separationStageCluster => 'تجميع الدرجات اللونية…';

  @override
  String get separationStagePlates => 'بناء الشبلونات…';

  @override
  String get separationStageDone => 'اكتمل الفصل';

  @override
  String get cancelSeparation => 'إلغاء الفصل';

  @override
  String get separationCancelling => 'جارٍ الإلغاء…';

  @override
  String get platesTitle => 'الشبلونات';

  @override
  String plateCount(String count) {
    return '$count شبلونة';
  }

  @override
  String plateCoverage(String percent) {
    return 'التغطية $percent%';
  }

  @override
  String get plateSettingsTitle => 'إعدادات الشبلونة';

  @override
  String get plateLpiLabel => 'التردد (LPI)';

  @override
  String get plateLpiHint => '0 = غير محدد، أو 10–300';

  @override
  String get plateLpiShort => 'LPI';

  @override
  String get plateAngleLabel => 'الزاوية (درجة)';

  @override
  String get plateAngleHint => 'من 0 إلى أقل من 360';

  @override
  String get plateAngleShort => 'الزاوية';

  @override
  String get plateCoverageLabel => 'التغطية';

  @override
  String get plateInkLabel => 'الحبر';

  @override
  String get platePreviewTitle => 'معاينة الشبلونة';

  @override
  String get platePreviewHint =>
      'معاينة تقريبية بالألوان — الفيلم النهائي 1-bit عند التصدير.';

  @override
  String get plateEnabled => 'تفعيل الشبلونة';

  @override
  String get applyPlateSettings => 'تطبيق';

  @override
  String get invalidLpi => 'أدخل 0 أو قيمة بين 10 و300.';

  @override
  String get invalidAngle => 'أدخل زاوية من 0 إلى أقل من 360.';

  @override
  String get optimizerTitle => 'محسّن عدد الشاشات';

  @override
  String get optimizerHint =>
      'يقارن ألوان الشبلونات بـ ΔE₀₀ ويقترح دمج الأقرب أولاً. لا تتغير الأقنعة قبل الضغط على دمج.';

  @override
  String get optimizerThresholdLabel => 'حد الفرق اللوني (ΔE₀₀)';

  @override
  String get optimizerThresholdHint => 'أكبر من صفر — الافتراضي 6';

  @override
  String get optimizerRun => 'اقترح دمجاً';

  @override
  String get optimizerEmpty => 'لا توجد ألوان قريبة ضمن هذا الحد.';

  @override
  String optimizerSuggestionLine(
      String absorb, String keep, String deltaE, String coverage) {
    return 'دمج $absorb في $keep — ΔE $deltaE · التغطية بعد الدمج $coverage%';
  }

  @override
  String get optimizerMergeAction => 'دمج';

  @override
  String get optimizerSplitLast => 'فك آخر دمج';

  @override
  String get optimizerSplitHint =>
      'يفك آخر دمج فقط ويعيد الشبلونتين كما كانتا.';

  @override
  String get optimizerInvalidThreshold => 'أدخل قيمة رقمية أكبر من صفر.';

  @override
  String get exportTitle => 'تصدير الفيلم';

  @override
  String get nextExportStep => 'التالي: تصدير الفيلم';

  @override
  String get exportFileTitle => 'ملف الفيلم الناتج';

  @override
  String get exportChoosePath => 'اختر مكان الحفظ واسم الملف';

  @override
  String get exportOutputPathHint => 'لم يتم اختيار ملف بعد';

  @override
  String get exportSummaryTitle => 'ملخص المطبعة (من خطوة الإعداد)';

  @override
  String get exportSheetSize => 'مقاس الشيت';

  @override
  String get exportSheetDpi => 'دقة الإخراج';

  @override
  String get exportMargin => 'الهامش الآمن';

  @override
  String get exportDesignArea => 'منطقة التصميم';

  @override
  String get exportPagesReady => 'صفحات الفيلم الجاهزة (شبلونات مفعّلة)';

  @override
  String get exportPlacementTitle => 'تموضع العمل الفني';

  @override
  String get exportPlacementFit => 'ملاءمة لمنطقة الطباعة';

  @override
  String get exportPlacementFitHint =>
      'أكبر مقاس داخل الهامش مع الحفاظ على النسبة.';

  @override
  String get exportPlacementActual => 'حجم فعلي 1:1';

  @override
  String get exportPlacementActualHint =>
      'المقاس الفيزيائي الحقيقي من دقة المصدر.';

  @override
  String get exportSourceDpi => 'دقة المصدر (DPI)';

  @override
  String get exportSourceDpiInvalid => 'أدخل عدداً صحيحاً بين 72 و1200.';

  @override
  String get exportActualTooBig =>
      'الحجم الفعلي أكبر من منطقة الطباعة — كبر الشيت أو اختر الملاءمة.';

  @override
  String get exportPolarityTitle => 'قطبية الفيلم';

  @override
  String get exportButton => 'تصدير الفيلم';

  @override
  String get exportCancelButton => 'إلغاء التصدير';

  @override
  String get exportCancelling => 'جارٍ إلغاء التصدير…';

  @override
  String get exportSuccessTitle => 'تم إنشاء ملف الفيلم';

  @override
  String exportPagesCount(int count) {
    return '$count صفحة فيلم (شبلونة لكل صفحة)';
  }

  @override
  String get exportCopyPath => 'نسخ المسار';

  @override
  String get exportCopiedPath => 'تم نسخ مسار الملف';

  @override
  String get exportNoPlates => 'افصل التصميم أولاً من خطوة الشبلونات.';

  @override
  String get exportNoEnabledPlates =>
      'لا توجد شبلونات مفعّلة — فعّل شبلونة واحدة على الأقل.';

  @override
  String get exportInvalid => 'المواصفات أو المسار غير صالح.';

  @override
  String get exportOutOfMemory => 'نفدت الذاكرة أثناء التصدير.';

  @override
  String get exportLimit => 'تجاوزت المواصفات حدود الأمان.';

  @override
  String get exportFailed => 'فشل التصدير.';

  @override
  String get exportPreviewTitle => 'معاينة صفحة الفيلم';

  @override
  String get exportPreviewHint =>
      'معاينة الصفحة مع العمل الفني كما سيُكتب في الملف.';

  @override
  String get separationColorsTitle => 'عدد ألوان الفصل';

  @override
  String get separationColorsAuto => 'تلقائي';

  @override
  String get separationColorsHint =>
      'حد أقصى لعدد الشبلونات. «لون واحد + عتبة» للشعارات والنصوص أحادية اللون.';

  @override
  String get separationThresholdLabel => 'عتبة اللون الواحد (L*)';

  @override
  String get thresholdPreviewHint =>
      'معاينة تقريبية أثناء السحب — النتيجة النهائية بالدقة الكاملة عند الإفلات.';

  @override
  String get invertColorsLabel => 'عكس الألوان (تصميم فاتح على خلفية غامقة)';

  @override
  String get invertColorsHint =>
      'الخلفية الغامقة تصبح فارغة والأجزاء الفاتحة هي الحبر.';

  @override
  String get optimizerExplain =>
      'التحسين يقترح دمج الشبلونات ذات الألوان شديدة التقارب فقط. الرقم هنا حدّ تشابه الألوان (ΔE) — وليس عدد الشبلونات. كلما كبر دمّج أكثر وشوّه أكثر؛ ابقَ عند 6 ما لم تعرف لماذا.';

  @override
  String get optimizerFarWarning => 'ألوان متباعدة — الدمج سيغيّر الشكل.';

  @override
  String get commandCardHint => 'اكتب أمرًا';

  @override
  String get commandCardExample =>
      'مثال: خليها لون واحد / عطّل الشبلونة رقم ٢ / رجّع آخر خطوة';

  @override
  String get commandRun => 'تنفيذ';

  @override
  String get commandApplied => 'تم تنفيذ الأمر';

  @override
  String get commandNoMatch =>
      'ما فهمتش الأمر — جرّب: لون واحد، ٣ ألوان، عطّل الشبلونة رقم ٢، رجّع آخر خطوة';

  @override
  String get commandFailed => 'الأمر اترفض — شوف التفاصيل فوق';

  @override
  String get cleanupTitle => 'تنضيف الشبلونة المحددة';

  @override
  String get cleanupHint =>
      'إزالة النقاط والبقع الصغيرة أو تعديل سمك الخطوط. التراجع من بطاقة الأوامر («رجّع آخر خطوة»).';

  @override
  String get cleanupDespeckle => 'إزالة النقاط';

  @override
  String get cleanupOpen => 'فتح (Open)';

  @override
  String get cleanupClose => 'غلق (Close)';

  @override
  String get cleanupErode => 'تصغير (Erode)';

  @override
  String get cleanupDilate => 'تكبير (Dilate)';

  @override
  String get cleanupSizeMm => 'المقاس بالمليمتر';

  @override
  String get cleanupApply => 'تطبيق على الشبلونة';

  @override
  String get cleanupDone => 'تم التنضيف';

  @override
  String get bgRemoveLabel => 'عزل الخلفية';

  @override
  String get selectionToggle => 'تحديد المنطقة';

  @override
  String get selectionClickTool => 'لمسة';

  @override
  String get selectionRectTool => 'مستطيل';

  @override
  String get clearSelection => 'مسح التحديد';

  @override
  String get smartBgLabel => 'خلفية ذكية (قصّ الشخصية)';

  @override
  String get smartBgHint =>
      'يعزل الشخصية من أي خلفية — الأفضل للصور المزدحمة والدخانية';

  @override
  String get bgRemoveHint => 'الخلفية المتصلة بالحواف تُحذف وتُترك الرسمة فقط.';

  @override
  String get bgToleranceLabel => 'سماحية الخلفية';

  @override
  String get exportTargetWidthLabel => 'عرض الحبر الفعلي (مم)';

  @override
  String get targetAxisWidth => 'العرض';

  @override
  String get targetAxisHeight => 'الطول';

  @override
  String get exportTargetHeightLabel => 'طول الحبر الفعلي (مم)';

  @override
  String get exportTargetTooBig =>
      'المقاس المستهدف أكبر من منطقة الطباعة — كبر الشيت أو صغر المقاس.';

  @override
  String get effectiveDpiLabel => 'الدقة الفعالة';

  @override
  String get effectiveDpiOk => 'سليمة';

  @override
  String get effectiveDpiWarning => 'متوسطة — حواف طرية، تابع على مسؤوليتك';

  @override
  String get effectiveDpiCritical => 'منخفضة جداً — التفاصيل ستضيع';

  @override
  String get exportTargetInvalid => 'أدخل قيمة بين 1 و2000 مم.';

  @override
  String get exportUseTargetSize => 'مقاس مستهدف محدد للرسم';

  @override
  String get exportUseTargetSizeHint =>
      'الرسم يُكبَّر أو يُصغَّر موحّداً ليصيب المقاس المستهدف (عرضاً أو طولاً) بالضبط.';

  @override
  String get brushToggle => 'الفرشاة';

  @override
  String get brushPaint => 'رسم';

  @override
  String get brushErase => 'ممحاة';

  @override
  String get undoStroke => 'تراجع عن آخر ضربة';

  @override
  String get redoStroke => 'إعادة الضربة';

  @override
  String get dismiss => 'إغلاق';
}
