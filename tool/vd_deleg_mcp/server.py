#!/usr/bin/env python3
"""VD Delegation MCP bridge (local, stdio, stdlib-only).

Shared blackboard for the two VD agents (Architect/Reviewer <-> Implementer):
both OpenCode and Antigravity connect to this one server and read/write the
delegation contracts in VD/delegation/DELEG-FEAT-*.md through validated
tools instead of free-form file edits.

Source of truth stays the repo files + git history; this server only reads
and updates those files under a lock, and enforces the status machine:

    draft --owner--> approved --implementer--> implementing
    implementing --implementer--> implemented
    implemented --reviewer--> reviewing
    reviewing --reviewer--> changes-requested --> implementing ...
    reviewing --reviewer--> review-approved --owner--> merged

Repo root: $VD_REPO_ROOT or parents[2] of this file (tool/vd_deleg_mcp/../../).
"""

import json
import os
import re
import sys
import time
from contextlib import contextmanager
from datetime import datetime, timezone
from pathlib import Path

SERVER_NAME = "vd-deleg"
SERVER_VERSION = "0.1.0"
PROTOCOL_VERSIONS = ("2024-11-05", "2025-03-26")

REPO_ROOT = Path(
    os.environ.get("VD_REPO_ROOT") or Path(__file__).resolve().parents[2]
)
DELEG_DIR = REPO_ROOT / "VD" / "delegation"
LOCK_PATH = DELEG_DIR / ".vd_deleg.lock"

# status -> (next actor, next action hint)
NEXT_ACTION = {
    "draft": ("owner", "اعتماد العقد في القسم 3.4"),
    "approved": ("implementer", "بدء التنفيذ على فرع feat/*"),
    "implementing": ("implementer", "إكمال التنفيذ وتسجيل الأدلة في القسم 4"),
    "implemented": ("reviewer", "مراجعة الـ diff وتشغيل البوابات"),
    "reviewing": ("reviewer", "إصدار قرار المراجعة في القسم 5"),
    "changes-requested": ("implementer", "تنفيذ ملاحظات المراجعة"),
    "review-approved": ("owner", "دمج الفرع إلى main"),
    "merged": ("owner", "إغلاق التذكرة وتحديث PROGRESS/CHANGELOG"),
}

# (from, to) -> required actor
TRANSITIONS = {
    ("draft", "approved"): "owner",
    ("approved", "implementing"): "implementer",
    ("implementing", "implemented"): "implementer",
    ("implemented", "reviewing"): "reviewer",
    ("reviewing", "changes-requested"): "reviewer",
    ("reviewing", "review-approved"): "reviewer",
    ("changes-requested", "implementing"): "implementer",
    ("review-approved", "merged"): "owner",
}

STATUS_CELL = re.compile(r"\| \*\*الحالة\*\* \| ([^|]+)\|")
STATUS_NOTE = re.compile(r"الحالة الحالية: `([^`]+)`")


class DelegError(Exception):
    pass


def log(*args):
    print("[vd-deleg]", *args, file=sys.stderr, flush=True)


@contextmanager
def file_lock(path: Path):
    path.parent.mkdir(parents=True, exist_ok=True)
    deadline = time.time() + 10.0
    fd = None
    while fd is None:
        try:
            fd = os.open(str(path), os.O_CREAT | os.O_EXCL | os.O_WRONLY)
        except FileExistsError:
            try:
                if time.time() - path.stat().st_mtime > 30:
                    path.unlink(missing_ok=True)
                    continue
            except OSError:
                pass
            if time.time() > deadline:
                raise DelegError(f"deleg lock timeout: {path}")
            time.sleep(0.25)
    try:
        yield
    finally:
        os.close(fd)
        path.unlink(missing_ok=True)


def contract_path(contract_id: str) -> Path:
    name = contract_id.strip()
    if not re.fullmatch(r"DELEG-FEAT-\d+", name):
        raise DelegError(f"invalid contract id: {contract_id!r}")
    matches = sorted(DELEG_DIR.glob(f"{name}-*.md"))
    if not matches:
        raise DelegError(f"contract not found: {name}")
    return matches[0]


