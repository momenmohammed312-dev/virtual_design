# vd-deleg MCP Bridge

سيرفر MCP محلي (stdio، Python stdlib فقط) بيشاركه وكيلا VD: المعماري/المراجِع
(Antigravity) والمنفِّذ (OpenCode). مصدر الحقيقة يفضل ملفات
`VD/delegation/DELEG-FEAT-*.md` + Git — السيرفر بيقرأ ويكتب عليها فقط
تحت قفل ملف، وبيفرض آلة الحالة بين الأدوار.

## الأدوات

| الأداة | الوصف |
|---|---|
| `deleg_list` | كل العقود + الحالة + مين عليه الدور |
| `deleg_read` | عقد كامل (محتوى + حالة + next actor) |
| `deleg_set_status` | انتقال حالة متحقق منه بالدور (شوف الآلة تحت) |
| `deleg_append` | سطر سجل مؤرخ في نهاية العقد (أدلة تنفيذ / ملاحظات مراجعة) |
| `deleg_next` | مين عليه الدور دلوقتي وإيه الخطوة الجاية |

## آلة الحالة (لا انتقالات غير دي)

```
draft --owner--> approved --implementer--> implementing
implementing --implementer--> implemented
implemented --reviewer--> reviewing
reviewing --reviewer--> changes-requested --> implementing (تكرار)
reviewing --reviewer--> review-approved --owner--> merged
```

## التسجيل

**OpenCode** (`~/.config/opencode/opencode.json`، قسم `mcp`):

```json
"vd-deleg": {
  "type": "local",
  "command": ["python", "G:/Designs/design app/virtual_design/tool/vd_deleg_mcp/server.py"],
  "enabled": true
}
```

**Antigravity** (`~/.gemini/config/mcp_config.json`، قسم `mcpServers` —
أو من الواجهة: Manage MCP Servers ← View raw config):

```json
"vd-deleg": {
  "command": "python",
  "args": ["G:\\Designs\\design app\\virtual_design\\tool\\vd_deleg_mcp\\server.py"]
}
```

السيرفر بيلاقي جذر الريبو من مكانه (`tool/vd_deleg_mcp/../../`) أو من متغير
البيئة `VD_REPO_ROOT`.

## الاختبار

```powershell
python tool/vd_deleg_mcp/test_server.py
```

بيشغّل السيرفر الحقيقي على stdio ضد ريبو مؤقت وبيختبر: initialize،
tools/list، رفض دور خاطئ، تخطي حالة، انتقالات سليمة، append، وnext.

## حدود صريحة

- الـ MCP قناة تواصل منظمة، لكنه **لا يوقظ** الوكيل الآخر: كل دور محتاج
  trigger (رسالة المالك للوكيل المعني).
- لا قاعدة بيانات: كل كتابة بتعدّل ملفات الريبو مباشرة (قابلة للمراجعة بـ git diff).
