Branch: claude/text-to-motion-recipe-17963818277684
Status: done
Pull request: pending
Files:
- src/motioncombine.*
- src/motionsearch.*
- tests/motionsearch/**
- tests/texttomotion/**
- tests/assistant/recipes.py
- docs/ASSISTANT_GUIDE.md
- docs/testing/next-beta.md
- src/controlapicombine.cpp
- src/controlapi.cpp
- src/controlapi.h
- src/CMakeLists.txt
- tests/motioncombine/**
- tests/CMakeLists.txt
- tests/tst_control.cpp
- tools/mcp/commands.json
- fuzz/fuzz_retargetbvh.cpp
- fuzz/control.dict
- fuzz/README.md
- docs/CONTROL.md
- docs/packages/WP-16-text-to-motion.md
- docs/STATUS.md

## What

Text to motion, part 1 (WP-16 task 1): the control command `combine_motion` puts two clips together by body part
(the legs of a clip that sits, the arms of a clip that waves), so a sentence can become a draft animation on the
user's own PC from the library's clips.