def parse_status(text: str) -> str:
    m = STATUS_CELL.search(text)
    if m:
        return m.group(1).strip()
    m = STATUS_NOTE.search(text)
    if m:
        return m.group(1).strip()
    return "unknown"


def parse_title(text: str) -> str:
    for line in text.splitlines():
        line = line.strip()
        if line.startswith("# "):
            return line[2:].strip()
    return ""


def next_info(status: str):
    actor, hint = NEXT_ACTION.get(status, ("owner", "حالة غير معروفة — راجع العقد"))
    return {"next_actor": actor, "next_action": hint}


def tool_deleg_list(_args):
    out = []
    for path in sorted(DELEG_DIR.glob("DELEG-FEAT-*.md")):
        text = path.read_text(encoding="utf-8", errors="replace")
        cid = path.name.split("-")[0] + "-" + path.name.split("-")[1] \
            if path.name.count("-") >= 2 else path.stem
        # DELEG-FEAT-001-slug.md -> id is DELEG-FEAT-001
        m = re.match(r"(DELEG-FEAT-\d+)", path.name)
        cid = m.group(1) if m else path.stem
        status = parse_status(text)
        entry = {"id": cid, "title": parse_title(text), "status": status}
        entry.update(next_info(status))
        out.append(entry)
    return out


def tool_deleg_read(args):
    path = contract_path(args["id"])
    text = path.read_text(encoding="utf-8", errors="replace")
    status = parse_status(text)
    result = {
        "id": re.match(r"(DELEG-FEAT-\d+)", path.name).group(1),
        "file": str(path),
        "status": status,
        "content": text[:60000],
    }
    result.update(next_info(status))
    if len(text) > 60000:
        result["truncated"] = True
    return result


def tool_deleg_set_status(args):
    cid = args["id"]
    new_status = args["status"].strip()
    actor = args["actor"].strip()
    if actor not in ("architect", "implementer", "reviewer", "owner"):
        raise DelegError(f"invalid actor: {actor!r}")
    path = contract_path(cid)
    with file_lock(LOCK_PATH):
        text = path.read_text(encoding="utf-8", errors="replace")
        current = parse_status(text)
        required = TRANSITIONS.get((current, new_status))
        if required is None:
            allowed = [t for (f, t) in TRANSITIONS if f == current]
            raise DelegError(
                f"transition {current} -> {new_status} not allowed; "
                f"allowed next: {allowed or 'none'}"
            )
        if actor != required:
            raise DelegError(
                f"transition {current} -> {new_status} requires actor "
                f"{required!r}, got {actor!r}"
            )
        new_text, n = STATUS_CELL.subn(
            f"| **الحالة** | {new_status} |", text, count=1
        )
        if n == 0:
            new_text, n = STATUS_NOTE.subn(
                f"الحالة الحالية: `{new_status}`", text, count=1
            )
        if n == 0:
            raise DelegError("status cell not found in contract file")
        stamp = datetime.now(timezone.utc).isoformat()
        new_text += f"\n<!-- deleg_log: {stamp} {actor} {current}->{new_status} -->\n"
        path.write_text(new_text, encoding="utf-8")
    result = {"id": cid, "from": current, "status": new_status, "actor": actor}
    result.update(next_info(new_status))
    return result


def tool_deleg_append(args):
    path = contract_path(args["id"])
    actor = args.get("actor", "implementer").strip()
    text = args["text"].strip()
    if not text:
        raise DelegError("empty text")
    with file_lock(LOCK_PATH):
        content = path.read_text(encoding="utf-8", errors="replace")
        stamp = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
        entry = f"\n\n---\n### سجل {actor} — {stamp}\n\n{text}\n"
        path.write_text(content.rstrip() + entry, encoding="utf-8")
    return {"id": args["id"], "appended": True, "actor": actor, "at": stamp}


