Branch: claude/project-thread-tt706t
Status: done
Pull request: #834
Files:
- src/cli/suite.*
- src/cli/pinglyscript.cpp
- tests/test_pinglyscript.py
- docs/SCRIPT_CLI.md
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md
- src/cli/report_junit.*
- src/CMakeLists.txt
- tests/pinglyscript/CMakeLists.txt
- tests/test_pinglyscript_suite.py
- tests/pinglysuite/**
- rlv-tools-template/pinglysuite.json
- rlv-tools-template/README.md

## What

Test Center core (task 2 of the 8 Dec test-platform plan, WP-08 item 30): `pinglyscript suite <folder>` finds every script and test file in a project, runs check, rlv, run, crawl and scenario, and keeps the results locally in `.pinglytest/` (one JSON per run, the last JUnit XML, a cache by file content), so `--changed` runs only what changed and `--repeat N` finds tests whose answer depends on the script order. No new program, no server, no GitHub Actions needed.

## Wishes

| 2026-12-08 | owner | Test Center: one local command that tests a whole script project, with stored results, JUnit and JSON, a cache and "run only what changed", no new app or server and no GitHub Actions (plan PLAN_pinglyscript_testplattform_8des task 2; «Start alle», 8 Dec 09:49) | One command tests every script and test file of a project on the owner's own machine; only what changed runs again; VS Code and other tools read the JUnit file | Done: `pinglyscript suite` with the store in `.pinglytest/` (JSON per run, JUnit, cache by file content), `--changed`, `--repeat N` with shuffled orders and `run --seed`, `pinglysuite.json`; golden log and git hook not done (pull request 834) | [WP-08](../packages/WP-08-script-test-cli.md) |
