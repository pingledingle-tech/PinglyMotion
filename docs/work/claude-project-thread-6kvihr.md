Branch: claude/project-thread-6kvihr
Status: done
Pull request: #743
Files:
- src/scriptlab/lsl/crawl.*
- src/scriptlab/lsl/control.cpp
- src/scriptlab/lsl/control.h
- src/scriptlab/CMakeLists.txt
- src/CMakeLists.txt
- src/controlapi.cpp
- src/cli/pinglyscript.cpp
- tools/mcp/commands.json
- tests/pinglyscript/**
- tests/test_pinglyscript.py
- tests/tst_control.cpp
- fuzz/corpus/control/**
- fuzz/control.dict
- tests/pinglyscript/crawl_*
- docs/SCRIPT_CLI.md
- docs/CONTROL.md
- docs/packages/WP-29-menu-crawler.md
- docs/packages/WISHES.md
- docs/STATUS.md
- docs/README.md

## What

A command that presses every button of a script's menus (llDialog) in one go, built in the Script Lab core (`lsl_crawl`) so the program and `pinglyscript crawl` share the same code (WP-29, wish from issue 651).
