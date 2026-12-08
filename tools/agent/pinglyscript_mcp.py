#!/usr/bin/env python3
"""pinglyscript MCP server: lets an AI agent check, run and test Second Life scripts (LSL, SLua, RLV) with the
Pingly LSL/RLV Script Checker, without the PinglyMotion window (AI agent kit, WP-08 item 32).

It speaks the Model Context Protocol over stdio (one JSON-RPC message per line) and starts `pinglyscript` for each
call with a fixed argument list (never a shell). Only the Python standard library is needed (Python 3.8 or newer).

  python3 pinglyscript_mcp.py [--root <folder>]... [--pinglyscript <path>] [--read-only] [--timeout <seconds>]

  --root          a folder the agent may use; every path in a call must be inside one (default: the folder the
                  server was started in). Repeat it for more folders.
  --pinglyscript  the tool; default: $PINGLYSCRIPT, then pinglyscript(.exe) next to this file or in the folder
                  above it (the Windows installer's layout), then on PATH
  --read-only     never write: suite runs with --no-store and pinglyscript_new_test cannot save
  --timeout       the most seconds one call may take (default 600, at most 3600)
  --self-test     start pinglyscript once, print its version and stop

The sandbox is a simulation, not Second Life: every answer says so. Nothing is sent over the network.
Setup for Claude, Codex and other agents: tools/agent/README.md. Rules for agents: tools/agent/AI_TEST_STANDARD.md.
Licensed under the GNU General Public License version 2 or later."""
import json
import os
import re
import shutil
import subprocess
import sys

SERVER_NAME = "pinglyscript"
SERVER_VERSION = "1.0.0"
PROTOCOLS = ["2025-06-18", "2025-03-26", "2024-11-05"]
HERE = os.path.dirname(os.path.abspath(__file__))
MAX_LINE = 4 * 1024 * 1024          # the longest request line read (bytes)
MAX_OUTPUT = 2 * 1024 * 1024        # the most of pinglyscript's output passed back (characters)
MAX_FILES = 200                     # files in one check / rlv / scenario call
SIMULATION = "Simulation: a sandbox with a simulated clock, not Second Life. A pass is a result in the sandbox: test the final script in Second Life too."
SCRIPT_SUFFIXES = (".lsl", ".luau", ".slua", ".lua")


class ToolError(Exception):
    """A mistake in a call: answered as a tool result with isError, so the agent can fix and retry."""


# ---------------------------------------------------------------------------------------------- configuration

class Config:
    def __init__(self, argv):
        self.roots = []
        self.tool = None
        self.read_only = False
        self.timeout = 600
        self.self_test = False
        i = 0
        while i < len(argv):
            arg = argv[i]
            value = argv[i + 1] if i + 1 < len(argv) else None
            if arg == "--root" and value is not None:
                self.roots.append(value)
                i += 1
            elif arg == "--pinglyscript" and value is not None:
                self.tool = value
                i += 1
            elif arg == "--timeout" and value is not None:
                try:
                    self.timeout = max(10, min(3600, int(value)))
                except ValueError:
                    raise SystemExit("--timeout needs a whole number of seconds")
                i += 1
            elif arg == "--read-only":
                self.read_only = True
            elif arg == "--self-test":
                self.self_test = True
            elif arg in ("-h", "--help"):
                print(__doc__)
                raise SystemExit(0)
            else:
                raise SystemExit("unknown option: %s (see --help)" % arg)
            i += 1
        if not self.roots:
            self.roots = [os.getcwd()]
        self.roots = [os.path.realpath(os.path.abspath(os.path.expanduser(r))) for r in self.roots]
        for root in self.roots:
            if not os.path.isdir(root):
                raise SystemExit("--root is not a folder: %s" % root)
        self.tool = self.find_tool(self.tool)

    @staticmethod
    def find_tool(given):
        exe = "pinglyscript.exe" if os.name == "nt" else "pinglyscript"
        for candidate in (given, os.environ.get("PINGLYSCRIPT"), os.path.join(HERE, exe), os.path.join(os.path.dirname(HERE), exe),
                          os.path.join(HERE, "pinglyscript-linux", "pinglyscript")):
            if candidate and os.path.isfile(candidate):
                return os.path.abspath(candidate)
        found = shutil.which("pinglyscript")
        return os.path.abspath(found) if found else None


# ---------------------------------------------------------------------------------------------- paths

def inside(path, root):
    try:
        return os.path.commonpath([os.path.normcase(path), os.path.normcase(root)]) == os.path.normcase(root)
    except ValueError:      # another drive on Windows
        return False


def resolve(cfg, value, what, must_exist=True, kind="any"):
    """A path from a call, made absolute against the first root and checked to be inside a root (links followed)."""
    if not isinstance(value, str) or not value.strip():
        raise ToolError("%s must be a path (text)." % what)
    if "\x00" in value:
        raise ToolError("%s holds a NUL character." % what)
    raw = os.path.expanduser(value.strip())
    if not os.path.isabs(raw):
        raw = os.path.join(cfg.roots[0], raw)
    real = os.path.realpath(raw)
    if not any(inside(real, root) for root in cfg.roots):
        raise ToolError("%s is outside the folders this server may use (%s). Start the server with --root for that folder." % (what, ", ".join(cfg.roots)))
    if must_exist and not os.path.exists(real):
        raise ToolError("%s does not exist: %s" % (what, shown(cfg, real)))
    if must_exist and kind == "file" and not os.path.isfile(real):
        raise ToolError("%s is not a file: %s" % (what, shown(cfg, real)))
    if must_exist and kind == "folder" and not os.path.isdir(real):
        raise ToolError("%s is not a folder: %s" % (what, shown(cfg, real)))
    return real


