Branch: claude/project-thread-tt706t
Status: active
Pull request: #834
Files:
- src/cli/suite.*
- src/cli/report_junit.*
- src/CMakeLists.txt
- tests/pinglyscript/CMakeLists.txt
- tests/test_pinglyscript_suite.py
- tests/pinglysuite/**
- rlv-tools-template/pinglysuite.json
- rlv-tools-template/README.md

## What

Test Center core (task 2 of the 8 Dec test-platform plan, WP-08 item 30): `pinglyscript suite <folder>` finds every script and test file in a project, runs check, rlv, run, crawl and scenario, and keeps the results locally in `.pinglytest/` (one JSON per run, the last JUnit XML, a cache by file content), so `--changed` runs only what changed and `--repeat N` finds tests whose answer depends on the script order. No new program, no server, no GitHub Actions needed. The one dispatch line in `src/cli/pinglyscript.cpp`, the text in `docs/SCRIPT_CLI.md` and the WP-08 tick are added when pull requests 831 and 833 (which claim those files) have merged.

## Wishes

| 2026-12-08 | owner | Test Center: one local command that tests a whole script project, with stored results, JUnit and JSON, a cache and "run only what changed", no new app or server and no GitHub Actions (plan PLAN_pinglyscript_testplattform_8des task 2; «Start alle», 8 Dec 09:49) | One command tests every script and test file of a project on the owner's own machine; only what changed runs again; VS Code and other tools read the JUnit file | Running: pull request 834 | [WP-08](../packages/WP-08-script-test-cli.md) |
