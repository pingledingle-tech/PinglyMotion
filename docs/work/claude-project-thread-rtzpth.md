Branch: claude/project-thread-rtzpth
Status: done
Pull request: pending
Files:
- src/lucideicons.cpp
- tests/viewtools/tst_viewtools.cpp
- tests/scriptlabpanel/tst_scriptlabdesign.cpp

## What

Full engineering audit 18 Dec 2026, finding P3-1: every toolbar button asked for its Lucide icon on
each paint, and each time the SVG path data was read again and the icon drawn again at six sizes in
three modes. Now each outline is read once and each icon in the same colours is drawn once and
shared (QIcon copies share their pictures); new colours after a theme change make new icons, and the
list is emptied if it ever passes 1024 icons. Nothing changes on screen. Test: tests/viewtools
iconsAreDrawnOnce (fails before the change); the Script Lab folding test now expects the down
chevron to be the same shared icon again.

## Wishes

| 2026-12-18 | owner | Full engineering audit, simplification and stabilisation of the whole repository, security first | Safer, smaller and easier to maintain program, with measured evidence | Running: CodeQL v4.39.7 (pull request 872), idle redraw fix (873), unsaved work kept after a crash (877); icons made once instead of on every paint in this pull request | - |
