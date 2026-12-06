# VD — Virtual Design Project Operating System

> مجلد `VD/` هو **مركز تشغيل المشروع** (Project OS) على نمط `MADAR` في مشروع POS.
> لا يحتوي كوداً؛ يحتوي القواعد، الخطط، القوالب، وسجلات القرار التي تجعل عمل الوكلاء قابلاً للمراجعة.

---

## 1. لماذا هذا المجلد؟

المشروع يُبنى بواسطة أكثر من وكيل/موديل (OpenCode, Antigravity, Claude, Codex, Gemini). بدون نظام تشغيل موحّد:
- تتكرر نفس الأخطاء.
- تُفتح ميزات قبل إغلاق المرحلة.
- تُكتب ادعاءات نجاح بلا دليل.
- تختلط قرارات v1 (GetX/Python) بقرارات v2 (Riverpod/C++).

`VD/` يمنع ذلك عبر **SOPs إلزامية + قوالب + Integration Lock + Definition of Done**.

---

## 2. المحتويات

| المسار | الوظيفة |
|---|---|
| `INTEGRATION_LOCK.md` | الفروع، ملكية الدمج، وممنوعات الكتابة المباشرة. |
| `PLAN-M1-screen-printing.md` | خطة M1 التفصيلية ومعايير القبول وبوابة M1. |
| `SOP/SOP-01-task-intake-triage.md` | استقبال الطلب وتصنيفه وتحويله إلى Issue. |
| `SOP/SOP-02-bug-investigation.md` | التحقيق في الأعطال وإثبات السبب الجذري. |
| `SOP/SOP-03-native-core-change.md` | أي تعديل في C++ / C ABI / ffigen. |
| `issues/_template-bug.md` | قالب بلاغ عطل. |
| `issues/_template-feature.md` | قالب طلب ميزة/تعديل. |
| `delegation/README.md` | نظام التفويض متعدد الوكلاء. |
| `delegation/_template-delegated-feature.md` | قالب ميزة مفوّضة. |
| `policies/issue-lifecycle-priorities.md` | تعريف P0–P3 ودورة حياة البلاغ. |

---

## 3. دورة العمل المختصرة

```text
طلب
  ↓ SOP-01 (تصنيف + أولوية + أسئلة)
ملف Issue من القالب المناسب
  ↓ خطة صغيرة + موافقة عند الحاجة
تنفيذ (فرع feat/* أو fix/* أو core/*)
  ↓ SOP-02 للعطل / SOP-03 لتعديل النواة
اختبارات + بناء + قياس
  ↓ تحديث PROGRESS.md + CHANGELOG.md
مراجعة Diff + دمج
```

---

## 4. قواعد التسمية

- بلاغ عطل: `VD/issues/BUG-<رقم>-<slug>.md` — مثال: `BUG-001-mask-polarity-flip-before-export.md`.
- ميزة: `VD/issues/FEAT-<رقم>-<slug>.md`.
- تفويض: `VD/delegation/DELEG-FEAT-<رقم>-<slug>.md`.
- رقم تسلسلي واحد لكل نوع، لا يُعاد استخدامه.

---

## 5. العلاقة بـ `.agents/skills/`

- `VD/` = **القواعد والعمليات** (ماذا نفعل ومتى).
- `.agents/skills/` = **تعليمات تنفيذية قصيرة** تُحمّل عند الحاجة (كيف ننفذ داخل المجال).
- السكيلز العامة (Flutter/C++/OpenCV/RTL) تُثبّت عالمياً عبر `npx skills add -g`، وليست داخل المشروع.

---

## 6. قاعدة ذهبية

> **لا يوجد "شغال" بدون دليل. ولا يوجد "خلصنا" بدون تحديث `PROGRESS.md`.**

أي ملف في `VD/` يمكن تعديله، لكن تغيير **قرار مقفول** يتطلب موافقة صاحب المشروع وذكر السبب في `CHANGELOG.md`.
