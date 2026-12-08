Branch: claude/project-thread-djzke1
Status: active
Pull request: #816
Files:
- src/bodylist.*
- src/bodylistdialog.*
- src/pinglymotionwindowbodies.cpp
- src/pinglymotionwindow.cpp
- src/pinglymotionwindow.h
- src/pinglymotionwindowaurora.cpp
- src/menuspec.h
- src/CMakeLists.txt
- tests/bodylist/**
- tests/CMakeLists.txt
- tests/menutexts/tst_menutexts.cpp
- tests/mainwindow/tst_mainwindow.cpp
- tests/tooltips/tst_tooltips.cpp
- tests/keyboardfocus/tst_keyboardfocus.cpp
- cmake/test_locks.cmake
- fuzz/fuzz_bodyshape.cpp
- fuzz/bodyshape.dict
- fuzz/corpus/bodyshape/**
- translations/*.ts
- docs/MANUAL.md
- docs/MANUAL.no.md
- docs/manual.html
- docs/manual.no.html
- docs/manual.mare.html
- docs/mockup/index.html
- docs/packages/WP-26-aurora-body-shape.md
- docs/packages/WISHES.md
- docs/STATUS.md

## What

A list of named bodies in View > Body: each body keeps its own shape file and its own hover table, one click switches between them, and the list is remembered between starts (the owner's «Så start liste», 8 Dec 2026).
