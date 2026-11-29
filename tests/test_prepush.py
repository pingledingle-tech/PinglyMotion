"""Tests for tools/prepush.py, the fast checks before a push (issue 580): every check names a file that
exists, the website tests are all picked up, the pre-push hook of tools/setup_clone.sh runs the script,
and a failing check stops the push while a warning does not."""
import importlib.util
import os
import subprocess
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
spec = importlib.util.spec_from_file_location("prepush", os.path.join(ROOT, "tools", "prepush.py"))
prepush = importlib.util.module_from_spec(spec)
spec.loader.exec_module(prepush)


class PrepushTest(unittest.TestCase):
    def test_every_check_names_an_existing_script(self):
        for name, command, _ in prepush.checks("origin/main", "HEAD"):
            self.assertTrue(os.path.isfile(os.path.join(ROOT, command[1])), name)

    def test_privacy_stops_the_push(self):
        found = [c for c in prepush.checks("A", "B") if c[1][1] == "tools/check_privacy.py"]
        self.assertEqual(len(found), 1)
        self.assertEqual(found[0][1][2:], ["A", "B"])
        self.assertTrue(found[0][2])

    def test_all_website_tests_are_included(self):
        site = sorted(f for f in os.listdir(os.path.join(ROOT, "tests")) if f.startswith("test_site_") and f.endswith(".py"))
        listed = sorted(os.path.basename(c[1][1]) for c in prepush.checks("A", "B") if "test_site_" in c[1][1])
        self.assertEqual(listed, site)

    def test_hook_runs_the_script(self):
        text = open(os.path.join(ROOT, "tools", "setup_clone.sh"), encoding="utf-8").read()
        self.assertIn('python3 "$root/tools/prepush.py" "$base" "$local_sha" || status=1', text)
        # an older branch without the script still gets the privacy check
        self.assertIn('python3 "$root/tools/check_privacy.py" "$base" "$local_sha" || status=1', text)

    def test_failure_stops_and_warning_does_not(self):
        ok = [sys.executable, "-c", "pass"]
        bad = [sys.executable, "-c", "import sys; print('broken'); sys.exit(1)"]
        original = prepush.checks
        try:
            prepush.checks = lambda base, head: [("fine", ok, True), ("only a warning", bad, False)]
            self.assertEqual(prepush.main([]), 0)
            prepush.checks = lambda base, head: [("fine", ok, True), ("must pass", bad, True)]
            self.assertEqual(prepush.main([]), 1)
        finally:
            prepush.checks = original

    def test_checks_do_not_get_the_hooks_git_variables(self):
        # a pre-push hook runs with GIT_DIR set; a checker test that makes its own repository in a
        # temporary folder wrote its commits into this repository when the variable reached it
        saved = dict(os.environ)
        try:
            os.environ["GIT_DIR"] = "/somewhere/.git"
            os.environ["GIT_INDEX_FILE"] = "/somewhere/index"
            env = prepush.clean_environment()
            self.assertNotIn("GIT_DIR", env)
            self.assertNotIn("GIT_INDEX_FILE", env)
            self.assertEqual(env.get("PATH"), os.environ.get("PATH"))
            show = [sys.executable, "-c", "import os, sys; sys.exit(1 if 'GIT_DIR' in os.environ else 0)"]
            self.assertEqual(prepush.run(("no git variables", show, True))[2], 0)
        finally:
            os.environ.clear()
            os.environ.update(saved)

    def test_list_runs_nothing(self):
        result = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "prepush.py"), "--list"],
                                capture_output=True, text=True, timeout=30)
        self.assertEqual(result.returncode, 0)
        self.assertIn("tools/check_privacy.py origin/main HEAD", result.stdout)


if __name__ == "__main__":
    unittest.main()
