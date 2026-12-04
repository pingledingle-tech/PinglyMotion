Branch: claude/project-thread-j6kiej
Status: done
Pull request: pending
Files:
- src/controlapi.cpp
- src/controlapi.h
- tests/tst_control.cpp
- docs/work/claude-project-thread-j6kiej.md

## What

The AI connection no longer sends the PC account name: every string in every answer is scrubbed of the home folder, and state, save_file and export_anim give the file name only. New test: answersNeverHoldTheHomeFolder.
