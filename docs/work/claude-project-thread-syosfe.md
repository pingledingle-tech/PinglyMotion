Branch: claude/project-thread-syosfe
Status: done
Pull request: #831
Files:
- src/scriptlab/lsl/world.h
- src/scriptlab/lsl/world.cpp
- src/scriptlab/lsl/sandbox.h
- src/scriptlab/lsl/sandbox.cpp
- src/scriptlab/lsl/sandbox_damage.cpp
- src/scriptlab/lsl/sandbox_internal.h
- src/scriptlab/lsl/sandbox_scripts.cpp
- src/scriptlab/lsl/sandbox_input.cpp
- src/scriptlab/lsl/builtins_gap.cpp
- src/scriptlab/lsl/builtins_object.cpp
- src/scriptlab/lsl/builtins_region.cpp
- src/scriptlab/lsl/sandbox_objects.cpp
- src/scriptlab/lsl/builtins_detail_objects.h
- src/scriptlab/lsl/builtins_detail_appearance.h
- src/scriptlab/lsl/interp.cpp
- src/scriptlab/lsl/interp.h
- src/cli/pinglyscript.cpp
- tests/tst_lslgap.cpp
- tests/tst_lslshared.cpp
- tests/tst_lslrest.cpp
- tests/CMakeLists.txt
- tests/pinglyscript/sharedworld/**
- tests/test_pinglyscript.py
- docs/SCRIPT_CLI.md
- docs/SCRIPT_LAB.md
- docs/DEV.md
- docs/LSL_GAP_FUNCTIONS.md
- docs/packages/WP-08-script-test-cli.md
- docs/packages/WISHES.md
- docs/STATUS.md

## What

WP-08 task 29 (plan "pinglyscript as test platform", task 1; code review of 8 Dec 2026, A1-A10): one shared world in the Script Lab sandbox. Health, region sky, parcel sale and game control are kept per object, avatar and region instead of per script; llGetHealth, PRIM_HEALTH and OBJECT_HEALTH give one answer; damage is not lost when a script changes state or resets; llAdjustDamage outside on_damage and more than 10 llDamage calls in 30 seconds give a DEBUG_CHANNEL error, so `no_errors` fails as in Second Life; test files only read files next to them; upper-case keys find the avatar.
