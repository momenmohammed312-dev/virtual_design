import 'dart:async';

import 'package:flutter/foundation.dart';
import 'package:flutter/widgets.dart';
import 'package:flutter_localizations/flutter_localizations.dart';
import 'package:intl/intl.dart' as intl;

import 'v2_localizations_ar.dart';
import 'v2_localizations_en.dart';

// ignore_for_file: type=lint

/// Callers can lookup localized strings with an instance of V2Localizations
/// returned by `V2Localizations.of(context)`.
///
/// Applications need to include `V2Localizations.delegate()` in their app's
/// `localizationDelegates` list, and the locales they support in the app's
/// `supportedLocales` list. For example:
///
/// ```dart
/// import 'gen/v2_localizations.dart';
///
/// return MaterialApp(
///   localizationsDelegates: V2Localizations.localizationsDelegates,
///   supportedLocales: V2Localizations.supportedLocales,
///   home: MyApplicationHome(),
/// );
/// ```
///
/// ## Update pubspec.yaml
///
/// Please make sure to update your pubspec.yaml to include the following
/// packages:
///
/// ```yaml
/// dependencies:
///   # Internationalization support.
///   flutter_localizations:
///     sdk: flutter
///   intl: any # Use the pinned version from flutter_localizations
///
///   # Rest of dependencies
/// ```
///
/// ## iOS Applications
///
/// iOS applications define key application metadata, including supported
/// locales, in an Info.plist file that is built into the application bundle.
/// To configure the locales supported by your app, you’ll need to edit this
/// file.
///
/// First, open your project’s ios/Runner.xcworkspace Xcode workspace file.
/// Then, in the Project Navigator, open the Info.plist file under the Runner
/// project’s Runner folder.
///
/// Next, select the Information Property List item, select Add Item from the
/// Editor menu, then select Localizations from the pop-up menu.
///
/// Select and expand the newly-created Localizations item then, for each
/// locale your application supports, add a new item and select the locale
/// you wish to add from the pop-up menu in the Value field. This list should
/// be consistent with the languages listed in the V2Localizations.supportedLocales
/// property.
abstract class V2Localizations {
  V2Localizations(String locale)
      : localeName = intl.Intl.canonicalizedLocale(locale.toString());

  final String localeName;

  static V2Localizations of(BuildContext context) {
    return Localizations.of<V2Localizations>(context, V2Localizations)!;
  }

  static const LocalizationsDelegate<V2Localizations> delegate =
      _V2LocalizationsDelegate();

  /// A list of this localizations delegate along with the default localizations
  /// delegates.
  ///
  /// Returns a list of localizations delegates containing this delegate along with
  /// GlobalMaterialLocalizations.delegate, GlobalCupertinoLocalizations.delegate,
  /// and GlobalWidgetsLocalizations.delegate.
  ///
  /// Additional delegates can be added by appending to this list in
  /// MaterialApp. This list does not have to be used at all if a custom list
  /// of delegates is preferred or required.
  static const List<LocalizationsDelegate<dynamic>> localizationsDelegates =
      <LocalizationsDelegate<dynamic>>[
    delegate,
    GlobalMaterialLocalizations.delegate,
    GlobalCupertinoLocalizations.delegate,
    GlobalWidgetsLocalizations.delegate,
  ];

  /// A list of this localizations delegate's supported locales.
  static const List<Locale> supportedLocales = <Locale>[
    Locale('ar'),
    Locale('en')
  ];

  /// No description provided for @appTitle.
  ///
  /// In ar, this message translates to:
  /// **'Virtual Design'**
  String get appTitle;

  /// No description provided for @appSubtitle.
  ///
  /// In ar, this message translates to:
  /// **'استوديو تجهيز السلك سكرين'**
  String get appSubtitle;

  /// No description provided for @switchLanguage.
  ///
  /// In ar, this message translates to:
  /// **'English'**
  String get switchLanguage;

  /// No description provided for @stepSetup.
  ///
  /// In ar, this message translates to:
  /// **'الإعداد وقالب المطبعة'**
  String get stepSetup;

  /// No description provided for @stepSeparation.
  ///
  /// In ar, this message translates to:
  /// **'الفصل'**
  String get stepSeparation;

  /// No description provided for @stepMasks.
  ///
  /// In ar, this message translates to:
  /// **'التنظيف والأقنعة'**
  String get stepMasks;

  /// No description provided for @stepUnderbase.
  ///
  /// In ar, this message translates to:
  /// **'الأساس والتقاطع'**
  String get stepUnderbase;

  /// No description provided for @stepHalftone.
  ///
  /// In ar, this message translates to:
  /// **'الشبلونة النصفية'**
  String get stepHalftone;

  /// No description provided for @stepExport.
  ///
  /// In ar, this message translates to:
  /// **'تصدير فيلم PDF'**
  String get stepExport;

  /// No description provided for @jobDetailsTitle.
  ///
  /// In ar, this message translates to:
  /// **'بيانات المهمة'**
  String get jobDetailsTitle;

  /// No description provided for @jobDetailsSubtitle.
  ///
  /// In ar, this message translates to:
  /// **'حدّد مقاس الورق والدقة قبل استيراد التصميم.'**
  String get jobDetailsSubtitle;

  /// No description provided for @jobNameLabel.
  ///
  /// In ar, this message translates to:
  /// **'اسم المهمة'**
  String get jobNameLabel;

