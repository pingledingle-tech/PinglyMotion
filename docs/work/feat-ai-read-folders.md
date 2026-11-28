Branch: feat/ai-read-folders
Status: active
Pull request: pending
Files:
- src/aiassistant.*
- src/aiconnectdialog.*
- src/controlapi.*
- src/pinglymotionwindow.cpp
- tests/tst_control.cpp
- tests/aiassistant/tst_aiassistant.cpp
- tests/scriptlabpanel/tst_scriptlabpanel.cpp
- tests/scriptlabpanel/tst_scriptlabdesign.cpp
- tools/mcp/commands.json
- tools/mcp/README.txt
- translations/pinglymotion_en.ts
- docs/TEACHING.md
- docs/SECURITY_PRIVACY.md
- docs/CONTROL.md
- docs/SCRIPT_LAB.md
- docs/packages/WP-03-audit-release-cleanup.md
- docs/STATUS.md

## What

WP-03 item "Tighten AI assistant folder reading": an AI may read scripts (lab_watch) only in the PinglyMotion folder (always first, cannot be removed) and in folders the user adds in the AI Assistant window under "Folders an AI may read scripts from" (Add folder…, Remove). Only the user changes the list; no control command can. A folder that is not on the list is refused with the owner-approved message. Notice lines AI-03 and AI-04 get the owner-approved new wording.
