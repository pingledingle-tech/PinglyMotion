Branch: claude/project-thread-6vb7td
Status: active
Pull request: pending
Files:
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md
- docs/CONTROL.md
- docs/SCRIPT_LAB.md
- docs/LSL_GAP_FUNCTIONS.md
- docs/LSL_DEFINITION_CHECK.md
- src/CMakeLists.txt
- src/scriptlab/lsl/pathfinding.*
- src/scriptlab/lsl/builtins*
- src/scriptlab/lsl/interp.*
- src/scriptlab/lsl/parser.*
- src/scriptlab/lsl/sandbox.*
- src/scriptlab/lsl/world.h
- src/scriptlab/lslbuiltins_extra.inc
- tools/gen_lsl_extra.py
- tools/lsl_definition_check.py
- tests/CMakeLists.txt
- tests/lslhidenav.h
- tests/tst_lslpathfinding.cpp
- tests/tst_lsl*.cpp
- tests/tst_labweight.cpp

## What

WP-08, the last 15 LSL functions (12 pathfinding and 3 god-mode), simulated: a character model on flat open ground without a navmesh that moves in `step` inputs and raises `path_update`, and the three god-mode functions as "the owner has no god bit". Every guess is named in docs/LSL_GAP_FUNCTIONS.md, groups 5 and 6.
