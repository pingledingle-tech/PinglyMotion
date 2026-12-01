Branch: claude/pinglyscript-expect-keys
Status: done
Pull request: pending
Files:
- src/cli/pinglyscript.cpp
- tests/test_pinglyscript.py
- tests/pinglyscript/typo_nolog.json
- docs/SCRIPT_CLI.md

## What

A misspelt field in a `log` or `no_log` expectation of a pinglyscript test file matched nothing, so `no_log` passed
for nothing. It is now a `test-file` error that names the field.
