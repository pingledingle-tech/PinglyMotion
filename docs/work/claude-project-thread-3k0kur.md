Branch: claude/project-thread-3k0kur
Status: active
Pull request: pending
Files:
- .github/workflows/release.yml
- .github/workflows/build.yml
- .signpath/artifact-configuration.xml
- tests/test_windows_signing.py
- docs/WINDOWS_SIGNING.md
- docs/CODE_SIGNING_POLICY.md
- docs/README.md
- docs/packages/PARKED.md
- docs/packages/WISHES.md
- docs/STATUS.md

## What

Prepare Windows code signing through SignPath Foundation (issue 146) so it can be turned on with one repository variable: release workflow steps that are off by default, the artifact configuration, a test, docs and a draft code signing policy. No account is created; applying is the owner's own step.
