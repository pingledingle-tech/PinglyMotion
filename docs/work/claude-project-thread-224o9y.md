Branch: claude/project-thread-224o9y
Status: active
Pull request: pending
Files:
- .github/workflows/build.yml
- .github/workflows/codeql.yml
- tools/ci/auto_merge.py
- tests/test_ci_auto_merge.py
- docs/DEV.md

## What

Close the gap that let pull request 661 auto-merge before the Windows and sanitizer
builds had run: its last push was made as a draft, the builds were skipped, and
auto-merge counted "skipped" as passed. Build and CodeQL now read the draft state
when they start, CodeQL's analyze check is skipped (not passed) for a draft, and
auto-merge refuses a skipped build or analysis when the change needs it.
Workflow change: draft pull request, merged only after the project owner approves.
