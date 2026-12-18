Branch: claude/project-thread-467g4y
Status: done
Pull request: #892
Files:
- .github/workflows/build.yml
- tests/test_ci_workflows_cost.py
- docs/DEV.md
- tools/ci/auto_merge.py
- tests/test_ci_auto_merge.py

## What

ASan cache after every merge (audit 18 Dec, CI cost): after a merge to main the asan-ubsan job
only builds and saves its compiler cache (no tests), so the next pull request's sanitizer build
reuses main's objects instead of the nightly ones. At most one such build runs at a time; a newer
merge replaces a waiting one. Shares build.yml with draft pull request 749 (other lines, no overlap).

## Wishes

| 2026-12-18 | owner | Save the sanitizer compiler cache after every merge to main («start» on the CI cost audit proposal) | Pull requests get green sooner: the slowest required check (asan-ubsan) starts from main's newest compiled files instead of last night's | Done: after a merge the sanitizer job only builds and saves its cache, one build at a time; pull requests and the nightly run keep every test (pull request 892) | - |
