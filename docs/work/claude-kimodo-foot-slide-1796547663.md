Branch: claude/kimodo-foot-slide-1796547663
Status: done
Pull request: #791
Files:
- src/footlock.*
- src/footlockopen.*
- src/animcheck.cpp
- src/motiondescribe.*
- src/controlapi.cpp
- src/controlapi.h
- src/controlapiimport.cpp
- src/controlapimotion.cpp
- tools/motion2sl_bvh.cpp
- tools/mcp/commands.json
- tools/kimodo/README.md
- tests/footlock/**
- tests/retargetsoma/**
- tests/tst_control.cpp
- tests/assistant/**
- docs/CONTROL.md
- docs/ASSISTANT_GUIDE.md
- docs/packages/WISHES.md
- docs/packages/WP-*.md
- docs/STATUS.md

## What

Sliding feet in clips converted from another skeleton (text-to-motion clips): the retarget puts the source's turns on Second Life bones of other lengths, so planted feet drift more than in the source. Foot lock also lifts a foot that glides flat along the floor into a low step; it is on by default in import_motion and motion2sl_bvh, check_animation's foot_sliding measures the same thing, a new control command keep_feet_still runs it on the open animation, and motion2sl_bvh gets --feet-only and --feet-report for an already converted library.
