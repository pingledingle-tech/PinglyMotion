Branch: feat/wp02-f1-import-motion
Status: active
Pull request: #593
Files:
- docs/research/TEXT_TO_MOTION.md
- docs/packages/WP-02-ai-scriptlab-tools.md
- docs/STATUS.md
- src/motionimport.*
- src/controlapi.*
- src/controlapiimport.cpp
- src/controlserver.cpp
- tests/footlock/CMakeLists.txt
- docs/testing/next-beta.md
- src/CMakeLists.txt
- tests/motionimport/**
- tests/CMakeLists.txt
- tests/tst_control.cpp
- docs/CONTROL.md
- docs/TEXT_TO_MOTION_GUIDE.md
- docs/ASSISTANT_GUIDE.md
- tools/mcp/commands.json
- tools/mcp/pinglymotion_mcp.js
- fuzz/**
- .gitignore

## What

WP-02 task F1 (text-to-motion bridge, issue 18): a short plan in the research note, then the part that can be built and tested offline: a control command that imports a BVH made by an outside text-to-motion tool from the PinglyMotion folder, with the existing joint mapping and clean-up, so an assistant can bring it in and check it. No model, no download, nothing sent anywhere.
