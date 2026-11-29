Branch: feat/wp07-avatar-state
Status: active
Pull request: pending
Files:
- src/scriptlab/rlvstate.*
- src/scriptlab/lsl/sandbox.*
- tests/tst_rlvstate.cpp
- tests/tst_lslworld.cpp
- reference/rlv/known.txt
- docs/CONTROL.md
- docs/SCRIPT_LAB.md
- docs/packages/WP-07-script-lab-tools.md
- docs/STATUS.md

## What

WP-07 task: keep avatar state consistent between LSL and RLV. While the LSL sandbox runs scripts it tells the RLV state what the owner sits on and wears, so @getsitid and @getattach agree with the LSL side; without a sandbox the fixed answers stay.
