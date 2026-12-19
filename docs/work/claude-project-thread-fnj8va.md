Branch: claude/project-thread-fnj8va
Status: active
Pull request: pending
Files:
- src/scriptlab/lsl/crawl.*
- src/scriptlab/lsl/lint.cpp
- src/scriptlab/lsl/sandbox.h
- src/scriptlab/lsl/sandbox_input.cpp
- src/scriptlab/lsl/sandbox_scripts.cpp
- src/scriptlab/lsl/sandbox_objects.cpp
- src/scriptlab/lsl/control.cpp
- src/scriptlab/lsl/control_read.cpp
- src/scriptlab/lsl/control_read_world.cpp
- src/scriptlab/lsl/interp.*
- src/scriptlab/lsl/interp_events.cpp
- src/cli/pinglyscript_commands.cpp
- tests/test_pinglyscript.py
- tests/pinglyscript/oc3_*
- tests/pinglyscript/crawl_oc3_*
- src/controlapi.cpp
- tools/mcp/commands.json
- tools/agent/schemas/*
- docs/SCRIPT_CLI.md
- docs/SCRIPT_LAB.md
- docs/CONTROL.md
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md

## What

Script checker gaps found by the OpenCollar test, round 3 (19 Dec 2026): a relog ends the owner's RLV restrictions; a
cross can be a teleport and a rezzed object with "stays" is left in its region; the crawler confirms a silent button by
waiting 10 seconds more, and takes "skip" and "max_seconds"; key-not-null warns when the key is also set to "";
attach-logout is quiet when only the wearer is told; list-compare is quiet for the length check before an item compare.
Also fixed: CHANGED_TELEPORT is 0x200, not 0x400, for the arrival memory peak.

## Wishes

| 2026-12-19 | owner | Check every OpenCollar button, stress them, and fix the script checker's gaps from the OpenCollar test, round 3 («sjekk alle knapper og stress det», «fiks scriptchecker også», 19 Dec 01:40 and 01:43) | A crawl reaches every button of a big menu without false "silent button" alarms, and relog, teleport and three lint checks answer like Second Life, so a green test means more | Running: pull request pending | [WP-08](../packages/WP-08-script-test-cli.md) |
