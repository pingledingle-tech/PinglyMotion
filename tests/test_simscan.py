#!/usr/bin/env python3
"""The Pingle Sim Analyzer HUD in examples/simscan/ (asked for by the project owner on 14 Dec 2026, version 1.1 on
19 Dec 2026, version 1.2 the same night): the five scripts compile with no warning (pinglyscript check --strict), every test file passes
(pinglyscript run), the scripts never call a function that changes, returns, deletes or sends something (the HUD
reads only), the report never holds the region's name, the folder has its manuals and licence, and the export's
SLM lines fit in a chat message and are read and joined by tools/slmeasure/slmformat.py (parse_scan), also when
lines are lost, doubled or garbled; version 1.2's lines of what avatars wear and of the owner pass (SA, SN, SW) are
read too, and the guide's chat messages fit.
A pass is a result in the pinglyscript sandbox, a simulation, not in Second Life.
Usage: test_simscan.py <path of pinglyscript>
Licensed under the GNU General Public License version 2 or later."""
import glob
import hashlib
import json
import os
import random
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOL = os.path.abspath(sys.argv[1])
FOLDER = os.path.join(ROOT, "examples", "simscan")
SCRIPTS = ["simscan_core.lsl", "simscan_ui.lsl", "simscan_land.lsl", "simscan_export.lsl", "simscan_people.lsl"]
sys.path.insert(0, os.path.join(ROOT, "tools", "slmeasure"))
import slmformat  # noqa: E402
env = dict(os.environ, QT_QPA_PLATFORM="offscreen")
problems = []

# functions that change the region, other people's things or send data out: the HUD must never call them
FORBIDDEN = [
    "llDie", "llDerezObject", "llReturnObjectsByID", "llReturnObjectsByOwner", "llRezObject", "llRezAtRoot",
    "llRezObjectWithParams", "llSetRegionPos", "llRemoteLoadScriptPin", "llGiveInventory", "llGiveInventoryList",
    "llGiveMoney", "llTransferLindenDollars", "llHTTPRequest", "llEmail", "llInstantMessage", "llRegionSay",
    "llRegionSayTo", "llShout", "llSay", "llWhisper", "llEjectFromLand", "llAddToLandBanList",
    "llAddToLandPassList", "llTeleportAgentHome", "llTeleportAgentGlobalCoords", "llModifyLand",
    "llSetParcelMusicURL", "llParcelMediaCommandList", "llManageEstateAccess", "llRequestURL",
    "llRequestSecureURL", "llCreateLink", "llBreakLink", "llSetLinkPrimitiveParamsFast", "llPushObject",
]


def tool(*args):
    p = subprocess.run([TOOL, *args], capture_output=True, text=True, timeout=600, env=env, cwd=FOLDER)
    return p.returncode, p.stdout.replace("\r\n", "\n")


def passes(name, args):
    code, out = tool(*args)
    last = out.strip().splitlines()[-1] if out.strip() else ""
    if code != 0 or not last.startswith("RESULT") or "PASS" not in last:
        problems.append("%s: exit %d\n%s" % (name, code, out[-3000:]))


passes("check --strict", ["check", "--strict", *SCRIPTS])
tests = sorted(glob.glob(os.path.join(FOLDER, "tests", "*.pinglytest.json")))
if len(tests) < 10:
    problems.append("expected 10 test files in examples/simscan/tests, found %d" % len(tests))
for path in tests:
    passes("run " + os.path.basename(path), ["run", "--test", os.path.relpath(path, FOLDER)])

for name in SCRIPTS:
    with open(os.path.join(FOLDER, name), encoding="utf-8") as f:
        code = re.sub(r"//[^\n]*", "", f.read())
    for func in FORBIDDEN:
        if re.search(r"\b%s\s*\(" % func, code):
            problems.append("%s calls %s: the HUD must only read" % (name, func))
    if "llGetRegionName" in code:
        problems.append("%s reads the region's name: it must stay out of the report" % name)
    # the only teleport is the owner's own tour, after the owner said yes
    for m in re.finditer(r"llTeleportAgent\s*\(([^,]+),", code):
        if m.group(1).strip() != "llGetOwner()":
            problems.append("%s teleports someone else: %s" % (name, m.group(0)))

