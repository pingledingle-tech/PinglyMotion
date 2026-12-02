Branch: claude/project-thread-gyop3o
Status: active
Pull request: pending
Files:
- tools/get_pinglyscript.sh
- tests/test_get_pinglyscript.py
- tests/CMakeLists.txt
- src/scriptlab/lsl/interp.cpp
- tests/tst_lslsensors.cpp
- tests/tst_lslinterp.cpp
- docs/CONTROL.md
- docs/SCRIPT_CLI.md
- docs/VSCODE.md
- CLAUDE.md

## What

1. `tools/get_pinglyscript.sh` tries GitHub's API and, when that fails (403), the direct release download, so it
   works where either way is blocked. `--way api|direct` and `--tag <tag>`. Offline tests with a fake curl.
2. Issue 649: `llDetectedPos`, `llDetectedRot` and `llDetectedVel` in touch events are the touching avatar's.
3. Issue 652: a test pins that an unset `key` is `""`, not `NULL_KEY` (not checked in Second Life).
