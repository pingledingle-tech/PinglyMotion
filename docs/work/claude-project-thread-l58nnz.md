Branch: claude/project-thread-l58nnz
Status: active
Pull request: pending
Files:
- CMakeLists.txt
- cmake/test_locks.cmake
- src/CMakeLists.txt
- src/pinglymotionwindow.cpp
- src/pinglymotionwindow.h
- tests/mainwindow/**
- docs/DEV.md

## What

Refactoring after the 4 Dec review, part 5: build the main window as a library the program and the tests both link, and test the real window and its 3D view (title, menus, open and save, camera moves of the mouse and keys).