def shown(cfg, path):
    """A path as the agent gave it: relative to the first root when it is inside it."""
    root = cfg.roots[0]
    if inside(path, root):
        rel = os.path.relpath(path, root)
        return "." if rel == "." else rel.replace(os.sep, "/")
    return path


def file_refs(value):
    """Every "file" value anywhere in a test file (objects, scripts, object items in inventories)."""
    if isinstance(value, dict):
        for key, item in value.items():
            if key == "file" and isinstance(item, str):
                yield item
            else:
                yield from file_refs(item)
    elif isinstance(value, list):
        for item in value:
            yield from file_refs(item)


def check_refs(cfg, test_path):
    """pinglyscript lets a test file name scripts in its own folder or the folder above; the server also keeps those
    inside its --root folders, so a test file at the top of a root cannot reach a script one folder above it."""
    try:
        with open(test_path, encoding="utf-8") as handle:
            data = json.loads(handle.read(1024 * 1024 + 1))
    except (OSError, ValueError):
        return          # pinglyscript itself answers a broken test file
    base = os.path.dirname(test_path)
    for ref in file_refs(data):
        target = os.path.realpath(os.path.join(base, os.path.expanduser(ref)))
        if not any(inside(target, root) for root in cfg.roots):
            raise ToolError("%s names the file %r, which is outside the folders this server may use." % (shown(cfg, test_path), ref))


def check_folder_refs(cfg, folder):
    """check_refs for every test and crawl file a suite would run below folder (folders starting with . are skipped)."""
    seen = 0
    for here, dirs, files in os.walk(folder):
        dirs[:] = [d for d in dirs if not d.startswith(".")]
        for name in files:
            if name.endswith((".pinglytest.json", ".pinglycrawl.json")):
                seen += 1
                if seen > 5000:
                    raise ToolError("More than 5000 test files below %s." % shown(cfg, folder))
                check_refs(cfg, os.path.join(here, name))


# ---------------------------------------------------------------------------------------------- running pinglyscript

def run_tool(cfg, args, cwd=None, timeout=None):
    if not cfg.tool:
        raise ToolError("pinglyscript was not found. Install it (tools/agent/README.md) or start the server with --pinglyscript <path>.")
    env = dict(os.environ)
    env.setdefault("LANG", "C.UTF-8")
    env["QT_QPA_PLATFORM"] = "offscreen"
    try:
        p = subprocess.run([cfg.tool] + list(args), cwd=cwd or cfg.roots[0], env=env, stdin=subprocess.DEVNULL,
                           capture_output=True, timeout=timeout or cfg.timeout)
    except subprocess.TimeoutExpired:
        raise ToolError("pinglyscript took longer than %d seconds and was stopped." % (timeout or cfg.timeout))
    except OSError as error:
        raise ToolError("pinglyscript could not be started: %s" % error)
    out = p.stdout.decode("utf-8", "replace").replace("\r\n", "\n")
    err = p.stderr.decode("utf-8", "replace").replace("\r\n", "\n")
    return p.returncode, out, err


def json_answer(cfg, args, cwd=None, timeout=None):
    """Runs a --json command and gives (exit code, the answer as a dict, the raw text)."""
    code, out, err = run_tool(cfg, list(args) + ["--json"], cwd, timeout)
    try:
        answer = json.loads(out)
    except ValueError:
        answer = None
    if not isinstance(answer, dict):
        text = (out + ("\n" + err if err.strip() else "")).strip()
        if code == 2:
            raise ToolError("pinglyscript refused the command line: %s" % clip(text, 4000))
        answer = {"text": clip(text, MAX_OUTPUT)}
    return code, answer


def clip(text, most):
    return text if len(text) <= most else text[:most] + "\n... (cut: the answer was %d characters)" % len(text)


def result(cfg, command, code, answer, extra=None):
    """The tool result: a short summary line first, then the whole JSON answer."""
    summary = {
        "command": command,
        "exit_code": code,
        "passed": code == 0,
        "meaning": {0: "passed", 1: "errors or failed expectations: read findings", 2: "the command line was wrong"}.get(code, "pinglyscript stopped"),
        "simulation": SIMULATION if command in ("run", "scenario", "crawl", "compare", "suite", "cover", "mutate", "states") else None,
    }
    if extra:
        summary.update(extra)
    summary = {k: v for k, v in summary.items() if v is not None}
    head = "%s: %s (exit %d)" % (command, "PASS" if code == 0 else "FAIL", code)
    body = json.dumps({"summary": summary, "answer": answer}, ensure_ascii=False, indent=1)
    return {"content": [{"type": "text", "text": head + "\n" + clip(body, MAX_OUTPUT)}], "isError": False}


def text_result(text, error=False):
    return {"content": [{"type": "text", "text": text}], "isError": error}


# ---------------------------------------------------------------------------------------------- argument helpers

def arg_str(args, key, default=None, allowed=None):
    value = args.get(key, default)
    if value is None:
        return None
    if not isinstance(value, str):
        raise ToolError("%s must be text." % key)
    if allowed and value not in allowed:
        raise ToolError("%s must be one of: %s." % (key, ", ".join(allowed)))
    return value


