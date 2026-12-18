Branch: claude/project-thread-rtzpth
Status: done
Pull request: pending
Files:
- tests/mainwindow/tst_mainwindow.cpp

## What

Full engineering audit 18 Dec 2026, finding P2-5 (coverage): File > Save, File > Save As and the
"File Exists" question had no test (pinglymotionwindowfile.cpp 25 % of lines run). New test
`fileMenuSaveAndSaveAs` in tests/mainwindow drives the menu actions and answers the real file
picker and question: Save writes the opened file; Save As cancelled writes nothing; Save As with a
new name adds .dingle and renames the title; over an existing file "No" leaves that file as it was
and "Yes" overwrites it. A changed overwrite check makes the test fail.

Found on the way: the window's destructor calls qApp->exit (as File > Exit does), so in a test
program every dialog after the first test's window returned at once, as if cancelled. The test's
cleanup now runs one event loop to its end, which clears that. No program code changes.

## Wishes

| 2026-12-18 | owner | Full engineering audit, simplification and stabilisation of the whole repository, security first | Safer, smaller and easier to maintain program, with measured evidence | Running: CodeQL v4.39.7 (pull request 872), idle redraw fix (873), unsaved work kept after a crash (877), icons made once (878), check_animation in named steps (881); File menu save test in this pull request | - |
