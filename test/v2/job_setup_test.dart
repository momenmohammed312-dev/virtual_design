import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:virtual_design/v2/features/job_setup/application/job_setup_notifier.dart';
import 'package:virtual_design/v2/features/job_setup/domain/job_setup.dart';

void main() {
  group('JobSetup geometry', () {
    test('A3 at 300 DPI matches the exact M1 pixel size', () {
      const setup = JobSetup();
      expect(setup.outputWidthPx, 3508);
      expect(setup.outputHeightPx, 4961);
    });

    test('A4 at 600 DPI rounds once at the boundary', () {
      const setup = JobSetup(paper: PaperPreset.a4, dpi: 600);
      expect(setup.outputWidthPx, 4961);
      expect(setup.outputHeightPx, 7016);
    });

    test('shop presets expose their exact millimetre size', () {
      expect(const JobSetup(paper: PaperPreset.cm25x35).sheetWidthMm, 250);
      expect(const JobSetup(paper: PaperPreset.cm25x35).sheetHeightMm, 350);
      expect(const JobSetup(paper: PaperPreset.cm35x50).sheetWidthMm, 350);
      expect(const JobSetup(paper: PaperPreset.cm50x70).sheetWidthMm, 500);
      expect(const JobSetup(paper: PaperPreset.cm60x90).sheetHeightMm, 900);
      expect(const JobSetup(paper: PaperPreset.cm70x100).sheetWidthMm, 700);
      expect(const JobSetup(paper: PaperPreset.cm100x140).sheetHeightMm, 1400);
      expect(const JobSetup(paper: PaperPreset.sra3).sheetWidthMm, 320);
      expect(const JobSetup(paper: PaperPreset.sra3).sheetHeightMm, 450);
    });

    test('custom sheet size drives the pixel geometry', () {
      const setup = JobSetup(
        paper: PaperPreset.custom,
        customWidthMm: 120,
        customHeightMm: 180,
      );
      expect(setup.sheetWidthMm, 120);
      expect(setup.sheetHeightMm, 180);
      expect(setup.outputWidthPx, 1417);
      expect(setup.outputHeightPx, 2126);
      expect(setup.designWidthMm, 100);
      expect(setup.designHeightMm, 160);
    });

    test('margin is removed from both sides of the design area', () {
      const setup = JobSetup(paper: PaperPreset.a3, marginMm: 10);
      expect(setup.designWidthMm, closeTo(277, 1e-9));
      expect(setup.designHeightMm, closeTo(400, 1e-9));
    });

    test('a margin larger than the sheet collapses the design area to zero',
        () {
      const setup = JobSetup(paper: PaperPreset.a4, marginMm: 200);
      expect(setup.designWidthMm, 0);
      expect(setup.designHeightMm, 0);
    });

    test('copyWith keeps unrelated fields and supports equality', () {
      const base = JobSetup();
      final updated = base.copyWith(
        paper: PaperPreset.a3Plus,
        registrationMarks: false,
      );
      expect(updated.paper, PaperPreset.a3Plus);
      expect(updated.registrationMarks, isFalse);
      expect(updated.dpi, base.dpi);
      expect(updated, isNot(base));
      expect(updated, updated.copyWith());
    });
  });

  group('JobSetupNotifier', () {
    late ProviderContainer container;

    setUp(() {
      container = ProviderContainer();
      addTearDown(container.dispose);
    });

    test('starts with the A3 press template', () {
      expect(container.read(jobSetupProvider), const JobSetup());
    });

    test('updates each field through the notifier', () {
      final notifier = container.read(jobSetupProvider.notifier);
      notifier.setJobName('مطعم النيل');
      notifier.setPaper(PaperPreset.a4);
      notifier.setDpi(600);
      notifier.setMarginMm(12.5);
      notifier.setRegistrationMarks(false);
      notifier.setPolarity(FilmPolarity.negative);

      final setup = container.read(jobSetupProvider);
      expect(setup.jobName, 'مطعم النيل');
      expect(setup.paper, PaperPreset.a4);
      expect(setup.dpi, 600);
      expect(setup.marginMm, 12.5);
      expect(setup.registrationMarks, isFalse);
      expect(setup.polarity, FilmPolarity.negative);
    });

    test('clamps the margin to the supported range', () {
      final notifier = container.read(jobSetupProvider.notifier);
      notifier.setMarginMm(99);
      expect(container.read(jobSetupProvider).marginMm, 30);
      notifier.setMarginMm(-4);
      expect(container.read(jobSetupProvider).marginMm, 0);
    });

    test('ignores a non-positive DPI', () {
      final notifier = container.read(jobSetupProvider.notifier);
      notifier.setDpi(0);
      expect(container.read(jobSetupProvider).dpi, 300);
    });

    test('accepts a valid custom size and switches the preset to custom', () {
      final notifier = container.read(jobSetupProvider.notifier);
      notifier.setCustomWidthMm(120);
      notifier.setCustomHeightMm(180);

      final setup = container.read(jobSetupProvider);
      expect(setup.paper, PaperPreset.custom);
      expect(setup.isCustomSize, isTrue);
      expect(setup.sheetWidthMm, 120);
      expect(setup.sheetHeightMm, 180);
    });

    test('ignores custom sizes outside the supported range', () {
      final notifier = container.read(jobSetupProvider.notifier);
      notifier.setCustomWidthMm(50);
      notifier.setCustomHeightMm(2500);
      notifier.setCustomWidthMm(double.nan);

      final setup = container.read(jobSetupProvider);
      expect(setup.customWidthMm, 500);
      expect(setup.customHeightMm, 700);
      expect(setup.paper, PaperPreset.a3);
    });

    test('keeps custom dimensions when switching between presets', () {
      final notifier = container.read(jobSetupProvider.notifier);
      notifier.setCustomWidthMm(300);
      notifier.setCustomHeightMm(400);
      notifier.setPaper(PaperPreset.a4);
      notifier.setPaper(PaperPreset.custom);

      final setup = container.read(jobSetupProvider);
      expect(setup.customWidthMm, 300);
      expect(setup.customHeightMm, 400);
      expect(setup.sheetWidthMm, 300);
    });

    test('linked width scales the height with the same ratio', () {
      final notifier = container.read(jobSetupProvider.notifier);
      notifier.setCustomWidthMm(500);
      notifier.setCustomHeightMm(700);
      notifier.setCustomAspectLocked(true);
      notifier.setCustomWidthMm(250);

      final setup = container.read(jobSetupProvider);
      expect(setup.customWidthMm, 250);
      expect(setup.customHeightMm, closeTo(350, 1e-9));
      expect(setup.paper, PaperPreset.custom);
    });

    test('linked height scales the width with the same ratio', () {
      final notifier = container.read(jobSetupProvider.notifier);
      notifier.setCustomWidthMm(500);
      notifier.setCustomHeightMm(700);
      notifier.setCustomAspectLocked(true);
      notifier.setCustomHeightMm(1400);

      final setup = container.read(jobSetupProvider);
      expect(setup.customWidthMm, closeTo(1000, 1e-9));
      expect(setup.customHeightMm, 1400);
    });

    test('linked dimensions clamp the dependent side to the sheet range', () {
      final notifier = container.read(jobSetupProvider.notifier);
      notifier.setCustomWidthMm(500);
      notifier.setCustomHeightMm(700);
      notifier.setCustomAspectLocked(true);
      notifier.setCustomWidthMm(2000);

      final setup = container.read(jobSetupProvider);
      expect(setup.customWidthMm, 2000);
      expect(setup.customHeightMm, JobSetup.maxSheetMm);
    });

    test('unlocking the ratio lets each dimension change independently', () {
      final notifier = container.read(jobSetupProvider.notifier);
      notifier.setCustomWidthMm(500);
      notifier.setCustomHeightMm(700);
      notifier.setCustomAspectLocked(true);
      notifier.setCustomAspectLocked(false);
      notifier.setCustomWidthMm(300);

      final setup = container.read(jobSetupProvider);
      expect(setup.customWidthMm, 300);
      expect(setup.customHeightMm, 700);
    });

    test('ignores an out-of-range value while the ratio is locked', () {
      final notifier = container.read(jobSetupProvider.notifier);
      notifier.setCustomWidthMm(500);
      notifier.setCustomHeightMm(700);
      notifier.setCustomAspectLocked(true);
      notifier.setCustomWidthMm(50);

      final setup = container.read(jobSetupProvider);
      expect(setup.customWidthMm, 500);
      expect(setup.customHeightMm, 700);
    });

    test('the ratio lock survives preset changes', () {
      final notifier = container.read(jobSetupProvider.notifier);
      notifier.setCustomAspectLocked(true);
      notifier.setPaper(PaperPreset.a4);
      notifier.setPaper(PaperPreset.custom);
      notifier.setCustomHeightMm(1400);

      final setup = container.read(jobSetupProvider);
      expect(setup.customAspectLocked, isTrue);
      expect(setup.customWidthMm, closeTo(1000, 1e-9));
    });
  });
}
