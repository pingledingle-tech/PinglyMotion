Branch: claude/project-thread-wv0glp
Status: active
Pull request: pending
Files:
- src/scriptlab/lsl/control.*
- src/scriptlab/lsl/sandbox.*
- src/scriptlab/lsl/interp.*
- src/scriptlab/labrecipe.*
- tests/tst_lsltimejump.cpp
- tests/tst_labrecipe.cpp
- tests/CMakeLists.txt
- tests/test_pinglyscript.py
- tests/pinglyscript/daily_quota.*
- translations/pinglymotion_en.ts
- docs/CONTROL.md
- docs/SCRIPT_LAB.md
- docs/SCRIPT_CLI.md
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md

## What

Time jump in Script Lab (wish 5 from the Pingle-Works test): the input `time_jump` with `skip` moves the whole simulated
clock forward at once, so daily quotas, cooldowns and "after some hours" rules are tested in seconds. The recipe step
`skip` does the same in the Script Lab window. Built in the sandbox, so `lsl_run`, `lsl_event` and `pinglyscript` all have it.
