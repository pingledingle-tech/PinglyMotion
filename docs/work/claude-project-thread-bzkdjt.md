Branch: claude/project-thread-bzkdjt
Status: done
Pull request: #819
Files:
- src/scriptlab/lua/**
- src/scriptlab/lsl/interp.cpp
- src/CMakeLists.txt
- CMakeLists.txt
- tests/test_pinglyscript_slua.py
- fuzz/CMakeLists.txt
- tests/pinglyscript/slua_*
- docs/SLUA_RULES.md
- docs/SCRIPT_CLI.md
- docs/DEV.md
- docs/packages/WP-20-slua-checker.md
- docs/packages/WISHES.md
- docs/STATUS.md

## What

Two gaps in the SLua part of the script checker (owner: «Start alle», 8 Dec 2026): a link message (or on_rez) that reaches an SLua script before its top-level code has run was lost, and SLua scripts had no type check. The event now waits until the script has started; Luau's own type checker with Linden Lab's definitions reports calls and operations that would fail when the script runs.
