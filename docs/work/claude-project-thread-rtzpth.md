Branch: claude/project-thread-rtzpth
Status: done
Pull request: #891
Files:
- src/animationview.h
- src/pinglymotionwindow.cpp
- tests/viewmouse/**
- CMakeLists.txt
- cmake/test_locks.cmake

## What

Engineering audit 18 Dec: a test of the mouse in the 3D view, the weakest-tested part of the
program (about 13 to 33 % of its lines ran in the tests). Clicking on a bone picks that joint,
clicking in empty space picks nothing, and dragging a forearm pulls the arm and moves it on screen.
The test needs real OpenGL: it runs where ctest has a display (the sanitizer job runs ctest under
xvfb) and skips offscreen. `AnimationView::toScreen` became public so the test can click where a
joint is drawn.

The test found a real fault: a window deleted without being closed first was hidden by ~QWidget
after its own part was gone, and the panels' signals then ran its code (UBSan in the sanitizer job).
The destructor now hides the window while it is still whole.

## Wishes
