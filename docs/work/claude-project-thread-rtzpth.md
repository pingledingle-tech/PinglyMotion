Branch: claude/project-thread-rtzpth
Status: done
Pull request: pending
Files:
- src/recovery.*
- src/pinglymotionwindowrecovery.cpp
- src/pinglymotionwindow.h
- src/pinglymotionwindow.cpp
- src/pinglymotionwindowfile.cpp
- src/animation.h
- src/animation.cpp
- src/CMakeLists.txt
- tests/recovery/**
- tests/CMakeLists.txt
- tests/mainwindow/tst_mainwindow.cpp
- bin/NEWS
- docs/testing/next-beta.md

## What

Full engineering audit 18 Dec 2026, finding P1-2 (owner chose «1 a»): a crash lost everything since
the last save. Now every animation with unsaved changes is copied once a minute as an ordinary
.dingle file into a folder of the program's own (next to the settings), with a lock while the
program runs. A normal close removes it. After a crash the next start asks: Open it (opens the work
as unsaved), Not now (asks again next time) or Throw it away. Two programs at once never see each
other's work. No file format changes; original files are never touched. Tests: a second process
that keeps work and is killed (tests/recovery), and the window keeping, finding and opening the work
again (tests/mainwindow).

## Wishes

| 2026-12-18 | owner | Full engineering audit, simplification and stabilisation of the whole repository, security first | Safer, smaller and easier to maintain program, with measured evidence | Running: phase 1 done (CodeQL v4.39.7 in pull request 872, idle redraw fix in pull request 873); unsaved work kept after a crash in pull request pending | - |
