Branch: claude/wp32-animesh-target-1796830351
Status: done
Pull request: #849
Files:
- src/auroralink.cpp
- src/auroralink.h
- src/setupdialog.cpp
- src/setupdialog.h
- src/pinglymotionwindow.cpp
- src/pinglymotionwindow.h
- src/pinglymotionwindowview.cpp
- tests/tst_auroralink.cpp
- tests/setupdialog/tst_setupdialog.cpp
- translations/pinglymotion_*.ts
- docs/AURORA_LINK.md
- docs/mockup/index.html
- docs/packages/WP-32-animesh-posing.md
- docs/testing/next-beta.md
- docs/STATUS.md

## What

WP-32 Animesh posing, task 4 (and the program side of task 3): Setup gets "Show the pose on: My avatar / Selected Animesh" under the live link to Aurora. With an Aurora build that lists `pose-target` (our own fork, branch `feat/livemesh-pose-target`), the live pose goes to the user's own Animesh that Aurora's Poser has open, shown only on the user's screen.

## Wishes
| 2026-12-03 | owner | Posing Animesh | Animesh makers pose creatures in the editor | Running: tasks 1-2 done (pull request 845: Animesh template, web figure); task 4 (Setup choice My avatar / Selected Animesh) in pull request 849; task 3 in the fork branch feat/livemesh-pose-target waits for the owner's Windows check | [WP-32](WP-32-animesh-posing.md) |
