Branch: claude/project-thread-fln9mf
Status: done
Pull request: #879
Files:
- src/pinglymotionwindow.ui
- src/usersettingsdialog.ui
- src/aboutdialog.ui
- src/camerakeysdialog.cpp
- src/keysmousedialog.cpp
- src/retargetdialog.cpp
- src/whatsnewdialog.cpp
- src/scriptlab/labhelpview.cpp
- src/pinglymotionwindowfile.cpp
- src/bvh.cpp
- src/propsinscene.*
- tests/keyboardfocus/tst_keyboardfocus.cpp
- tests/propsinfile/tst_propsinfile.cpp
- tests/propedit/tst_propedit.cpp
- tests/documentsafety/tst_documentsafety.cpp
- tests/test_site_pinglyscript.py
- docs/pinglyscript.html
- translations/pinglymotion_*.ts

## What

Audit 18 Dec 2026, phase 2, usability and accessibility (section 11 of the owner's audit). Every field,
list and text in the program gets a name a screen reader can say (label buddies or an accessible name),
and the keyboard test now checks it for every window. File > Save Props asked about the wrong file name
(without .prp, so an existing .prp was overwritten without a question), asked twice for a name ending in
.prp, and failed silently when the file could not be written; now it asks once about the real name,
writes in one go and says what went wrong. The retarget dialog's error text used a fixed red instead of
the theme's danger colour. Two error boxes put a file path into rich text unescaped. 53 texts were
missing in Japanese and Chinese (unsaved work dialog, Animesh link, Script Lab coverage). The scrolling
code blocks on the pinglyscript web page can be reached by Tab.

## Wishes

| 2026-12-18 | owner | Full engineering audit, section 11: usability and accessibility of the real program and website | Screen readers name every field, saving props never fails silently, Japanese and Chinese users see the newest dialogs in their language | Done: 15 fields named for screen readers and checked by test, Save Props asks about the right name and never fails silently, retarget error colour from the theme, 53 Japanese and Chinese texts, keyboard access to code blocks on the website (pull request 879); larger layout proposals in the Drive audit note | - |
