Branch: claude/project-thread-ia6wmw
Status: active
Pull request: pending
Files:
- src/**
- tests/tooltips/**
- CMakeLists.txt
- cmake/test_locks.cmake
- tests/emptystate/tst_emptystate.cpp
- tests/guidance/tst_guidance.cpp
- tests/selectedjoint/tst_selectedjoint.cpp
- translations/pinglymotion_en.ts
- docs/TEACHING_TEXTS.md
- docs/packages/WP-33-beginner-tips.md
- docs/packages/WISHES.md
- docs/STATUS.md

## What

Every button, tab, slider and field in the program gets a short tip in plain words
(no unexplained short forms), area by area in a few pull requests, with an automatic
test that walks the real window and fails on a control without a tip, an empty tip
or a tip that is too long (WP-33).
