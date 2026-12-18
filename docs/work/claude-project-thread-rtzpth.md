Branch: claude/project-thread-rtzpth
Status: active
Pull request: pending
Files:
- .github/workflows/codeql.yml

## What

Full engineering audit, phase 1 (owner 18 Dec 2026): first fix. Moves the CodeQL
actions (init, analyze) from v4.39.5 to v4.39.7, the release that fixes advisory
GHSA-r4rr-x8p7-qv2x (Dependabot pull request 867 only goes to v4.39.6). The
pinned commit 536ab0cf61cdc964bbc218ac93b5274e7c297b2c is the tag v4.39.7 in
github/codeql-action. Baseline commit of the audit: 4adb77b.

## Wishes

| 2026-12-18 | owner | Full engineering audit, simplification and stabilisation of the whole repository, security first | Safer, smaller and easier to maintain program, with measured evidence | Running: phase 1 baseline and security; first fix CodeQL action v4.39.7 (pull request pending) | - |
