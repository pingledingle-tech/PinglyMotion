Branch: claude/project-thread-0c84xl
Status: done
Pull request: #658
Files:
- CMakeLists.txt
- src/CMakeLists.txt
- src/cli/pinglyscript.cpp
- src/buildinfo.h.in
- tests/test_pinglyscript.py
- tests/test_latest_changes.py
- tools/ci/package_pinglyscript_linux.sh
- tools/ci/check_pinglyscript_linux.sh
- tools/ci/pack_pinglyscript_file.sh
- tools/ci/latest_changes.py
- tools/get_pinglyscript.sh
- .github/workflows/build.yml
- .github/workflows/latest.yml
- .github/workflows/release.yml
- docs/SCRIPT_CLI.md
- docs/VSCODE.md
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md
- CLAUDE.md

## What

pinglyscript for Linux runs on older systems (glibc 2.35, so Claude sessions on Ubuntu 24.04 can use it), one full version
string with commit and build date (`pinglyscript --version`, `capabilities`, file names), a dated download file and a download
script that does not need the release download page. Technical part; the website page follows in its own draft pull request.