  /// No description provided for @jobNameHint.
  ///
  /// In ar, this message translates to:
  /// **'مثال: شعار مطعم النيل'**
  String get jobNameHint;

  /// No description provided for @paperSizeLabel.
  ///
  /// In ar, this message translates to:
  /// **'مقاس ورق الطباعة'**
  String get paperSizeLabel;

  /// No description provided for @dpiLabel.
  ///
  /// In ar, this message translates to:
  /// **'دقة الإخراج'**
  String get dpiLabel;

  /// No description provided for @marginLabel.
  ///
  /// In ar, this message translates to:
  /// **'هامش الأمان'**
  String get marginLabel;

  /// No description provided for @registrationMarksLabel.
  ///
  /// In ar, this message translates to:
  /// **'علامات التسجيل'**
  String get registrationMarksLabel;

  /// No description provided for @filmPolarityLabel.
  ///
  /// In ar, this message translates to:
  /// **'قطبية الفيلم'**
  String get filmPolarityLabel;

  /// No description provided for @polarityPositive.
  ///
  /// In ar, this message translates to:
  /// **'موجب'**
  String get polarityPositive;

  /// No description provided for @polarityNegative.
  ///
  /// In ar, this message translates to:
  /// **'سالب'**
  String get polarityNegative;

  /// No description provided for @polarityPositiveHint.
  ///
  /// In ar, this message translates to:
  /// **'الحبر أسود على فيلم شفاف.'**
  String get polarityPositiveHint;

  /// No description provided for @polarityNegativeHint.
  ///
  /// In ar, this message translates to:
  /// **'الفيلم معكوس للطباعة السلبية.'**
  String get polarityNegativeHint;

  /// No description provided for @summaryTitle.
  ///
  /// In ar, this message translates to:
  /// **'ملخص القالب'**
  String get summaryTitle;

  /// No description provided for @summaryPaper.
  ///
  /// In ar, this message translates to:
  /// **'الورق'**
  String get summaryPaper;

  /// No description provided for @summaryPixels.
  ///
  /// In ar, this message translates to:
  /// **'بكسل الإخراج'**
  String get summaryPixels;

  /// No description provided for @summaryDesignArea.
  ///
  /// In ar, this message translates to:
  /// **'منطقة التصميم'**
  String get summaryDesignArea;

  /// No description provided for @summaryMargin.
  ///
  /// In ar, this message translates to:
  /// **'الهامش'**
  String get summaryMargin;

  /// No description provided for @summaryMarks.
  ///
  /// In ar, this message translates to:
  /// **'العلامات'**
  String get summaryMarks;

  /// No description provided for @summaryPolarity.
  ///
  /// In ar, this message translates to:
  /// **'القطبية'**
  String get summaryPolarity;

  /// No description provided for @marksOn.
  ///
  /// In ar, this message translates to:
  /// **'مفعّلة'**
  String get marksOn;

  /// No description provided for @marksOff.
  ///
  /// In ar, this message translates to:
  /// **'متوقفة'**
  String get marksOff;

  /// No description provided for @startImport.
  ///
  /// In ar, this message translates to:
  /// **'استيراد تصميم'**
  String get startImport;

  /// No description provided for @importFormats.
  ///
  /// In ar, this message translates to:
  /// **'PNG · JPEG · TIFF · BMP'**
  String get importFormats;

  /// No description provided for @changeImage.
  ///
  /// In ar, this message translates to:
  /// **'تغيير التصميم'**
  String get changeImage;

  /// No description provided for @previewTitle.
  ///
  /// In ar, this message translates to:
  /// **'معاينة التصميم'**
  String get previewTitle;

  /// No description provided for @previewEmptyTitle.
  ///
  /// In ar, this message translates to:
  /// **'لا يوجد تصميم بعد'**
  String get previewEmptyTitle;

  /// No description provided for @previewEmptyBody.
  ///
  /// In ar, this message translates to:
  /// **'استورد ملف تصميم لعرضه هنا قبل الفصل.'**
  String get previewEmptyBody;

  /// No description provided for @previewZoomHint.
  ///
  /// In ar, this message translates to:
  /// **'اسحب للتحريك، واستخدم عجلة الفأرة للتكبير.'**
  String get previewZoomHint;

  /// No description provided for @previewDecodeFailed.
  ///
  /// In ar, this message translates to:
  /// **'تعذّر عرض المعاينة.'**
  String get previewDecodeFailed;

  /// No description provided for @imageInfoTitle.
  ///
  /// In ar, this message translates to:
  /// **'بيانات الصورة'**
  String get imageInfoTitle;

  /// No description provided for @imageDimensions.
  ///
  /// In ar, this message translates to:
  /// **'الأبعاد'**
  String get imageDimensions;

  /// No description provided for @imageChannels.
  ///
  /// In ar, this message translates to:
  /// **'قنوات المصدر'**
  String get imageChannels;

  /// No description provided for @imageBitDepth.
  ///
  /// In ar, this message translates to:
  /// **'عمق اللون'**
  String get imageBitDepth;

  /// No description provided for @imageAlpha.
  ///
  /// In ar, this message translates to:
  /// **'قناة الشفافية'**
  String get imageAlpha;

