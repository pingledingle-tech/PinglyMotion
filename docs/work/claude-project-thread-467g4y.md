Branch: claude/project-thread-467g4y
Status: active
Pull request: pending
Files:
- .github/workflows/build.yml
- tests/test_ci_workflows_cost.py
- docs/DEV.md
- tools/ci/auto_merge.py

## What

ASan cache after every merge (audit 18 Dec, CI cost): after a merge to main the asan-ubsan job
only builds and saves its compiler cache (no tests), so the next pull request's sanitizer build
reuses main's objects instead of the nightly ones. At most one such build runs at a time; a newer
merge replaces a waiting one. Shares build.yml with draft pull request 749 (other lines, no overlap).

## Wishes

