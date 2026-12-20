Branch: claude/project-thread-x33oju
Status: active
Pull request: pending
Files:
- docs/SCRIPT_LAB.md
- docs/SCRIPT_CLI.md
- docs/CONTROL.md
- docs/packages/WP-09-object-lifecycle.md
- docs/packages/notes/WP-09-estimat.md
- src/cli/pinglyscript.cpp
- src/scriptlab/labweight.cpp
- src/scriptlab/labimproveview.cpp
- src/scriptlab/lsl/sandbox_objects.cpp
- src/scriptlab/lsl/soak.*
- tests/test_pinglyscript.py
- tests/tst_labweight.cpp
- tests/pinglyscript/same_name*
- tools/agent/codes.json
- translations/pinglymotion_*.ts

## What

Sandbox limits made true in the docs (topic: sandbox docs and script memory): the old cap of 16 objects is gone from the
WP-09 texts (256 objects and 512 scripts since 8 Dec 2026); the script memory estimate is measured again against the one
script measured in Second Life (the SL measure kit's logger: about 41 300 bytes there, 30 617 to 31 789 here, 23 to 26
percent too low), and every message, tip and doc that said "about 30 percent off" now says what was measured; a new test
shows two objects with the same name at once (two Worker Buckets rezzed from one item) and what the sandbox does with them.

## Wishes

| 2026-12-20 | owner | Fix the sandbox docs and measure script memory again («alle 3», 20 Dec 17:20): the old "16 objects" text, the "about 30 percent" memory claim, and a test of two objects with the same name | The limits and the memory margin the program states are the measured ones, and two Worker Buckets at once are tested | Running: pull request pending | [WP-08](WP-08-script-test-cli.md) |
