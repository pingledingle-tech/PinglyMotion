Branch: claude/project-thread-d7zknz
Status: active
Pull request: pending
Files:
- src/bodylistdialog.cpp
- tests/bodylist/**
- docs/ASSISTANT_GUIDE.md
- aqtinstall.log
- .gitignore
- docs/packages/WISHES.md
- docs/work/**

## What

Small fixes from the 8 Dec 2026 audit (program and usability): the hover table in View > Body >
Bodies and hover takes only what is kept (hover from -200 to 200 cm in steps of 0.1, pose names of at
most 63 characters without |), so a value is never changed without a word when the window keeps it;
the assistant guide no longer says the program window is English only (it has Japanese and Simplified
Chinese since WP-35); a stray aqtinstall.log in the root of the repository is removed and ignored.