for want in ("README.md", "LES_MEG.md", "BUILD.md", "BYGG_HUD.md", "AI_PROMPT.md", "LATER.md", "LICENSE.txt",
             "pinglysuite.json"):
    if not os.path.exists(os.path.join(FOLDER, want)):
        problems.append("missing examples/simscan/" + want)
with open(os.path.join(FOLDER, "LICENSE.txt"), encoding="utf-8") as f:
    if "Pingle" not in f.read():
        problems.append("LICENSE.txt does not credit Pingle")


# the export: every chat message fits (at most 1024 bytes in Second Life), and slmformat.parse_scan reads it
code, out = tool("run", "--test", os.path.join("tests", "export_alone.pinglytest.json"), "--json")
said = [e["text"] for e in json.loads(out)["answer"]["log"]
        if e.get("type") == "owner_say" and e.get("script") == "simscan_export"]
for text in said:
    if len(text.encode("utf-8")) > 1000:
        problems.append("an export chat message has %d bytes (at most 1000)" % len(text.encode("utf-8")))
log = "\n".join("[23:01] Sim Analyzer: " + t for t in said)          # as a viewer's chat log keeps them
scan = slmformat.parse_scan(log)
OWNER = hashlib.sha256(b"test-salt" b"a2e76fcd-9360-4f6d-a924-000000000001").hexdigest()[:8]
bed = scan["objects"].get("1a000001-0000-4000-8000-000000000001", {})
checks = [
    (len(scan["objects"]), 16), (len(scan["parcels"]), 2), (len(scan["cells"]), 3), (scan["problems"], []),
    ([p["complete"] for p in scan["parts"]], [True, True, True]), ([p["taken_out"] for p in scan["parts"]], ["0", "1", "0"]),
    (bed.get("owner"), OWNER), (bed.get("name"), "Bed; big"),
    (bed.get("parcel_key"), "5a7d0000-0000-4000-8000-000000000001"),
    (scan["objects"].get("1a000003-0000-4000-8000-000000000003", {}).get("name"), "Kjøkkenbenk æøå ☃"),
    (slmformat.scan_summary(scan)["area_found"], 65536), (slmformat.scan_summary(scan)["area_missing"], 0),
    (slmformat.scan_summary(scan)["li_total"], 80), (slmformat.scan_summary(scan)["scripts"], 50),
    (slmformat.bands_of(scan["cells"]["0"]), [0, 1]), (scan["region"]["unix"], "1767225640"),
]
# the same log twice (pasted again, as on 19 Dec): every part counts once
twice = slmformat.parse_scan(log + "\n" + log)
checks += [(twice["repeated"], 3), (len(twice["objects"]), 16), (len(twice["parts"]), 3)]
# a lost line: the part is not complete and the reader says so
lost = slmformat.parse_scan("\n".join(l for l in log.splitlines() if "Chair 4," not in l))
checks += [([p["complete"] for p in lost["parts"]], [False, False, True]), (len(lost["problems"]), 2)]
# a newer export wins for an object, and parcels are joined by key after a Clear gave them new numbers
newer = log + "\n" + "\n".join([
    "SLM|SH|1|simscan|1767300000|1|" + ",".join(slmformat.OBJECT_FIELDS),
    "SLM|SG|simscan|1767300000,Estate / Full Region,30000,1.000000,1,1,30000,65536,1,1,0",
    "SLM|SP|simscan|7,5a7d0000-0000-4000-8000-000000000001,2,2,49152,31,750,%s,0" % OWNER,
    "SLM|SC|simscan|0,2,4,1",
    "SLM|SO|simscan|1a000001-0000-4000-8000-000000000001,Bed; big,%s,-,7,40,60,22,30,30,1,1,1920,12,30,2024-05-01,0,1,1" % OWNER,
    "SLM|SE|simscan|1767300000|1|1|0"])
