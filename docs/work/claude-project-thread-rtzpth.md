Branch: claude/project-thread-rtzpth
Status: done
Pull request: pending
Files:
- src/helpermode.cpp
- src/helpermode.h
- tests/helpermode/tst_helpermode.cpp

## What

Full engineering audit 18 Dec 2026, finding P1-1: the window was drawn again and again while
nothing happened. The Helper switch got a new icon at every refresh; a new icon tells the toolbar
button its action changed, the window is laid out again, and that layout starts the next refresh of
the hint cards and the Helper. Measured on Linux (Xvfb, software OpenGL): about 2.2 processor cores
at rest before, 0.1 % after. The icon is now set only when on/off or the theme colours change.
New test `helperRestsWhenNothingHappens` (1250 changes of the switch in half a second before the
fix, 0 after).

## Wishes

| 2026-12-18 | owner | Full engineering audit, simplification and stabilisation of the whole repository, security first | Safer, smaller and easier to maintain program, with measured evidence | Running: phase 1 done (CodeQL v4.39.7 in pull request 872; idle redraw fix in pull request pending); ranked job list in the owner's notes | - |
