Branch: claude/creator-defs-watch-1796528675
Status: active
Pull request: none
Files:
- src/controlapi.cpp
- src/scriptlab/lsl/builtins_internal.h
- src/scriptlab/lsl/builtins_object.cpp
- src/scriptlab/lsl/control.cpp
- src/scriptlab/lsl/sandbox.cpp
- src/scriptlab/lsl/sandbox.h
- src/scriptlab/lsl/world.h
- tools/mcp/commands.json
- tools/lsl_definitions_watch.py
- tools/weekly_report.py
- tests/CMakeLists.txt
- tests/test_lsl_definitions_watch.py
- tests/test_weekly_report.py
- tests/test_pinglyscript.py
- tests/tst_lslownobject.cpp
- tests/pinglyscript/creator_*
- tests/data/lsl-definitions/README.md
- docs/CONTROL.md
- docs/SCRIPT_CLI.md
- docs/SCRIPT_LAB.md
- docs/packages/WP-08-script-test-cli.md
- docs/packages/WISHES.md
- docs/STATUS.md

## What

Items 6 and 7 of the 6 Dec script checker list (owner «Kjør alt untatt lua tingene», 6 Dec 04:44 Oslo):
a test can set who made the object (llGetCreator, OBJECT_CREATOR), and a watch reports new or changed
Linden function definitions (lsl-definitions) in the nightly report. SLua items are left out.
