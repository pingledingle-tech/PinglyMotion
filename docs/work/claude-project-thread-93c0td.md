Branch: claude/project-thread-93c0td
Status: done
Pull request: #896
Files:
- src/scriptlab/lsl/parcels.*
- src/scriptlab/lsl/world.*
- src/scriptlab/lsl/sandbox.h
- src/scriptlab/lsl/sandbox_objects.cpp
- src/scriptlab/lsl/builtins_region.cpp
- src/scriptlab/lsl/builtins_physics.cpp
- src/scriptlab/lsl/builtins_detail_objects.h
- src/scriptlab/lsl/builtins_detail_values.h
- src/scriptlab/lsl/control_read_world.cpp
- src/CMakeLists.txt
- src/controlapi.cpp
- tools/mcp/commands.json
- tools/agent/schemas/*
- tests/CMakeLists.txt
- tests/tst_lslparcels.cpp
- tests/tst_lslland.cpp
- tests/tst_lslregion.cpp
- tests/tst_lslsensors.cpp
- tests/pinglyscript/parcel_survey*
- tests/pinglyscript/region_mainland.json
- tests/test_pinglyscript.py
- docs/CONTROL.md
- docs/SCRIPT_LAB.md
- docs/SCRIPT_CLI.md
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md
- examples/simscan/tests/*.pinglytest.json

## What

Script Lab sandbox more like Second Life for scanners and region limits (job C of the plan for tools against a
region's script limit, items S1 to S4): a sensor gives 32, a Full Region holds 20000 (option for 30000), several
parcels with their own owner, and OBJECT_SCRIPT_MEMORY per script kind. Only facts from the wiki or Linden Lab;
item S6 (a rez block for scripts) waits for a measurement in Second Life.

## Wishes

| 2026-12-19 | owner | Make the sandbox answer like Second Life for scanners and a region's limits: sensor of 32, a Full Region of 20000 or 30000, several parcels, script memory per script kind («Lag alle og jobb», 19 Dec, plan items S1 to S4) | A land or object scanner can be tested in pinglyscript with the numbers Second Life gives, so a test no longer passes a scanner that would miss things in-world | Done: Script Lab and pinglyscript give a sensor of 32, a Full Region of 20000 (option 30000), several parcels with their own owner, and script memory per script kind (pull request 896); the rez block for scripts waits for a measurement in Second Life | [WP-08](../packages/WP-08-script-test-cli.md) |
