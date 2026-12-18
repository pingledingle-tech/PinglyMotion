Branch: claude/project-thread-fabns3
Status: done
Pull request: #889
Files:
- .github/workflows/auto-merge.yml
- .github/workflows/build.yml
- docs/DEV.md
- tests/test_ci_workflows_cost.py
- tests/test_ci_changes.py
- .github/workflows/work-board.yml

## What

Audit 18 Dec, build and CI cost: measured four days of workflow runs (14-17 Dec), then
two safe fixes that weaken no required check. (1) The `auto-merge` label trigger
(`pull_request_target`) has ended as "startup_failure" on every run since 3 Dec, because
GitHub blocks `pull_request_target` in public repositories; the trigger is removed (the
run after each check and the half-hourly sweep already do the merging). (2) The
`asan-ubsan` compiler cache is full: the nightly run cleans it 87 times during one build,
so every pull request recompiles 10-27 % of the files under the sanitizers (build step
11-27 minutes, the longest part of the slowest required check). The cache gets room for
one whole build.

PR 749 (draft, Windows signing) also lists `build.yml`, but changes one line in the
`linux` job; this job changes only the `asan-ubsan` job, so the two do not touch the same lines.

## Wishes

| 2026-12-18 | owner | Full engineering audit: cut build and CI cost and run time without weakening any required check | Pull requests get green sooner (the sanitizer build, the slowest required check, compiles less), and no red "startup_failure" runs hide real failures in the Actions list | Done: dead label trigger removed and -g1 really used in the sanitizer build (pull request 889) | - |
