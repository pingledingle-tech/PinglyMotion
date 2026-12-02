#!/usr/bin/env python3
"""Which "latest" test downloads must be built again, from the files changed since each was built.

The release with the tag "latest" (.github/workflows/latest.yml) holds three test downloads:

  windows  the Windows program (zip, with pinglyscript.exe next to it)
  linux    the Linux program (AppImage)
  cli      pinglyscript for Linux (tar.gz), the command-line tool without a window

Each is only built again when a file that goes into it changed. Usage:

  git diff --name-only <commit it was built from> HEAD | latest_changes.py <kind>

prints "true" (build it) or "false" (keep the old file). The workflow itself and this
script count for every kind, so a change to how it is built builds it again.
Tests: tests/test_latest_changes.py.
"""

import sys

# changes to how the downloads are made: every kind is built again
ALWAYS = (
    ".github/workflows/latest.yml",
    "tools/ci/latest_changes.py",
    "CMakeLists.txt",
    "cmake/",
)

# what goes into the program on both systems: the code, its data, the examples and
# library folders next to it, and the licence notices packed with it
PROGRAM = ALWAYS + (
    "src/",
    "thirdparty/",
    "translations/",
    "bin/",
    "examples/",
    "library/",
    "licenses/",
    "tests/motions/",
    "tests/data/generated/",
    "tools/ci/package_examples.sh",
    "tools/ci/package_notices.sh",
    "LICENSE",
    "CREDITS.md",
    "THIRD_PARTY_NOTICES.md",
)

PREFIXES = {
    # the Windows zip also carries the mcp folder (extension, Node server, guide)
    "windows": PROGRAM + (
        "tools/mcp/",
        "tools/ci/package_mcp.sh",
        "docs/ASSISTANT_GUIDE.md",
    ),
    "linux": PROGRAM,
    # pinglyscript is built from src/cli/ and the Script Lab core (QtCore only, src/CMakeLists.txt)
    # (its generated tables are in src/scriptlab/ too) plus the few headers it shares with the program
    "cli": ALWAYS + (
        "src/CMakeLists.txt",
        "src/cli/",
        "src/scriptlab/",
        "src/logging.h",
        "src/constants.h",
        "src/versionnumber.h",
        "src/versionnumber.cpp",
        "src/buildinfo.h.in",
        "tools/ci/package_pinglyscript_linux.sh",
        "tools/ci/check_pinglyscript_linux.sh",
        "tools/ci/pack_pinglyscript_file.sh",
    ),
}


def matches(path, prefixes):
    for p in prefixes:
        if p.endswith("/"):
            if path.startswith(p):
                return True
        elif path == p:
            return True
    return False


def needs_build(kind, files):
    prefixes = PREFIXES[kind]
    return any(matches(f.strip(), prefixes) for f in files if f.strip())


def main(argv):
    if len(argv) != 2 or argv[1] not in PREFIXES:
        sys.stderr.write("usage: latest_changes.py windows|linux|cli < changed files\n")
        return 2
    print("true" if needs_build(argv[1], sys.stdin.read().splitlines()) else "false")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
