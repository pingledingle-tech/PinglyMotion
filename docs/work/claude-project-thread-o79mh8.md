Branch: claude/project-thread-o79mh8
Status: active
Pull request: pending
Files:
- src/scriptlab/lsl/sandbox*
- src/scriptlab/lsl/interp.*
- src/scriptlab/lsl/control.cpp
- src/scriptlab/lsl/control_read*.cpp
- src/scriptlab/lsl/world.h
- src/cli/pinglyscript.cpp
- tests/tst_lsl*.cpp
- tests/data/scriptlab/scenarios.json
- tests/pinglyscript/**
- tests/test_pinglyscript*.py
- docs/CONTROL.md
- docs/SCRIPT_CLI.md
- docs/SCRIPT_LAB.md
- docs/packages/WP-08-script-test-cli.md
- docs/packages/WISHES.md
- docs/STATUS.md

## What

Sandbox gap item 3 (owner «Start alle», 8 Dec): a run stops at its `seconds` (events that would start later wait, so the END time no longer runs far past the test), and an object's own scripts get the object's permissions, so a full-perm product such as OpenCollar no longer complains about mod/copy/trans at start.
