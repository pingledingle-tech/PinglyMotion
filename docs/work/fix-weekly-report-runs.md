Branch: fix/weekly-report-runs
Status: done
Pull request: pending
Files:
- tools/weekly_report.py
- tests/test_weekly_report.py

## What

The weekly report read only the newest 100 workflow runs, which covered the last hours, not
the week (issue 580). It now reads the failed runs and every Build run, one day per query.
