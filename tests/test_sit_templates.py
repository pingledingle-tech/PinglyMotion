#!/usr/bin/env python3
"""The LSL sit templates in examples/sit/ (WP-17): every template compiles with no warning (pinglyscript check
--strict), every *.pinglytest.json next to them passes (pinglyscript run), and a few edge cases run here: no
animation in the object, a touch from someone else, a second avatar on a pose ball that is taken.
A pass is a result in the pinglyscript sandbox, a simulation, not in Second Life.
Usage: test_sit_templates.py <path of pinglyscript>
Licensed under the GNU General Public License version 2 or later."""
import glob
import json
import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOL = os.path.abspath(sys.argv[1])
SIT = os.path.join(ROOT, "examples", "sit")
env = dict(os.environ, QT_QPA_PLATFORM="offscreen")
problems = []

ADA = "aaaaaaaa-0000-0000-0000-000000000001"
BO = "bbbbbbbb-0000-0000-0000-000000000002"


def tool(*args, cwd=SIT):
    p = subprocess.run([TOOL, *args], capture_output=True, text=True, timeout=120, env=env, cwd=cwd)
    return p.returncode, p.stdout.replace("\r\n", "\n")


def passes(name, args, cwd=SIT):
    code, out = tool(*args, cwd=cwd)
    last = out.strip().splitlines()[-1] if out.strip() else ""
    if code != 0 or not last.startswith("RESULT") or "PASS" not in last:
        problems.append("%s: exit %d\n%s" % (name, code, out))


# every template compiles, with no lint warning either
scripts = sorted(glob.glob(os.path.join(SIT, "*.lsl")))
if len(scripts) < 2:
    problems.append("examples/sit should hold the pose ball and furniture templates, found: %s" % scripts)
for path in scripts:
    passes("check " + os.path.basename(path), ["check", "--strict", os.path.basename(path)])

# every test file next to them passes: name.pinglytest.json is the test of name.lsl, or has its own objects
tests = sorted(glob.glob(os.path.join(SIT, "*.pinglytest.json")))
for path in tests:
    base = os.path.basename(path)
    with open(path, encoding="utf-8") as f:
        data = json.load(f)
    if not data.get("expect"):
        problems.append("%s has no expectations" % base)
    script = base[: -len(".pinglytest.json")] + ".lsl"
    if "objects" in data:
        passes("run " + base, ["run", "--test", base])
    elif os.path.exists(os.path.join(SIT, script)):
        passes("run " + base, ["run", script, "--test", base])
    else:
        problems.append("%s: no %s next to it and no objects" % (base, script))
for want in ("poseball.pinglytest.json", "furniture.pinglytest.json", "couple.pinglytest.json"):
    if not os.path.exists(os.path.join(SIT, want)):
        problems.append("missing examples/sit/" + want)


def case(name, script, test):
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "case.json")
        with open(path, "w", encoding="utf-8") as f:
            json.dump(test, f)
        passes(name, ["run", os.path.join(SIT, script), "--test", path], cwd=tmp)


avatars = [{"name": "Ada Resident", "key": ADA}, {"name": "Bo Resident", "key": BO}]

# no animation in the object: both templates say so and play nothing when someone sits
for script in ("poseball.lsl", "furniture.lsl"):
    case("empty " + script, script, {
        "seconds": 3, "avatars": avatars,
        "inputs": [{"at": 1, "type": "sit", "name": "Bo Resident", "id": BO}],
        "expect": [{"said": "Put "}, {"no_log": {"type": "animation_start"}},
                   {"no_log": {"type": "permissions"}}, {"no_errors": True}]})

# furniture: a touch before anyone sits explains how to sit; a stranger's touch gives no menu; the owner's does
case("furniture touches", "furniture.lsl", {
    "seconds": 8, "avatars": avatars,
    "inventory": [{"name": "Sit A", "type": "animation"}, {"name": "Sit B", "type": "animation"}],
    "inputs": [
        {"at": 1, "type": "touch", "name": "Ada Resident", "id": ADA},
        {"at": 2, "type": "sit", "name": "Bo Resident", "id": BO},
        {"at": 4, "type": "touch", "name": "Ada Resident", "id": ADA},
        {"at": 5, "type": "touch"},
        {"at": 7, "type": "dialog", "button": "Sit B"}],
    "expect": [
        {"said": "Sit on me first"},
        {"log": {"type": "dialog", "to": BO}},
        {"no_log": {"type": "dialog", "to": ADA}},
        {"log": {"type": "animation_start", "name": "Sit B"}},
        {"no_errors": True}]})

# pose ball: a second avatar on a taken ball gets no sit target and changes nothing; the first keeps the pose
case("poseball taken", "poseball.lsl", {
    "seconds": 6, "avatars": avatars,
    "inventory": [{"name": "Pose", "type": "animation"}],
    "inputs": [
        {"at": 1, "type": "sit", "name": "Bo Resident", "id": BO},
        {"at": 2, "type": "sit", "name": "Ada Resident", "id": ADA},
        {"at": 3, "type": "stand", "id": ADA}],
    "expect": [
        {"log": {"type": "animation_start", "name": "Pose"}},
        {"no_log": {"type": "animation_stop", "name": "Pose"}},
        {"no_errors": True}]})

if problems:
    print("\n\n".join(problems))
    sys.exit(1)
print("sit templates: all checks passed (%d scripts, %d test files, 4 edge cases; simulated, not Second Life)"
      % (len(scripts), len(tests)))
