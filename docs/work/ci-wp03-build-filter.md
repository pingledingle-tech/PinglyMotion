Branch: ci/wp03-build-filter
Status: active
Pull request: pending
Files:
- tools/ci/changes.py
- tests/test_ci_changes.py
- .github/workflows/build.yml
- docs/DEV.md
- docs/packages/WP-03-audit-release-cleanup.md
- docs/STATUS.md
- docs/work/ci-wp03-build-filter.md

## What

WP-03 build filter: mockup changes run the C++ tests that read the mockup; the Pages
workflow and the auto-merge script run only the website job (and CodeQL), not the full builds.
