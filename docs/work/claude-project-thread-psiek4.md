Branch: claude/project-thread-psiek4
Status: active
Pull request: #836
Files:
- tools/agent/**
- tests/test_pinglyscript_mcp.py
- tests/pinglyscript/CMakeLists.txt
- docs/SCRIPT_CLI.md
- docs/STATUS.md

## What

AI agent kit for pinglyscript (task 5 of the plan "pinglyscript as test platform", 8 Dec 2026; the project owner on 8 Dec 2026: «Start alle»): an MCP server over stdio around the command line tool (no program window), a JSON Schema for test files, `explain <code>`, a PowerShell installer for Windows and a shared test standard for AI agents (`tools/agent/AI_TEST_STANDARD.md`), so outside AI agents can install, discover, write and run tests and read the results. The whole kit lives in `tools/agent/`. The WP-08 tick is added after pull request 835 (which claims the work package file) merges.

## Wishes

| 2026-12-08 | owner | AI agent kit for pinglyscript: an MCP server without the program window, a JSON Schema for test files, `explain <code>`, a Windows installer and a shared test standard for AI agents (plan PLAN_pinglyscript_testplattform_8des task 5; «Start alle», 8 Dec 09:49) | Outside AI agents (Claude, Codex and others) can install the script checker, find what it can do, write and run tests and read the results without a person or the PinglyMotion window | Done: `tools/agent/` with `pinglyscript_mcp.py` (16 tools, only inside `--root`, `--read-only`), `schemas/pinglytest.schema.json` and `pinglycrawl.schema.json`, `codes.json`, `get_pinglyscript.ps1` and `AI_TEST_STANDARD.md`; new instruction text for AIs in Drive (pull request 836) | [WP-08](../packages/WP-08-script-test-cli.md) task 32 |
