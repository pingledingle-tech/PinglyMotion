Branch: claude/project-thread-5345os
Status: active
Pull request: #747
Files:
- src/facetab.*
- src/facepose.*
- src/controlapiface.cpp
- src/controlapi.cpp
- src/controlapi.h
- src/pinglymotionwindow.h
- src/pinglymotionwindow.cpp
- src/pinglymotionwindowjoints.cpp
- src/pinglymotionwindowbuild.cpp
- src/pinglymotionwindowundo.cpp
- src/CMakeLists.txt
- src/lucideicons.cpp
- src/posedescribe.cpp
- src/motiondescribe.cpp
- tests/facetab/**
- tests/facepose/**
- tests/CMakeLists.txt
- tests/tst_control.cpp
- tests/keyboardfocus/**
- tests/uirender/**
- tools/mcp/commands.json
- fuzz/corpus/control/**
- translations/**
- docs/mockup/index.html
- docs/MANUAL*.md
- docs/manual*.html
- docs/CONTROL.md
- docs/ASSISTANT_GUIDE.md
- docs/packages/WP-27-bento-face.md
- docs/packages/WISHES.md
- docs/STATUS.md
- docs/testing/next-beta.md

## What

WP-27 parts 2 and 3: the Face tab of the Joints panel (expression tiles by part, a Strength slider,
a line that says what the face shows, Reset face, Blink and Look at the camera over a frame range)
and the face over time in `set_face` (blink, look at the camera) and in `describe_pose`.
Built on part 1 (PR 738).
