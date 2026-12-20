#!/usr/bin/env python3
"""The AI agent kit (tools/agent/, WP-08 item 32): the MCP server pinglyscript_mcp.py over stdio (protocol, every tool,
folder limits, --read-only), the JSON Schemas (up to date, the same top-level and expect keys pinglyscript accepts,
every test file of the repository fits them except the ones that are broken on purpose), codes.json (an explanation for
every code pinglyscript lists) and the Windows installer get_pinglyscript.ps1 (static rules; parsed by PowerShell where
there is one, as on the Windows build).
Usage: test_pinglyscript_mcp.py <path of pinglyscript>
Licensed under the GNU General Public License version 2 or later."""
import glob
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
AGENT = os.path.join(ROOT, "tools", "agent")
SERVER = os.path.join(AGENT, "pinglyscript_mcp.py")
TOOL = os.path.abspath(sys.argv[1])
sys.path.insert(0, AGENT)
import pinglyscript_mcp as mcp      # noqa: E402  (the validator and the tool table, used directly too)

problems = []


def want(cond, text):
    if not cond:
        problems.append(text)


def tool_json(*args):
    env = dict(os.environ, QT_QPA_PLATFORM="offscreen", LANG="C.UTF-8")
    p = subprocess.run([TOOL, *args], capture_output=True, text=True, timeout=120, env=env)
    return p.returncode, p.stdout


class Session:
    """One MCP server process; call() sends a request and reads its reply line."""

    def __init__(self, *args):
        self.p = subprocess.Popen([sys.executable, "-I", SERVER, "--pinglyscript", TOOL, *args], stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, encoding="utf-8")
        self.next = 0

    def send(self, message):
        self.p.stdin.write(json.dumps(message) + "\n")
        self.p.stdin.flush()

    def call(self, method, params=None):
        self.next += 1
        self.send({"jsonrpc": "2.0", "id": self.next, "method": method, "params": params or {}})
        line = self.p.stdout.readline()
        reply = json.loads(line)
        want(reply.get("id") == self.next, "reply id %r for request %d" % (reply.get("id"), self.next))
        return reply

    def tool(self, name, **args):
        reply = self.call("tools/call", {"name": name, "arguments": args})
        res = reply.get("result", {})
        text = res.get("content", [{}])[0].get("text", "")
        return res.get("isError"), text

    def close(self):
        self.p.stdin.close()
        self.p.wait(timeout=30)


def body(text):
    """The JSON part of a tool result (after the first line when it is a summary line)."""
    start = text.find("{")
    return json.loads(text[start:])


GOOD = 'default\n{\n    state_entry()\n    {\n        llListen(7, "", llGetOwner(), "");\n        llOwnerSay("Ready");\n    }\n' \
       '    touch_start(integer n)\n    {\n        llDialog(llDetectedKey(0), "Menu", ["Lock", "Close"], 7);\n    }\n' \
       '    listen(integer channel, string name, key id, string message)\n    {\n        llOwnerSay("Got " + message);\n    }\n}\n'
BAD = 'default\n{\n    state_entry()\n    {\n        integer x = "text";\n    }\n}\n'
RLV = 'default\n{\n    state_entry()\n    {\n        llOwnerSay("@detach=n");\n    }\n}\n'


def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(text)


# ---- the schemas: up to date, the same keys as the tool ----
p = subprocess.run([sys.executable, "-I", os.path.join(AGENT, "make_schemas.py"), "--check"], capture_output=True, text=True)
want(p.returncode == 0, "make_schemas.py --check: %s%s" % (p.stdout, p.stderr))
test_schema = mcp.load_schema("pinglytest.schema.json")
crawl_schema = mcp.load_schema("pinglycrawl.schema.json")

