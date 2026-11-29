Branch: fix/wp07-reply-bytes
Status: active
Pull request: pending
Files:
- src/scriptlab/utf8cut.h
- src/scriptlab/rlvstate.*
- src/scriptlab/lsl/world.*
- src/scriptlab/lsl/control.cpp
- src/scriptlab/lsl/builtins_internal.h
- tests/tst_rlvstate.cpp
- tests/tst_lslworld.cpp
- tests/tst_lslstubs.cpp
- docs/CONTROL.md
- docs/SCRIPT_LAB.md
- docs/packages/WP-07-script-lab-tools.md
- docs/STATUS.md

## What

WP-07 task: RLV answers and Script Lab log texts are cut at 1023 UTF-8 bytes (Aurora's limit), never inside a character, instead of being counted in characters.