def arg_int(args, key, low, high, default=None):
    value = args.get(key, default)
    if value is None:
        return None
    if isinstance(value, bool) or not isinstance(value, (int, float)) or int(value) != value:
        raise ToolError("%s must be a whole number." % key)
    value = int(value)
    if not low <= value <= high:
        raise ToolError("%s must be from %d to %d." % (key, low, high))
    return value


def arg_num(args, key, low, high):
    value = args.get(key)
    if value is None:
        return None
    if isinstance(value, bool) or not isinstance(value, (int, float)) or not low <= value <= high:
        raise ToolError("%s must be a number from %g to %g." % (key, low, high))
    return value


def arg_bool(args, key):
    value = args.get(key, False)
    if not isinstance(value, bool):
        raise ToolError("%s must be true or false." % key)
    return value


def arg_paths(cfg, args, key, kind="file"):
    value = args.get(key)
    if isinstance(value, str):
        value = [value]
    if not isinstance(value, list) or not value:
        raise ToolError("%s must be a path or a list of paths." % key)
    if len(value) > MAX_FILES:
        raise ToolError("At most %d paths in %s." % (MAX_FILES, key))
    return [resolve(cfg, v, key, kind=kind) for v in value]


def mode_args(args):
    mode = arg_str(args, "mode", allowed=("rlva", "rlv"))
    return ["--mode", mode] if mode else []


# ---------------------------------------------------------------------------------------------- tools

def t_version(cfg, args):
    code, answer = json_answer(cfg, ["version"])
    answer["server"] = {"name": SERVER_NAME, "version": SERVER_VERSION, "roots": cfg.roots, "read_only": cfg.read_only, "tool": cfg.tool}
    return result(cfg, "version", code, answer, {"say_in_every_answer": "pinglyscript %s" % answer.get("version", "?")})


def t_capabilities(cfg, args):
    code, answer = json_answer(cfg, ["capabilities"])
    return result(cfg, "capabilities", code, answer)


def load_codes():
    try:
        with open(os.path.join(HERE, "codes.json"), encoding="utf-8") as handle:
            return json.load(handle)
    except (OSError, ValueError):
        return {"codes": {}, "lint": {}, "slua_lint": {}}


def explain(code_name):
    codes = load_codes()
    name = code_name.strip().lower()
    if name in codes.get("codes", {}):
        entry = dict(codes["codes"][name])
        entry["code"] = name
        return entry
    for group, kind in (("lint", "lint warning (check)"), ("slua_lint", "SLua lint warning (check)")):
        if name in codes.get(group, {}):
            return {"code": name, "severity": "warning", "kind": kind, "text": codes[group][name],
                    "fix": "Usually a mistake: fix it, or leave it when it is on purpose (lint warnings do not fail check unless --strict)."}
    if name.startswith("runtime-"):
        return {"code": name, "severity": "error", "text": "The script stopped while running (%s). Read the LOG lines before it." % name[len("runtime-"):]}
    return None


def t_explain(cfg, args):
    code_name = arg_str(args, "code")
    if not code_name:
        raise ToolError("code is required, for example \"listen-leak\" or \"expect-failed\".")
    entry = explain(code_name)
    if entry is None:
        known = load_codes()
        names = sorted(list(known.get("codes", {})) + list(known.get("lint", {})) + list(known.get("slua_lint", {})))
        raise ToolError("Unknown code %r. Known codes: %s." % (code_name, ", ".join(names)))
    entry["more"] = "docs/SCRIPT_CLI.md, 'Output' (codes table)"
    return text_result(json.dumps(entry, ensure_ascii=False, indent=1))


def t_check(cfg, args):
    files = arg_paths(cfg, args, "files")
    extra = []
    if arg_bool(args, "strict"):
        extra.append("--strict")
    language = arg_str(args, "language", allowed=("lsl", "slua"))
    if language:
        extra += ["--language", language]
    code, answer = json_answer(cfg, ["check"] + files + extra)
    return result(cfg, "check", code, answer)


def t_rlv(cfg, args):
    files = arg_paths(cfg, args, "files")
    extra = mode_args(args) + (["--strict"] if arg_bool(args, "strict") else [])
    code, answer = json_answer(cfg, ["rlv"] + files + extra)
    return result(cfg, "rlv", code, answer)


def t_run(cfg, args):
    cmd = ["run"]
    script = args.get("script")
    test = args.get("test")
    if script is None and test is None:
        raise ToolError("Give script (a .lsl/.luau file), test (a test file with objects), or both.")
    if script is not None:
        cmd.append(resolve(cfg, script, "script", kind="file"))
    if test is not None:
        cmd += ["--test", resolve(cfg, test, "test", kind="file")]
        check_refs(cfg, cmd[-1])
    seconds = arg_num(args, "seconds", 0, 3600)
    if seconds is not None:
        cmd += ["--seconds", repr(seconds)]
    seed = arg_int(args, "seed", 0, 4294967295)
    if seed is not None:
        cmd += ["--seed", str(seed)]
    language = arg_str(args, "language", allowed=("lsl", "slua"))
    if language:
        cmd += ["--language", language]
    cmd += mode_args(args)
    code, answer = json_answer(cfg, cmd)
    log = answer.get("answer", {}).get("log") if isinstance(answer.get("answer"), dict) else None
    most = arg_int(args, "max_log", 0, 200000, 400)
    if isinstance(log, list) and len(log) > most:
        answer["answer"]["log"] = log[:most]
        answer["answer"]["log_shortened_by_mcp"] = "kept the first %d of %d log entries (max_log); use log_types in the test file for a shorter log" % (most, len(log))
    return result(cfg, "run", code, answer)


