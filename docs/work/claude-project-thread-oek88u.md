Branch: claude/project-thread-oek88u
Status: done
Pull request: #799
Files:
- src/scriptlab/lsl/sandbox*
- src/scriptlab/lsl/world.h
- src/scriptlab/lsl/builtins_object.cpp
- src/controlapi.cpp
- docs/CONTROL.md
- docs/DECISIONS.md
- tests/tst_lsllink.cpp
- tests/tst_labchains.cpp
- tools/mcp/commands.json
- tests/lsllink/**
- tests/pinglyscript/**
- docs/SCRIPT_LAB.md
- docs/SCRIPT_CLI.md
- docs/packages/WP-08*.md
- docs/packages/notes/WP-09-estimat.md

## What

Parked item 5, started by the project owner on 7 Dec 2026 («5 fiks det»): `llRegionSayTo` between prims in the Script Lab sandbox. Each prim gets its own key (`llGetKey` as `llGetLinkKey`), and `llRegionSayTo` to a prim's key reaches only that prim, as in Second Life.
