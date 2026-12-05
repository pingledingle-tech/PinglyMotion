Branch: claude/project-thread-v1srax
Status: done
Pull request: #768
Files:
- tools/web/scriptlab/figure_test.mjs

## What

Make the Script Lab figure web test wait for the run to reach the figure (and for the dark redraw) instead of a fixed time, so it no longer fails by chance and the website deploy runs again (audit 5 Dec, finding 1).
