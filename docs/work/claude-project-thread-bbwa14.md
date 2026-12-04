Branch: claude/project-thread-bbwa14
Status: done
Pull request: #693
Files:
- tools/firestorm/lsl_questions_*.lsl
- tools/firestorm/compare_lsl_chat.py
- tools/firestorm/README.md
- tests/test_lslref.py
- docs/testing/next-beta.md
- docs/STATUS.md
- docs/LSL_GAP_FUNCTIONS.md
- CREDITS.md
- src/scriptlab/lsl/builtins_gap.cpp
- src/scriptlab/lsl/pathfinding.h
- src/scriptlab/lsl/world.h
- src/scriptlab/lsl/sandbox.*
- tests/tst_lslpathfinding.cpp
- tests/data/scriptlab/scenarios.json

## What

More LSL question scripts for Second Life, for the answers the sandbox only guesses (docs/LSL_GAP_FUNCTIONS.md):
pathfinding (group 5), and god mode, protected linkset data, render materials and the day offset (groups 1, 2
and 6). The comparison tool gets `--script`, so the same chat-to-sandbox comparison works for every part.
Nothing is measured in Second Life yet; the owner runs them when it suits.
