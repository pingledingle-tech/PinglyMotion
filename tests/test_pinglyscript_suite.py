#!/usr/bin/env python3
"""pinglyscript suite (the Test Center core, WP-08 item 30): what it finds, the exact lines and exit codes, the store
in .pinglytest/ (cache, run files, last.json, last.junit.xml, .gitignore), --changed, --repeat with shuffled orders,
--json, --junit, --no-store, pinglysuite.json (exclude, expect_fail, objects, strict, mode, coverage), --cover, --mutate
(WP-08 item 31) and run --seed, on copies of
the folders in tests/pinglysuite/ and rlv-tools-template/.
Usage: test_pinglyscript_suite.py <path of pinglyscript>
Licensed under the GNU General Public License version 2 or later."""
import json
import os
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOL = os.path.abspath(sys.argv[1])
SRC = os.path.join(ROOT, "tests", "pinglysuite")
TEMPLATE = os.path.join(ROOT, "rlv-tools-template")
SIM = "Simulation: a sandbox with a simulated clock, not Second Life. Test the final scripts in Second Life too."
problems = []


def run(cwd, *args):
    env = dict(os.environ, QT_QPA_PLATFORM="offscreen")
    p = subprocess.run([TOOL, *args], capture_output=True, text=True, timeout=300, cwd=cwd, env=env)
    return p.returncode, p.stdout.replace("\r\n", "\n").splitlines()


def want(cond, text):
    if not cond:
        problems.append(text)


def same(got, expected, what):
    want(got == expected, "%s:\n--- got\n%s\n--- expected\n%s" % (what, "\n".join(got), "\n".join(expected)))


def without_results_line(out):
    return [l for l in out if not l.startswith("Results: ")]


