import 'package:flutter_riverpod/flutter_riverpod.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:virtual_design/v2/features/export/application/export_notifier.dart';
import 'package:virtual_design/v2/features/export/application/export_repository.dart';
import 'package:virtual_design/v2/features/export/domain/export_film.dart';
import 'package:virtual_design/v2/features/job_setup/application/job_setup_notifier.dart';
import 'package:virtual_design/v2/features/job_setup/domain/job_setup.dart';

final class _FakeExportRepository implements FilmExportRepository {
  ExportRequest? lastRequest;
  Object? failure;
  int cancelCalls = 0;

  @override
  Future<void> exportPdf(
    ExportRequest request, {
    void Function(ExportProgress progress)? onProgress,
  }) async {
    lastRequest = request;
    onProgress?.call(
      const ExportProgress(jobId: 1, progress: 0.5, stage: 7),
    );
    onProgress?.call(
      const ExportProgress(jobId: 1, progress: 1.0, stage: 2),
    );
    final error = failure;
    if (error != null) {
      throw error;
    }
  }

  @override
  void cancelExport() {
    cancelCalls++;
  }
}

void main() {
  group('ExportNotifier', () {
    late _FakeExportRepository fake;
    late ProviderContainer container;

    setUp(() {
      fake = _FakeExportRepository();
      container = ProviderContainer(
        overrides: [
          exportFilmRepositoryProvider.overrideWithValue(fake),
        ],
      );
      addTearDown(container.dispose);
    });

    ExportNotifier notifier() => container.read(exportProvider.notifier);

    test('builds the request from the default press template', () async {
      await notifier().exportTo(r'C:\films\azma_films.pdf');

      final request = fake.lastRequest;
      expect(request, isNotNull);
      expect(request!.pageWidthMm, 297); // A3 default paper.
      expect(request.pageHeightMm, 420);
      expect(request.dpi, 300);
      expect(request.marginMm, 10);
      expect(request.registrationMarks, isTrue);
      expect(request.polarity, FilmPolarity.positive);
      expect(request.placement, ExportPlacement.fit);
      expect(request.sourceDpi, isNull);
      expect(request.jobId, '');

      final state = container.read(exportProvider);
      expect(state.busy, isFalse);
      expect(state.resultPath, r'C:\films\azma_films.pdf');
      expect(state.progress, 1.0);
    });

    test('applies step-3 overrides over the template', () async {
      container.read(jobSetupProvider.notifier)
        ..setPaper(PaperPreset.a4)
        ..setJobName('AZMA Girl')
        ..setPolarity(FilmPolarity.negative);
      notifier()
        ..setPlacement(ExportPlacement.actualSize)
        ..setSourceDpi(600)
        ..setRegistrationMarks(false);

      await notifier().exportTo(r'C:\films\a4.pdf');

      final request = fake.lastRequest!;
      expect(request.pageWidthMm, 210);
      expect(request.pageHeightMm, 297);
      expect(request.jobId, 'AZMA Girl');
      expect(request.polarity, FilmPolarity.negative);
      expect(request.registrationMarks, isFalse);
      expect(request.placement, ExportPlacement.actualSize);
      expect(request.sourceDpi, 600);
    });

    test('target width flows into the request only when enabled', () async {
      notifier().setTargetWidthMm(74);
      await notifier().exportTo('x.pdf');
      expect(fake.lastRequest!.targetWidthMm, isNull);

      notifier().setTargetWidthEnabled(true);
      await notifier().exportTo('y.pdf');
      expect(fake.lastRequest!.targetWidthMm, 74);

      notifier().setTargetWidthMm(-5);
      expect(container.read(exportProvider).targetWidthMm, 74);
    });

    test('followTemplate drops the polarity and marks overrides', () {
      container.read(jobSetupProvider.notifier)
        ..setPolarity(FilmPolarity.negative)
        ..setRegistrationMarks(false);
      notifier()
        ..setPolarity(FilmPolarity.positive)
        ..setRegistrationMarks(true);

      expect(
        notifier().buildRequest('x.pdf').polarity,
        FilmPolarity.positive,
      );
      expect(notifier().buildRequest('x.pdf').registrationMarks, isTrue);

      notifier().followTemplate();

      expect(
        notifier().buildRequest('x.pdf').polarity,
        FilmPolarity.negative,
      );
      expect(notifier().buildRequest('x.pdf').registrationMarks, isFalse);
    });

    test('ignores an out-of-range source DPI', () {
      notifier().setSourceDpi(10);
      expect(container.read(exportProvider).sourceDpi, 300);
      notifier().setSourceDpi(1201);
      expect(container.read(exportProvider).sourceDpi, 300);
      notifier().setSourceDpi(600);
      expect(container.read(exportProvider).sourceDpi, 600);
    });

    test('keeps settings and clears the run after cancellation', () async {
      fake.failure = const ExportCancelled();
      notifier().setPlacement(ExportPlacement.actualSize);

      await notifier().exportTo('x.pdf');

      final state = container.read(exportProvider);
      expect(state.busy, isFalse);
      expect(state.error, isNull);
      expect(state.placement, ExportPlacement.actualSize);
      expect(state.resultPath, isNull);
    });

    test('surfaces a classified failure with its details', () async {
      fake.failure = const ExportFailure(
        'pp_project_export_pdf: no enabled plates',
        code: ExportFailureCode.invalidArgument,
      );

      await notifier().exportTo('x.pdf');

      final state = container.read(exportProvider);
      expect(state.busy, isFalse);
      expect(state.error, contains('no enabled plates'));
      expect(state.errorCode, ExportFailureCode.invalidArgument);
      expect(state.resultPath, isNull);
    });

    test('cancel delegates to the repository while busy', () async {
      final pending = notifier().exportTo('x.pdf');
      expect(container.read(exportProvider).busy, isTrue);

      notifier().cancel();
      await pending;

      expect(fake.cancelCalls, 1);
      expect(container.read(exportProvider).cancelling, isFalse);
      expect(container.read(exportProvider).resultPath, 'x.pdf');
    });
  });

  group('suggestedExportFileName', () {
    test('uses the sanitized job name', () {
      expect(
        suggestedExportFileName(jobName: 'a/b:c*d'),
        'a_b_c_d_films.pdf',
      );
    });

    test('falls back to the artwork stem, then to films', () {
      expect(
        suggestedExportFileName(
          jobName: '  ',
          sourcePath: r'C:\art\my design.png',
        ),
        'my design_films.pdf',
      );
      expect(suggestedExportFileName(jobName: ''), 'films_films.pdf');
    });
  });
}
