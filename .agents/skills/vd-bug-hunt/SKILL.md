---
name: vd-bug-hunt
description: Runs Virtual Design's bug investigation protocol: evidence first, layer isolation (UI/Dart/FFI/C++/PDF), minimal reproduction, root cause, one regression test, and proof-based closure. Use when a bug, crash, wrong film, polarity issue, PDF size error, performance regression, or RTL defect is reported.
---

# VD Bug Hunt — Evidence → Root Cause → Regression

## اقرأ أولاً
- `VD/SOP/SOP-02-bug-investigation.md`
- `VD/policies/issue-lifecycle-priorities.md`
- `AGENTS.md` (الأقسام 7 و9 و10)

## الخطوات

1. **صنّف**: P0 إن كان فيلماً/قطبية/بيانات/انهيار تصدير. أوقف الميزات.
2. **اجمع الأدلة**: خطوات، ملف إدخال مصغر، Screenshot/Log، `PPStatus`، commit.
3. **اعزل الطبقة**:
   - هل يظهر في `prepress_cli` بدون Flutter؟ → C++/خوارزمية.
   - لا؟ → FFI/Dart/UI.
4. **أعد إنتاج مصغراً**: 64×64، لونان، استدعاء ABI مباشر، اختبار وحدة.
5. **أثبت الجذر**: `file:line` + لماذا + لماذا لم يمسكه اختبار.
6. **أصلح مرة واحدة** + أضف اختبار انحدار يفشل قبل وينجح بعد.
7. **تحقق**: analyze + test + build + selftest + PDF/القطبية إن انطبق.
8. **أغلق**: وثّق المخرج، `PROGRESS/CHANGELOG` إن لزم.

## قواعد صارمة

- لا إصلاح قبل إعادة إنتاج.
- لا "اختبرته وشغال" بدون مخرج.
- لا تخلط أكثر من عطل في نفس الـ commit.
- لا تخفِ الخطأ بـ try/catch أو `if` على المظهر.
- أي عطل قطبية/PDF = اختبار بصري + برمجي على فيلم 1-bit.
- لا بيانات عميل حقيقية في الاختبارات.

## مخرجات التحقيق

```text
BUG: <رقم> — <عنوان>
الطبقة: UI / Dart / FFI / C++ / PDF / Build
إعادة الإنتاج: <أمر/خطوات>
السبب الجذري: <file:line + لماذا>
الإصلاح: <ماذا تغير>
اختبار الانحدار: <ملف + أمر + مخرج>
التحقق: analyze/test/native/pdf
الدرس المستفاد: <سطر>
```