def t_crawl(cfg, args):
    cmd = ["crawl"]
    script, test = args.get("script"), args.get("test")
    if script is None and test is None:
        raise ToolError("Give script (a .lsl file), test (a crawl or test file with objects), or both.")
    if script is not None:
        cmd.append(resolve(cfg, script, "script", kind="file"))
    if test is not None:
        cmd += ["--test", resolve(cfg, test, "test", kind="file")]
        check_refs(cfg, cmd[-1])
    entry = args.get("entry")
    if entry is not None:
        if isinstance(entry, dict):
            entry = json.dumps(entry)
        if not isinstance(entry, str):
            raise ToolError("entry must be touch, touch:<object> or an input as JSON.")
        cmd += ["--entry", entry]
    boxes = args.get("textbox", [])
    if not isinstance(boxes, list) or not all(isinstance(b, str) and "=" in b for b in boxes):
        raise ToolError("textbox must be a list of \"<part of the prompt>=<answer>\".")
    for box in boxes[:20]:
        cmd += ["--textbox", box]
    runs = arg_int(args, "max_runs", 1, 5000)
    if runs is not None:
        cmd += ["--max-runs", str(runs)]
    cmd += mode_args(args)
    code, answer = json_answer(cfg, cmd)
    return result(cfg, "crawl", code, answer, {"coverage": answer.get("coverage"), "complete": answer.get("complete")})


def t_scenario(cfg, args):
    paths = arg_paths(cfg, args, "paths", kind="any")
    cmd = ["scenario"] + paths
    objects = args.get("objects")
    if objects is not None:
        cmd += ["--objects", resolve(cfg, objects, "objects", kind="folder")]
    code, answer = json_answer(cfg, cmd + mode_args(args))
    return result(cfg, "scenario", code, answer)


def t_compare(cfg, args):
    old = resolve(cfg, args.get("old"), "old", kind="file")
    new = resolve(cfg, args.get("new"), "new", kind="file")
    cmd = ["compare", old, new]
    for path in (old, new):
        if path.lower().endswith(".json"):
            check_refs(cfg, path)
    seconds = arg_num(args, "seconds", 0, 3600)
    if seconds is not None:
        cmd += ["--seconds", repr(seconds)]
    code, answer = json_answer(cfg, cmd + mode_args(args))
    return result(cfg, "compare", code, answer)


def t_suite(cfg, args):
    folder = resolve(cfg, args.get("folder", "."), "folder", kind="folder")
    check_folder_refs(cfg, folder)
    cmd = ["suite", folder]
    if arg_bool(args, "changed"):
        cmd.append("--changed")
    repeat = arg_int(args, "repeat", 1, 100)
    if repeat is not None:
        cmd += ["--repeat", str(repeat)]
    seed = arg_int(args, "seed", 0, 4294967295)
    if seed is not None:
        cmd += ["--seed", str(seed)]
    if arg_bool(args, "strict"):
        cmd.append("--strict")
    if cfg.read_only or arg_bool(args, "no_store"):
        cmd.append("--no-store")
    code, answer = json_answer(cfg, cmd, cwd=folder)
    failed = [c for c in answer.get("cases", []) if isinstance(c, dict) and c.get("result") != "passed"]
    return result(cfg, "suite", code, answer, {"failed_cases": [{"kind": c.get("kind"), "name": c.get("name"), "result": c.get("result"), "command": c.get("command")} for c in failed][:50],
                                               "store": None if (cfg.read_only or arg_bool(args, "no_store")) else shown(cfg, os.path.join(folder, ".pinglytest"))})


def coverage_args(cfg, args):
    """[script] --test ... for cover and mutate (WP-08 task 31; builds before it answer that the command is unknown)."""
    cmd = []
    script = args.get("script")
    if script is not None:
        cmd.append(resolve(cfg, script, "script", kind="file"))
    for test in arg_paths(cfg, args, "tests"):
        check_refs(cfg, test)
        cmd += ["--test", test]
    seconds = arg_num(args, "seconds", 0, 3600)
    if seconds is not None:
        cmd += ["--seconds", repr(seconds)]
    return cmd + mode_args(args)


def t_cover(cfg, args):
    cmd = ["cover"] + coverage_args(cfg, args)
    low = arg_int(args, "min", 0, 100)
    if low is not None:
        cmd += ["--min", str(low)]
    code, answer = json_answer(cfg, cmd)
    return result(cfg, "cover", code, answer)


def t_mutate(cfg, args):
    cmd = ["mutate"] + coverage_args(cfg, args)
    most = arg_int(args, "max", 1, 1000)
    if most is not None:
        cmd += ["--max", str(most)]
    score = arg_int(args, "min_score", 0, 100)
    if score is not None:
        cmd += ["--min-score", str(score)]
    code, answer = json_answer(cfg, cmd)
    return result(cfg, "mutate", code, answer)


def t_states(cfg, args):
    cmd = ["states"] + arg_paths(cfg, args, "files")
    test = args.get("test")
    if test is not None:
        cmd += ["--test", resolve(cfg, test, "test", kind="file")]
        check_refs(cfg, cmd[-1])
    code, answer = json_answer(cfg, cmd + mode_args(args))
    return result(cfg, "states", code, answer)


