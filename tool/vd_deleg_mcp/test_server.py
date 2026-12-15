#!/usr/bin/env python3
"""Smoke test for server.py over real stdio JSON-RPC.

Spawns the server against a temp repo with one synthetic contract and
exercises: initialize, tools/list, deleg_list, invalid actor rejection,
valid status transitions, deleg_append, deleg_next.
Run: python tool/vd_deleg_mcp/test_server.py
"""

import json
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
SERVER = HERE / "server.py"

failures = 0


def check(cond, label):
    global failures
    print(("[PASS] " if cond else "[FAIL] ") + label)
    if not cond:
        failures += 1


def rpc(proc, method, params=None, msg_id=1, notify=False):
    msg = {"jsonrpc": "2.0", "method": method, "params": params or {}}
    if not notify:
        msg["id"] = msg_id
    proc.stdin.write(json.dumps(msg) + "\n")
    proc.stdin.flush()
    if notify:
        return None
    line = proc.stdout.readline()
    return json.loads(line)


def call_tool(proc, name, args, msg_id):
    resp = rpc(proc, "tools/call", {"name": name, "arguments": args}, msg_id)
    result = resp.get("result") or {}
    text = result.get("content", [{}])[0].get("text", "")
    try:
        data = json.loads(text)
    except json.JSONDecodeError:
        data = {"raw": text}
    return result.get("isError", False), data


def main():
    tmp = Path(tempfile.mkdtemp(prefix="vd_deleg_test_"))
    deleg = tmp / "VD" / "delegation"
    deleg.mkdir(parents=True)
    contract = deleg / "DELEG-FEAT-999-smoke.md"
    contract.write_text(
        "# DELEG-FEAT-999 — smoke\n\n"
        "| **الحالة** | draft |\n\n"
        "## 3. العقد\nمحتوى تجريبي\n",
        encoding="utf-8",
    )

    env = dict(**{k: v for k, v in __import__("os").environ.items()})
    env["VD_REPO_ROOT"] = str(tmp)
    proc = subprocess.Popen(
        [sys.executable, str(SERVER)],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        encoding="utf-8",
        env=env,
    )
    try:
        resp = rpc(proc, "initialize", {"protocolVersion": "2024-11-05"}, 1)
        check(resp["result"]["serverInfo"]["name"] == "vd-deleg", "initialize")
        rpc(proc, "notifications/initialized", {}, notify=True)

        resp = rpc(proc, "tools/list", {}, 2)
        names = {t["name"] for t in resp["result"]["tools"]}
        check(
            names == {"deleg_list", "deleg_read", "deleg_set_status",
                      "deleg_append", "deleg_next"},
            f"tools/list has 5 tools ({sorted(names)})",
        )

        is_err, data = call_tool(proc, "deleg_list", {}, 3)
        check(not is_err and len(data) == 1 and data[0]["id"] == "DELEG-FEAT-999",
              "deleg_list finds the contract")
        check(data[0]["status"] == "draft" and data[0]["next_actor"] == "owner",
              "deleg_list reports draft -> owner")

        is_err, data = call_tool(
            proc, "deleg_set_status",
            {"id": "DELEG-FEAT-999", "status": "approved", "actor": "implementer"}, 4)
        check(is_err, "implementer cannot approve (actor enforced)")

        is_err, data = call_tool(
            proc, "deleg_set_status",
            {"id": "DELEG-FEAT-999", "status": "approved", "actor": "owner"}, 5)
        check(not is_err and data["status"] == "approved", "owner approves")

        is_err, data = call_tool(
            proc, "deleg_set_status",
            {"id": "DELEG-FEAT-999", "status": "implemented", "actor": "implementer"}, 6)
        check(is_err, "skipping implementing is rejected")

        is_err, data = call_tool(
            proc, "deleg_set_status",
            {"id": "DELEG-FEAT-999", "status": "implementing", "actor": "implementer"}, 7)
        check(not is_err and data["next_actor"] == "implementer", "implementing starts")

        is_err, data = call_tool(
            proc, "deleg_append",
            {"id": "DELEG-FEAT-999", "actor": "implementer",
             "text": "نفذت الشريحة الأولى وكل الاختبارات خضراء."}, 8)
        check(not is_err and data["appended"], "deleg_append writes evidence")

        is_err, data = call_tool(
            proc, "deleg_set_status",
            {"id": "DELEG-FEAT-999", "status": "implemented", "actor": "implementer"}, 9)
        check(not is_err and data["next_actor"] == "reviewer", "implemented -> reviewer next")

        is_err, data = call_tool(proc, "deleg_next", {"id": "DELEG-FEAT-999"}, 10)
        check(not is_err and data["next_actor"] == "reviewer", "deleg_next agrees")

        is_err, data = call_tool(proc, "deleg_read", {"id": "DELEG-FEAT-999"}, 11)
        check(not is_err and "نفذت الشريحة" in data["content"]
              and data["status"] == "implemented", "deleg_read sees append + status")
    finally:
        proc.stdin.close()
        proc.terminate()
        proc.wait(timeout=10)

    print("\nVD DELEG MCP TESTS " + ("PASSED" if failures == 0 else f"FAILED: {failures}"))
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
