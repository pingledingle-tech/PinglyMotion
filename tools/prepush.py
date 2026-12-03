#!/usr/bin/env python3
"""The fast checks of the pull request checks, run on your machine before a push (issue 580).

Each check here takes under three seconds and needs no build; together they caught more than ten
red pull request runs in the CI audit of issue 580 that could have been seen before pushing. They
run side by side, so the whole script takes about as long as the slowest one.

    python3 tools/prepush.py               what HEAD adds to origin/main
    python3 tools/prepush.py BASE HEAD     what HEAD adds to BASE (the pre-push hook does this)
    python3 tools/prepush.py --list        the checks, without running them

tools/setup_clone.sh installs a pre-push hook that runs this script, so a push stops when a check
fails. "git push --no-verify" skips the hook in an emergency; the pull request checks still run.
Exit code 1 when a check fails; a warning (W below) is printed but never stops the push.
Python 3 standard library only.
"""
import concurrent.futures
import glob
import os
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PY = sys.executable or "python3"


def checks(base, head):
    """(name, command, stops the push) for every check; the same commands as the workflows."""
    out = [
        ("privacy: no personal data", [PY, "tools/check_privacy.py", base, head], True),
        ("privacy: no old project name", [PY, "tools/check_old_name.py", base, head], True),
        ("tests use the shared test library", [PY, "tools/check_shared_lib.py"], True),
        ("tests that share a user file have their lock", [PY, "tools/check_test_locks.py"], True),
        # a warning in the Work board workflow as well: two jobs on the same file is something to look at
        ("work board: no overlapping job (warning only)", [PY, "tools/work.py", "check", "--mine"], False),
        ("overviews change with the program (warning only)", [PY, "tools/site/check_docs.py", "--with-app", base, head], False),
        ("CI path filter", [PY, "tests/test_ci_changes.py"], True),
        ("auto-merge rules", [PY, "tests/test_ci_auto_merge.py"], True),
        ("Claude Desktop extension (.mcpb)", [PY, "tests/test_mcpb.py"], True),
        ("checker tests", [PY, "tests/test_check_privacy.py"], True),
        ("checker tests (old name)", [PY, "tests/test_check_old_name.py"], True),
        ("AI line cleaning tests", [PY, "tests/test_strip_ai_lines.py"], True),
        ("no AI tool lines in commit messages", [PY, "tools/strip_ai_lines.py", "--check-commits", base, head], True),
        ("checker tests (shared library)", [PY, "tests/test_check_shared_lib.py"], True),
        ("checker tests (test locks)", [PY, "tests/test_check_test_locks.py"], True),
        ("work board tests", [PY, "tests/test_work.py"], True),
        ("status page tests", [PY, "tests/test_build_status.py"], True),
        ("tests of this script", [PY, "tests/test_prepush.py"], True),
        # only a warning in the Privacy workflow as well (continue-on-error)
        ("texts (warning only)", [PY, "tests/test_check_texts.py"], False),
    ]
    for path in sorted(glob.glob(os.path.join(ROOT, "tests", "test_site_*.py"))):
        name = os.path.basename(path)[len("test_site_"):-3].replace("_", " ")
        out.append((f"website: {name}", [PY, os.path.relpath(path, ROOT)], True))
    return out


def clean_environment():
    """the environment without git's own variables: a pre-push hook gets GIT_DIR and others, and a
    test that makes a git repository in a temporary folder would then write its commits into this
    repository instead (the checks find the repository from their folder, as on GitHub)"""
    return {k: v for k, v in os.environ.items() if not k.startswith("GIT_")}


def run(check):
    name, command, stops = check
    started = time.monotonic()
    try:
        result = subprocess.run(command, cwd=ROOT, env=clean_environment(), capture_output=True, text=True, timeout=120)
        code, text = result.returncode, (result.stdout + result.stderr)
    except subprocess.TimeoutExpired:
        code, text = 1, "timed out after 120 seconds"
    except OSError as error:
        code, text = 1, str(error)
    return name, stops, code, text, time.monotonic() - started


def main(argv):
    args = [a for a in argv if not a.startswith("--")]
    base = args[0] if len(args) > 0 else "origin/main"
    head = args[1] if len(args) > 1 else "HEAD"
    todo = checks(base, head)
    if "--list" in argv:
        for name, command, stops in todo:
            print(("   " if stops else "W  ") + name + ": " + " ".join(command[1:]))
        return 0

    started = time.monotonic()
    with concurrent.futures.ThreadPoolExecutor(max_workers=max(2, os.cpu_count() or 2)) as pool:
        results = list(pool.map(run, todo))
    failed = 0
    for name, stops, code, text, seconds in results:
        if code == 0:
            print(f"ok    {name} ({seconds:.1f} s)")
            continue
        mark = "FAIL " if stops else "W    "
        print(f"{mark} {name} ({seconds:.1f} s)")
        lines = text.strip().splitlines()
        shown = lines[-60:] if stops else lines[-3:]   # a warning stays short
        print("      " + "\n      ".join(shown))
        if stops:
            failed += 1
    total = time.monotonic() - started
    if failed:
        print(f"{failed} check(s) failed in {total:.1f} s: the push is stopped. Fix them, or push with --no-verify in an emergency.")
        return 1
    print(f"All fast checks passed in {total:.1f} s.")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
