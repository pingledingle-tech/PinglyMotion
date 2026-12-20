Branch: claude/project-thread-4zqkr2
Status: active
Pull request: #900
Files:
- src/scriptlab/lua/sluascript.cpp
- src/cli/suite.cpp
- src/cli/pinglyscript.cpp
- tests/test_pinglyscript_slua.py
- tests/pinglyscript/slua_ext.lua
- docs/SCRIPT_CLI.md
- docs/SLUA_LSP_LESSONS.md
- docs/README.md
- CREDITS.md
- src/scriptlab/lsl/sluadata.*
- tests/test_pinglyscript_mcp.py
- tests/pinglyscript/slua_nil.luau
- tests/pinglyscript/slua_typo.luau
- tests/pinglyscript/slua_count.luau
- tools/agent/codes.json

## What

`pinglyscript` now reads a `.lua` file as SLua when `--language` is not given (before, it read it as LSL and gave a false
error on every `.lua` file). Also writes down what the comparison with slua-lsp taught us, and credits slua-lsp as an idea source.

## Wishes

| 2026-12-20 | owner | Fix the .lua reading in pinglyscript and note the lessons from the slua-lsp comparison («Rett lua. noter lærdom og kunnskap», 20 Dec 02:15 Oslo) | A `.lua` script is checked as SLua without a flag, so no false error | Done: a `.lua` file is SLua by its name (this pull request) | [SLUA_LSP_LESSONS](../SLUA_LSP_LESSONS.md) |
| 2026-12-20 | owner | New lint: a `nil` (or a value that may be nil) passed to `pairs` or `ipairs` in SLua (from the slua-lsp comparison, not built) | A script that fails at run time on a loop over nothing is warned about before it runs | Done: built (this pull request) | [SLUA_LSP_LESSONS](../SLUA_LSP_LESSONS.md) |
| 2026-12-20 | owner | New lint: "did you mean" for a misspelled `ll.` function or event name in SLua (from the slua-lsp comparison, not built) | A typo gets its likely fix named, not only "unknown" | Done: built (this pull request) | [SLUA_LSP_LESSONS](../SLUA_LSP_LESSONS.md) |
| 2026-12-20 | owner | Guard for the type check: never report "at least N arguments" for a call that leaves out untyped parameters (slua-lsp gives 61 such false findings on the measured file) | Keeps `slua-type` free of false positives if the check grows | Done: kept out by a test (this pull request) | [SLUA_LSP_LESSONS](../SLUA_LSP_LESSONS.md) |
