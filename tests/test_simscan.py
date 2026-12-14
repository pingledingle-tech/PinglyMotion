#!/usr/bin/env python3
"""The Pingle Sim Analyzer HUD in examples/simscan/ (asked for by the project owner on 14 Dec 2026): both scripts
compile with no warning (pinglyscript check --strict), every test file passes (pinglyscript run), the scripts never
call a function that changes, returns, deletes or sends something (the HUD reads only), the report never holds
the region's name, and the folder has its manuals and licence.
A pass is a result in the pinglyscript sandbox, a simulation, not in Second Life.
Usage: test_simscan.py <path of pinglyscript>
Licensed under the GNU General Public License version 2 or later."""
import glob
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOL = os.path.abspath(sys.argv[1])
FOLDER = os.path.join(ROOT, "examples", "simscan")
SCRIPTS = ["simscan_core.lsl", "simscan_ui.lsl"]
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
if len(tests) < 5:
    problems.append("expected 5 test files in examples/simscan/tests, found %d" % len(tests))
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

if problems:
    print("\n\n".join(problems))
    sys.exit(1)
print("simscan: %d test files and the read-only rules passed (sandbox, not Second Life)" % len(tests))
