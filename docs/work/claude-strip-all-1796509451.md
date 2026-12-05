Branch: claude/strip-all-1796509451
Status: active
Pull request: pending
Files:
- .github/workflows/strip-ai-lines.yml
- tools/strip_ai_lines.py
- tests/test_strip_ai_lines.py
- docs/packages/WISHES.md

## What

Part 2 of the Strip AI lines fix: a manual run can clean every pull request and issue
text and every comment in the repository, open or closed, with its saves spaced out
below GitHub's limit; a server error (502) is tried again instead of stopping the sweep.