  /// No description provided for @channelValue.
  ///
  /// In ar, this message translates to:
  /// **'{count} قناة'**
  String channelValue(String count);

  /// No description provided for @bitDepthValue.
  ///
  /// In ar, this message translates to:
  /// **'{bits} بت'**
  String bitDepthValue(String bits);

  /// No description provided for @yes.
  ///
  /// In ar, this message translates to:
  /// **'نعم'**
  String get yes;

  /// No description provided for @no.
  ///
  /// In ar, this message translates to:
  /// **'لا'**
  String get no;

  /// No description provided for @effectiveDpi.
  ///
  /// In ar, this message translates to:
  /// **'الدقة الفعلية'**
  String get effectiveDpi;

  /// No description provided for @importFailedTitle.
  ///
  /// In ar, this message translates to:
  /// **'تعذّر استيراد التصميم'**
  String get importFailedTitle;

  /// No description provided for @importFailedBody.
  ///
  /// In ar, this message translates to:
  /// **'تأكد أن الملف صورة سليمة بصيغة مدعومة.'**
  String get importFailedBody;

  /// No description provided for @technicalDetails.
  ///
  /// In ar, this message translates to:
  /// **'التفاصيل التقنية'**
  String get technicalDetails;

  /// No description provided for @retry.
  ///
  /// In ar, this message translates to:
  /// **'إعادة المحاولة'**
  String get retry;

  /// No description provided for @statusReady.
  ///
  /// In ar, this message translates to:
  /// **'جاهز'**
  String get statusReady;

  /// No description provided for @statusImporting.
  ///
  /// In ar, this message translates to:
  /// **'جارٍ الاستيراد…'**
  String get statusImporting;

  /// No description provided for @validationJobName.
  ///
  /// In ar, this message translates to:
  /// **'اكتب اسم المهمة.'**
  String get validationJobName;

  /// No description provided for @unsupportedFormat.
  ///
  /// In ar, this message translates to:
  /// **'الصيغة غير مدعومة. استخدم PNG أو JPEG أو TIFF أو BMP.'**
  String get unsupportedFormat;

  /// No description provided for @paper25x35.
  ///
  /// In ar, this message translates to:
  /// **'25 × 35 سم — 250 × 350 مم'**
  String get paper25x35;

  /// No description provided for @paper35x50.
  ///
  /// In ar, this message translates to:
  /// **'35 × 50 سم — 350 × 500 مم'**
  String get paper35x50;

  /// No description provided for @paperA4.
  ///
  /// In ar, this message translates to:
  /// **'A4 — 210 × 297 مم'**
  String get paperA4;

  /// No description provided for @paperA3.
  ///
  /// In ar, this message translates to:
  /// **'A3 — 297 × 420 مم'**
  String get paperA3;

  /// No description provided for @paperA3Plus.
  ///
  /// In ar, this message translates to:
  /// **'A3+ — 329 × 483 مم'**
  String get paperA3Plus;

  /// No description provided for @paperSra3.
  ///
  /// In ar, this message translates to:
  /// **'SRA3 — 320 × 450 مم'**
  String get paperSra3;

  /// No description provided for @paper50x70.
  ///
  /// In ar, this message translates to:
  /// **'50 × 70 سم — 500 × 700 مم'**
  String get paper50x70;

  /// No description provided for @paper60x90.
  ///
  /// In ar, this message translates to:
  /// **'60 × 90 سم — 600 × 900 مم'**
  String get paper60x90;

  /// No description provided for @paper70x100.
  ///
  /// In ar, this message translates to:
  /// **'70 × 100 سم — 700 × 1000 مم'**
  String get paper70x100;

  /// No description provided for @paper100x140.
  ///
  /// In ar, this message translates to:
  /// **'100 × 140 سم — 1000 × 1400 مم'**
  String get paper100x140;

  /// No description provided for @paperCustom.
  ///
  /// In ar, this message translates to:
  /// **'مقاس مخصص'**
  String get paperCustom;

  /// No description provided for @customWidthLabel.
  ///
  /// In ar, this message translates to:
  /// **'العرض (مم)'**
  String get customWidthLabel;

  /// No description provided for @customHeightLabel.
  ///
  /// In ar, this message translates to:
  /// **'الارتفاع (مم)'**
  String get customHeightLabel;

  /// No description provided for @mmUnit.
  ///
  /// In ar, this message translates to:
  /// **'مم'**
  String get mmUnit;

  /// No description provided for @validationCustomSize.
  ///
  /// In ar, this message translates to:
  /// **'أدخل مقاساً بين 100 و 2000 مم.'**
  String get validationCustomSize;

  /// No description provided for @linkAspectRatio.
  ///
  /// In ar, this message translates to:
  /// **'قفل نسبة العرض والارتفاع'**
  String get linkAspectRatio;

  /// No description provided for @unlinkAspectRatio.
  ///
  /// In ar, this message translates to:
  /// **'إلغاء قفل نسبة العرض والارتفاع'**
  String get unlinkAspectRatio;

  /// No description provided for @aspectRatioLockedHint.
  ///
  /// In ar, this message translates to:
  /// **'النسبة مقفولة — تعديل العرض أو الارتفاع يضبط البُعد الآخر تلقائياً.'**
  String get aspectRatioLockedHint;

