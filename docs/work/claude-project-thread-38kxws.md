Branch: claude/project-thread-38kxws
Status: active
Pull request: pending
Files:
- src/libraryindex.cpp
- src/controlapilibrary.cpp
- tests/librarypanel/tst_librarypanel.cpp
- tests/tst_control.cpp
- docs/CONTROL.md
- docs/REFERENCE_LIBRARY_SCHEMA.md
- docs/packages/WISHES.md
- docs/STATUS.md
- docs/work/claude-project-thread-38kxws.md

## What

A big own reference library (several thousand clips, set with
PINGLYMOTION_LIBRARY_FOLDER) must work in text to motion (find_reference with a
sentence) and in the Library panel. Today the Library panel refuses an index.json
over 8 MB and find_reference silently drops a cards.json over 20 MB. Raise both
limits so a library of about 15000 clips fits, with tests.
