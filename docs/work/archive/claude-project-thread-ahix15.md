Branch: claude/project-thread-ahix15
Status: done
Pull request: #705
Files:
- src/scriptlab/lsl/**
- src/cli/pinglyscript.cpp
- tests/pinglyscript/**
- tests/test_pinglyscript.py
- tests/tst_lslanswers.cpp
- tests/tst_lsllink.cpp
- tests/tst_lslworld.cpp
- tests/data/scriptlab/scenarios.json
- docs/CONTROL.md
- docs/SCRIPT_CLI.md
- docs/packages/WP-15-script-lab-web.md
- docs/STATUS.md

## What

WP-15 tasks 6 to 8, three gaps in the Script Lab sandbox that the Pingle-Works tests found after WP-14: the whole log in long runs (log_limit), a start delay when a script is loaded (start_delay), and simulated L$ balances (balance, balances, expectation balance). pinglyscript and the web page get them from the same code.