with tempfile.TemporaryDirectory() as tmp:
    write(os.path.join(tmp, "a.lsl"), GOOD)
    write(os.path.join(tmp, "a.json"), '{"zz_not_an_option": 1}')
    code, out = tool_json("run", os.path.join(tmp, "a.lsl"), "--test", os.path.join(tmp, "a.json"))
    m = re.search(r"Options: ([a-z_, ]+)\.", out)
    want(m is not None, "pinglyscript did not list its options for an unknown key: %s" % out[:400])
    if m:
        options = {k.strip() for k in m.group(1).split(",")} - {"source"}
        schema_keys = set(test_schema["properties"])
        test_only = {"expect", "note", "mode", "log_types", "rlv"}
        want(schema_keys - test_only == options, "schema top-level keys differ from pinglyscript's options: only in the schema %s, only in the tool %s"
             % (sorted(schema_keys - test_only - options), sorted(options - (schema_keys - test_only))))

code, out = tool_json("capabilities", "--json")
caps = json.loads(out)
want(set(test_schema["$defs"]["expectation"]["properties"]) == set(caps["expect_keys"]) | {"note"},
     "expect keys of the schema differ from capabilities: %s" % sorted(set(test_schema["$defs"]["expectation"]["properties"]) ^ (set(caps["expect_keys"]) | {"note"})))

# ---- codes.json explains every code pinglyscript lists ----
for name in caps.get("codes", []) + caps.get("lint_ids", []) + caps.get("slua_lint_ids", []):
    want(mcp.explain(name) is not None, "codes.json has no explanation for %s" % name)
codes = json.load(open(os.path.join(AGENT, "codes.json"), encoding="utf-8"))
for group in ("lint", "slua_lint"):
    for name in codes[group]:
        want(name in caps.get("lint_ids", []) + caps.get("slua_lint_ids", []) + ["slua-unknown-function", "slua-removed", "slua-arguments", "slua-unknown-event", "slua-nil-iterate", "slua-type"],
             "codes.json explains a lint id pinglyscript does not have: %s" % name)

# ---- every test file of the repository fits the schema, except the ones broken on purpose ----
BROKEN_ON_PURPOSE = {"tests/pinglyscript/broken.json", "tests/pinglyscript/hud_fail.json", "tests/pinglyscript/rlv_mode_bad.json"}
files = sorted(set(glob.glob(os.path.join(ROOT, "tests", "pinglyscript", "**", "*.json"), recursive=True)
                   + glob.glob(os.path.join(ROOT, "tests", "pinglysuite", "**", "*.pinglytest.json"), recursive=True)
                   + glob.glob(os.path.join(ROOT, "tests", "pinglysuite", "**", "*.pinglycrawl.json"), recursive=True)
                   + glob.glob(os.path.join(ROOT, "rlv-tools-template", "**", "*.pinglytest.json"), recursive=True)))
checked = 0
for path in files:
    rel = os.path.relpath(path, ROOT).replace(os.sep, "/")
    if os.path.basename(path) == "pinglysuite.json":
        continue
    try:
        data = json.load(open(path, encoding="utf-8"))
    except ValueError:
        want(rel in BROKEN_ON_PURPOSE, "%s is not JSON" % rel)
        continue
    if not isinstance(data, dict):
        continue
    crawl = os.path.basename(path).startswith("crawl") or path.endswith(".pinglycrawl.json")
    schema = crawl_schema if crawl else test_schema
    found = []
    mcp.validate(data, schema, schema, "$", found)
    checked += 1
    if rel in BROKEN_ON_PURPOSE:
        want(found, "%s is broken on purpose but fits the schema" % rel)
    else:
        want(not found, "%s does not fit %s: %s" % (rel, "pinglycrawl" if crawl else "pinglytest", found[:3]))
want(checked >= 40, "only %d repository test files were checked" % checked)

