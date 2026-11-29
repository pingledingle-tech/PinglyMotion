#!/usr/bin/env python3
# Tests for tools/check_test_locks.py
import os
import shutil
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
sys.path.insert(0, os.path.join(ROOT, "tools"))
import check_test_locks as c  # noqa: E402

LOCKS = """
# SET (PINGLYMOTION_LOCK_user_settings commented)
SET (PINGLYMOTION_LOCK_user_settings a b)
SET (PINGLYMOTION_LOCK_control_file
     a)
SET (PINGLYMOTION_LOCK_aurora_tokens)
SET (PINGLYMOTION_LOCK_skeleton_maps)
SET (PINGLYMOTION_LOCK_scriptlab_data)
SET (PINGLYMOTION_LOCK_GROUPS user_settings control_file)
"""


class TestLocks(unittest.TestCase):
    def setUp(self):
        self.root = tempfile.mkdtemp()
        os.makedirs(os.path.join(self.root, "tests", "b"))
        os.makedirs(os.path.join(self.root, "src"))

    def tearDown(self):
        shutil.rmtree(self.root)

    def write(self, rel, text):
        with open(os.path.join(self.root, rel), "w", encoding="utf-8") as f:
            f.write(text)

    def test_reads_groups_and_skips_comments(self):
        g = c.lock_groups(LOCKS)
        self.assertEqual(g["user_settings"], ["a", "b"])
        self.assertEqual(g["control_file"], ["a"])
        self.assertNotIn("GROUPS", g)

    def test_finds_a_missing_lock_through_a_listed_src_file(self):
        self.write("tests/CMakeLists.txt",
                   "ADD_EXECUTABLE (pa tst_a.cpp)\nADD_TEST (NAME a COMMAND pa)\n")
        self.write("tests/tst_a.cpp", "PinglyMotionWindow w; ControlServer s;")
        self.write("tests/b/CMakeLists.txt",
                   "ADD_EXECUTABLE (pb tst_b.cpp ${CMAKE_SOURCE_DIR}/src/x.cpp)\n"
                   "ADD_TEST (NAME b WORKING_DIRECTORY d COMMAND pb)\n")
        self.write("tests/b/tst_b.cpp", "int main() {}")
        self.write("src/x.cpp", "AuroraLink link;")
        tests = c.tests_and_sources(self.root)
        self.assertEqual(sorted(tests), ["a", "b"])
        found = c.problems(c.lock_groups(LOCKS), tests)
        self.assertTrue(any("'b'" in p and "aurora_tokens" in p for p in found), found)
        self.assertFalse(any("'a'" in p and "user_settings" in p and "uses" in p for p in found), found)

    def test_unknown_name_in_a_group(self):
        found = c.problems(c.lock_groups(LOCKS), {})
        self.assertTrue(any("names 'b', which is not a test" in p for p in found), found)

    def test_foreach_loops_are_written_out(self):
        text = c.expand_foreach("FOREACH (T x y)\n  ADD_TEST (NAME ${T} COMMAND p_${T})\nENDFOREACH ()\n"
                                "FOREACH (n IN LISTS L)\nADD_TEST (NAME ${n} COMMAND q)\nENDFOREACH ()")
        self.assertIn("ADD_TEST (NAME x COMMAND p_x)", text)
        self.assertIn("ADD_TEST (NAME y COMMAND p_y)", text)
        self.assertIn("IN LISTS L", text)

    def test_serial_and_slow_names(self):
        self.assertEqual(c.name_list("SET (PINGLYMOTION_SERIAL_TESTS a b)", "PINGLYMOTION_SERIAL_TESTS"), ["a", "b"])
        self.assertEqual(c.name_list("SET (OTHER a)", "PINGLYMOTION_SERIAL_TESTS"), [])

    def test_repository_is_clean(self):
        root = os.path.abspath(ROOT)
        with open(os.path.join(root, "cmake", "test_locks.cmake"), encoding="utf-8") as f:
            groups = c.lock_groups(f.read())
        self.assertEqual(c.problems(groups, c.tests_and_sources(root)), [])


if __name__ == "__main__":
    unittest.main()
