#!/usr/bin/env python3
"""Writes the JSON Schemas for pinglyscript test files (AI agent kit, WP-08 item 32):

  tools/agent/schemas/pinglytest.schema.json    <name>.pinglytest.json, the test file of `pinglyscript run --test`
  tools/agent/schemas/pinglycrawl.schema.json   <name>.pinglycrawl.json, the file of `pinglyscript crawl --test`

The options of a run come from the lsl_run parameters in tools/mcp/commands.json (generated from src/controlapi.cpp),
plus the options pinglyscript takes that commands.json does not describe, plus the keys only a test file has. The
top level and the expectations are strict (pinglyscript refuses an unknown key there too); inputs and objects stay open,
because their fields depend on the input type. tests/test_pinglyscript_mcp.py checks that the files are up to date and
that the top-level keys are exactly the ones pinglyscript itself accepts.

Usage: make_schemas.py [--check]     --check: only say whether the files are up to date (exit 1 when not)
Licensed under the GNU General Public License version 2 or later."""
import copy
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
COMMANDS = os.path.join(ROOT, "tools", "mcp", "commands.json")
OUT = os.path.join(HERE, "schemas")
BASE_URL = "https://github.com/pingledingle-tech/PinglyMotion/blob/main/tools/agent/schemas/"

# lsl_run parameters that a test file cannot give (the script comes from the command line or "objects")
NOT_IN_TEST_FILE = {"source", "file", "expect", "rlv", "log_types"}

# options pinglyscript's run takes that commands.json has no description of (docs/SCRIPT_CLI.md, docs/CONTROL.md)
EXTRA_OPTIONS = {
    "avatars": {"type": "array", "items": {"type": "object"},
                "description": "Other avatars in the region: name, key, position, velocity, rotation, in_group, height, online, login, logout, friend, balance, rlv (true, \"rlv\" or \"rlva\": the avatar wears its own RLV viewer)"},
    "experience": {"type": "object", "description": "The experience the scripts run in (docs/CONTROL.md, experiences)"},
    "estate": {"type": "object", "description": "The estate the region belongs to (docs/CONTROL.md)"},
    "script_memory": {"type": "integer", "description": "65536: a script that goes over its memory limit stops as in Second Life (Stack-Heap Collision); without it the sandbox only warns"},
    "rlv_folders": {"description": "The #RLV folder of the owner's viewer for @getinv, @findfolder and the folder force commands (docs/SCRIPT_LAB.md, Kokua findings)"},
    "log_limit": {"type": "integer", "minimum": 2000, "maximum": 200000, "description": "Keep at most this many log entries (default 200000 in pinglyscript)"},
    "balance": {"type": "integer", "description": "The owner's L$ at the start; with balances, payments move simulated L$ (no real L$ ever moves)"},
    "start_delay": {"type": "number", "minimum": 0, "maximum": 60, "description": "Simulated seconds before the one script starts (link messages sent before are lost, as in Second Life)"},
    "language": {"enum": ["lsl", "slua"], "description": "The language of the script when the file name does not say it"},
    "copy": {"type": "boolean", "description": "The object's copy permission (default true)"},
    "modify": {"type": "boolean", "description": "The object's modify permission (default true)"},
    "transfer": {"type": "boolean", "description": "The object's transfer permission (default true)"},
    "next_owner": {"type": "object", "properties": {"copy": {"type": "boolean"}, "modify": {"type": "boolean"}, "transfer": {"type": "boolean"}},
                   "additionalProperties": False,
                   "description": "The next owner's permissions, for example {\"copy\": true, \"modify\": true, \"transfer\": true} for a full-permission product"},
    # wave 2 of the test platform (WP-08 tasks 36 and 37, docs/SCRIPT_CLI.md)
    "chaos": {"type": "object", "properties": {"seed": {"type": "integer", "minimum": 0}, "faults": {"type": "array", "items": {"enum": ["reset", "region_restart", "relog", "permissions", "replies"]}},
                                               "count": {"type": "integer", "minimum": 0}, "from": {"type": "number"}, "until": {"type": "number"}},
              "additionalProperties": False,
              "description": "Faults at random times from a seed: script resets, region restarts, relogs, random permission and RLV/dataserver answers; the same seed gives the same run (--chaos N sets the seed)"},
    "contracts": {"type": "array", "items": {"type": "object"},
                  "description": "Rules for the link messages or chat between scripts: name, link_message {num, from} or chat {channel, from}, text (a regular expression), parts {separator, min, max}, id, required; a broken or unused contract is an error"},
    "memory_curve": {"type": "number", "minimum": 1,
                     "description": "Sample every script's memory and open listeners every so many simulated seconds; memory-growing and listens-growing warn when they only grow"},
    # 15 Dec 2026: time like a real region (docs/SCRIPT_LAB.md, "Time like a real region")
    "timing": {"anyOf": [{"enum": ["sl", "plain"]},
                         {"type": "object", "properties": {"frames": {"type": "boolean"}, "script_time": {"type": "boolean"},
                                                           "timer_late": {"anyOf": [{"type": "boolean"}, {"type": "object"}]},
                                                           "dips": {"anyOf": [{"type": "boolean"}, {"type": "object"}]},
                                                           "seed": {"type": "integer", "minimum": 0}},
                          "additionalProperties": False}],
               "description": "How time behaves, from measurements in Second Life: \"sl\" (all on), \"plain\" (exact times as before 15 Dec 2026) or {frames, script_time, timer_late, dips, seed}; frames and script_time are on by default"},
}

