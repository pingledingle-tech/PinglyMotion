Branch: claude/project-thread-n10um2
Status: done
Pull request: #811
Files:
- src/scriptlab/lsl/**
- src/scriptlab/rlvbehaviours.*
- src/scriptlab/rlvstate.*
- src/cli/pinglyscript.cpp
- tests/**
- reference/rlv/known.txt
- docs/SCRIPT_CLI.md
- docs/SCRIPT_LAB.md
- docs/CONTROL.md
- docs/packages/WP-08-script-test-cli.md
- docs/packages/WISHES.md
- docs/STATUS.md
- src/controlapi.cpp
- tools/mcp/commands.json

## What

Four script checker gaps the project owner found with pinglyscript 0.3.0-beta.4-102 (7 Dec 2026): where a touch hits a face (face, ST, UV and more in a touch input), RLVa's own answer to `@versionnew` (as Firestorm), `llRegionSayTo` to what an avatar wears (check and test), and the RLV mode in the test file. Also fixes old text that says sitting cannot be tested.
