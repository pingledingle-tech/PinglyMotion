Branch: feat/sl-restraint-groundsit-test
Status: done
Pull request: pending
Files:
- examples/sltests/**
- docs/packages/WP-04-pingle-ao.md
- docs/testing/next-beta.md
- docs/STATUS.md
- docs/work/feat-sl-restraint-groundsit-test.md

## What

A separate LSL test script (a worn HUD) that answers the open restraint and ground sit questions in
local chat: animations while restraints are active, `@sitground=force` while locked, leaving ground
sit while bound, and hover before and after (`@getheightoffset`). It never touches the owner's
real pose HUD. Plain Norwegian how-to in `examples/sltests/README.md`.
