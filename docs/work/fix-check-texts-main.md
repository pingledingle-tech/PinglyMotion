Branch: fix/check-texts-main
Status: done
Pull request: pending
Files:
- tools/check_texts.py
- tests/test_check_texts.py
- docs/TEACHING.md
- docs/work/fix-check-texts-main.md

## What

The text check was red on main. The checker now follows the approved voice
guide (dialog text may have sentences over 12 words; three dots after a word
are an ongoing action, not a placeholder), and the AI notice rows use an
accepted status word. No shown text changed.
