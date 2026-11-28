Branch: feat/wp02-b-body-measure
Status: active
Pull request: pending
Files:
- src/avatarprofile.*
- src/bodymeasure.*
- src/controlapi.*
- src/controlserver.cpp
- src/CMakeLists.txt
- CMakeLists.txt
- bin/data/firestorm/avatar_skeleton.xml
- bin/data/firestorm/README.md
- tests/tst_control.cpp
- tests/bodymeasure/**
- tests/CMakeLists.txt
- tests/data/shapes/**
- fuzz/**
- tools/mcp/commands.json
- docs/CONTROL.md
- docs/ASSISTANT_GUIDE.md
- docs/packages/WP-02-ai-scriptlab-tools.md
- docs/STATUS.md

## What

WP-02 part B: body measuring for the AI. B1 reads a Second Life shape XML into an avatar profile, B2 `measure_clearance` (floor contact and distance between body parts on every frame, blue/yellow limits, steps in walking), B3 balance, B4 hover suggestion and hover table notecard.
