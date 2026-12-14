Branch: claude/project-thread-llnt6b
Status: done
Pull request: #861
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

| 2026-12-14 | owner | Stronger tests for the measuring kit and the sim analyser HUD: they caught only about 57 % of the faults the script checker makes, the goal is 80 % (offered by the job chat, owner «start» 14 Dec 08:13 Oslo) | Faults in the logger and the HUD are caught by a test before they reach Second Life | Done: measuring kit 56.7 % to 80.8 % (goal met); sim analyser HUD 63.0 % to 72.5 %, the rest are faults the sandbox cannot show (script time is 0, no worn or group objects, one parcel); report bug fixed (objects without a rez date counted as 56 years old) | [examples/simscan](../../examples/simscan/README.md) |
