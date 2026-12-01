"""Runs one automatic test and always keeps what it printed in a file (issue 580).

On the Windows runner the output of a test that crashes or fails does not always reach ctest, so the
log showed only "***Failed" and the reason was lost (tools/ci/rerun_failed_tests.py could only run the
test again, and a test that fails now and then passed there). This script is ctest's test launcher in
the Windows job (cmake -DCMAKE_TEST_LAUNCHER=..., CMake 3.29 or newer), so it runs every test:

- a Qt Test program (its name starts with pinglymotion_) writes its result into
  <folder>/<test>.txt itself as it goes (Qt Test's "-o file,txt", flushed line by line, so a crash
  keeps everything up to the crash) and to the screen as before;
- everything the test prints, also from a crash handler, goes to the screen and into <folder>/<test>.log;
- the exit code is written at the end of the .log, with the name of a Windows crash code
  (0xC0000005 is an access violation, for example).

The exit code of the test is passed on, so ctest decides pass or fail as before. The workflow uploads
the folder when the tests failed, and rerun_failed_tests.py prints the files of the failed tests.

Usage: python tools/ci/test_output.py <folder> <test program> [arguments...]
Python 3 standard library only.
"""
import hashlib
import os
import subprocess
import sys

CRASH_CODES = {
    0xC0000005: "access violation (a bad pointer)",
    0xC000001D: "illegal instruction",
    0xC0000094: "integer division by zero",
    0xC00000FD: "stack overflow",
    0xC0000135: "a DLL was not found",
    0xC0000139: "a function was not found in a DLL",
    0xC0000374: "heap corruption",
    0xC0000409: "stack buffer overrun or abort()",
    0x40000015: "abort() (fatal application exit)",
    0x80000003: "breakpoint (an assert in a debug build)",
}


def describe(code):
    unsigned = code & 0xFFFFFFFF
    text = f"exit code {code} ({unsigned:#x})"
    if unsigned in CRASH_CODES:
        text += ": " + CRASH_CODES[unsigned]
    return text


def file_name(command):
    """the program's name, plus a short hash when it has arguments (one program may run several tests)"""
    name = os.path.splitext(os.path.basename(command[0]))[0]
    if len(command) > 1:
        name += "-" + hashlib.sha1("\0".join(command[1:]).encode("utf-8")).hexdigest()[:8]
    return name


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    folder, command = argv[0], list(argv[1:])
    os.makedirs(folder, exist_ok=True)
    name = file_name(command)
    if os.path.basename(command[0]).startswith("pinglymotion_") and "-o" not in command:
        command += ["-o", os.path.join(folder, name + ".txt") + ",txt", "-o", "-,txt"]
    log_path = os.path.join(folder, name + ".log")
    with open(log_path, "wb") as log:
        log.write(("$ " + " ".join(command) + "\n").encode("utf-8"))
        log.flush()
        try:
            process = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        except OSError as error:
            message = f"could not start the test: {error}\n".encode("utf-8")
            log.write(message)
            sys.stdout.buffer.write(message)
            return 1
        for line in iter(process.stdout.readline, b""):
            sys.stdout.buffer.write(line)
            sys.stdout.buffer.flush()
            log.write(line)
            log.flush()
        code = process.wait()
        end = describe(code) + "\n"
        log.write(end.encode("utf-8"))
        if code != 0:
            sys.stdout.buffer.write(end.encode("utf-8"))
            sys.stdout.buffer.flush()
    return code


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
