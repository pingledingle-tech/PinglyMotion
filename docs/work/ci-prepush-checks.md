Branch: ci/prepush-checks
Status: active
Pull request: pending
Files:
- tools/prepush.py
- tools/setup_clone.sh
- tests/test_prepush.py
- .github/workflows/work-board.yml
- docs/DEV.md

## What

Issue 580 follow-up 3: the fast checks of the pull request checks (privacy, old name, shared test
library, CI rules, .mcpb, website tests; about 2 seconds side by side) run before every push through
the hook of tools/setup_clone.sh, not only on GitHub.