def t_last_results(cfg, args):
    folder = resolve(cfg, args.get("folder", "."), "folder", kind="folder")
    last = os.path.join(folder, ".pinglytest", "last.json")
    if os.path.exists(last):
        last = resolve(cfg, last, "the stored result", kind="file")
    if not os.path.isfile(last):
        raise ToolError("No stored suite result in %s: run pinglyscript_suite on that folder first." % shown(cfg, folder))
    with open(last, encoding="utf-8") as handle:
        try:
            answer = json.load(handle)
        except ValueError:
            raise ToolError("%s is not valid JSON." % shown(cfg, last))
    failed = [c for c in answer.get("cases", []) if isinstance(c, dict) and c.get("result") != "passed"]
    summary = {"file": shown(cfg, last), "passed": answer.get("passed"), "counts": answer.get("counts"), "version": answer.get("version"),
               "failed_cases": failed[:50], "simulation": SIMULATION}
    return text_result(json.dumps(summary, ensure_ascii=False, indent=1))


# ---- a small JSON Schema check (the parts the kit's schemas use), so no package has to be installed

def load_schema(name):
    with open(os.path.join(HERE, "schemas", name), encoding="utf-8") as handle:
        return json.load(handle)


def type_ok(value, kind):
    return {
        "object": isinstance(value, dict),
        "array": isinstance(value, list),
        "string": isinstance(value, str),
        "boolean": isinstance(value, bool),
        "integer": isinstance(value, int) and not isinstance(value, bool),
        "number": isinstance(value, (int, float)) and not isinstance(value, bool),
        "null": value is None,
    }.get(kind, True)


def validate(value, schema, root, where, problems):
    if len(problems) >= 50:
        return
    if "$ref" in schema:
        ref = schema["$ref"]
        if ref.startswith("#/$defs/"):
            schema = root["$defs"][ref[len("#/$defs/"):]]
    if "anyOf" in schema:
        if not any(not validate_collect(value, s, root) for s in schema["anyOf"]):
            problems.append("%s: does not fit any allowed form" % where)
        return
    kind = schema.get("type")
    if kind and not type_ok(value, kind):
        problems.append("%s: must be %s" % (where, {"object": "an object", "array": "a list", "string": "text", "boolean": "true or false",
                                                    "integer": "a whole number", "number": "a number"}.get(kind, kind)))
        return
    if "const" in schema and value != schema["const"]:
        problems.append("%s: must be %s" % (where, json.dumps(schema["const"])))
    if "enum" in schema and value not in schema["enum"]:
        problems.append("%s: must be one of %s" % (where, ", ".join(json.dumps(e) for e in schema["enum"])))
    if isinstance(value, (int, float)) and not isinstance(value, bool):
        if "minimum" in schema and value < schema["minimum"]:
            problems.append("%s: at least %s" % (where, schema["minimum"]))
        if "maximum" in schema and value > schema["maximum"]:
            problems.append("%s: at most %s" % (where, schema["maximum"]))
    if isinstance(value, list):
        if "minItems" in schema and len(value) < schema["minItems"]:
            problems.append("%s: at least %d items" % (where, schema["minItems"]))
        if "maxItems" in schema and len(value) > schema["maxItems"]:
            problems.append("%s: at most %d items" % (where, schema["maxItems"]))
        if "items" in schema:
            for i, item in enumerate(value):
                validate(item, schema["items"], root, "%s[%d]" % (where, i), problems)
    if isinstance(value, dict):
        props = schema.get("properties", {})
        for key in schema.get("required", []):
            if key not in value:
                problems.append("%s: needs %s" % (where, key))
        if "minProperties" in schema and len(value) < schema["minProperties"]:
            problems.append("%s: needs at least %d key(s)" % (where, schema["minProperties"]))
        for key, item in value.items():
            if key in props:
                validate(item, props[key], root, "%s.%s" % (where, key), problems)
            elif schema.get("additionalProperties") is False:
                problems.append("%s: unknown key %r (allowed: %s)" % (where, key, ", ".join(sorted(props))))


def validate_collect(value, schema, root):
    problems = []
    validate(value, schema, root, "", problems)
    return problems


def schema_for(path):
    return "pinglycrawl.schema.json" if path.lower().endswith(".pinglycrawl.json") else "pinglytest.schema.json"


def t_validate_test(cfg, args):
    path = resolve(cfg, args.get("file"), "file", kind="file")
    kind = arg_str(args, "kind", allowed=("test", "crawl"))
    name = {"test": "pinglytest.schema.json", "crawl": "pinglycrawl.schema.json"}.get(kind) or schema_for(path)
    if os.path.getsize(path) > 1024 * 1024:
        raise ToolError("A test file is at most 1 MB.")
    with open(path, encoding="utf-8") as handle:
        text = handle.read()
    try:
        data = json.loads(text)
    except ValueError as error:
        return text_result(json.dumps({"file": shown(cfg, path), "valid": False, "schema": name, "problems": ["not valid JSON: %s" % error]}, indent=1))
    schema = load_schema(name)
    problems = []
    validate(data, schema, schema, "$", problems)
    for i, item in enumerate(data.get("objects", []) if isinstance(data, dict) else []):
        if isinstance(item, dict) and "file" in item and isinstance(item["file"], str):
            target = os.path.realpath(os.path.join(os.path.dirname(path), item["file"]))
            if not any(inside(target, root) for root in cfg.roots):
                problems.append("$.objects[%d].file: %s is outside the folders this server may use" % (i, item["file"]))
            elif not os.path.isfile(target):
                problems.append("$.objects[%d].file: %s is not there" % (i, item["file"]))
    answer = {"file": shown(cfg, path), "valid": not problems, "schema": "tools/agent/schemas/" + name, "problems": problems,
              "note": "The schema checks keys and types; pinglyscript checks the rest (ranges, names, script files) when it runs the test."}
    return text_result(json.dumps(answer, ensure_ascii=False, indent=1))


