#!/usr/bin/env python3
"""Tests for tools/ci/latest_changes.py: which "latest" test download is built again."""

import os
import subprocess
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
sys.path.insert(0, os.path.join(ROOT, "tools", "ci"))
import latest_changes as lc  # noqa: E402


class WhichKind(unittest.TestCase):
    def kinds(self, files):
        return {k for k in ("windows", "linux", "cli") if lc.needs_build(k, files)}

    def test_text_only_builds_nothing(self):
        self.assertEqual(self.kinds(["docs/DEV.md", "README.md", "tests/tst_bento.cpp", "tools/work.py"]), set())

    def test_nothing_changed(self):
        self.assertEqual(self.kinds([]), set())
        self.assertEqual(self.kinds(["", "  "]), set())

    def test_program_code_builds_both_programs(self):
        self.assertEqual(self.kinds(["src/animationview.cpp"]), {"windows", "linux", "cli"})

    def test_script_lab_core_builds_all(self):
        self.assertEqual(self.kinds(["src/scriptlab/lsl/interp.cpp"]), {"windows", "linux", "cli"})

    def test_cli_only(self):
        self.assertEqual(self.kinds(["tools/ci/package_pinglyscript_linux.sh"]), {"cli"})
        self.assertEqual(self.kinds(["tools/ci/check_pinglyscript_linux.sh"]), {"cli"})
        self.assertEqual(self.kinds(["tools/ci/pack_pinglyscript_file.sh"]), {"cli"})

    def test_cli_source_builds_both_programs_too(self):
        # pinglyscript.exe is packed in the Windows zip, and src/ is the program's code
        self.assertEqual(self.kinds(["src/cli/pinglyscript.cpp"]), {"windows", "linux", "cli"})

    def test_mcp_only_windows(self):
        self.assertEqual(self.kinds(["tools/mcp/pinglymotion_mcp.js"]), {"windows"})
        self.assertEqual(self.kinds(["docs/ASSISTANT_GUIDE.md"]), {"windows"})

    def test_cli_follows_every_program_build(self):
        # the owner, 3 Dec 2026: pinglyscript is updated together with the build
        self.assertEqual(self.kinds(["examples/wave.dingle", "bin/NEWS"]), {"windows", "linux", "cli"})
        self.assertEqual(self.kinds(["src/animationview.cpp"]), {"windows", "linux", "cli"})

    def test_build_setup_builds_all(self):
        for f in (".github/workflows/latest.yml", "tools/ci/latest_changes.py", "CMakeLists.txt", "cmake/slua.cmake"):
            self.assertEqual(self.kinds([f]), {"windows", "linux", "cli"}, f)

    def test_prefix_is_a_folder_not_a_name_start(self):
        self.assertEqual(self.kinds(["srcx/a.cpp", "bins/x", "CMakeLists.txt.orig"]), set())

    def test_other_tests_folder_is_not_packed(self):
        self.assertEqual(self.kinds(["tests/data/other.bvh"]), set())
        self.assertEqual(self.kinds(["tests/motions/walk.bvh"]), {"windows", "linux", "cli"})

    def test_listed_files_exist(self):
        for kind, prefixes in lc.PREFIXES.items():
            for p in prefixes:
                self.assertTrue(os.path.exists(os.path.join(ROOT, p.rstrip("/"))), "%s: %s" % (kind, p))


class CommandLine(unittest.TestCase):
    def run_script(self, args, stdin):
        return subprocess.run([sys.executable, os.path.join(ROOT, "tools", "ci", "latest_changes.py")] + args,
                              input=stdin, capture_output=True, text=True)

    def test_prints_true_or_false(self):
        self.assertEqual(self.run_script(["cli"], "src/scriptlab/labtint.cpp\n").stdout, "true\n")
        self.assertEqual(self.run_script(["cli"], "src/animationview.cpp\n").stdout, "true\n")
        self.assertEqual(self.run_script(["cli"], "docs/DEV.md\n").stdout, "false\n")

    def test_unknown_kind_fails(self):
        r = self.run_script(["mac"], "")
        self.assertEqual(r.returncode, 2)
        self.assertEqual(r.stdout, "")


if __name__ == "__main__":
    unittest.main()
