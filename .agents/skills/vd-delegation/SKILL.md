---
name: vd-delegation
description: Coordinates multi-agent delegation for Virtual Design using the VD/delegation contract: architect hand-off, implementer evidence, independent reviewer, and owner merge gate. Use when splitting a complex feature or P0 fix across models/agents, writing a DELEG-FEAT brief, or reviewing delegated work.
---

# VD Delegation — Architect → Implementer → Reviewer

## اقرأ أولاً
- `VD/delegation/README.md`
- `VD/delegation/_template-delegated-feature.md`
- `VD/INTEGRATION_LOCK.md`
- `AGENTS.md`

## الأدوار

| الدور | يفعل | لا يفعل |
|---|---|---|
| Architect | يحلل، يكتب عقد التنفيذ، يحدد الملفات المسموحة/الممنوعة. | لا ينفّذ ولا يراجع نفسه. |
| Implementer | ينفّذ العقد + الاختبارات + الأدلة. | لا يغيّر الـ ABI/القطبية بلا نص صريح. |
| Reviewer | يراجع الـ Diff فقط + يشغّل البوابات. | لا يصلح الكود بنفسه (يعيده للمنفّذ). |
| Owner | يعتمد العقد ويدمج. | لا يتجاوز البوابات. |

## القواعد

1. عقد واحد = ميزة واحدة.
2. كل brief يحدد الملفات المسموح تعديلها والممنوعة.
3. كل ادعاء نجاح يحتاج مخرج أمر أو ملف/لقطة.
4. المنفّذ لا يراجع عمله.
5. لا دمج بدون `PROGRESS.md` + `CHANGELOG.md`.
6. عند استحالة العقد: توقف وأعد التفاوض، لا تلتزم الصمت.
7. سجّل أسماء/إصدارات الموديلات.

## التسمية

```text
VD/delegation/DELEG-FEAT-<رقم>-<slug>.md
```

## عند المراجعة

- افحص الـ Diff فقط؛ لا تُعد كتابة المشروع.
- شغّل `vd-qa-gates`.
- أعطِ قراراً واحداً: APPROVED / APPROVED WITH NOTES / CHANGES REQUIRED.
- إن كان `CHANGES REQUIRED`: اذكر السبب والملف والسطر، لا رأياً عاماً.
