Branch: claude/project-thread-llnt6b
Status: active
Pull request: pending
Files:
- tools/slmeasure/
- examples/simscan/
- tests/test_slmeasure.py
- tests/test_simscan.py

## What

Stronger tests for the Second Life measuring kit (`tools/slmeasure/`) and the sim analyser HUD
(`examples/simscan/`): at merge they caught 56.7 % and 63 % of the small faults that
`pinglyscript suite . --mutate` puts in the scripts, under the goal of 80 %. This job adds checks in the
test files (and fixes in the scripts where a test shows a real fault) until the goal is reached, or says why not.

## Wishes
