Branch: claude/project-thread-ih4175
Status: done
Pull request: #628
Files:
- src/cli/**
- src/CMakeLists.txt
- CMakeLists.txt
- tests/test_pinglyscript.py
- tests/pinglyscript/**
- docs/SCRIPT_CLI.md
- docs/DEV.md
- docs/SCRIPT_LAB.md
- docs/PRODUCT.md
- docs/packages/WP-07-script-lab-tools.md
- docs/packages/WP-08-script-test-cli.md
- docs/STATUS.md

## What

A command-line tool without a window, `pinglyscript`, built on the existing Script Lab core
(LSL interpreter, RLV core, `.rlvtest` recipes): check one LSL script (errors and lint warnings),
run one script in the sandbox with a JSON test file and expectations, check RLV lines, and run
`.rlvtest` scenarios. Plain text answers with file, line and code, readable by an AI; `--json`
for machines. The project owner approved parts 1 and 2 on 30 Nov 2026 («1 og 2, bygg på det vi har»).
