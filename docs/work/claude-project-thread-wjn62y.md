Branch: claude/project-thread-wjn62y
Status: active
Pull request: pending
Files:
- src/scriptlab/labcoverage.*
- src/scriptlab/labimproveview.*
- src/scriptlab/labwatcher.*
- src/scriptlab/scriptlabpanelwindow.cpp
- src/CMakeLists.txt
- tests/scriptlabpanel/tst_labimproveview.cpp
- translations/*.ts
- docs/SCRIPT_LAB.md
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md

## What

Code coverage in Script Lab (owner, 9 Dec 2026: «Start 1, 2, 3, 4», item 2). The page Improve a setup gets a table
"How much of the scripts ran": per LSL script the lines and conditions that the folder run and the replays of the
recording reached, and what was never reached (lines, events, functions, conditions, states). Enter on a row shows the
first line that never ran in the editor. The coverage goals in `pinglysuite.json` and `suite` were already merged (PR 838).

## Wishes

| 2026-12-08 | owner | Code coverage, mutation testing and a state graph for LSL scripts (plan PLAN_pinglyscript_testplattform_8des task 4; «Start alle», 8 Dec 09:49) | Sees which lines, branches and states the tests never reach, and whether the tests would notice a fault | Done: `pinglyscript cover` (lines, branches, handlers, functions, states and state changes the tests never reach), `pinglyscript mutate` (small changes no test noticed) and `pinglyscript states` (state graph, unreachable states, DOT) for LSL scripts; coverage goals in `suite` (pull request 838) and a coverage table on the Improve a setup page of Script Lab (pull request pending) | [WP-08](../packages/WP-08-script-test-cli.md) |