  /// No description provided for @pixelValue.
  ///
  /// In ar, this message translates to:
  /// **'{width} × {height} بكسل'**
  String pixelValue(String width, String height);

  /// No description provided for @areaValue.
  ///
  /// In ar, this message translates to:
  /// **'{width} × {height} مم'**
  String areaValue(String width, String height);

  /// No description provided for @mmValue.
  ///
  /// In ar, this message translates to:
  /// **'{value} مم'**
  String mmValue(String value);

  /// No description provided for @dpiValue.
  ///
  /// In ar, this message translates to:
  /// **'{value} DPI'**
  String dpiValue(String value);

  /// No description provided for @fileSummary.
  ///
  /// In ar, this message translates to:
  /// **'{name} — {width} × {height} بكسل'**
  String fileSummary(String name, String width, String height);

  /// No description provided for @startSeparation.
  ///
  /// In ar, this message translates to:
  /// **'ابدأ الفصل'**
  String get startSeparation;

  /// No description provided for @separationTitle.
  ///
  /// In ar, this message translates to:
  /// **'فصل الألوان'**
  String get separationTitle;

  /// No description provided for @separationRunning.
  ///
  /// In ar, this message translates to:
  /// **'جارٍ فصل الألوان…'**
  String get separationRunning;

  /// No description provided for @separationEmpty.
  ///
  /// In ar, this message translates to:
  /// **'لم يُعثر على ألوان قابلة للفصل في هذا التصميم.'**
  String get separationEmpty;

  /// No description provided for @separationEmptyBody.
  ///
  /// In ar, this message translates to:
  /// **'جرّب تصميمًا يحتوي على ألوان غير بيضاء.'**
  String get separationEmptyBody;

  /// No description provided for @separationFailedTitle.
  ///
  /// In ar, this message translates to:
  /// **'تعذّر فصل الألوان'**
  String get separationFailedTitle;

  /// No description provided for @separationFailedBody.
  ///
  /// In ar, this message translates to:
  /// **'راجع التفاصيل التقنية ثم أعد المحاولة.'**
  String get separationFailedBody;

  /// No description provided for @separationLimitExceededTitle.
  ///
  /// In ar, this message translates to:
  /// **'عدد الألوان يتجاوز الحد'**
  String get separationLimitExceededTitle;

  /// No description provided for @separationLimitExceededBody.
  ///
  /// In ar, this message translates to:
  /// **'الحد الأقصى 32 حبراً للتصميم الواحد. قلّل عدد الألوان أو بسّط التصميم ثم أعد المحاولة.'**
  String get separationLimitExceededBody;

  /// No description provided for @separationStagePreparing.
  ///
  /// In ar, this message translates to:
  /// **'تجهيز الصورة…'**
  String get separationStagePreparing;

  /// No description provided for @separationStageLab.
  ///
  /// In ar, this message translates to:
  /// **'تحليل الألوان في Lab…'**
  String get separationStageLab;

  /// No description provided for @separationStageCluster.
  ///
  /// In ar, this message translates to:
  /// **'تجميع الدرجات اللونية…'**
  String get separationStageCluster;

  /// No description provided for @separationStagePlates.
  ///
  /// In ar, this message translates to:
  /// **'بناء الشبلونات…'**
  String get separationStagePlates;

  /// No description provided for @separationStageDone.
  ///
  /// In ar, this message translates to:
  /// **'اكتمل الفصل'**
  String get separationStageDone;

  /// No description provided for @cancelSeparation.
  ///
  /// In ar, this message translates to:
  /// **'إلغاء الفصل'**
  String get cancelSeparation;

  /// No description provided for @separationCancelling.
  ///
  /// In ar, this message translates to:
  /// **'جارٍ الإلغاء…'**
  String get separationCancelling;

  /// No description provided for @platesTitle.
  ///
  /// In ar, this message translates to:
  /// **'الشبلونات'**
  String get platesTitle;

  /// No description provided for @plateCount.
  ///
  /// In ar, this message translates to:
  /// **'{count} شبلونة'**
  String plateCount(String count);

  /// No description provided for @plateCoverage.
  ///
  /// In ar, this message translates to:
  /// **'التغطية {percent}%'**
  String plateCoverage(String percent);

  /// No description provided for @plateSettingsTitle.
  ///
  /// In ar, this message translates to:
  /// **'إعدادات الشبلونة'**
  String get plateSettingsTitle;

  /// No description provided for @plateLpiLabel.
  ///
  /// In ar, this message translates to:
  /// **'التردد (LPI)'**
  String get plateLpiLabel;

  /// No description provided for @plateLpiHint.
  ///
  /// In ar, this message translates to:
  /// **'0 = غير محدد، أو 10–300'**
  String get plateLpiHint;

  /// No description provided for @plateLpiShort.
  ///
  /// In ar, this message translates to:
  /// **'LPI'**
  String get plateLpiShort;

  /// No description provided for @plateAngleLabel.
  ///
  /// In ar, this message translates to:
  /// **'الزاوية (درجة)'**
  String get plateAngleLabel;

  /// No description provided for @plateAngleHint.
  ///
  /// In ar, this message translates to:
  /// **'من 0 إلى أقل من 360'**
  String get plateAngleHint;

  /// No description provided for @plateAngleShort.
  ///
  /// In ar, this message translates to:
  /// **'الزاوية'**
  String get plateAngleShort;

