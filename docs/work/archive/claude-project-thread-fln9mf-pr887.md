Branch: claude/project-thread-fln9mf
Status: done
Pull request: #887
Files:
- src/panellayout.h
- src/pinglymotionwindowview.cpp
- src/topbar.cpp
- src/framespeech.h
- src/pinglymotionwindowscene.cpp
- src/pinglymotionwindowfields.cpp
- CMakeLists.txt
- tests/framespeech/*
- tests/panellayout/tst_panellayout.cpp
- tests/uirender/tst_mainpanels.cpp
- tests/uirender/CMakeLists.txt
- tests/emptystate/tst_emptystate.cpp
- tests/test_site_menu.py
- tools/site/build_manual.py
- docs/site.css
- docs/download.html
- docs/library.html
- docs/privacy.html
- docs/pinglyscript.html
- docs/share.html
- docs/scriptlab/index.html
- docs/manual*.html
- translations/pinglymotion_*.ts

## What

Audit 18 Dec 2026, usability and accessibility, proposals A to C from the audit note. A: at 200 percent
on a 1920 x 1080 screen the window was held wider than the screen by the wide panel layout, so Setup and
the Selected joint panel were off screen; the panels are now laid out for the width the screen leaves
and the window shrinks to fit (never a maximised or full-screen window), and the top bar's "more
buttons" arrow is visible and named. B: the website pages get one banner landmark each, named footer
link lists and a named side box in the manual, so axe finds no landmark problems. C: a screen reader
hears "Frame 3 of 30" for the frame number and the frame slider, and stepping through a stopped
animation is said out loud (Qt 6.8 and newer), never while playing, dragging or when the slider has
the focus.

## Wishes

| 2026-12-18 | owner | Audit proposals A-C: 200 percent scaling fits a 1080p screen, website landmarks, current frame for screen readers | People with large text see every panel, screen reader users find their way on the website and hear the frame | Done: 200 percent fits a 1080p screen, website landmarks, current frame named and said for screen readers (pull request 887) | - |
