Branch: feat/save-script
Status: active
Pull request: #569
Files:
- src/controlapi.*
- src/aiconnectdialog.cpp
- src/controlserver.cpp
- tests/tst_control.cpp
- tests/aiassistant/tst_aiassistant.cpp
- tools/mcp/commands.json
- tools/mcp/README.txt
- translations/pinglymotion_en.ts
- docs/CONTROL.md
- docs/SCRIPT_LAB.md
- docs/TEACHING.md
- docs/SECURITY_PRIVACY.md
- docs/packages/WP-07-script-lab-tools.md
- docs/STATUS.md

## What

WP-07 first item: the control command `save_script` writes a new `.lsl` file into the watched
Script Lab folder, only when that folder is one the user allows an AI to read, never replacing
a file it did not make in this session. The AI window notice gets a line about saving scripts.