  /// No description provided for @plateCoverageLabel.
  ///
  /// In ar, this message translates to:
  /// **'التغطية'**
  String get plateCoverageLabel;

  /// No description provided for @plateInkLabel.
  ///
  /// In ar, this message translates to:
  /// **'الحبر'**
  String get plateInkLabel;

  /// No description provided for @platePreviewTitle.
  ///
  /// In ar, this message translates to:
  /// **'معاينة الشبلونة'**
  String get platePreviewTitle;

  /// No description provided for @platePreviewHint.
  ///
  /// In ar, this message translates to:
  /// **'معاينة تقريبية بالألوان — الفيلم النهائي 1-bit عند التصدير.'**
  String get platePreviewHint;

  /// No description provided for @plateEnabled.
  ///
  /// In ar, this message translates to:
  /// **'تفعيل الشبلونة'**
  String get plateEnabled;

  /// No description provided for @applyPlateSettings.
  ///
  /// In ar, this message translates to:
  /// **'تطبيق'**
  String get applyPlateSettings;

  /// No description provided for @invalidLpi.
  ///
  /// In ar, this message translates to:
  /// **'أدخل 0 أو قيمة بين 10 و300.'**
  String get invalidLpi;

  /// No description provided for @invalidAngle.
  ///
  /// In ar, this message translates to:
  /// **'أدخل زاوية من 0 إلى أقل من 360.'**
  String get invalidAngle;

  /// No description provided for @optimizerTitle.
  ///
  /// In ar, this message translates to:
  /// **'محسّن عدد الشاشات'**
  String get optimizerTitle;

  /// No description provided for @optimizerHint.
  ///
  /// In ar, this message translates to:
  /// **'يقارن ألوان الشبلونات بـ ΔE₀₀ ويقترح دمج الأقرب أولاً. لا تتغير الأقنعة قبل الضغط على دمج.'**
  String get optimizerHint;

  /// No description provided for @optimizerThresholdLabel.
  ///
  /// In ar, this message translates to:
  /// **'حد الفرق اللوني (ΔE₀₀)'**
  String get optimizerThresholdLabel;

  /// No description provided for @optimizerThresholdHint.
  ///
  /// In ar, this message translates to:
  /// **'أكبر من صفر — الافتراضي 6'**
  String get optimizerThresholdHint;

  /// No description provided for @optimizerRun.
  ///
  /// In ar, this message translates to:
  /// **'اقترح دمجاً'**
  String get optimizerRun;

  /// No description provided for @optimizerEmpty.
  ///
  /// In ar, this message translates to:
  /// **'لا توجد ألوان قريبة ضمن هذا الحد.'**
  String get optimizerEmpty;

  /// No description provided for @optimizerSuggestionLine.
  ///
  /// In ar, this message translates to:
  /// **'دمج {absorb} في {keep} — ΔE {deltaE} · التغطية بعد الدمج {coverage}%'**
  String optimizerSuggestionLine(
      String absorb, String keep, String deltaE, String coverage);

  /// No description provided for @optimizerMergeAction.
  ///
  /// In ar, this message translates to:
  /// **'دمج'**
  String get optimizerMergeAction;

  /// No description provided for @optimizerSplitLast.
  ///
  /// In ar, this message translates to:
  /// **'فك آخر دمج'**
  String get optimizerSplitLast;

  /// No description provided for @optimizerSplitHint.
  ///
  /// In ar, this message translates to:
  /// **'يفك آخر دمج فقط ويعيد الشبلونتين كما كانتا.'**
  String get optimizerSplitHint;

  /// No description provided for @optimizerInvalidThreshold.
  ///
  /// In ar, this message translates to:
  /// **'أدخل قيمة رقمية أكبر من صفر.'**
  String get optimizerInvalidThreshold;

  /// No description provided for @exportTitle.
  ///
  /// In ar, this message translates to:
  /// **'تصدير الفيلم'**
  String get exportTitle;

  /// No description provided for @nextExportStep.
  ///
  /// In ar, this message translates to:
  /// **'التالي: تصدير الفيلم'**
  String get nextExportStep;

  /// No description provided for @exportFileTitle.
  ///
  /// In ar, this message translates to:
  /// **'ملف الفيلم الناتج'**
  String get exportFileTitle;

  /// No description provided for @exportChoosePath.
  ///
  /// In ar, this message translates to:
  /// **'اختر مكان الحفظ واسم الملف'**
  String get exportChoosePath;

  /// No description provided for @exportOutputPathHint.
  ///
  /// In ar, this message translates to:
  /// **'لم يتم اختيار ملف بعد'**
  String get exportOutputPathHint;

  /// No description provided for @exportSummaryTitle.
  ///
  /// In ar, this message translates to:
  /// **'ملخص المطبعة (من خطوة الإعداد)'**
  String get exportSummaryTitle;

  /// No description provided for @exportSheetSize.
  ///
  /// In ar, this message translates to:
  /// **'مقاس الشيت'**
  String get exportSheetSize;

  /// No description provided for @exportSheetDpi.
  ///
  /// In ar, this message translates to:
  /// **'دقة الإخراج'**
  String get exportSheetDpi;

  /// No description provided for @exportMargin.
  ///
  /// In ar, this message translates to:
  /// **'الهامش الآمن'**
  String get exportMargin;

