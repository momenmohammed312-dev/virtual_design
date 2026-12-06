---
name: vd-qa-gates
description: Runs Virtual Design's pre-commit and pre-merge quality gates: analyze, tests, native build, ABI selftest, mask polarity/PDF checks, forbidden Python/HTTP/Process greps, and honest evidence reporting. Use before any commit, merge, release, or claim that M1 works.
---

# VD QA Gates — No Evidence, No Merge

## أوامر البوابات

```powershell
flutter analyze
flutter test
powershell -ExecutionPolicy Bypass -File tool/build_native.ps1
native\prepress_core\build\bin\Release\prepress_cli.exe --selftest
```

عند مسّ PDF/القطبية:
- افتح الفيلم الناتج وتحقق من 1-bit + المقاس + `Ink=0` في PDF.
- شغّل اختبار القطبية الداخلي (`Ink=255`).

عند مسّ الأداء:
- شغّل `prepress_bench` على الجهاز المرجعي، وسجّل الرقم في `PROGRESS.md`.

## فحوصات ثابتة (Static Greps)

```powershell
# ممنوع في مسار المنتج
Select-String -Path lib\**\*.dart -Pattern 'Process\.(start|run)|http://192\.168|localhost:8000'
# ممنوع قلب القناع خارج PDF writer
Select-String -Path native\prepress_core\src -Pattern 'bitwise_not|255\s*-'
```

> أي نتيجة يجب تفسيرها: إما إزالة أو توثيق استثناء مبرر.

## قائمة ما قبل الدمج

- [ ] `flutter analyze` نظيف.
- [ ] `flutter test` ينجح.
- [ ] بناء النواة + selftest ينجحان.
- [ ] لا Python/HTTP/Process في مسار المنتج.
- [ ] لا اعتمادية GPL.
- [ ] لا أسرار/بيانات عميل.
- [ ] اختبار انحدار مضاف لأي إصلاح.
- [ ] اختبار قطبية/PDF إن انطبق.
- [ ] Git نظيف من `venv` و`python/output_*` و`native/.../build`.
- [ ] `PROGRESS.md` و`CHANGELOG.md` محدّثان.

## طريقة الإبلاغ

```text
Gate: <اسم البوابة>
Command: <الأمر>
Result: PASS/FAIL
Evidence: <مخرج مختصر أو وصف دقيق>
Notes: <استثناءات مبررة فقط>
```

**ممنوع:** "تم الاختبار بنجاح" بدون مخرج. **ممنوع:** تجاهل فشل اختبار لأنه "قديم".