TOOLS = {
    "deleg_list": (
        "List all VD delegation contracts with status and who acts next.",
        {"type": "object", "properties": {}},
        tool_deleg_list,
    ),
    "deleg_read": (
        "Read one delegation contract (id like DELEG-FEAT-001): status, "
        "next actor, and full markdown content.",
        {
            "type": "object",
            "properties": {"id": {"type": "string"}},
            "required": ["id"],
        },
        tool_deleg_read,
    ),
    "deleg_set_status": (
        "Move a contract through the status machine. Actor must match the "
        "transition: draft->approved (owner), approved->implementing "
        "(implementer), implementing->implemented (implementer), "
        "implemented->reviewing (reviewer), reviewing->changes-requested/"
        "review-approved (reviewer), changes-requested->implementing "
        "(implementer), review-approved->merged (owner).",
        {
            "type": "object",
            "properties": {
                "id": {"type": "string"},
                "status": {"type": "string"},
                "actor": {
                    "type": "string",
                    "enum": ["architect", "implementer", "reviewer", "owner"],
                },
            },
            "required": ["id", "status", "actor"],
        },
        tool_deleg_set_status,
    ),
    "deleg_append": (
        "Append a timestamped log entry (implementation evidence or review "
        "notes) to a contract file.",
        {
            "type": "object",
            "properties": {
                "id": {"type": "string"},
                "actor": {"type": "string"},
                "text": {"type": "string"},
            },
            "required": ["id", "text"],
        },
        tool_deleg_append,
    ),
    "deleg_next": (
        "Who acts next on a contract and what the next action is.",
        {
            "type": "object",
            "properties": {"id": {"type": "string"}},
            "required": ["id"],
        },
        lambda a: {
            "id": a["id"],
            **next_info(parse_status(
                contract_path(a["id"]).read_text(
                    encoding="utf-8", errors="replace"))),
        },
    ),
}


def handle(msg):
    method = msg.get("method", "")
    msg_id = msg.get("id")
    params = msg.get("params") or {}

    def reply(result):
        return {"jsonrpc": "2.0", "id": msg_id, "result": result}

    def error(code, message):
        return {
            "jsonrpc": "2.0",
            "id": msg_id,
            "error": {"code": code, "message": message},
        }

    if method == "initialize":
        requested = params.get("protocolVersion", "")
        version = requested if requested in PROTOCOL_VERSIONS else PROTOCOL_VERSIONS[0]
        return reply({
            "protocolVersion": version,
            "capabilities": {"tools": {}},
            "serverInfo": {"name": SERVER_NAME, "version": SERVER_VERSION},
        })
    if method.startswith("notifications/"):
        return None
    if method == "ping":
        return reply({})
    if method == "tools/list":
        return reply({
            "tools": [
                {"name": name, "description": desc, "inputSchema": schema}
                for name, (desc, schema, _fn) in TOOLS.items()
            ]
        })
    if method == "tools/call":
        name = params.get("name", "")
        args = params.get("arguments") or {}
        entry = TOOLS.get(name)
        if entry is None:
            return error(-32602, f"unknown tool: {name}")
        try:
            result = entry[2](args)
        except DelegError as exc:
            return reply({
                "content": [{"type": "text", "text": f"ERROR: {exc}"}],
                "isError": True,
            })
        except Exception as exc:  # keep the server alive on bad input
            log("tool error", name, exc)
            return error(-32603, f"internal error in {name}: {exc}")
        return reply({
            "content": [
                {"type": "text", "text": json.dumps(result, ensure_ascii=False)}
            ]
        })
    return error(-32601, f"method not found: {method}")


def main():
    # Windows consoles default to cp1252; MCP stdio is UTF-8 JSON-RPC.
    for stream in (sys.stdin, sys.stdout, sys.stderr):
        try:
            stream.reconfigure(encoding="utf-8")
        except Exception:
            pass
    log(f"start repo={REPO_ROOT} deleg_dir={DELEG_DIR}")
    for line in sys.stdin:
        line = line.strip()
        if not line:
            continue
        try:
            msg = json.loads(line)
        except json.JSONDecodeError:
            continue
        resp = handle(msg)
        if resp is not None:
            sys.stdout.write(json.dumps(resp, ensure_ascii=False) + "\n")
            sys.stdout.flush()


if __name__ == "__main__":
    main()
