Branch: feat/wp04-ao-restraints
Status: active
Pull request: pending
Files:
- examples/ao/**
- tests/tst_pingleao.cpp
- docs/packages/WP-04-pingle-ao.md
- docs/testing/next-beta.md
- docs/STATUS.md

## What

WP-04 task 7: before a ground pose the Pingle AO looks at the names of the worn attachments;
when one looks like a restraint it only sits down (no own animation, no hover, no crawl), so
the restraint's own ground sit animation and height win. Sandbox tests only.
