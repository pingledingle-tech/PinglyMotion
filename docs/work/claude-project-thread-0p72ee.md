Branch: claude/project-thread-0p72ee
Status: done
Pull request: #771
Files:
- src/handmotion.*
- src/CMakeLists.txt
- src/controlapi.*
- src/handstab.*
- src/librarycard.cpp
- src/pinglymotionwindow.h
- src/pinglymotionwindowjoints.cpp
- library/cards.json
- tools/mcp/commands.json
- fuzz/control.dict
- tests/CMakeLists.txt
- tests/handmotion/**
- tests/handstab/tst_handstab.cpp
- tests/mainwindow/tst_mainwindow.cpp
- tests/tst_control.cpp
- translations/pinglymotion_en.ts
- docs/CONTROL.md
- docs/ASSISTANT_GUIDE.md
- docs/packages/WP-02-ai-scriptlab-tools.md
- docs/packages/WISHES.md
- docs/testing/next-beta.md
- docs/STATUS.md
- docs/work/claude-project-thread-0p72ee.md

## What

Living hands: the 531 library clips have no finger joints, so their hands stayed stiff. Finger
motion is now made from each clip's own arm motion (src/handmotion.h): load_reference and Use this
give both hands living hands (option hands: still to skip), and the Hands tab has a "Make the
fingers move" button for any animation. Owner started it with «Start: fingerbevegelse» (5 Dec 2026).
