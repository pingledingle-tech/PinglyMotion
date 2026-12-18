Branch: claude/project-thread-801jo5
Status: done
Pull request: pending
Files:
- tests/mainwindow/tst_mainwindow.cpp
- tests/recovery/tst_recovery.cpp
- tests/recovery/CMakeLists.txt

## What

Audit 18 Dec, data integrity tests (coverage showed the save-before-close question and the real
File > Save were never run by a test). New tests: in the real main window, "Unsaved Changes" before
File > New (Cancel keeps everything, Don't Save, Save writes the file) and a save that fails (the folder
is gone) keeps the work open and unsaved, from File > Save and from the question. In tests/recovery, a
second process that saves without a pause is killed at random moments 20 times; the file is whole
every time (atomic save). No product code changes.