joined = slmformat.parse_scan(newer)
checks += [(joined["objects"]["1a000001-0000-4000-8000-000000000001"]["scripts"], "30"),
           (joined["objects"]["1a000001-0000-4000-8000-000000000001"]["parcel_key"], "5a7d0000-0000-4000-8000-000000000001"),
           (len(joined["parcels"]), 2), (joined["parcels"]["5a7d0000-0000-4000-8000-000000000001"]["li_total"], "31"),
           (joined["cells"]["0"]["state"], "1"), (slmformat.bands_of(joined["cells"]["0"]), [0, 1, 2, 32]),
           (joined["region"]["region_max_prims"], "30000")]
for got, expected in checks:
    if got != expected:
        problems.append("parse_scan: got %r, expected %r" % (got, expected))
# version 1.2: the five scripts with two avatars; every chat message of the export and the guide fits, and the
# reader finds what avatars wear (numbers only) and the owner pass
code, out = tool("run", "--test", os.path.join("tests", "people_hud.pinglytest.json"), "--json")
said = [e for e in json.loads(out)["answer"]["log"] if e.get("type") == "owner_say"]
for e in said:
    if len(e["text"].encode("utf-8")) > 1024:
        problems.append("a chat message of %s has %d bytes (at most 1024)" % (e.get("script"), len(e["text"].encode("utf-8"))))
people = slmformat.parse_scan("\n".join("[23:30] Sim Analyzer: " + e["text"] for e in said
                                        if e.get("script") == "simscan_export"))
summary = slmformat.scan_summary(people)
checks = [(people["problems"], []), (len(people["avatars"]), 2), (people["avatars"][0]["running"] if people["avatars"] else "", "2"),
          (people["avatars"][0]["hud_running"] if people["avatars"] else "", "6"), (summary["worn_running"], 5),
          (summary["hud_running"], 8), (summary["stopped"], 3), ((people["owner_pass"] or {}).get("read"), "1"),
          (OWNER in people["owners"].get("5a7d0000-0000-4000-8000-000000000001", {}), True)]
# an older export keeps its owner pass; a newer reading of the avatars wins; an SA line with a column missing is a problem
older = "\n".join(["SLM|SH|2|simscan|1767000000|1|" + ",".join(slmformat.OBJECT_FIELDS),
                   "SLM|SA|simscan|1,9,9,9,9,9,0,0,9,1767000000", "SLM|SN|simscan|3,3,0,2,40,1767999999",
                   "SLM|SW|simscan|9,aaaa0001,30", "SLM|SW|simscan|9,bbbb0002,10", "SLM|SA|simscan|1,2,3",
                   "SLM|SE|simscan|1767000000|1|0|0"])
both = slmformat.parse_scan(older + "\n" + "\n".join("[23:30] Sim Analyzer: " + e["text"] for e in said
                                                     if e.get("script") == "simscan_export"))
checks += [(len(both["avatars"]), 2), (both["owner_pass"]["unix"], "1767999999"), (both["owners"], {"#9": {"aaaa0001": 30, "bbbb0002": 10}}),
           (slmformat.scan_summary(both)["owners_li"], 40), (slmformat.scan_summary(both)["owners"], 2), (len(both["problems"]), 1)]
for got, expected in checks:
    if got != expected:
        problems.append("parse_scan (1.2): got %r, expected %r" % (got, expected))

# garbled lines (cut, letters lost or doubled, columns moved) never make the reader fail
rnd = random.Random(19122026)
lines = log.splitlines()
for _ in range(3000):
    garbled = []
    for line in lines:
        if rnd.random() < 0.3 and line:
            i = rnd.randrange(len(line))
            line = rnd.choice([line[:i], line[:i] + line[i + 1:], line[:i] + rnd.choice("|,\n;SLM0-") + line[i:]])
        garbled.append(line)
    try:
        slmformat.parse_scan("\n".join(garbled))
    except Exception as e:  # noqa: BLE001 - any exception is a fault here
        problems.append("parse_scan failed on garbled lines: %r" % e)
        break

if problems:
    print("\n\n".join(problems))
    sys.exit(1)
print("simscan: %d test files and the read-only rules passed (sandbox, not Second Life)" % len(tests))