# ---- the MCP server ----
with tempfile.TemporaryDirectory() as tmp:
    proj = os.path.join(tmp, "proj")
    write(os.path.join(proj, "hud.lsl"), GOOD)
    write(os.path.join(proj, "bad.lsl"), BAD)
    write(os.path.join(proj, "cuff.lsl"), RLV)
    write(os.path.join(tmp, "outside.lsl"), GOOD)

    s = Session("--root", proj)
    init = s.call("initialize", {"protocolVersion": "2025-03-26", "capabilities": {}, "clientInfo": {"name": "test", "version": "1"}})
    res = init.get("result", {})
    want(res.get("protocolVersion") == "2025-03-26", "initialize did not keep the client's protocol: %s" % res)
    want(res.get("serverInfo", {}).get("name") == "pinglyscript", "serverInfo: %s" % res.get("serverInfo"))
    want("not Second Life" in res.get("instructions", "") or "sandbox" in res.get("instructions", ""), "instructions do not mention the sandbox")
    s.send({"jsonrpc": "2.0", "method": "notifications/initialized"})     # a notification gets no reply
    want(s.call("ping").get("result") == {}, "ping")
    want(s.call("no/such/method").get("error", {}).get("code") == -32601, "an unknown method is not -32601")

    tools = s.call("tools/list")["result"]["tools"]
    names = [t["name"] for t in tools]
    want(names == [t[0] for t in mcp.TOOLS], "tools/list: %s" % names)
    for t in tools:
        want(t["inputSchema"].get("type") == "object" and t["description"], "tool %s lacks a schema or description" % t["name"])

    resources = s.call("resources/list")["result"]["resources"]
    uris = {r["uri"] for r in resources}
    want(uris == {"pinglyscript://standard", "pinglyscript://schema/pinglytest", "pinglyscript://schema/pinglycrawl", "pinglyscript://codes"}, "resources: %s" % uris)
    std = s.call("resources/read", {"uri": "pinglyscript://standard"})["result"]["contents"][0]["text"]
    want("not in Second Life" in std, "the standard does not say a pass is not Second Life")
    want(s.call("resources/read", {"uri": "pinglyscript://../../etc/passwd"}).get("error") is not None, "an unknown resource was read")

    err, text = s.tool("pinglyscript_version")
    want(not err and body(text)["answer"].get("version") == caps["version"], "version: %s" % text[:300])
    err, text = s.tool("pinglyscript_capabilities")
    want(not err and "expect_keys" in body(text)["answer"], "capabilities: %s" % text[:300])

    err, text = s.tool("pinglyscript_explain", code="listen-leak")
    want(not err and "llListen" in text, "explain listen-leak: %s" % text[:300])
    err, text = s.tool("pinglyscript_explain", code="expect-failed")
    want(not err and "expectation" in text, "explain expect-failed: %s" % text[:300])
    err, text = s.tool("pinglyscript_explain", code="no-such-code")
    want(err and "Known codes" in text, "explain of an unknown code: %s" % text[:300])

    err, text = s.tool("pinglyscript_check", files=["hud.lsl"])
    want(not err and text.startswith("check: PASS (exit 0)"), "check hud.lsl: %s" % text[:300])
    err, text = s.tool("pinglyscript_check", files="bad.lsl")
    want(not err and text.startswith("check: FAIL (exit 1)") and '"compile"' in text, "check bad.lsl: %s" % text[:400])
    err, text = s.tool("pinglyscript_rlv", files=["cuff.lsl"])
    want(not err and text.startswith("rlv: PASS"), "rlv cuff.lsl: %s" % text[:300])

    # folder limits: outside, a missing file, a link that leads out
    err, text = s.tool("pinglyscript_check", files=[os.path.join(tmp, "outside.lsl")])
    want(err and "outside the folders" in text, "a file outside --root was accepted: %s" % text[:300])
    err, text = s.tool("pinglyscript_check", files=["../outside.lsl"])
    want(err and "outside the folders" in text, "../ was accepted: %s" % text[:300])
    err, text = s.tool("pinglyscript_check", files=["missing.lsl"])
    want(err and "does not exist" in text, "a missing file: %s" % text[:300])
    if hasattr(os, "symlink"):
        try:
            os.symlink(os.path.join(tmp, "outside.lsl"), os.path.join(proj, "link.lsl"))
        except OSError:
            pass        # Windows without the right to make links
        else:
            err, text = s.tool("pinglyscript_check", files=["link.lsl"])
            want(err and "outside the folders" in text, "a link out of --root was followed: %s" % text[:300])
            os.remove(os.path.join(proj, "link.lsl"))
    # pinglyscript lets a test file name a script one folder up; the server keeps it inside --root too
    write(os.path.join(proj, "up.json"), json.dumps({"objects": [{"name": "o", "file": "../outside.lsl"}], "expect": [{"no_errors": True}]}))
    err, text = s.tool("pinglyscript_run", test="up.json")
    want(err and "outside the folders" in text, "a test file reached a script above --root: %s" % text[:300])
    os.remove(os.path.join(proj, "up.json"))
    write(os.path.join(proj, "up.pinglytest.json"), json.dumps({"objects": [{"name": "o", "file": "../outside.lsl"}]}))
    err, text = s.tool("pinglyscript_suite")
    want(err and "outside the folders" in text, "suite with a test file that reaches above --root: %s" % text[:300])
    err, text = s.tool("pinglyscript_validate_test", file="up.pinglytest.json")
    want(not err and "outside the folders" in text, "validate of a file above --root: %s" % text[:300])
    os.remove(os.path.join(proj, "up.pinglytest.json"))
    err, text = s.tool("pinglyscript_run", seconds=5)
    want(err and "Give script" in text, "run without script or test: %s" % text[:300])
    err, text = s.tool("pinglyscript_run", script="hud.lsl", seconds="ten")
    want(err and "seconds" in text, "a bad seconds value: %s" % text[:300])
    err, text = s.tool("pinglyscript_check", files=["hud.lsl"], extra_key=True)
    want(not err, "an extra argument stopped the call")     # unknown arguments are ignored, as most MCP servers do

    # a starter test, saved once, never overwritten; it validates and passes
    err, text = s.tool("pinglyscript_new_test", script="hud.lsl", save=True)
    want(not err and body(text)["saved"], "new_test save: %s" % text[:300])
    starter = json.load(open(os.path.join(proj, "hud.pinglytest.json"), encoding="utf-8"))
    want({"said": "Ready"} in starter["expect"] and {"no_errors": True} in starter["expect"], "starter test: %s" % starter)
    want({"at": 1, "type": "touch"} in starter.get("inputs", []), "starter test has no touch: %s" % starter)
    err, text = s.tool("pinglyscript_new_test", script="hud.lsl", save=True)
    want(err and "never overwritten" in text, "new_test overwrote a file: %s" % text[:300])
    err, text = s.tool("pinglyscript_validate_test", file="hud.pinglytest.json")
    want(not err and body(text)["valid"], "validate the starter test: %s" % text[:400])
    err, text = s.tool("pinglyscript_run", script="hud.lsl", test="hud.pinglytest.json", max_log=3)
    want(not err and text.startswith("run: PASS (exit 0)"), "run the starter test: %s" % text[:400])
    if not err:
        answer = body(text)
        want(len(answer["answer"]["answer"]["log"]) == 3 and "log_shortened_by_mcp" in answer["answer"]["answer"], "max_log did not shorten the log")
        want("not Second Life" in answer["summary"]["simulation"], "run has no simulation note")

    # validate: an unknown key, a wrong expectation, a missing script file
    write(os.path.join(proj, "wrong.pinglytest.json"), json.dumps({"seconds": 2, "secs": 3, "objects": [{"name": "x", "file": "nope.lsl"}],
                                                                  "expect": [{"sayd": "Ready"}, {"no_errors": False}]}))
    err, text = s.tool("pinglyscript_validate_test", file="wrong.pinglytest.json")
    report = body(text) if not err else {}
    joined = " ".join(report.get("problems", []))
    want(not err and report.get("valid") is False and "'secs'" in joined and "'sayd'" in joined and "no_errors" in joined and "nope.lsl" in joined,
         "validate wrong.pinglytest.json: %s" % text[:600])
    write(os.path.join(proj, "menu.pinglycrawl.json"), json.dumps({"entry": [{"type": "touch"}], "max_runs": 20, "chain": 1}))
    err, text = s.tool("pinglyscript_validate_test", file="menu.pinglycrawl.json")
    want(not err and body(text)["valid"] and "pinglycrawl" in body(text)["schema"], "validate a crawl file: %s" % text[:400])
    os.remove(os.path.join(proj, "wrong.pinglytest.json"))
    os.remove(os.path.join(proj, "menu.pinglycrawl.json"))

    err, text = s.tool("pinglyscript_crawl", script="hud.lsl", max_runs=20)
    want(not err and text.startswith("crawl: PASS") and '"coverage"' in text, "crawl hud.lsl: %s" % text[:400])
    err, text = s.tool("pinglyscript_compare", old="hud.lsl", new="hud.lsl", seconds=3)
    want(not err and text.startswith("compare: PASS"), "compare: %s" % text[:300])

    # cover, mutate and states (WP-08 task 31): only where this build has them
    if "cover" in caps.get("commands", []):
        err, text = s.tool("pinglyscript_cover", script="hud.lsl", tests=["hud.pinglytest.json"])
        want(not err and text.startswith("cover: PASS"), "cover: %s" % text[:400])
        err, text = s.tool("pinglyscript_states", files=["hud.lsl"])
        want(not err and text.startswith("states: PASS"), "states: %s" % text[:400])
        err, text = s.tool("pinglyscript_mutate", script="hud.lsl", tests="hud.pinglytest.json", max=5)
        want(not err and text.startswith(("mutate: PASS", "mutate: FAIL (exit 1)")), "mutate: %s" % text[:400])
    else:
        err, text = s.tool("pinglyscript_cover", script="hud.lsl", tests=["hud.pinglytest.json"])
        want(err and "refused the command line" in text, "cover on a build without it: %s" % text[:300])

    # suite: bad.lsl fails; the store is written; last_results reads it
    err, text = s.tool("pinglyscript_suite", folder=".")
    want(not err and text.startswith("suite: FAIL (exit 1)"), "suite with bad.lsl: %s" % text[:300])
    if not err:
        summary = body(text)["summary"]
        want([c["name"] for c in summary["failed_cases"]] == ["bad.lsl"], "suite failed cases: %s" % summary["failed_cases"])
        want(summary.get("store") == ".pinglytest", "suite store: %s" % summary.get("store"))
    want(os.path.isfile(os.path.join(proj, ".pinglytest", "last.json")), "suite wrote no last.json")
    err, text = s.tool("pinglyscript_last_results", folder=".")
    want(not err and body(text)["failed_cases"][0]["name"] == "bad.lsl", "last_results: %s" % text[:400])
    os.remove(os.path.join(proj, "bad.lsl"))
    err, text = s.tool("pinglyscript_suite", changed=True)
    want(not err and text.startswith("suite: PASS (exit 0)"), "suite after the fix: %s" % text[:300])
    s.close()

    # --read-only: no store, no saving
    shutil.rmtree(os.path.join(proj, ".pinglytest"), ignore_errors=True)
    if os.path.exists(os.path.join(proj, "hud.pinglytest.json")):
        os.remove(os.path.join(proj, "hud.pinglytest.json"))
    s = Session("--root", proj, "--read-only")
    s.call("initialize", {"protocolVersion": "1999-01-01"})
    err, text = s.tool("pinglyscript_suite")
    want(not err and text.startswith("suite: PASS") and not os.path.exists(os.path.join(proj, ".pinglytest")), "read-only suite wrote a store: %s" % text[:300])
    err, text = s.tool("pinglyscript_new_test", script="hud.lsl", save=True)
    want(err and "read-only" in text and not os.path.exists(os.path.join(proj, "hud.pinglytest.json")), "read-only new_test saved: %s" % text[:300])
    err, text = s.tool("pinglyscript_new_test", script="hud.lsl")
    want(not err and body(text)["saved"] is False, "read-only new_test without save: %s" % text[:300])
    # a batch, a line that is not JSON, an unknown tool
    s.p.stdin.write("this is not json\n")
    s.p.stdin.flush()
    want(json.loads(s.p.stdout.readline()).get("error", {}).get("code") == -32700, "a line that is not JSON is not -32700")
    s.send([{"jsonrpc": "2.0", "id": 900, "method": "ping"}, {"jsonrpc": "2.0", "method": "notifications/x"}, {"jsonrpc": "2.0", "id": 901, "method": "tools/list"}])
    batch = json.loads(s.p.stdout.readline())
    want(isinstance(batch, list) and [b["id"] for b in batch] == [900, 901], "batch: %s" % str(batch)[:200])
    want(s.call("tools/call", {"name": "rm_everything", "arguments": {}}).get("error", {}).get("code") == -32602, "an unknown tool")
    s.close()

    # a server without the tool says how to get it
    p = subprocess.run([sys.executable, "-I", SERVER, "--pinglyscript", os.path.join(tmp, "none"), "--root", proj], input=json.dumps(
        {"jsonrpc": "2.0", "id": 1, "method": "tools/call", "params": {"name": "pinglyscript_version", "arguments": {}}}) + "\n",
        capture_output=True, text=True, timeout=60, env=dict(os.environ, PATH=os.path.dirname(sys.executable), PINGLYSCRIPT=""))
    res = json.loads(p.stdout.splitlines()[0])["result"]
    want(res["isError"] and "not found" in res["content"][0]["text"], "no tool: %s" % res)

