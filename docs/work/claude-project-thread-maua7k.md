Branch: claude/project-thread-maua7k
Status: active
Pull request: pending
Files:
- src/scriptlab/lsl/world.h
- src/scriptlab/lsl/world.cpp
- src/scriptlab/lsl/sandbox.h
- src/scriptlab/lsl/sandbox.cpp
- src/scriptlab/lsl/sandbox_damage.cpp
- src/scriptlab/lsl/sandbox_internal.h
- src/scriptlab/lsl/sandbox_scripts.cpp
- src/scriptlab/lsl/sandbox_input.cpp
- src/scriptlab/lsl/sandbox_objects.cpp
- src/scriptlab/lsl/sandbox_rez.cpp
- src/scriptlab/lsl/builtins_gap.cpp
- src/scriptlab/lsl/builtins_detail_objects.h
- src/scriptlab/lsl/interp.cpp
- src/scriptlab/lsl/interp.h
- tests/tst_lslshared.cpp
- tests/tst_lslgap.cpp
- tests/pinglyscript/shared_*
- docs/LSL_GAP_FUNCTIONS.md
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md

## What

WP-08 task 30 (the project owner on 9 Dec 2026: «Fiks alt»; the rest of the code review of 8 Dec 2026, B2, B3, B5, B7 and the duplication point): negative llDamage heals an avatar (the wiki), several hits waiting for one script come in one on_damage (num_detected), an avatar at 0 health gets its health back (region setting restore_health) and regains health over time (health_regen_rate), llGetAttachedList and llGetAttachedListFiltered list in the order the objects were attached, and one helper gives an object's owner instead of 27 copies of the same expression.

## Wishes

| 2026-12-09 | owner | Fix the rest of the code review of 8 Dec: healing, several hits in one on_damage, respawn, attach order | Damage and healing scripts are tested like in Second Life | Running: pull request pending | [WP-08](../packages/WP-08-script-test-cli.md) |
