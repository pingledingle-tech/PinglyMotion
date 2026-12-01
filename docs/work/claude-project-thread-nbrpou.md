Branch: claude/project-thread-nbrpou
Status: done
Pull request: pending
Files:
- .github/workflows/latest.yml

## What

The latest pinglyscript for Linux did not start on Ubuntu 24.04 (built on ubuntu-latest, it asked
for glibc 2.43). Build it on Ubuntu 22.04 with Qt from aqt, as the AppImage. Earlier parts: #654, #655.
