"""Tests for tools/ci/test_output.py, the test launcher that keeps what every test printed (issue 580):
the output goes to the screen and into a file, the exit code is passed on and named for a Windows
crash, a Qt Test program also writes its own result file, and rerun_failed_tests.py finds the files."""
import os
import stat
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools", "ci"))
import test_output  # noqa: E402

LAUNCHER = os.path.join(ROOT, "tools", "ci", "test_output.py")


class TestOutputTest(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.out = os.path.join(self.dir.name, "test-output")

    def tearDown(self):
        self.dir.cleanup()

    def program(self, name, body):
        path = os.path.join(self.dir.name, name)
        with open(path, "w", encoding="utf-8") as f:
            f.write("#!" + sys.executable + "\nimport sys\n" + body + "\n")
        os.chmod(path, os.stat(path).st_mode | stat.S_IXUSR)
        return path

    def launch(self, *command):
        return subprocess.run([sys.executable, LAUNCHER, self.out, *command], capture_output=True, text=True, timeout=60)

    @unittest.skipIf(os.name == "nt", "the fake test programs are scripts with #!")
    def test_output_is_kept_and_the_exit_code_passed_on(self):
        prog = self.program("plain_test", "print('half way'); sys.stdout.flush(); sys.exit(3)")
        result = self.launch(prog)
        self.assertEqual(result.returncode, 3)
        self.assertIn("half way", result.stdout)
        log = open(os.path.join(self.out, "plain_test.log"), encoding="utf-8").read()
        self.assertIn("half way", log)
        self.assertTrue(log.rstrip().endswith("exit code 3 (0x3)"), log)

    @unittest.skipIf(os.name == "nt", "the fake test programs are scripts with #!")
    def test_a_qt_test_writes_its_own_result_file(self):
        prog = self.program("pinglymotion_fake_tests", "print(' '.join(sys.argv[1:]))")
        result = self.launch(prog)
        self.assertEqual(result.returncode, 0)
        result_file = os.path.join(self.out, "pinglymotion_fake_tests.txt")
        self.assertIn("-o " + result_file + ",txt -o -,txt", result.stdout)
        # its own -o is left alone
        result = self.launch(prog, "-o", "mine.xml,xml")
        self.assertNotIn(",txt", result.stdout)

    def test_windows_crash_codes_are_named(self):
        self.assertEqual(test_output.describe(-1073741819), "exit code -1073741819 (0xc0000005): access violation (a bad pointer)")
        self.assertEqual(test_output.describe(0xC0000409), "exit code 3221226505 (0xc0000409): stack buffer overrun or abort()")
        self.assertEqual(test_output.describe(1), "exit code 1 (0x1)")

    def test_one_program_with_different_arguments_gets_different_files(self):
        self.assertEqual(test_output.file_name(["build/tests/pinglymotion_x_tests.exe"]), "pinglymotion_x_tests")
        a = test_output.file_name(["pinglymotion_x_tests", "caseA"])
        b = test_output.file_name(["pinglymotion_x_tests", "caseB"])
        self.assertNotEqual(a, b)
        self.assertTrue(a.startswith("pinglymotion_x_tests-"))

    def test_rerun_script_reads_the_kept_files(self):
        text = open(os.path.join(ROOT, "tools", "ci", "rerun_failed_tests.py"), encoding="utf-8").read()
        self.assertIn("test_output.file_name(cmd)", text)


if __name__ == "__main__":
    unittest.main()
