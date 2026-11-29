#!/usr/bin/env python3
# PinglyMotion - fails when a test that shares a user file is missing from its
# lock group in cmake/test_locks.cmake.
# CI runs ctest with -j (several tests at once). Tests that touch the same file
# in the user's folders get one RESOURCE_LOCK so that they never run together.
# A test whose source (its tst_*.cpp or a src/ file listed in ADD_EXECUTABLE)
# uses one of the PATTERNS below must be in that group; a name in a group that
# is not a test is reported too (a renamed test would lose its lock).
# Usage: python3 tools/check_test_locks.py [repo root]
# Licensed under the GNU GPL version 2 or later.
import os
import re
import sys

from check_shared_lib import call_args, strip_comments, words

# group -> what in a test's source means it touches the group's shared file
PATTERNS = {
    "user_settings": r"PinglyMotionWindow|Constants::organizationName|AppLog|CodexConfig",
    "control_file": r"ControlServer",
    "aurora_tokens": r"AuroraLink",
    "skeleton_maps": r"skeleton-maps|RetargetMapping|MAPPING_DIR",
    "scriptlab_data": r"LabBeginner|labbeginner",
}

SOURCE_VARS = ("${CMAKE_SOURCE_DIR}", "${PROJECT_SOURCE_DIR}")


def name_list(text, variable):
    """The names in SET (<variable> ...), or [] when there is none."""
    for args in call_args(strip_comments(text), "SET"):
        w = words(args)
        if w and w[0] == variable:
            return w[1:]
    return []


def lock_groups(text):
    """{group: [test names]} from the SET (PINGLYMOTION_LOCK_<group> ...) lines."""
    groups = {}
    for args in call_args(strip_comments(text), "SET"):
        w = words(args)
        if w and w[0].startswith("PINGLYMOTION_LOCK_") and w[0] != "PINGLYMOTION_LOCK_GROUPS":
            groups[w[0][len("PINGLYMOTION_LOCK_"):]] = w[1:]
    return groups


def expand_foreach(text):
    """Write out FOREACH (VAR a b c) ... ENDFOREACH () loops once per item, with ${VAR}
    replaced (loops over IN LISTS stay as they are)."""
    rx = re.compile(r"FOREACH\s*\(\s*(\w+)\s+([^)]*)\)(.*?)ENDFOREACH\s*\([^)]*\)", re.I | re.S)

    def expand(m):
        items = m.group(2).split()
        if items and items[0].upper() == "IN":
            return m.group(0)
        return "\n".join(m.group(3).replace("${%s}" % m.group(1), item) for item in items)
    return rx.sub(expand, text)


def tests_and_sources(root):
    """{test name: [source files, absolute]} for every ADD_TEST in a CMakeLists.txt
    whose COMMAND is a program made by ADD_EXECUTABLE."""
    sources, commands = {}, {}
    for folder, _dirs, files in os.walk(os.path.join(root, "tests")):
        if "CMakeLists.txt" not in files:
            continue
        with open(os.path.join(folder, "CMakeLists.txt"), encoding="utf-8") as f:
            text = expand_foreach(strip_comments(f.read()))
        for args in call_args(text, "ADD_EXECUTABLE"):
            w = words(args)
            files_ = []
            for s in w[1:]:
                for var in SOURCE_VARS:
                    s = s.replace(var, root)
                s = s.replace("${CMAKE_CURRENT_SOURCE_DIR}", folder)
                if "$" in s or not s.endswith((".cpp", ".h")):
                    continue
                files_.append(os.path.normpath(os.path.join(folder, s)))
            sources[w[0]] = files_
        for args in call_args(text, "ADD_TEST"):
            w = words(args)
            if len(w) >= 2 and w[0].upper() == "NAME" and "COMMAND" in [x.upper() for x in w]:
                cmd = w[[x.upper() for x in w].index("COMMAND") + 1]
                commands[w[1]] = cmd
    return {name: sources.get(cmd, []) for name, cmd in commands.items()}


def problems(groups, tests):
    out = []
    for group, pattern in PATTERNS.items():
        listed = groups.get(group)
        if listed is None:
            out.append(f"cmake/test_locks.cmake: no PINGLYMOTION_LOCK_{group}")
            continue
        rx = re.compile(pattern)
        for name, files in sorted(tests.items()):
            uses = False
            for path in files:
                try:
                    with open(path, encoding="utf-8", errors="replace") as f:
                        if rx.search(f.read()):
                            uses = True
                            break
                except OSError:
                    pass
            if uses and name not in listed:
                out.append(f"test '{name}' uses /{pattern}/: add it to PINGLYMOTION_LOCK_{group} "
                           "in cmake/test_locks.cmake")
        for name in listed:
            if name not in tests:
                out.append(f"PINGLYMOTION_LOCK_{group} names '{name}', which is not a test")
    return out


def main():
    root = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else
                           os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
    with open(os.path.join(root, "cmake", "test_locks.cmake"), encoding="utf-8") as f:
        text = f.read()
    groups = lock_groups(text)
    tests = tests_and_sources(root)
    found = problems(groups, tests)
    for variable in ("PINGLYMOTION_SERIAL_TESTS", "PINGLYMOTION_SLOW_TESTS"):
        for name in name_list(text, variable):
            if name not in tests:
                found.append(f"{variable} names '{name}', which is not a test")
    for p in found:
        print(p)
    if found:
        print("Tests that share a user file must not run at the same time under ctest -j.")
        return 1
    print("check_test_locks: every test that shares a user file has its lock")
    return 0


if __name__ == "__main__":
    sys.exit(main())