  /// No description provided for @exportDesignArea.
  ///
  /// In ar, this message translates to:
  /// **'منطقة التصميم'**
  String get exportDesignArea;

  /// No description provided for @exportPagesReady.
  ///
  /// In ar, this message translates to:
  /// **'صفحات الفيلم الجاهزة (شبلونات مفعّلة)'**
  String get exportPagesReady;

  /// No description provided for @exportPlacementTitle.
  ///
  /// In ar, this message translates to:
  /// **'تموضع العمل الفني'**
  String get exportPlacementTitle;

  /// No description provided for @exportPlacementFit.
  ///
  /// In ar, this message translates to:
  /// **'ملاءمة لمنطقة الطباعة'**
  String get exportPlacementFit;

  /// No description provided for @exportPlacementFitHint.
  ///
  /// In ar, this message translates to:
  /// **'أكبر مقاس داخل الهامش مع الحفاظ على النسبة.'**
  String get exportPlacementFitHint;

  /// No description provided for @exportPlacementActual.
  ///
  /// In ar, this message translates to:
  /// **'حجم فعلي 1:1'**
  String get exportPlacementActual;

  /// No description provided for @exportPlacementActualHint.
  ///
  /// In ar, this message translates to:
  /// **'المقاس الفيزيائي الحقيقي من دقة المصدر.'**
  String get exportPlacementActualHint;

  /// No description provided for @exportSourceDpi.
  ///
  /// In ar, this message translates to:
  /// **'دقة المصدر (DPI)'**
  String get exportSourceDpi;

  /// No description provided for @exportSourceDpiInvalid.
  ///
  /// In ar, this message translates to:
  /// **'أدخل عدداً صحيحاً بين 72 و1200.'**
  String get exportSourceDpiInvalid;

  /// No description provided for @exportActualTooBig.
  ///
  /// In ar, this message translates to:
  /// **'الحجم الفعلي أكبر من منطقة الطباعة — كبر الشيت أو اختر الملاءمة.'**
  String get exportActualTooBig;

  /// No description provided for @exportPolarityTitle.
  ///
  /// In ar, this message translates to:
  /// **'قطبية الفيلم'**
  String get exportPolarityTitle;

  /// No description provided for @exportButton.
  ///
  /// In ar, this message translates to:
  /// **'تصدير الفيلم'**
  String get exportButton;

  /// No description provided for @exportCancelButton.
  ///
  /// In ar, this message translates to:
  /// **'إلغاء التصدير'**
  String get exportCancelButton;

  /// No description provided for @exportCancelling.
  ///
  /// In ar, this message translates to:
  /// **'جارٍ إلغاء التصدير…'**
  String get exportCancelling;

  /// No description provided for @exportSuccessTitle.
  ///
  /// In ar, this message translates to:
  /// **'تم إنشاء ملف الفيلم'**
  String get exportSuccessTitle;

  /// No description provided for @exportPagesCount.
  ///
  /// In ar, this message translates to:
  /// **'{count} صفحة فيلم (شبلونة لكل صفحة)'**
  String exportPagesCount(int count);

  /// No description provided for @exportCopyPath.
  ///
  /// In ar, this message translates to:
  /// **'نسخ المسار'**
  String get exportCopyPath;

  /// No description provided for @exportCopiedPath.
  ///
  /// In ar, this message translates to:
  /// **'تم نسخ مسار الملف'**
  String get exportCopiedPath;

  /// No description provided for @exportNoPlates.
  ///
  /// In ar, this message translates to:
  /// **'افصل التصميم أولاً من خطوة الشبلونات.'**
  String get exportNoPlates;

  /// No description provided for @exportNoEnabledPlates.
  ///
  /// In ar, this message translates to:
  /// **'لا توجد شبلونات مفعّلة — فعّل شبلونة واحدة على الأقل.'**
  String get exportNoEnabledPlates;

  /// No description provided for @exportInvalid.
  ///
  /// In ar, this message translates to:
  /// **'المواصفات أو المسار غير صالح.'**
  String get exportInvalid;

  /// No description provided for @exportOutOfMemory.
  ///
  /// In ar, this message translates to:
  /// **'نفدت الذاكرة أثناء التصدير.'**
  String get exportOutOfMemory;

  /// No description provided for @exportLimit.
  ///
  /// In ar, this message translates to:
  /// **'تجاوزت المواصفات حدود الأمان.'**
  String get exportLimit;

  /// No description provided for @exportFailed.
  ///
  /// In ar, this message translates to:
  /// **'فشل التصدير.'**
  String get exportFailed;

  /// No description provided for @exportPreviewTitle.
  ///
  /// In ar, this message translates to:
  /// **'معاينة صفحة الفيلم'**
  String get exportPreviewTitle;

  /// No description provided for @exportPreviewHint.
  ///
  /// In ar, this message translates to:
  /// **'معاينة الصفحة مع العمل الفني كما سيُكتب في الملف.'**
  String get exportPreviewHint;

  /// No description provided for @separationColorsTitle.
  ///
  /// In ar, this message translates to:
  /// **'عدد ألوان الفصل'**
  String get separationColorsTitle;

  /// No description provided for @separationColorsAuto.
  ///
  /// In ar, this message translates to:
  /// **'تلقائي'**
  String get separationColorsAuto;

