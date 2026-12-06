Branch: claude/project-thread-jey6sm
Status: done
Pull request: #777
Files:
- src/scriptlab/lsl/expect.*
- src/scriptlab/lsl/world.*
- src/scriptlab/lsl/builtins.cpp
- src/cli/pinglyscript.cpp
- src/scriptlab/scriptlabpanellive.cpp
- tests/pinglyscript/debug_*
- tests/test_pinglyscript.py
- tests/scriptlabpanel/tst_scriptlabpanel.cpp
- tests/tst_lsl*.cpp
- tests/tst_control.cpp
- tests/data/scriptlab/scenarios.json
- translations/pinglymotion_en.ts
- docs/SCRIPT_CLI.md
- docs/CONTROL.md
- docs/SCRIPT_LAB.md
- docs/packages/WP-08-script-test-cli.md
- docs/packages/WISHES.md
- docs/STATUS.md

## What

Job 1 of the 6 Dec script checker list (owner «start 1 2 og 3»): an error the sandbox shows on the debug channel
(llDialog with more than 12 buttons and the like) fails `no_errors`, pinglyscript's run (`runtime-debug`) and the
Script Lab status line, with the line of the call, unless a `log` expectation names it.
