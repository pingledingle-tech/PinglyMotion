Branch: ci/build-report-nightly
Status: active
Pull request: pending
Files:
- tools/build_stats.py
- tools/weekly_report.py
- tests/test_build_stats.py
- tests/test_weekly_report.py
- .github/workflows/weekly-report.yml
- .github/workflows/work-board.yml

## What

Issue 580 follow-up: the report now shows the middle build time per machine, how full the build cache is and the wasted minutes, and runs every night. The numbers come from `tools/build_stats.py`, which the homepage build page uses next.
