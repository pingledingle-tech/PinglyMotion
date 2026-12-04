Branch: claude/project-thread-ak36ea
Status: active
Pull request: pending
Files:
- tools/library_cards.cpp
- tests/librarycards/**
- docs/AURORA_LINK.md
- docs/packages/WISHES.md

## What

Own animations saved as BVH from our Aurora fork ("Save as BVH") become a private library with text cards: `library_cards --own <folder>` writes index.json and cards.json with the program's own card code, so find_reference and load_reference read them.
