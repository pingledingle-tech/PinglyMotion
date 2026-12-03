Branch: claude/project-thread-h9nkf3
Status: active
Pull request: pending
Files:
- docs/packages/WP-09-object-lifecycle.md
- docs/packages/PARKED.md
- docs/STATUS.md
- docs/ROADMAP.md
- docs/IDEAS.md
- docs/SCRIPT_LAB.md
- docs/SCRIPT_CLI.md
- docs/CONTROL.md
- docs/LSL_GAP_FUNCTIONS.md
- src/scriptlab/lsl/sandbox.*
- src/scriptlab/lsl/world.*
- src/scriptlab/lsl/interp.*
- src/scriptlab/lsl/control.cpp
- src/scriptlab/lsl/expect.cpp
- src/scriptlab/lsl/builtins_object.cpp
- src/scriptlab/lsl/builtins_gap.cpp
- src/scriptlab/lsl/builtins_strings.cpp
- src/scriptlab/lsl/builtins_internal.h
- src/cli/pinglyscript.cpp
- tests/tst_lslrez.cpp
- tests/CMakeLists.txt
- tests/pinglyscript/**
- tests/test_pinglyscript.py

## What

WP-09 parts 1 and 2, approved by the project owner on 3 Dec 2026 («ta del 1 og 2»): in the Script Lab sandbox an object rezzed from an inventory item with scripts and Linkset Data really runs (new key, on_rez, can llDie), and the owner can take it and rez it again with its Linkset Data and script state kept. Copy and give stay parked.