# keys only a run test file has
TEST_KEYS = {
    "note": {"type": "string", "description": "Free text, ignored"},
    "mode": {"enum": ["rlva", "rlv"], "description": "The RLV dialect for the run: rlva (Firestorm, default) or rlv (the RLV specification, Kokua); --mode wins"},
    "log_types": {"type": "array", "items": {"type": "string"},
                  "description": "Print only the log entries of these types, for example [\"owner_say\", \"dialog\"]; expectations still read the whole log"},
    "rlv": {"anyOf": [{"type": "boolean"}, {"const": "used"}],
            "description": "The rlv block of the --json answer: true (default), false (left out) or \"used\""},
}

# the expectation keys (docs/SCRIPT_CLI.md, "Test files for run"); pinglyscript refuses any other key
EXPECT = {
    "said": {"type": "string", "description": "A chat line contains this text (any case); with exact: the same text"},
    "not_said": {"type": "string", "description": "No chat line contains this text"},
    "exact": {"type": "boolean", "description": "With said / not_said: the whole line must be equal"},
    "log": {"type": "object", "description": "A log entry has every field given, for example {\"type\": \"dialog\", \"buttons\": [\"Lock\"]}"},
    "no_log": {"type": "object", "description": "No log entry matches"},
    "state": {"type": "string", "description": "The script's state at the end (one script only)"},
    "stopped": {"type": "boolean", "description": "The script has (true) or has not (false) stopped"},
    "timer": {"type": "number", "description": "The timer interval at the end (one script only)"},
    "listens": {"type": "integer", "description": "The number of open listens at the end (one script only)"},
    "restriction": {"type": "string", "description": "This RLV restriction is held at the end, for example detach"},
    "no_restriction": {"type": "string", "description": "This RLV restriction is not held at the end"},
    "avatar": {"type": "string", "description": "With restriction, no_restriction, balance, inventory: the avatar (name or key)"},
    "linkset_data": {"type": "object", "description": "The object's Linkset Data has these keys and values"},
    "object": {"type": "string", "description": "With linkset_data, owner, inventory: the object (default the first)"},
    "dialog_buttons": {"type": "array", "items": {"type": "string"}, "description": "The buttons of the last llDialog, in order"},
    "no_errors": {"const": True, "description": "No run-time error, debug-channel error, rejected input or refused RLV line"},
    "max_memory": {"type": "integer", "minimum": 0, "description": "No script's peak memory is higher (bytes)"},
    "no_memory_warning": {"const": True, "description": "No script came within 20 percent of its memory limit"},
    "balance": {"type": "integer", "description": "The owner (or avatar) has this many L$ at the end"},
    "owner": {"type": "string", "description": "The object is owned by this avatar at the end (name or key)"},
    "inventory": {"type": "string", "description": "An item of this name is in the inventory at the end (owner's, avatar's or object's)"},
    "note": {"type": "string", "description": "Free text, ignored"},
}

# the fields of a crawl file (src/scriptlab/lsl/crawl.cpp, docs/SCRIPT_CLI.md "Press every menu button")
CRAWL_KEYS = {
    "entry": {"type": "array", "minItems": 1, "maxItems": 20, "items": {"type": "object"},
              "description": "1 to 20 inputs that open the first menu, for example [{\"type\": \"touch\", \"object\": \"hud\"}]; an at is the earliest time"},
    "textbox": {"type": "array", "items": {"type": "object", "properties": {"prompt": {"type": "string"}, "text": {"type": "string"}},
                                           "required": ["prompt", "text"], "additionalProperties": False},
                "description": "Answers for text boxes whose message contains prompt"},
    "same": {"type": "array", "items": {"type": "object", "properties": {"text": {"type": "string"}, "as": {"type": "string"}},
                                        "required": ["text", "as"], "additionalProperties": False},
             "description": "Texts that count as the same when two dialogs are compared, for example [x] as [ ]"},
    "close": {"type": "array", "items": {"type": "string"}, "description": "Button words that close a menu (defaults Close, Cancel, Exit, ...)"},
    "back": {"type": "array", "items": {"type": "string"}, "description": "Button words that go back (defaults Back, Main, Menu, ...)"},
    "max_runs": {"type": "integer", "minimum": 1, "maximum": 5000, "description": "Default 500"},
    "max_depth": {"type": "integer", "minimum": 1, "maximum": 30, "description": "Default 10"},
    "step": {"type": "number", "description": "Simulated seconds between presses, default 2"},
    "chain": {"type": "integer", "minimum": 1, "maximum": 100, "description": "New presses in one run, default 20; 1 presses every button in a fresh run"},
    "no_close": {"enum": ["summary", "each", "off"], "description": "How dialog-no-close is reported (default summary)"},
    "snapshot": {"type": "boolean", "description": "Start the world once and begin every run from a copy (default true; checked against fresh runs first)"},
}