  /// No description provided for @separationColorsHint.
  ///
  /// In ar, this message translates to:
  /// **'حد أقصى لعدد الشبلونات. «لون واحد + عتبة» للشعارات والنصوص أحادية اللون.'**
  String get separationColorsHint;

  /// No description provided for @separationThresholdLabel.
  ///
  /// In ar, this message translates to:
  /// **'عتبة اللون الواحد (L*)'**
  String get separationThresholdLabel;

  /// No description provided for @thresholdPreviewHint.
  ///
  /// In ar, this message translates to:
  /// **'معاينة تقريبية أثناء السحب — النتيجة النهائية بالدقة الكاملة عند الإفلات.'**
  String get thresholdPreviewHint;

  /// No description provided for @invertColorsLabel.
  ///
  /// In ar, this message translates to:
  /// **'عكس الألوان (تصميم فاتح على خلفية غامقة)'**
  String get invertColorsLabel;

  /// No description provided for @invertColorsHint.
  ///
  /// In ar, this message translates to:
  /// **'الخلفية الغامقة تصبح فارغة والأجزاء الفاتحة هي الحبر.'**
  String get invertColorsHint;

  /// No description provided for @optimizerExplain.
  ///
  /// In ar, this message translates to:
  /// **'التحسين يقترح دمج الشبلونات ذات الألوان شديدة التقارب فقط. الرقم هنا حدّ تشابه الألوان (ΔE) — وليس عدد الشبلونات. كلما كبر دمّج أكثر وشوّه أكثر؛ ابقَ عند 6 ما لم تعرف لماذا.'**
  String get optimizerExplain;

  /// No description provided for @optimizerFarWarning.
  ///
  /// In ar, this message translates to:
  /// **'ألوان متباعدة — الدمج سيغيّر الشكل.'**
  String get optimizerFarWarning;

  /// No description provided for @commandCardHint.
  ///
  /// In ar, this message translates to:
  /// **'اكتب أمرًا'**
  String get commandCardHint;

  /// No description provided for @commandCardExample.
  ///
  /// In ar, this message translates to:
  /// **'مثال: خليها لون واحد / عطّل الشبلونة رقم ٢ / رجّع آخر خطوة'**
  String get commandCardExample;

  /// No description provided for @commandRun.
  ///
  /// In ar, this message translates to:
  /// **'تنفيذ'**
  String get commandRun;

  /// No description provided for @commandApplied.
  ///
  /// In ar, this message translates to:
  /// **'تم تنفيذ الأمر'**
  String get commandApplied;

  /// No description provided for @commandNoMatch.
  ///
  /// In ar, this message translates to:
  /// **'ما فهمتش الأمر — جرّب: لون واحد، ٣ ألوان، عطّل الشبلونة رقم ٢، رجّع آخر خطوة'**
  String get commandNoMatch;

  /// No description provided for @commandFailed.
  ///
  /// In ar, this message translates to:
  /// **'الأمر اترفض — شوف التفاصيل فوق'**
  String get commandFailed;

  /// No description provided for @cleanupTitle.
  ///
  /// In ar, this message translates to:
  /// **'تنضيف الشبلونة المحددة'**
  String get cleanupTitle;

  /// No description provided for @cleanupHint.
  ///
  /// In ar, this message translates to:
  /// **'إزالة النقاط والبقع الصغيرة أو تعديل سمك الخطوط. التراجع من بطاقة الأوامر («رجّع آخر خطوة»).'**
  String get cleanupHint;

  /// No description provided for @cleanupDespeckle.
  ///
  /// In ar, this message translates to:
  /// **'إزالة النقاط'**
  String get cleanupDespeckle;

  /// No description provided for @cleanupOpen.
  ///
  /// In ar, this message translates to:
  /// **'فتح (Open)'**
  String get cleanupOpen;

  /// No description provided for @cleanupClose.
  ///
  /// In ar, this message translates to:
  /// **'غلق (Close)'**
  String get cleanupClose;

  /// No description provided for @cleanupErode.
  ///
  /// In ar, this message translates to:
  /// **'تصغير (Erode)'**
  String get cleanupErode;

  /// No description provided for @cleanupDilate.
  ///
  /// In ar, this message translates to:
  /// **'تكبير (Dilate)'**
  String get cleanupDilate;

  /// No description provided for @cleanupSizeMm.
  ///
  /// In ar, this message translates to:
  /// **'المقاس بالمليمتر'**
  String get cleanupSizeMm;

  /// No description provided for @cleanupApply.
  ///
  /// In ar, this message translates to:
  /// **'تطبيق على الشبلونة'**
  String get cleanupApply;

  /// No description provided for @cleanupDone.
  ///
  /// In ar, this message translates to:
  /// **'تم التنضيف'**
  String get cleanupDone;

  /// No description provided for @bgRemoveLabel.
  ///
  /// In ar, this message translates to:
  /// **'عزل الخلفية'**
  String get bgRemoveLabel;

  /// No description provided for @selectionToggle.
  ///
  /// In ar, this message translates to:
  /// **'تحديد المنطقة'**
  String get selectionToggle;

  /// No description provided for @selectionClickTool.
  ///
  /// In ar, this message translates to:
  /// **'لمسة'**
  String get selectionClickTool;

  /// No description provided for @selectionRectTool.
  ///
  /// In ar, this message translates to:
  /// **'مستطيل'**
  String get selectionRectTool;