with tempfile.TemporaryDirectory() as tmp:
    for name in ("project", "order", "failing", "covered"):
        shutil.copytree(os.path.join(SRC, name), os.path.join(tmp, name))

    # ---- a project that passes: check, rlv for the script with an RLV line, run for the test file in tests/ ----
    code, out = run(tmp, "suite", "project")
    want(code == 0, "project: exit %d" % code)
    same(without_results_line(out), [
        "PASS check cuff.lsl (0 errors, 0 warnings)",
        "PASS rlv cuff.lsl (0 errors, 0 warnings)",
        "PASS check door.lsl (0 errors, 0 warnings)",
        "PASS run tests/door.pinglytest.json (0 errors, 0 warnings)",
        SIM,
        "RESULT suite: PASS (4 cases: 4 passed, 0 failed; 4 ran, 0 from the cache) [simulated, source-checked, syntax-checked]",
    ], "project, first run")
    results = [l for l in out if l.startswith("Results: ")]
    want(len(results) == 1 and results[0].startswith("Results: project/.pinglytest/runs/") and results[0].endswith(".json, project/.pinglytest/last.junit.xml"),
         "results line: %s" % results)
    store = os.path.join(tmp, "project", ".pinglytest")
    for f in (".gitignore", "cache.json", "last.json", "last.junit.xml"):
        want(os.path.isfile(os.path.join(store, f)), "store lacks " + f)
    with open(os.path.join(store, ".gitignore"), encoding="utf-8") as f:
        want(f.read().splitlines()[-1] == "*", ".gitignore must ignore everything in the store")
    want(len(os.listdir(os.path.join(store, "runs"))) == 1, "one run file after one run")
    with open(os.path.join(store, "last.json"), encoding="utf-8") as f:
        last = json.load(f)
    want(last["command"] == "suite" and last["result"] == "passed" and last["counts"] == {"cases": 4, "passed": 4, "failed": 0, "ran": 4, "cached": 0},
         "last.json: %s" % {k: last.get(k) for k in ("command", "result", "counts")})
    want([(c["kind"], c["name"]) for c in last["cases"]] == [("check", "cuff.lsl"), ("rlv", "cuff.lsl"), ("check", "door.lsl"), ("run", "tests/door.pinglytest.json")],
         "cases in last.json: %s" % [(c["kind"], c["name"]) for c in last["cases"]])
    want(last["cases"][3]["command"] == "pinglyscript run project/door.lsl --test project/tests/door.pinglytest.json",
         "the test file in tests/ must use the script in the folder above: " + last["cases"][3]["command"])
    want(last["simulation"] == SIM, "the answer must say it is a simulation")

    # JUnit: one testcase per case, nothing failed
    junit = ET.parse(os.path.join(store, "last.junit.xml")).getroot()
    want(junit.tag == "testsuites" and junit.get("tests") == "4" and junit.get("failures") == "0" and junit.get("errors") == "0",
         "junit head: %s" % junit.attrib)
    names = [(c.get("classname"), c.get("name")) for c in junit.iter("testcase")]
    want(names == [("pinglyscript.check", "cuff.lsl"), ("pinglyscript.rlv", "cuff.lsl"), ("pinglyscript.check", "door.lsl"), ("pinglyscript.run", "tests/door.pinglytest.json")],
         "junit testcases: %s" % names)

    # ---- --changed: nothing changed, so everything comes from the cache ----
    code, out = run(tmp, "suite", "project", "--changed")
    want(code == 0, "--changed: exit %d" % code)
    same(without_results_line(out)[:4], [
        "PASS check cuff.lsl (0 errors, 0 warnings; unchanged, from the cache)",
        "PASS rlv cuff.lsl (0 errors, 0 warnings; unchanged, from the cache)",
        "PASS check door.lsl (0 errors, 0 warnings; unchanged, from the cache)",
        "PASS run tests/door.pinglytest.json (0 errors, 0 warnings; unchanged, from the cache)",
    ], "--changed with nothing changed")
    want(out[-1] == "RESULT suite: PASS (4 cases: 4 passed, 0 failed; 0 ran, 4 from the cache) [simulated, source-checked, syntax-checked]", "--changed result: " + out[-1])
    want(len(os.listdir(os.path.join(store, "runs"))) == 2, "a run file for each run")

    # the script changes: its check runs again, and so does the test file that uses it; the other script stays cached
    with open(os.path.join(tmp, "project", "door.lsl"), "a", encoding="utf-8") as f:
        f.write("// changed\n")
    code, out = run(tmp, "suite", "project", "--changed")
    want(out[-1] == "RESULT suite: PASS (4 cases: 4 passed, 0 failed; 2 ran, 2 from the cache) [simulated, source-checked, syntax-checked]",
         "after a change: " + out[-1])
    want("PASS check door.lsl (0 errors, 0 warnings)" in out and "PASS run tests/door.pinglytest.json (0 errors, 0 warnings)" in out,
         "the changed script and its test must run again:\n" + "\n".join(out))

    # the test breaks: the failure is shown with its finding line, and a later --changed run keeps the failure from the cache
    with open(os.path.join(tmp, "project", "tests", "door.pinglytest.json"), "w", encoding="utf-8") as f:
        json.dump({"seconds": 3, "expect": [{"said": "Opening"}]}, f)
    code, out = run(tmp, "suite", "project", "--changed")
    want(code == 1, "a failing test: exit %d" % code)
    want("FAIL run tests/door.pinglytest.json (1 error, 0 warnings)" in out, "FAIL line:\n" + "\n".join(out))
    want(any(l.startswith("project/tests/door.pinglytest.json: error expect-failed: ") for l in out), "finding line of the failure:\n" + "\n".join(out))
    code, out = run(tmp, "suite", "project", "--changed")
    want(code == 1 and "FAIL run tests/door.pinglytest.json (1 error, 0 warnings; unchanged, from the cache)" in out,
         "a cached failure stays a failure:\n" + "\n".join(out))
    junit = ET.parse(os.path.join(store, "last.junit.xml")).getroot()
    failures = [c for c in junit.iter("testcase") if c.find("failure") is not None]
    want(junit.get("failures") == "1" and len(failures) == 1 and "expect-failed" in failures[0].find("failure").text,
         "junit failure: %s" % ET.tostring(junit, encoding="unicode")[:600])

    # ---- the runs folder keeps the newest 20 ----
    for _ in range(20):
        run(tmp, "suite", "project", "--changed")
    want(len(os.listdir(os.path.join(store, "runs"))) == 20, "runs kept: %d" % len(os.listdir(os.path.join(store, "runs"))))

    # ---- a folder that fails, --json, --junit, --no-store ----
    code, out = run(tmp, "suite", "failing", "--no-store")
    want(code == 1, "failing: exit %d" % code)
    same(out, [
        "FAIL check broken.lsl (1 error, 0 warnings)",
        "failing/broken.lsl:6:21: error compile: Cannot set the integer x to a string.",
        SIM,
        "RESULT suite: FAIL (1 case: 0 passed, 1 failed; 1 ran, 0 from the cache) [syntax-checked]",
    ], "failing folder")
    want(not os.path.exists(os.path.join(tmp, "failing", ".pinglytest")), "--no-store must write nothing")
    junit_path = os.path.join(tmp, "out.xml")
    code, out = run(tmp, "suite", "failing", "--no-store", "--json", "--junit", junit_path)
    answer = json.loads("\n".join(out))
    want(code == 1 and answer["result"] == "failed" and answer["passed"] is False and answer["junit"] == junit_path and "store" not in answer,
         "--json: %s" % {k: answer.get(k) for k in ("result", "passed", "junit", "store")})
    case = answer["cases"][0]
    want(case["kind"] == "check" and case["result"] == "failed" and case["exit"] == 1 and case["errors"] == 1 and case["level"] == "syntax-checked"
         and case["findings"][0]["code"] == "compile", "--json case: %s" % case)
    want(ET.parse(junit_path).getroot().get("failures") == "1", "--junit file")

    # ---- --repeat: a test whose answer depends on the order of the scripts ----
    code, out = run(tmp, "suite", "order", "--no-store")
    want(code == 0, "order without --repeat passes (the test file's own order): exit %d\n%s" % (code, "\n".join(out)))
    code, out = run(tmp, "suite", "order", "--no-store", "--repeat", "3")
    want(code == 1, "order with --repeat 3: exit %d" % code)
    want("FAIL run pair.pinglytest.json (1 error, 0 warnings, 3 shuffled orders)" in out, "--repeat FAIL line:\n" + "\n".join(out))
    want("order/pair.pinglytest.json: error suite-order: The answer changes with the order the scripts run in: the test file's own order and seeds 1, 3 give one answer, "
         "seed 2 another. Run it again with: pinglyscript run --test order/pair.pinglytest.json --seed 2" in out, "suite-order line:\n" + "\n".join(out))
    code, out = run(tmp, "suite", "project", "--no-store", "--repeat", "3")
    want(code == 1 and "FAIL run tests/door.pinglytest.json (1 error, 0 warnings, 3 shuffled orders)" in out and not any("suite-order" in l for l in out),
         "a test that fails the same way in every order is not an order problem:\n" + "\n".join(out))

    # run --seed itself: the order is shuffled with that seed and the answer says so
    code, out = run(os.path.join(tmp, "order"), "run", "--test", "pair.pinglytest.json", "--seed", "2", "--json")
    order = json.loads("\n".join(out))["answer"].get("order")
    want(code == 1 and order == {"mode": "shuffle", "scripts": ["Speaker/Script", "Listener/Script"], "seed": 2}, "run --seed 2: exit %d, order %s" % (code, order))
    code, out = run(tmp, "run", "--seed", "x", "--test", "order/pair.pinglytest.json")
    want(code == 2 and out[0] == "usage error: --seed must be a whole number from 0 to 4294967295.", "run --seed x: %d %s" % (code, out[:1]))

    # ---- a crawl test file: the menu crawler runs and the case says how many buttons it pressed ----
    crawl = os.path.join(tmp, "crawl")
    os.makedirs(crawl)
    shutil.copy(os.path.join(ROOT, "tests", "pinglyscript", "crawl_menu.lsl"), crawl)
    shutil.copy(os.path.join(ROOT, "tests", "pinglyscript", "crawl_menu.json"), os.path.join(crawl, "crawl_menu.pinglycrawl.json"))
    code, out = run(tmp, "suite", "crawl", "--no-store", "--json")
    answer = json.loads("\n".join(out))
    crawled = [c for c in answer["cases"] if c["kind"] == "crawl"]
    want(code == 1 and len(crawled) == 1 and crawled[0]["command"] == "pinglyscript crawl crawl/crawl_menu.lsl --test crawl/crawl_menu.pinglycrawl.json"
         and crawled[0]["coverage"]["buttons"]["pressed"] == crawled[0]["coverage"]["buttons"]["total"] > 0
         and crawled[0]["summary"].endswith("of %d buttons pressed" % crawled[0]["coverage"]["buttons"]["total"]),
         "crawl case: %s" % crawled)

    # ---- pinglysuite.json and the RLV tools template ----
    template = os.path.join(tmp, "template")
    shutil.copytree(TEMPLATE, template, ignore=shutil.ignore_patterns(".pinglytest"))
    code, out = run(template, "suite")
    want(code == 0, "the RLV tools template must pass with its pinglysuite.json: exit %d\n%s" % (code, "\n".join(out)))
    want("PASS scenario examples/failing/tests_nothing.rlvtest (1 error, 0 warnings, failed as expected)" in out, "expect_fail:\n" + "\n".join(out))
    want("PASS scenario scenarios/cuffs_lock.rlvtest (0 errors, 0 warnings)" in out, "scenarios run against scripts/:\n" + "\n".join(out))
    want(not any(" template/" in l for l in out), "template/ is excluded:\n" + "\n".join(out))
    want("PASS coverage LSL scripts (lines 225 of 313 (71.9 %), branches 146 of 242, states 5 of 5 in 5 LSL scripts)" in out,
         "the template's scenarios reach its coverage goal (70 % of the lines):\n" + "\n".join(out))
    with open(os.path.join(template, "pinglysuite.json"), "w", encoding="utf-8") as f:
        json.dump({"expect_fail": ["examples/failing/**", "scenarios/cuffs_lock.rlvtest"], "exclude": ["template/"]}, f)
    code, out = run(template, "suite", "--no-store")
    want(code == 1 and "FAIL scenario scenarios/cuffs_lock.rlvtest (0 errors, 0 warnings, passed but must fail)" in out
         and "scenarios/cuffs_lock.rlvtest: error suite-expected-fail: This case is listed in expect_fail (pinglysuite.json) but it passed." in out,
         "a case in expect_fail that passes fails:\n" + "\n".join(out))
    for bad, message in (('{"exclud": []}', "pinglysuite.json: unknown key \"exclud\". Keys: exclude, expect_fail, objects, strict, mode, coverage, note."),
                         ('{"objects": "../x"}', "pinglysuite.json: \"objects\" must be a folder inside the tested folder."),
                         ('[1]', "pinglysuite.json is not a JSON object (not an object).")):
        with open(os.path.join(template, "pinglysuite.json"), "w", encoding="utf-8") as f:
            f.write(bad)
        code, out = run(template, "suite", "--no-store")
        want(code == 2 and out[:1] == ["usage error: " + message], "bad pinglysuite.json %s: %d %s" % (bad, code, out[:1]))

    # ---- coverage and mutation goals (WP-08 item 31): the door's weak test misses them, the lamp has no test ----
    code, out = run(tmp, "suite", "covered", "--no-store")
    want(code == 1, "covered: exit %d" % code)
    same(out, [
        "PASS check door.lsl (0 errors, 0 warnings)",
        "PASS run door.pinglytest.json (0 errors, 0 warnings)",
        "PASS check lamp.lsl (0 errors, 0 warnings)",
        "FAIL coverage LSL scripts (lines 6 of 16 (37.5 %), branches 2 of 4, states 1 of 4 in 2 LSL scripts, 1 untested)",
        "covered/lamp.lsl: warning suite-untested: No test file runs this script (0 of 2 lines). Give it a <name>.pinglytest.json.",
        "(all LSL scripts): error suite-coverage: Lines: 6 of 16 (37.5 %), below the goal of 40 % in pinglysuite.json.",
        SIM,
        "RESULT suite: FAIL (4 cases: 3 passed, 1 failed; 4 ran, 0 from the cache) [simulated, syntax-checked]",
    ], "covered")
    code, out = run(tmp, "suite", "covered", "--no-store", "--mutate")
    want(code == 1 and "FAIL mutation test files (4 of 10 mutants killed (40.0 %), 6 survived, 9 on lines no test runs, 2 not tried, 1 test file)" in out
         and "(all test files): error suite-mutation: 4 of 10 mutants killed (40.0 %), below the goal of 80 % in pinglysuite.json." in out
         and not any("suite-mutant-survived" in l for l in out), "covered --mutate: %d\n%s" % (code, "\n".join(out)))
    code, out = run(tmp, "suite", "covered", "--no-store", "--mutate", "--strict")
    want(sum("warning suite-mutant-survived" in l for l in out) == 6, "covered --mutate --strict shows the 6 survivors:\n" + "\n".join(out))
    code, out = run(tmp, "suite", "covered", "--no-store", "--mutate", "--json")
    answer = json.loads("\n".join(out))
    cov = [c for c in answer["cases"] if c["kind"] == "coverage"][0]
    mut = [c for c in answer["cases"] if c["kind"] == "mutation"][0]
    want(cov["coverage"]["lines"] == {"hit": 6, "total": 16} and cov["goals"]["lines"] == 40 and len(cov["coverage"]["scripts"]) == 2,
         "coverage case JSON: %s" % cov)
    want(mut["mutation"]["killed"] == 4 and mut["mutation"]["survived"] == 6 and mut["goals"] == {"mutation": 80}, "mutation case JSON: %s" % mut)
    # better tests reach the goals: the door locks and opens again, the lamp is touched
    os.makedirs(os.path.join(tmp, "covered", "tests"))
    touches = [{"at": t, "type": "touch"} for t in (1, 2, 3, 4)]
    with open(os.path.join(tmp, "covered", "tests", "door.pinglytest.json"), "w") as f:
        json.dump({"seconds": 12, "inputs": touches, "expect": [{"said": "closed", "exact": True}, {"said": "locked", "exact": True},
                                                               {"log": {"type": "state", "name": "locked"}}, {"no_errors": True}]}, f)
    with open(os.path.join(tmp, "covered", "lamp.pinglytest.json"), "w") as f:
        json.dump({"seconds": 2, "inputs": [{"at": 1, "type": "touch"}], "expect": [{"no_errors": True}]}, f)
    code, out = run(tmp, "suite", "covered", "--no-store")
    want(code == 0 and "PASS coverage LSL scripts (lines 15 of 16 (93.8 %), branches 4 of 4, states 3 of 4 in 2 LSL scripts)" in out,
         "covered with better tests: %d\n%s" % (code, "\n".join(out)))
    # --cover without goals measures and never fails; --changed runs the test files again when coverage is on
    shutil.copytree(os.path.join(SRC, "project"), os.path.join(tmp, "project2"))
    code, out = run(tmp, "suite", "project2", "--cover")
    want(code == 0 and "PASS coverage LSL scripts (lines 3 of 4 (75.0 %), branches 1 of 2, states 1 of 2 in 2 LSL scripts, 1 untested)" in out, "project --cover: %d\n%s" % (code, "\n".join(out)))
    code, out = run(tmp, "suite", "project2", "--cover", "--changed")
    want(code == 0 and out[-1].endswith("(5 cases: 5 passed, 0 failed; 2 ran, 3 from the cache) [simulated, source-checked, syntax-checked]"),
         "project --cover --changed: %d\n%s" % (code, "\n".join(out)))
    # wrong goals
    for goals, message in (({"lines": 120}, "pinglysuite.json: \"coverage\": \"lines\" must be a percentage from 0 to 100."),
                           ({"mutants": 0}, "pinglysuite.json: \"coverage\": \"mutants\" must be a whole number from 1 to 500."),
                           ({"speed": 1}, "pinglysuite.json: \"coverage\": unknown key \"speed\". Keys: lines, branches, states, mutation, mutants, untested, note."),
                           ([70], "pinglysuite.json: \"coverage\" must be an object such as {\"lines\": 70, \"mutation\": 80}.")):
        with open(os.path.join(tmp, "covered", "pinglysuite.json"), "w") as f:
            json.dump({"coverage": goals}, f)
        code, out = run(tmp, "suite", "covered", "--no-store")
        want(code == 2 and out[:1] == ["usage error: " + message], "goals %s: %d %s" % (goals, code, out[:1]))
    # "untested": "fail"
    with open(os.path.join(tmp, "covered", "pinglysuite.json"), "w") as f:
        json.dump({"coverage": {"untested": "fail"}}, f)
    os.remove(os.path.join(tmp, "covered", "lamp.pinglytest.json"))
    code, out = run(tmp, "suite", "covered", "--no-store")
    want(code == 1 and "covered/lamp.lsl: error suite-untested: No test file runs this script (0 of 2 lines). Give it a <name>.pinglytest.json." in out,
         "untested fail: %d\n%s" % (code, "\n".join(out)))

    # ---- wrong command lines and an empty folder ----
    os.makedirs(os.path.join(tmp, "empty"))
    code, out = run(tmp, "suite", "empty", "--no-store")
    want(code == 1 and out[0] == "empty: error suite-empty: No scripts, test files or scenarios were found below this folder, so nothing was tested.",
         "empty folder: %d %s" % (code, out[:1]))
    for args, message in ((["suite", "nowhere"], "nowhere is not a folder."),
                          (["suite", "project", "--changed", "--no-store"], "--no-store cannot go with --changed or --store."),
                          (["suite", "project", "--repeat", "0"], "--repeat must be a whole number from 1 to 100."),
                          (["suite", "project", "failing"], "suite takes one folder."),
                          (["suite", "project", "--fast"], "Unknown option --fast for suite. Options: --changed, --repeat, --chaos, --seed, --cover, --mutate, --junit, --store, --no-store, --strict, --mode, --json, --install-hook, --remove-hook.")):
        code, out = run(tmp, *args)
        want(code == 2 and out[:1] == ["usage error: " + message], "%s: %d %s" % (" ".join(args), code, out[:1]))

    # ---- the optional git hook: --install-hook writes .git/hooks/pre-push, --remove-hook takes it away ----
    repo = os.path.join(tmp, "repo")
    shutil.copytree(os.path.join(SRC, "project"), os.path.join(repo, "proj"))
    hook = os.path.join(repo, ".git", "hooks", "pre-push")
    code, out = run(tmp, "suite", "repo/proj", "--install-hook")
    want(code == 2 and out[0] == "usage error: repo/proj is not inside a git working copy, so there is no hook to install.", "no git: %d %s" % (code, out[:1]))
    git = shutil.which("git")
    if git:
        subprocess.run([git, "init", "-q", repo], check=True)
    else:
        os.makedirs(os.path.dirname(hook))
    code, out = run(tmp, "suite", "repo/proj", "--install-hook", "--strict")
    want(code == 0 and out[0] == 'Installed the Test Center hook repo/.git/hooks/pre-push: each git push from this computer first runs "pinglyscript suite . --changed" '
         "in proj and stops the push when a test fails.", "install: %d %s" % (code, out[:1]))
    with open(hook, encoding="utf-8") as f:
        text = f.read()
    want(text.startswith("#!/bin/sh\n# pinglyscript-suite-hook:") and "\"$tool\" suite . --changed --strict\n" in text and "/'proj' || exit 0\n" in text,
         "hook text:\n" + text)
    want(os.name == "nt" or os.access(hook, os.X_OK), "the hook must be executable")
    code, out = run(tmp, "suite", "repo/proj", "--install-hook")
    want(code == 0 and out[0].startswith("Updated the Test Center hook"), "install again: %d %s" % (code, out[:1]))
    sh = shutil.which("sh")
    if git and sh and os.name != "nt":
        # the hook itself: passes on the good project, stops on a broken script (as git push would)
        env = dict(os.environ, PINGLYSCRIPT=TOOL, QT_QPA_PLATFORM="offscreen")
        p = subprocess.run([sh, hook], cwd=repo, capture_output=True, text=True, timeout=300, env=env)
        want(p.returncode == 0 and "RESULT suite: PASS" in p.stdout, "hook on a good project: %d\n%s%s" % (p.returncode, p.stdout, p.stderr))
        with open(os.path.join(repo, "proj", "bad.lsl"), "w", encoding="utf-8") as f:
            f.write('default { state_entry() { integer x = "a"; } }\n')
        p = subprocess.run([sh, hook], cwd=repo, capture_output=True, text=True, timeout=300, env=env)
        want(p.returncode == 1 and "Test Center: the push was stopped because a test failed" in p.stderr, "hook on a broken script: %d\n%s%s" % (p.returncode, p.stdout, p.stderr))
        p = subprocess.run([sh, hook], cwd=repo, capture_output=True, text=True, timeout=300, env=dict(env, PINGLYSCRIPT="/nowhere/pinglyscript", PATH="/usr/bin:/bin"))
        want(p.returncode == 0 and "pinglyscript was not found" in p.stderr, "hook without the tool lets the push go: %d %s" % (p.returncode, p.stderr))
    code, out = run(tmp, "suite", "repo/proj", "--remove-hook")
    want(code == 0 and out == ["Removed the Test Center hook repo/.git/hooks/pre-push: git push no longer runs pinglyscript suite."] and not os.path.exists(hook),
         "remove: %d %s" % (code, out))
    code, out = run(tmp, "suite", "repo/proj", "--remove-hook")
    want(code == 0 and out == ["No pre-push hook in repo/.git/hooks/pre-push: nothing to remove."], "remove again: %d %s" % (code, out))
    with open(hook, "w", encoding="utf-8") as f:
        f.write("#!/bin/sh\nexit 0\n")
    for flag, message in (("--install-hook", 'repo/.git/hooks/pre-push already holds another pre-push hook; it is left alone. Add the line "pinglyscript suite . --changed" to it yourself.'),
                          ("--remove-hook", "repo/.git/hooks/pre-push was not written by pinglyscript; it is left alone.")):
        code, out = run(tmp, "suite", "repo/proj", flag)
        want(code == 2 and out[:1] == ["usage error: " + message], "%s on a foreign hook: %d %s" % (flag, code, out[:1]))
    with open(hook, encoding="utf-8") as f:
        want(f.read() == "#!/bin/sh\nexit 0\n", "a foreign hook must stay as it was")
    code, out = run(tmp, "suite", "repo/proj", "--install-hook", "--changed")
    want(code == 2 and out[0] == "usage error: --install-hook and --remove-hook take only the folder (and --strict or --mode for the hook's runs).", "hook + --changed: %s" % out[:1])

    # ---- capabilities and help name the command ----
    code, out = run(tmp, "capabilities", "--json")
    want("suite" in json.loads("\n".join(out))["commands"], "capabilities must list suite")
    code, out = run(tmp, "help")
    want(any(l.startswith("  pinglyscript suite [<folder>]") for l in out), "help must show suite")

if problems:
    print("\n\n".join(problems))
    print("\n%d problem(s)" % len(problems))
    sys.exit(1)
print("pinglyscript suite: all checks passed")
