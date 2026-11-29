Branch: feat/wp02-c4-c7-fingers
Status: done
Pull request: #581
Files:
- src/animcheck.*
- src/animexport.*
- src/animexportdialog.*
- src/controlapi.cpp
- src/handaxes.*
- src/motiondescribe.*
- tests/animexport/**
- tests/animexportdialog/**
- tests/tst_control.cpp
- tools/mcp/commands.json
- translations/pinglymotion_en.ts
- docs/ASSISTANT_GUIDE.md
- docs/CONTROL.md
- docs/MANUAL*.md
- docs/manual*.html
- docs/manual/img/export-dialog.png
- docs/packages/WP-02-ai-scriptlab-tools.md
- docs/testing/next-beta.md
- docs/STATUS.md
- docs/work/feat-wp02-c4-c7-fingers.md
- bin/NEWS
- tests/test_mcp_node.py

## What

WP-02 part C, C4 to C7: the finger guide in docs/ASSISTANT_GUIDE.md (hand words, human limits,
the sign trap, what Second Life does with fingers, 19 recipes with measured describe_pose values);
finger checks in check_animation (finger_backwards, thumb_range, finger_crossing, fingers_missing;
warnings only) and the hands in describe_motion; Finger priority in the export dialog and
finger_priority / joint_priority in export_anim, with the note that the hand pose only works on the
classic hands; C7 (one hand pose tested in Second Life) collected in docs/testing/next-beta.md.
