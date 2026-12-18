Branch: claude/project-thread-2t1fqe
Status: done
Pull request: #883
Files:
- src/pinglymotion.rc
- src/icons.qrc
- src/pinglymotionwindow.cpp
- tests/mainwindow/tst_mainwindow.cpp
- tests/test_app_icon.py
- docs/testing/next-beta.md

## What

Program icon while the program runs: the owner saw no PinglyMotion icon in the Windows taskbar.
The Windows resource file named the icon `appIcon`, but Qt looks for `IDI_ICON1` to give its
windows an icon, so the exe had an icon in Explorer and the running windows had none. Renamed it to
`IDI_ICON1`, and the main window now also sets the stick-figure icon (from `icons.qrc`) on itself and
as the program's icon, so Linux and the panels taken out of the window get it too.

## Wishes

| 2026-12-18 | owner | Show the program icon in the taskbar while PinglyMotion runs | The user finds the running program by its stick-figure icon in the taskbar and Alt+Tab | Running: pull request 883 | - |