# ---- a starter test for a script

def literal_strings(source, function):
    return re.findall(r"\b%s\s*\(\s*\"((?:[^\"\\\n]|\\.){1,200})\"" % function, source)


def starter_test(source):
    """A first test file from what a script plainly does: a touch when it has touch_start, a chat line when it listens
    on a fixed channel, and the expectations no_errors plus the first fixed llOwnerSay text. A start to edit, not a test."""
    inputs, expect = [], []
    at = 1
    if re.search(r"\btouch_start\s*\(", source):
        inputs.append({"at": at, "type": "touch"})
        at += 1
    channels = re.findall(r"\bllListen\s*\(\s*(-?\d+)\s*,", source)
    if channels:
        inputs.append({"at": at, "channel": int(channels[0]), "text": "menu"})
        at += 1
    said = [s for s in literal_strings(source, "llOwnerSay") if not s.startswith("@")]
    if said:
        expect.append({"said": said[0].replace("\\\"", "\"")})
    if re.search(r"\bllDialog\s*\(", source):
        expect.append({"log": {"type": "dialog"}})
    expect.append({"no_errors": True})
    test = {"note": "Starter test written by pinglyscript_new_test: change the inputs and add expectations for what the script must do.",
            "seconds": max(5, at + 3)}
    if inputs:
        test["inputs"] = inputs
    test["expect"] = expect
    return test


def t_new_test(cfg, args):
    script = resolve(cfg, args.get("script"), "script", kind="file")
    if not script.lower().endswith(SCRIPT_SUFFIXES):
        raise ToolError("script must be a .lsl, .luau, .slua or .lua file.")
    with open(script, encoding="utf-8", errors="replace") as handle:
        source = handle.read(262144)
    test = starter_test(source)
    text = json.dumps(test, indent=2, ensure_ascii=False) + "\n"
    target = os.path.splitext(script)[0] + ".pinglytest.json"
    saved = None
    if arg_bool(args, "save"):
        if cfg.read_only:
            raise ToolError("The server runs with --read-only: it does not save files. Write the text yourself.")
        if os.path.exists(target):
            raise ToolError("%s is there already; it is never overwritten." % shown(cfg, target))
        with open(target, "x", encoding="utf-8", newline="\n") as handle:
            handle.write(text)
        saved = shown(cfg, target)
    answer = {"test_file": shown(cfg, target), "saved": saved is not None, "content": test,
              "next": "Run it: pinglyscript_run with script %s and test %s; then pinglyscript_suite on the folder." % (shown(cfg, script), shown(cfg, target))}
    return text_result(json.dumps(answer, ensure_ascii=False, indent=1))


# ---------------------------------------------------------------------------------------------- the tool list

def schema(props, required=()):
    return {"type": "object", "properties": props, "required": list(required), "additionalProperties": False}


PATH = {"type": "string", "description": "A path inside the server's folders (relative to the first one, or whole)"}
PATHS = {"anyOf": [{"type": "string"}, {"type": "array", "items": {"type": "string"}, "maxItems": MAX_FILES}], "description": "A path or a list of paths"}
MODE = {"type": "string", "enum": ["rlva", "rlv"], "description": "RLV dialect: rlva (Firestorm, default) or rlv (the RLV specification, Kokua)"}
READ = {"readOnlyHint": True, "destructiveHint": False, "idempotentHint": True, "openWorldHint": False}

