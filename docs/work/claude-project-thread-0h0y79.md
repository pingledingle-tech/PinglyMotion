Branch: claude/project-thread-0h0y79
Status: active
Pull request: #735
Files:
- src/scriptlab/labwatcher.*
- src/scriptlab/labfolder.*
- src/scriptlab/labeditor.*
- src/scriptlab/labtree.cpp
- src/scriptlab/scriptlabpanel*.cpp
- src/scriptlab/scriptlabpanelui.h
- src/scriptlab/lsl/control.*
- src/setupdialog.h
- src/controlapi.cpp
- src/cli/pinglyscript.cpp
- tests/setupdialog/**
- docs/MANUAL*.md
- docs/manual*.html
- docs/PRODUCT.md
- tests/tst_labwatcher*.cpp
- tests/labeditor/**
- tests/scriptlab*/**
- tests/CMakeLists.txt
- translations/**
- docs/SCRIPT_LAB.md
- docs/CONTROL.md
- docs/SCRIPT_CLI.md
- docs/packages/WP-20-slua-checker.md
- docs/packages/WISHES.md
- docs/STATUS.md
- docs/work/claude-project-thread-0h0y79.md

## What

WP-20 part 2: SLua in the Script Lab window. With the Lua switch on in Setup, `.luau` and
`.slua` files in the watched folder are checked and run by the same code as `pinglyscript`
(Linden Lab's SLua engine, the sandbox), and the editor's language follows the file.
Part 3 (release builds and the web page) follows in its own pull request.
