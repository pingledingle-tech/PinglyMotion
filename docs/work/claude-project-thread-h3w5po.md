Branch: claude/project-thread-h3w5po
Status: active
Pull request: pending
Files:
- src/facepose.*
- src/controlapiface.cpp
- src/controlapi.cpp
- src/controlapi.h
- src/CMakeLists.txt
- tests/facepose/**
- tests/CMakeLists.txt
- tests/tst_control.cpp
- tools/mcp/commands.json
- fuzz/corpus/control/**
- docs/CONTROL.md
- docs/ASSISTANT_GUIDE.md
- docs/packages/WP-27-bento-face.md
- docs/packages/PARKED.md
- docs/packages/WISHES.md
- docs/STATUS.md
- docs/README.md
- docs/ROADMAP.md
- docs/DECISIONS.md

## What

WP-27 part 1: ready-made Bento face expressions (mouth, eyes, brows, where the eyes look) that the
program turns into keys on the Second Life face joints, with a strength, and the control command
`set_face` for the AI assistant. Measured on the program's own Ruth2 and Max bodies in the tests.
