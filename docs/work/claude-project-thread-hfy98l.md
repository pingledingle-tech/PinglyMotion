Branch: claude/project-thread-hfy98l
Status: active
Pull request: #796
Files:
- src/scriptlab/rlvbehaviours.*
- src/scriptlab/rlvhelp_plain.inc
- src/scriptlab/rlvstate.*
- src/scriptlab/lsl/**
- src/scriptlab/lua/**
- src/cli/pinglyscript.*
- src/controlapi*.cpp
- tools/mcp/commands.json
- tests/tst_rlvtable.cpp
- tests/tst_rlvsources.cpp
- tests/tst_rlva.cpp
- tests/tst_lsl*.cpp
- tests/tst_labfolder.cpp
- src/scriptlab/labfolder.h
- docs/CONTROL.md
- docs/PLAYER_CHECK.md
- tests/tst_rlvstate.cpp
- tests/pinglyscript/**
- tests/test_pinglyscript.py
- tests/lsl/**
- tests/rlvtest/**
- tests/scriptlab/**
- reference/rlv/**
- docs/SCRIPT_CLI.md
- docs/SCRIPT_LAB.md
- docs/RLV_OPTION_TYPES.md
- docs/packages/WISHES.md
- docs/packages/WP-08*.md
- docs/STATUS.md
- docs/work/claude-project-thread-hfy98l.md

## What

Fixes in the script checker (Script Lab sandbox and pinglyscript) found by the
internal OpenCollar stress test of 6 Dec 2026 (owner said "start", 6 Dec 12:20 Oslo):

- RLV exception behaviours without a key (editobj, showhovertext, touchthis,
  recvchatfrom, recvemotefrom, recvimfrom, sendimto, startimto) are accepted as the
  null key, with a warning, as Firestorm, Aurora and Kokua do.
- `@setrot` is known in RLVa mode too.
- RLV lines the viewer refuses during a run give a finding (`rlv-refused`), and
  `no_errors` counts them.
- The cap of RLV lines per script per run gives a finding instead of a silent stop.
- A dialog press from a second avatar goes to that avatar's dialog.
- Step, event and real-time limits count per event, not per run.
- Small, safe items from the same list where they fit.
