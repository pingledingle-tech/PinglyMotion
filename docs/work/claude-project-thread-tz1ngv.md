Branch: claude/project-thread-tz1ngv
Status: active
Pull request: pending
Files:
- src/scriptlab/lsl/interp.*
- src/scriptlab/lsl/sandbox.*
- src/scriptlab/lsl/control.cpp
- src/scriptlab/lsl/expect.cpp
- src/scriptlab/labweight.*
- src/scriptlab/labimproveview.*
- src/cli/pinglyscript.cpp
- translations/pinglymotion_en.ts
- tests/tst_labweight.cpp
- tests/tst_lsllink.cpp
- tests/scriptlabpanel/tst_labimproveview.cpp
- tests/test_pinglyscript.py
- tests/pinglyscript/memory*
- docs/CONTROL.md
- docs/SCRIPT_CLI.md
- docs/SCRIPT_LAB.md
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md
- docs/work/claude-project-thread-tz1ngv.md

## What

A memory report per script, built in Script Lab (wish 4 of the Pingle-Works testing): the sandbox keeps the most memory each script used at any time (estimated code plus values), compared with its limit, with a warning from 80 percent. Script Lab's Improve a setup page shows it (Peak column and a warning line), `lsl_run` answers it in `memory`, and pinglyscript prints the same value (`MEMORY` line, `memory-near-limit` warning) and can hold it with the expect keys `max_memory` and `no_memory_warning`.
