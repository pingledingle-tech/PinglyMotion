Branch: claude/script-lint-1796518497
Status: done
Pull request: #778
Files:
- src/scriptlab/lsl/lint.cpp
- src/controlapi.cpp
- tools/mcp/commands.json
- tests/tst_lsllint.cpp
- tests/scriptlabpanel/tst_scriptlabpanel.cpp
- docs/SCRIPT_CLI.md
- docs/CONTROL.md
- docs/packages/WP-08-script-test-cli.md
- docs/packages/WISHES.md
- docs/STATUS.md

## What

Job 2 of the 6 Dec script checker list (owner «start 1 2 og 3»): new lint warnings for common Second Life mistakes
(too many dialog buttons, bad button names, an empty dialog message, listening on channel 0 without a filter,
piling-up listeners, timers and sensors set too fast), in Script Lab and pinglyscript from the same code.