# ---- the server source: never a shell ----
source = open(SERVER, encoding="utf-8").read()
want("shell=True" not in source and "os.system" not in source and "os.popen" not in source, "pinglyscript_mcp.py must never use a shell")

# ---- the Windows installer ----
ps1 = open(os.path.join(AGENT, "get_pinglyscript.ps1"), encoding="utf-8").read()
for needle in ("Get-FileHash", "latest-windows.txt", "SHA256SUMS", "api.github.com", "releases/download", "Qt6Core.dll", "libwinpthread-1.dll", "Set-StrictMode"):
    want(needle in ps1, "get_pinglyscript.ps1 lacks %s" % needle)
for banned in ("Invoke-Expression", "iex ", "DownloadString", "-Verb RunAs", "Set-ExecutionPolicy"):
    want(banned not in ps1, "get_pinglyscript.ps1 must not use %s" % banned)
for name in re.findall(r"'((?:schemas/)?[a-z_]+\.(?:py|json|md))'", ps1.split("$KitFiles", 1)[1].split("\n", 1)[0]):
    want(os.path.isfile(os.path.join(AGENT, name)), "get_pinglyscript.ps1 installs %s, which is not in tools/agent" % name)
shell = shutil.which("pwsh") or shutil.which("powershell")
if shell:
    script = ("$e=$null; [void][System.Management.Automation.Language.Parser]::ParseFile('%s',[ref]$null,[ref]$e); "
              "if ($e) { $e | ForEach-Object { $_.Message }; exit 1 }" % os.path.join(AGENT, "get_pinglyscript.ps1").replace("'", "''"))
    p = subprocess.run([shell, "-NoProfile", "-NonInteractive", "-Command", script], capture_output=True, text=True, timeout=120)
    want(p.returncode == 0, "PowerShell cannot parse get_pinglyscript.ps1: %s%s" % (p.stdout, p.stderr))
    p = subprocess.run([shell, "-NoProfile", "-NonInteractive", "-Command", "Get-Help '%s' | Out-String" % os.path.join(AGENT, "get_pinglyscript.ps1").replace("'", "''")],
                       capture_output=True, text=True, timeout=120)
    want("FromZip" in p.stdout, "Get-Help shows no parameters of get_pinglyscript.ps1: %s" % p.stdout[:300])
else:
    print("note: no PowerShell here, get_pinglyscript.ps1 only checked by its text")

if problems:
    print("FAIL test_pinglyscript_mcp:")
    for line in problems:
        print("  - " + line)
    sys.exit(1)
print("OK test_pinglyscript_mcp (%d repository test files fit the schemas)" % checked)
