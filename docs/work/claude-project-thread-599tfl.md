Branch: claude/project-thread-599tfl
Status: active
Pull request: pending
Files:
- src/scriptlab/lsl/builtins_gap.cpp
- src/scriptlab/lsl/sandbox_damage.cpp
- src/scriptlab/lsl/sandbox.h
- src/scriptlab/lsl/sandbox_internal.h
- src/scriptlab/lsl/sandbox_scripts.cpp
- src/scriptlab/lsl/world.h
- src/scriptlab/lsl/interp.*
- src/CMakeLists.txt
- tests/tst_lslgap.cpp
- docs/LSL_GAP_FUNCTIONS.md
- docs/CONTROL.md
- docs/packages/WP-08-script-test-cli.md
- docs/packages/WISHES.md
- docs/STATUS.md
- docs/work/**

## What

Item 6 of the sandbox gap list (small gaps; the project owner on 8 Dec 2026 02:52 Oslo: «Start alle»):
`llGiveAgentInventory` gives the items (not only a log line), `llGetAttachedListFiltered` applies its filter,
and `llDamage` on another object or avatar of the sandbox raises the damage events in their scripts.