TOOLS = [
    ("pinglyscript_version", t_version, "Which pinglyscript build answers (full version, commit, build time) and this server's folders. Name the full version in every answer you give about a script.",
     schema({}), READ),
    ("pinglyscript_capabilities", t_capabilities, "What this build can do: commands, finding codes, lint ids, expect keys, levels, how many LSL functions run, SLua support. Call it first in a new task.",
     schema({}), READ),
    ("pinglyscript_explain", t_explain, "Explains a finding code or lint id (for example listen-leak, expect-failed, rlv-unknown) in plain words, with how to fix it.",
     schema({"code": {"type": "string"}}, ["code"]), READ),
    ("pinglyscript_check", t_check, "Compiles LSL (.lsl) or SLua (.luau/.slua) scripts as Second Life does and adds lint warnings, without running them (level syntax-checked). Fix every error finding.",
     schema({"files": PATHS, "strict": {"type": "boolean", "description": "Warnings fail too"}, "language": {"type": "string", "enum": ["lsl", "slua"]}}, ["files"]), READ),
    ("pinglyscript_rlv", t_rlv, "Checks RLV lines (a .lsl script's llOwnerSay(\"@...\") text, or a text file of @ lines) against RLVa's source and the RLV specification (level source-checked).",
     schema({"files": PATHS, "mode": MODE, "strict": {"type": "boolean"}}, ["files"]), READ),
    ("pinglyscript_run", t_run, "Runs a script in the sandbox (a simulation with a simulated clock, not Second Life) with an optional test file (<name>.pinglytest.json: inputs and expect) and answers the event log, the findings and which expectations were met.",
     schema({"script": PATH, "test": PATH, "seconds": {"type": "number", "minimum": 0, "maximum": 3600}, "seed": {"type": "integer", "minimum": 0},
             "language": {"type": "string", "enum": ["lsl", "slua"]}, "mode": MODE,
             "max_log": {"type": "integer", "minimum": 0, "maximum": 200000, "description": "Log entries passed back (default 400)"}}), READ),
    ("pinglyscript_crawl", t_crawl, "Presses every button of every llDialog menu the script world shows, starting from an entry input (default a touch), and reports dialogs, findings and button coverage.",
     schema({"script": PATH, "test": PATH, "entry": {"description": "touch, touch:<object>, or an input object/JSON"},
             "textbox": {"type": "array", "items": {"type": "string"}, "description": "\"<part of the prompt>=<answer>\""},
             "max_runs": {"type": "integer", "minimum": 1, "maximum": 5000}, "mode": MODE}), READ),
    ("pinglyscript_scenario", t_scenario, "Runs .rlvtest scenarios (step by step, with expect lines between steps) against a folder of scripts.",
     schema({"paths": PATHS, "objects": PATH, "mode": MODE}, ["paths"]), READ),
    ("pinglyscript_compare", t_compare, "Runs two versions (two scripts or two test files) and compares start-up time, events, chat, link messages, RLV lines, dialogs, memory and findings.",
     schema({"old": PATH, "new": PATH, "seconds": {"type": "number", "minimum": 0, "maximum": 3600}, "mode": MODE}, ["old", "new"]), READ),
    ("pinglyscript_suite", t_suite, "Tests a whole project folder in one call (Test Center): check and rlv on every script, run on every <name>.pinglytest.json, crawl on every <name>.pinglycrawl.json, scenario on every .rlvtest. Stores results in <folder>/.pinglytest/ (git-ignored, never sent anywhere) unless no_store or --read-only.",
     schema({"folder": PATH, "changed": {"type": "boolean", "description": "Run only cases whose files changed (cache)"},
             "repeat": {"type": "integer", "minimum": 1, "maximum": 100, "description": "Also run every test file N times in shuffled script orders"},
             "seed": {"type": "integer", "minimum": 0}, "strict": {"type": "boolean"}, "no_store": {"type": "boolean"}}),
     {"readOnlyHint": False, "destructiveHint": False, "idempotentHint": True, "openWorldHint": False}),
    ("pinglyscript_cover", t_cover, "Code coverage of LSL scripts: runs the test files and shows which lines, branches, event handlers, functions, states and state changes they never reached (needs a build with the cover command).",
     schema({"script": PATH, "tests": PATHS, "min": {"type": "integer", "minimum": 0, "maximum": 100, "description": "Fail below this percent of lines run"},
             "seconds": {"type": "number", "minimum": 0, "maximum": 3600}, "mode": MODE}, ["tests"]), READ),
    ("pinglyscript_mutate", t_mutate, "Mutation test of LSL scripts: makes small changes on lines the tests run and lists the ones no test noticed (SURVIVED), so you can add the missing expectations. Slower: runs the tests once per change.",
     schema({"script": PATH, "tests": PATHS, "max": {"type": "integer", "minimum": 1, "maximum": 1000, "description": "Changes to try (default 40)"},
             "min_score": {"type": "integer", "minimum": 0, "maximum": 100}, "seconds": {"type": "number", "minimum": 0, "maximum": 3600}, "mode": MODE}, ["tests"]), READ),
    ("pinglyscript_states", t_states, "The state graph of LSL scripts: every state and state change, unreachable states; with a test file how often each change was taken.",
     schema({"files": PATHS, "test": PATH, "mode": MODE}, ["files"]), READ),
    ("pinglyscript_last_results", t_last_results, "Reads the newest stored suite result of a folder (.pinglytest/last.json) without running anything: which cases failed and with what command.",
     schema({"folder": PATH}), READ),
    ("pinglyscript_validate_test", t_validate_test, "Checks a test file (.pinglytest.json) or crawl file (.pinglycrawl.json) against the JSON Schema without running it: unknown keys, wrong types, missing script files.",
     schema({"file": PATH, "kind": {"type": "string", "enum": ["test", "crawl"]}}, ["file"]), READ),
    ("pinglyscript_new_test", t_new_test, "Writes a starter test file for a script (a touch if it has touch_start, a chat line if it listens on a fixed channel, no_errors and its first llOwnerSay text). With save it creates <name>.pinglytest.json next to the script, never over an existing file.",
     schema({"script": PATH, "save": {"type": "boolean"}}, ["script"]),
     {"readOnlyHint": False, "destructiveHint": False, "idempotentHint": False, "openWorldHint": False}),
]
HANDLERS = {name: handler for name, handler, _, _, _ in TOOLS}

RESOURCES = [
    ("pinglyscript://standard", "AI_TEST_STANDARD.md", "text/markdown", "The shared test standard every AI agent follows with pinglyscript"),
    ("pinglyscript://schema/pinglytest", os.path.join("schemas", "pinglytest.schema.json"), "application/schema+json", "JSON Schema of <name>.pinglytest.json"),
    ("pinglyscript://schema/pinglycrawl", os.path.join("schemas", "pinglycrawl.schema.json"), "application/schema+json", "JSON Schema of <name>.pinglycrawl.json"),
    ("pinglyscript://codes", "codes.json", "application/json", "Plain explanations of every finding code and lint id"),
]