def lsl_run_parameters():
    with open(COMMANDS, encoding="utf-8") as handle:
        commands = json.load(handle)["commands"]
    return next(c for c in commands if c["name"] == "lsl_run")["parameters"]


def options():
    """The run options a test file may give, with their schema."""
    props = {k: copy.deepcopy(v) for k, v in lsl_run_parameters().items() if k not in NOT_IN_TEST_FILE}
    for key, value in EXTRA_OPTIONS.items():
        props.setdefault(key, value)
    # commands.json lists only the first input types; pinglyscript takes more (time_jump, take, rez, copy, give,
    # relay_release, relay_ping, collision, ...), so the schema does not limit "type": the tool itself checks it
    kind = props.get("inputs", {}).get("items", {}).get("properties", {}).get("type")
    if isinstance(kind, dict) and "enum" in kind:
        kind["description"] = "The input type: chat (default), touch, dialog, textbox, attach, detach, changed, sit, stand, control, money, http_request, email, time_jump, take, rez, copy, give, relay_release, relay_ping and more (docs/CONTROL.md); pinglyscript checks it"
        del kind["enum"]
    return props


def expectation():
    return {"type": "object", "minProperties": 1, "properties": EXPECT, "additionalProperties": False}


def schemas():
    run_props = dict(options())
    run_props.update(TEST_KEYS)
    run_props["expect"] = {"type": "array", "maxItems": 200, "items": {"$ref": "#/$defs/expectation"},
                           "description": "Expectations, checked once at the end of the run; all must be met"}
    test = {
        "$schema": "https://json-schema.org/draft/2020-12/schema",
        "$id": BASE_URL + "pinglytest.schema.json",
        "title": "pinglyscript test file (<name>.pinglytest.json)",
        "description": "The test file of `pinglyscript run --test` (docs/SCRIPT_CLI.md, 'Test files for run'). Generated by tools/agent/make_schemas.py: do not edit by hand. A pass is a result in the sandbox, not in Second Life.",
        "type": "object",
        "properties": dict(sorted(run_props.items())),
        "additionalProperties": False,
        "$defs": {"expectation": expectation()},
    }
    crawl_props = dict(options())
    crawl_props.update({k: v for k, v in TEST_KEYS.items() if k in ("note", "mode")})
    crawl_props.update(CRAWL_KEYS)
    for key in ("expect", "log_types", "rlv"):    # a run test file can be crawled as it is: these are left out
        crawl_props[key] = {"description": "Left out by crawl (a run test file can be crawled as it is)"}
    crawl = {
        "$schema": "https://json-schema.org/draft/2020-12/schema",
        "$id": BASE_URL + "pinglycrawl.schema.json",
        "title": "pinglyscript crawl file (<name>.pinglycrawl.json)",
        "description": "The file of `pinglyscript crawl --test` (docs/SCRIPT_CLI.md, 'Press every menu button: crawl'). Generated by tools/agent/make_schemas.py: do not edit by hand.",
        "type": "object",
        "properties": dict(sorted(crawl_props.items())),
        "additionalProperties": False,
    }
    return {"pinglytest.schema.json": test, "pinglycrawl.schema.json": crawl}


def text_of(schema):
    return json.dumps(schema, indent=2, ensure_ascii=False, sort_keys=False) + "\n"


def main(argv):
    check = "--check" in argv
    stale = []
    for name, schema in schemas().items():
        path = os.path.join(OUT, name)
        want = text_of(schema)
        have = open(path, encoding="utf-8").read() if os.path.exists(path) else None
        if have == want:
            continue
        stale.append(name)
        if not check:
            os.makedirs(OUT, exist_ok=True)
            with open(path, "w", encoding="utf-8", newline="\n") as handle:
                handle.write(want)
    if check and stale:
        print("out of date: %s (run python3 tools/agent/make_schemas.py)" % ", ".join(stale))
        return 1
    print("schemas %s" % ("up to date" if not stale else "written: " + ", ".join(stale)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
