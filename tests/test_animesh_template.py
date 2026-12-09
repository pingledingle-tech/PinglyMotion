#!/usr/bin/env python3
"""The LSL Animesh template in examples/animesh/ (WP-32): it compiles with no warning (pinglyscript check --strict),
its test file passes (pinglyscript run), and the settings and edge cases run here: no animation in the object, a
stranger's touch with OWNER_ONLY, changing by itself every LOOP_SECONDS, not starting by itself, touch turned off,
a new animation in the contents and a new owner.
A pass is a result in the pinglyscript sandbox, a simulation, not in Second Life.
Usage: test_animesh_template.py <path of pinglyscript>
Licensed under the GNU General Public License version 2 or later."""
import json
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOL = os.path.abspath(sys.argv[1])
FOLDER = os.path.join(ROOT, "examples", "animesh")
SCRIPT = os.path.join(FOLDER, "animesh.lsl")
env = dict(os.environ, QT_QPA_PLATFORM="offscreen")
problems = []
cases = 0

BO = "bbbbbbbb-0000-0000-0000-000000000002"
TWO = [{"name": "Sit idle", "type": "animation"}, {"name": "Walk", "type": "animation"}]


def tool(*args, cwd=FOLDER):
    p = subprocess.run([TOOL, *args], capture_output=True, text=True, timeout=120, env=env, cwd=cwd)
    return p.returncode, p.stdout.replace("\r\n", "\n")


def passes(name, args, cwd=FOLDER):
    code, out = tool(*args, cwd=cwd)
    last = out.strip().splitlines()[-1] if out.strip() else ""
    if code != 0 or not last.startswith("RESULT") or "PASS" not in last:
        problems.append("%s: exit %d\n%s" % (name, code, out))


with open(SCRIPT, encoding="utf-8") as f:
    SOURCE = f.read()


def with_settings(**settings):
    """the template with some settings changed, as a user would change them"""
    text = SOURCE
    for key, value in settings.items():
        text, n = re.subn(r"^(\w+ %s = )[^;]+;" % key, lambda m: m.group(1) + value + ";", text, count=1, flags=re.M)
        if n != 1:
            problems.append("setting %s not found in animesh.lsl" % key)
    return text


def case(name, test, **settings):
    global cases
    cases += 1
    with tempfile.TemporaryDirectory() as tmp:
        script = os.path.join(tmp, "animesh.lsl")
        with open(script, "w", encoding="utf-8") as f:
            f.write(with_settings(**settings))
        path = os.path.join(tmp, "case.json")
        with open(path, "w", encoding="utf-8") as f:
            json.dump(test, f)
        passes(name, ["run", script, "--test", path], cwd=tmp)


passes("check animesh.lsl", ["check", "--strict", "animesh.lsl"])
passes("run animesh.pinglytest.json", ["run", "animesh.lsl", "--test", "animesh.pinglytest.json"])
passes("suite with the coverage goals", ["suite", ".", "--no-store"])
for want in ("animesh.lsl", "animesh.pinglytest.json", "pinglysuite.json", "README.md"):
    if not os.path.exists(os.path.join(FOLDER, want)):
        problems.append("missing examples/animesh/" + want)

# no animation in the object: it says what to do, plays nothing and a touch changes nothing
case("empty", {
    "seconds": 3, "inputs": [{"at": 1, "type": "touch"}],
    "expect": [{"log": {"t": 1, "type": "owner_say", "text": "Put an animation in this object's contents, and tick Animated Mesh in its Features."}},
               {"no_log": {"type": "object_animation", "op": "start"}}, {"no_errors": True}]})

# one animation: every touch plays it again (count == 1 is no special case)
case("single", {
    "seconds": 3, "inventory": [{"name": "Wag", "type": "animation"}], "inputs": [{"at": 1, "type": "touch"}],
    "expect": [{"log": {"t": 1, "type": "owner_say", "text": "Playing \"Wag\" (1 of 1)."}},
               {"log": {"t": 1, "type": "object_animation", "op": "start", "animation": "Wag"}}, {"no_errors": True}]})

# OWNER_ONLY: a stranger's touch changes nothing, the owner's does
case("owner only", {
    "seconds": 4, "inventory": TWO, "avatars": [{"name": "Bo Resident", "key": BO}],
    "inputs": [{"at": 1, "type": "touch", "name": "Bo Resident", "id": BO}, {"at": 2, "type": "touch"}],
    "expect": [{"said": "Playing \"Walk\" (2 of 2).", "exact": True},
               {"no_log": {"t": 1, "type": "object_animation", "op": "start", "animation": "Walk"}},
               {"log": {"t": 2, "type": "object_animation", "op": "start", "animation": "Walk"}},
               {"no_errors": True}]}, OWNER_ONLY="TRUE")

# a stranger may change it when OWNER_ONLY is FALSE (the default)
case("stranger", {
    "seconds": 3, "inventory": TWO, "avatars": [{"name": "Bo Resident", "key": BO}],
    "inputs": [{"at": 1, "type": "touch", "name": "Bo Resident", "id": BO}],
    "expect": [{"log": {"t": 1, "type": "object_animation", "op": "start", "animation": "Walk"}}, {"no_errors": True}]})

# LOOP_SECONDS: changes by itself, and the timer keeps running
case("loop", {
    "seconds": 5, "inventory": TWO,
    "expect": [{"log": {"t": 2, "type": "object_animation", "op": "start", "animation": "Walk"}},
               {"log": {"t": 4, "type": "object_animation", "op": "start", "animation": "Sit idle"}},
               {"timer": 2}, {"no_errors": True}]}, LOOP_SECONDS="2.0")

# START_PLAYING FALSE: nothing plays until the first touch, which plays the first animation
case("no start", {
    "seconds": 3, "inventory": TWO, "inputs": [{"at": 1, "type": "touch"}],
    "expect": [{"no_log": {"t": 0, "type": "object_animation", "op": "start"}},
               {"log": {"t": 1, "type": "object_animation", "op": "start", "animation": "Sit idle"}},
               {"no_errors": True}]}, START_PLAYING="FALSE")

# TOUCH_TO_CHANGE FALSE: a touch changes nothing
case("touch off", {
    "seconds": 3, "inventory": TWO, "inputs": [{"at": 1, "type": "touch"}],
    "expect": [{"no_log": {"type": "object_animation", "animation": "Walk"}}, {"no_errors": True}]},
    TOUCH_TO_CHANGE="FALSE")

# SAY_NAME FALSE: it plays without a word
case("quiet", {
    "seconds": 2, "inventory": TWO,
    "expect": [{"log": {"type": "object_animation", "op": "start", "animation": "Sit idle"}},
               {"not_said": "Playing"}, {"no_errors": True}]}, SAY_NAME="FALSE")

# new contents: starts again from the first animation; a new owner resets the script
case("changed", {
    "seconds": 4, "inventory": TWO,
    "inputs": [{"at": 1, "type": "touch"}, {"at": 2, "type": "changed", "change": 1}, {"at": 3, "type": "changed", "change": 128}],
    "expect": [{"log": {"t": 2, "type": "object_animation", "op": "start", "animation": "Sit idle"}},
               {"log": {"t": 3, "type": "state", "name": "default"}},
               {"no_errors": True}]})

if problems:
    print("\n\n".join(problems))
    sys.exit(1)
print("animesh template: all checks passed (1 script, 1 test file, %d cases; simulated, not Second Life)" % cases)
