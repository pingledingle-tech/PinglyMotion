Branch: feat/wp02-a1-joint-positions
Status: done
Pull request: #543
Files:
- src/jointpositions.*
- src/controlapi.*
- src/controlserver.cpp
- src/CMakeLists.txt
- fuzz/CMakeLists.txt
- fuzz/control.dict
- fuzz/corpus/control/**
- tests/tst_control.cpp
- tests/CMakeLists.txt
- docs/CONTROL.md
- docs/ASSISTANT_GUIDE.md
- tools/mcp/commands.json
- docs/packages/WP-02-ai-scriptlab-tools.md
- docs/STATUS.md

## What

WP-02 task A1: a read-only control command `joint_positions` that gives the world position of every joint on every frame (in-betweens included), with optional distances between joint pairs, so an assistant can measure knees and feet without hand calculation.
