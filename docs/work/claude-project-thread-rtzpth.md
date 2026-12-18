Branch: claude/project-thread-rtzpth
Status: done
Pull request: pending
Files:
- src/animationview.h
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

## Wishes
