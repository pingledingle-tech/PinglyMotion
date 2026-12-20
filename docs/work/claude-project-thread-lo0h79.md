Branch: claude/project-thread-lo0h79
Status: done
Pull request: pending
Files:
- src/scriptlab/lsl/lint.cpp
- src/scriptlab/lsl/lint.h
- src/scriptlab/lsl/lint_flags.inc
- tools/gen_lsl_lintflags.py
- tools/agent/codes.json
- tests/tst_lsllint.cpp
- tests/test_gen_lsl_lintflags.py
- tests/CMakeLists.txt
- docs/SCRIPT_CLI.md
- docs/packages/WP-08-script-test-cli.md
- CREDITS.md

## What

New lint checks for pinglyscript from the lsl-lsp comparison and the script-limit plan: must-use-result, deprecated from
Linden Lab's list, god-mode, empty if/else blocks and script-economy.

## Wishes

| 2026-12-20 | owner | «Start lint» / «Start alt når det passer»: new lint checks from the lsl-lsp comparison and the script economy plan | The checker finds more real faults (a thrown-away list, old functions, idle helper scripts) | Done: lint checks built, tests and docs in the same pull request (pull request 896) | [WP-08](../packages/WP-08-script-test-cli.md) |
