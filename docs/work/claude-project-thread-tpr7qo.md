Branch: claude/project-thread-tpr7qo
Status: done
Pull request: #750
Files:
- src/bodyshape.*
- src/controlapi.*
- src/controlapibody.cpp
- src/menuspec.h
- src/pinglymotionwindow.cpp
- src/pinglymotionwindow.h
- src/pinglymotionwindowaurora.cpp
- tests/bodyshape/**
- tests/bodymeasure/**
- tests/mainwindow/tst_mainwindow.cpp
- tests/menutexts/tst_menutexts.cpp
- tools/mcp/commands.json
- translations/pinglymotion_en.ts
- docs/CONTROL.md
- docs/ASSISTANT_GUIDE.md
- docs/AURORA_LINK.md
- docs/MANUAL*.md
- docs/manual*.html
- docs/packages/WP-26-aurora-body-shape.md
- docs/packages/WISHES.md
- docs/STATUS.md
- docs/testing/next-beta.md

## What

WP-26 part 2: the body measuring commands of the control API (avatar_profile, measure_clearance, check_balance, suggest_hover) use the body shape the window shows (View > Body, from Aurora or a shape file) when no shape is loaded with avatar_profile, and that shape is kept on the computer for the next start. Built on the branch of part 1 (pull request 737).