  /// No description provided for @clearSelection.
  ///
  /// In ar, this message translates to:
  /// **'مسح التحديد'**
  String get clearSelection;

  /// No description provided for @smartBgLabel.
  ///
  /// In ar, this message translates to:
  /// **'خلفية ذكية (قصّ الشخصية)'**
  String get smartBgLabel;

  /// No description provided for @smartBgHint.
  ///
  /// In ar, this message translates to:
  /// **'يعزل الشخصية من أي خلفية — الأفضل للصور المزدحمة والدخانية'**
  String get smartBgHint;

  /// No description provided for @bgRemoveHint.
  ///
  /// In ar, this message translates to:
  /// **'الخلفية المتصلة بالحواف تُحذف وتُترك الرسمة فقط.'**
  String get bgRemoveHint;

  /// No description provided for @bgToleranceLabel.
  ///
  /// In ar, this message translates to:
  /// **'سماحية الخلفية'**
  String get bgToleranceLabel;

  /// No description provided for @exportTargetWidthLabel.
  ///
  /// In ar, this message translates to:
  /// **'عرض الحبر الفعلي (مم)'**
  String get exportTargetWidthLabel;

  /// No description provided for @targetAxisWidth.
  ///
  /// In ar, this message translates to:
  /// **'العرض'**
  String get targetAxisWidth;

  /// No description provided for @targetAxisHeight.
  ///
  /// In ar, this message translates to:
  /// **'الطول'**
  String get targetAxisHeight;

  /// No description provided for @exportTargetHeightLabel.
  ///
  /// In ar, this message translates to:
  /// **'طول الحبر الفعلي (مم)'**
  String get exportTargetHeightLabel;

  /// No description provided for @exportTargetTooBig.
  ///
  /// In ar, this message translates to:
  /// **'المقاس المستهدف أكبر من منطقة الطباعة — كبر الشيت أو صغر المقاس.'**
  String get exportTargetTooBig;

  /// No description provided for @effectiveDpiLabel.
  ///
  /// In ar, this message translates to:
  /// **'الدقة الفعالة'**
  String get effectiveDpiLabel;

  /// No description provided for @effectiveDpiOk.
  ///
  /// In ar, this message translates to:
  /// **'سليمة'**
  String get effectiveDpiOk;

  /// No description provided for @effectiveDpiWarning.
  ///
  /// In ar, this message translates to:
  /// **'متوسطة — حواف طرية، تابع على مسؤوليتك'**
  String get effectiveDpiWarning;

  /// No description provided for @effectiveDpiCritical.
  ///
  /// In ar, this message translates to:
  /// **'منخفضة جداً — التفاصيل ستضيع'**
  String get effectiveDpiCritical;

  /// No description provided for @exportTargetInvalid.
  ///
  /// In ar, this message translates to:
  /// **'أدخل قيمة بين 1 و2000 مم.'**
  String get exportTargetInvalid;

  /// No description provided for @exportUseTargetSize.
  ///
  /// In ar, this message translates to:
  /// **'مقاس مستهدف محدد للرسم'**
  String get exportUseTargetSize;

  /// No description provided for @exportUseTargetSizeHint.
  ///
  /// In ar, this message translates to:
  /// **'الرسم يُكبَّر أو يُصغَّر موحّداً ليصيب المقاس المستهدف (عرضاً أو طولاً) بالضبط.'**
  String get exportUseTargetSizeHint;

  /// No description provided for @brushToggle.
  ///
  /// In ar, this message translates to:
  /// **'الفرشاة'**
  String get brushToggle;

  /// No description provided for @brushPaint.
  ///
  /// In ar, this message translates to:
  /// **'رسم'**
  String get brushPaint;

  /// No description provided for @brushErase.
  ///
  /// In ar, this message translates to:
  /// **'ممحاة'**
  String get brushErase;

  /// No description provided for @undoStroke.
  ///
  /// In ar, this message translates to:
  /// **'تراجع عن آخر ضربة'**
  String get undoStroke;

  /// No description provided for @redoStroke.
  ///
  /// In ar, this message translates to:
  /// **'إعادة الضربة'**
  String get redoStroke;

  /// No description provided for @dismiss.
  ///
  /// In ar, this message translates to:
  /// **'إغلاق'**
  String get dismiss;
}

class _V2LocalizationsDelegate extends LocalizationsDelegate<V2Localizations> {
  const _V2LocalizationsDelegate();

  @override
  Future<V2Localizations> load(Locale locale) {
    return SynchronousFuture<V2Localizations>(lookupV2Localizations(locale));
  }

  @override
  bool isSupported(Locale locale) =>
      <String>['ar', 'en'].contains(locale.languageCode);

  @override
  bool shouldReload(_V2LocalizationsDelegate old) => false;
}

V2Localizations lookupV2Localizations(Locale locale) {
  // Lookup logic when only language code is specified.
  switch (locale.languageCode) {
    case 'ar':
      return V2LocalizationsAr();
    case 'en':
      return V2LocalizationsEn();
  }

  throw FlutterError(
      'V2Localizations.delegate failed to load unsupported locale "$locale". This is likely '
      'an issue with the localizations generation tool. Please file an issue '
      'on GitHub with a reproducible sample app and the gen-l10n configuration '
      'that was used.');
}
