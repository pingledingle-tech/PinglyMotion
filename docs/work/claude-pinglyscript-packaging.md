Branch: claude/pinglyscript-packaging
Status: active
Pull request: pending
Files:
- .github/workflows/build.yml
- .github/workflows/release.yml
- .github/workflows/rlv-scenarios.yml
- docs/SCRIPT_CLI.md
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md
- rlv-tools-template/README.md
- tools/ci/pinglyscript_annotate.py
- tests/test_pinglyscript_annotate.py
- tests/pinglyscript/CMakeLists.txt

## What

WP-08 parts 2 and 3: `pinglyscript.exe` goes into the Windows zips next to the program, and the shared
GitHub workflow checks every `.lsl` file and runs every `*.pinglytest.json` with the tool, with findings
as annotations on the right line. Changes workflow files, so no `auto-merge` label.
