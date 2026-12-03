Branch: claude/project-thread-gte45c
Status: active
Pull request: pending
Files:
- library/**
- src/libraryindex.*
- src/librarycard.*
- src/aboutcredits.cpp
- translations/pinglymotion_en.ts
- tests/tst_control.cpp
- tests/librarypanel/tst_librarypanel.cpp
- tests/aboutdialog/tst_aboutdialog.cpp
- tests/test_*.py
- tools/build_reference_index.py
- tools/reference_library_more.py
- tools/reference_manifest.json
- tools/fetch_reference.py
- CREDITS.md
- docs/MANUAL*.md
- docs/manual*.html
- docs/PinglyMotion-Manual*.pdf
- docs/index*.html
- docs/site/*.json
- docs/mockup/index.html
- docs/mockup/library.js
- docs/REFERENCE_LIBRARY_PLAN.md
- docs/REFERENCE_LIBRARY_SCHEMA.md
- docs/CONTROL.md
- docs/packages/WP-02-ai-scriptlab-tools.md
- docs/STATUS.md
- docs/work/claude-project-thread-gte45c.md

## What
Remove the 45 Quaternius clips from the public repository and correct "CC0" for Quaternius.
Quaternius now uses its own licence (Quaternius Asset License v1.0, updated 28 August 2026),
which allows use in projects but not passing on the assets themselves. Mesh2Motion's 233 CC0
clips stay (including the ones with Quaternius names; undecided). Library: 576 to 531 clips.
Git history is not rewritten.
