Branch: claude/project-thread-jekzpq
Status: active
Pull request: pending
Files:
- src/CMakeLists.txt
- tests/test_pinglyscript.py
- docs/SCRIPT_CLI.md

## What

F1 of the Script Lab test report (multi-object menus): `pinglyscript.exe` asked for `Qt6Gui.dll`. The QtCore part of the Script Lab core becomes its own static library, so the tool links QtCore only.
