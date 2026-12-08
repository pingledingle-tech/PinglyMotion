Branch: claude/project-thread-jcu08b
Status: active
Pull request: pending
Files:
- src/scriptlab/lsl/coverage.*
- src/scriptlab/lsl/mutate.*
- src/scriptlab/lsl/stategraph.*
- src/scriptlab/lsl/interp.h
- src/scriptlab/lsl/interp_eval.cpp
- src/cli/cover_cmd.*
- tests/tst_lslcoverage.cpp
- tests/CMakeLists.txt
- tests/pinglyscript/cover/**
- tests/test_pinglyscript_cover.py
- docs/packages/WP-08-script-test-cli.md

## What

Task 4 of the plan "pinglyscript as test platform" (8 Dec 2026): code coverage, mutation testing and a state graph
for LSL scripts. Which lines, branches, event handlers and `state` changes a test reaches; `mutate` changes a script
in small ways and says which changes no test noticed; the state graph shows every state and change, and which were
taken. New code in its own files. The command lines in `src/cli/pinglyscript.cpp`, `src/CMakeLists.txt`,
`tests/pinglyscript/CMakeLists.txt` and the section in `docs/SCRIPT_CLI.md` are added after the Test Center pull
request (834) that claims those files has merged.

## Wishes

| 2026-12-08 | owner | Code coverage, mutation testing and a state graph for LSL scripts (plan PLAN_pinglyscript_testplattform_8des task 4; «Start alle», 8 Dec 09:49) | Sees which lines, branches and states the tests never reach, and whether the tests would notice a fault | Running: pull request pending | [WP-08](../packages/WP-08-script-test-cli.md) |
