Branch: feat/wp02-a2-compare
Status: active
Pull request: pending
Files:
- src/animcompare.*
- src/controlapi.*
- src/controlserver.cpp
- src/CMakeLists.txt
- fuzz/CMakeLists.txt
- fuzz/control.dict
- fuzz/corpus/control/**
- tests/tst_control.cpp
- docs/CONTROL.md
- docs/ASSISTANT_GUIDE.md
- tools/mcp/commands.json
- docs/packages/WP-02-ai-scriptlab-tools.md
- docs/STATUS.md

## What

WP-02 task A2: a read-only control command `compare` that diffs two versions of an animation on every frame and every joint (turned joints, moved joints, hip position, frames that changed, keys and easing, distances between joint pairs).
