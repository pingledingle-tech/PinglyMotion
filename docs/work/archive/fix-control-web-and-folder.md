Branch: fix/control-web-and-folder
Status: done
Pull request: #617
Files:
- src/controlserver.cpp
- src/controlapi.cpp
- tests/tst_control.cpp
- docs/CONTROL.md
- tests/smoke_control.py

## What

The control server also refuses requests with Sec-Fetch-* headers (web pages), and the state answer shows the home folder as `<home>` so the user's account name does not reach the AI app.
