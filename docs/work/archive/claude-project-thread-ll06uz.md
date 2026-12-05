Branch: claude/project-thread-ll06uz
Status: done
Pull request: #725
Files:
- docs/packages/WP-09-object-lifecycle.md
- docs/packages/PARKED.md
- docs/packages/WISHES.md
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
- src/scriptlab/lsl/expect.*
- src/scriptlab/lsl/builtins_object.cpp
- src/scriptlab/lsl/builtins_gap.cpp
- src/scriptlab/lsl/builtins_internal.h
- src/cli/pinglyscript.cpp
- tests/tst_lslrez.cpp
- tests/tst_lslgive.cpp
- tests/tst_lslworld.cpp
- tests/tst_lslanswers.cpp
- tests/tst_lslobjects.cpp
- tests/tst_lslsteps19.cpp
- tests/tst_lslmoney.cpp
- tests/tst_labwatcher.cpp
- tests/CMakeLists.txt
- tests/pinglyscript/**
- tests/test_pinglyscript.py
- tests/data/scriptlab/scenarios.json

## What

WP-09 parts 3 and 4 in the Script Lab sandbox: copy a rezzed object (both keep the same Linkset Data), give an object to another avatar with a real owner change (`give` input, `llGiveInventory` of an object, `llTransferOwnership`, `changed(CHANGED_OWNER)`, next-owner permissions, expectations `owner` and `inventory`). Approved by the project owner on 5 Dec 2026.
