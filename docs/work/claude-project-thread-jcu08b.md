Branch: claude/project-thread-jcu08b
Status: done
Pull request: #835
Files:
- src/scriptlab/lsl/coverage.*
- src/scriptlab/lsl/coverage_hook.h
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
- src/cli/pinglyscript.cpp
- src/CMakeLists.txt
- tests/test_pinglyscript.py
- docs/SCRIPT_CLI.md
- docs/STATUS.md

## What

Task 4 of the plan "pinglyscript as test platform" (8 Dec 2026): code coverage, mutation testing and a state graph
for LSL scripts. Which lines, branches, event handlers and `state` changes a test reaches; `mutate` changes a script
in small ways and says which changes no test noticed; the state graph shows every state and change, and which were
taken. New code in its own files. The command lines in `src/cli/pinglyscript.cpp`, `src/CMakeLists.txt` and the
section in `docs/SCRIPT_CLI.md` were added after the Test Center pull request (834) merged.

## Wishes

| 2026-12-08 | owner | Code coverage, mutation testing and a state graph for LSL scripts (plan PLAN_pinglyscript_testplattform_8des task 4; «Start alle», 8 Dec 09:49) | Sees which lines, branches and states the tests never reach, and whether the tests would notice a fault | Done: `pinglyscript cover` (lines, branches, handlers, functions, states and state changes the tests never reach), `pinglyscript mutate` (small changes no test noticed) and `pinglyscript states` (state graph, unreachable states, DOT) for LSL scripts; coverage inside `suite` not done (pull request 835) | [WP-08](../packages/WP-08-script-test-cli.md) |
