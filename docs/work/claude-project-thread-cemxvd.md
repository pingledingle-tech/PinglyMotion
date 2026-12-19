Branch: claude/project-thread-cemxvd
Status: done
Pull request: #893
Files:
- src/scriptlab/lsl/builtins_object.cpp
- src/scriptlab/lsl/world.h
- src/scriptlab/lsl/world.cpp
- src/scriptlab/lsl/control_read_world.cpp
- src/controlapi.cpp
- tools/mcp/commands.json
- tools/agent/schemas/*
- tests/tst_lslownobject.cpp
- tests/tst_lslregion.cpp
- tests/pinglyscript/region_*
- tests/test_pinglyscript.py
- docs/SCRIPT_LAB.md
- docs/CONTROL.md
- docs/SCRIPT_CLI.md
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md

## What

Sandbox fixes from the owner's fourth Second Life chat log (19 Dec 2026), topic: the script checker matches
more measured Second Life facts. A missing script named in llSetScriptState, llGetScriptState or
llResetOtherScript gives Second Life's own error text; the region channel list gains RC BlueSteel; the region
option takes the estate's own avatar limit (estates set 110, 50, 40 and 12 in the log).

## Wishes

| 2026-12-19 | owner | New Second Life logs for the sandbox («her kommer nye logger til sandkasse») | The script checker answers like Second Life in more places, so a script that passes there fails less often in-world | Done: Script Lab and pinglyscript give Second Life's own "Could not find script" text, take the channel RC BlueSteel and the estate's own avatar limit (pull request 893); the other findings wait as proposals in the owner's notes | [WP-08](../packages/WP-08-script-test-cli.md) |