INSTRUCTIONS = ("pinglyscript checks and runs Second Life scripts (LSL, SLua, RLV) in a sandbox. Follow the standard (resource "
                "pinglyscript://standard): name the full version (pinglyscript_version) in your answer; check every script and fix every error; "
                "rlv when it sends @ lines; write <name>.pinglytest.json next to the script (pinglyscript_new_test, pinglyscript_validate_test) "
                "with {\"no_errors\": true}; run it; crawl menus; finish with pinglyscript_suite on the folder. Say the level of each answer "
                "(syntax-checked, source-checked, simulated) and that a pass is the sandbox, not Second Life.")


def tool_list():
    return [{"name": name, "description": desc, "inputSchema": params, "annotations": notes} for name, _, desc, params, notes in TOOLS]


# ---------------------------------------------------------------------------------------------- the protocol

def handle(cfg, message):
    """One JSON-RPC message; gives the reply, or None for a notification."""
    if not isinstance(message, dict):
        return error_reply(None, -32600, "A request must be a JSON object.")
    mid = message.get("id")
    method = message.get("method")
    is_request = "id" in message
    params = message.get("params") or {}
    if not isinstance(method, str):
        return error_reply(mid, -32600, "No method.") if is_request else None
    if not is_request:
        return None                     # notifications/initialized, notifications/cancelled, ...
    if not isinstance(params, dict):
        return error_reply(mid, -32602, "params must be an object.")
    if method == "initialize":
        wanted = params.get("protocolVersion")
        return reply(mid, {"protocolVersion": wanted if wanted in PROTOCOLS else PROTOCOLS[0],
                           "capabilities": {"tools": {"listChanged": False}, "resources": {"listChanged": False}},
                           "serverInfo": {"name": SERVER_NAME, "version": SERVER_VERSION},
                           "instructions": INSTRUCTIONS})
    if method == "ping":
        return reply(mid, {})
    if method == "tools/list":
        return reply(mid, {"tools": tool_list()})
    if method == "resources/list":
        return reply(mid, {"resources": [{"uri": uri, "name": os.path.basename(rel), "mimeType": mime, "description": desc}
                                         for uri, rel, mime, desc in RESOURCES if os.path.isfile(os.path.join(HERE, rel))]})
    if method == "resources/read":
        uri = params.get("uri")
        for known, rel, mime, _ in RESOURCES:
            if uri == known and os.path.isfile(os.path.join(HERE, rel)):
                with open(os.path.join(HERE, rel), encoding="utf-8") as handle_:
                    return reply(mid, {"contents": [{"uri": uri, "mimeType": mime, "text": handle_.read()}]})
        return error_reply(mid, -32002, "Unknown resource: %s" % uri)
    if method == "prompts/list":
        return reply(mid, {"prompts": []})
    if method == "tools/call":
        name = params.get("name")
        args = params.get("arguments") or {}
        if name not in HANDLERS:
            return error_reply(mid, -32602, "Unknown tool: %s" % name)
        if not isinstance(args, dict):
            return error_reply(mid, -32602, "arguments must be an object.")
        try:
            return reply(mid, HANDLERS[name](cfg, args))
        except ToolError as error:
            return reply(mid, text_result(str(error), error=True))
        except Exception as error:      # a bug here must not stop the server: answer it as a tool error
            return reply(mid, text_result("Internal error in pinglyscript_mcp.py: %s: %s" % (type(error).__name__, error), error=True))
    return error_reply(mid, -32601, "Unknown method: %s" % method)


def reply(mid, value):
    return {"jsonrpc": "2.0", "id": mid, "result": value}


def error_reply(mid, code, text):
    return {"jsonrpc": "2.0", "id": mid, "error": {"code": code, "message": text}}


def serve(cfg, stdin, stdout):
    while True:
        line = stdin.readline(MAX_LINE + 1)
        if not line:
            return
        if len(line) > MAX_LINE:
            while line and not line.endswith(b"\n"):        # drop the rest of a line that is too long
                line = stdin.readline(MAX_LINE)
            answer = error_reply(None, -32600, "A request line is at most %d bytes." % MAX_LINE)
        else:
            text = line.decode("utf-8", "replace").strip()
            if not text:
                continue
            try:
                message = json.loads(text)
            except ValueError:
                answer = error_reply(None, -32700, "Not valid JSON.")
            else:
                if isinstance(message, list):           # a batch (protocol 2025-03-26)
                    answers = [a for a in (handle(cfg, m) for m in message) if a is not None]
                    answer = answers or None
                else:
                    answer = handle(cfg, message)
        if answer is not None:
            stdout.write((json.dumps(answer, ensure_ascii=False) + "\n").encode("utf-8"))
            stdout.flush()


def main(argv):
    cfg = Config(argv)
    if cfg.self_test:
        if not cfg.tool:
            print("pinglyscript not found (see --help)")
            return 1
        code, out, err = run_tool(cfg, ["--version"])
        print(out.strip() or err.strip())
        print("roots: %s" % ", ".join(cfg.roots))
        return code
    serve(cfg, sys.stdin.buffer, sys.stdout.buffer)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
