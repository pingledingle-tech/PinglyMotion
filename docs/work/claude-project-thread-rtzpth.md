Branch: claude/project-thread-rtzpth
Status: done
Pull request: pending
Files:
- src/scriptlab/lsl/sandbox_input.cpp
- src/scriptlab/lsl/sandbox.h

## What

Full engineering audit 18 Dec 2026, finding P2-3 (second half): `Sandbox::deliver`, which hands a
test input (touch, sit, money, dialog, ...) to the sandbox, was one function of 662 lines with a
complexity of 239. The inputs that go to one object now have their shared checks in
`deliverToObject` and one named step each (`inputTouch`, `inputSit`, `inputMoney`, ...,
`inputDialogAnswer`), sharing one small `ObjectInput` struct. The code in each step is moved, not
rewritten. `deliver` is now 174 lines (complexity 74). Same answers: pinglyscript run and crawl on
every .lsl script and test file in the repository give byte-identical output before and after.

## Wishes

| 2026-12-18 | owner | Full engineering audit, simplification and stabilisation of the whole repository, security first | Safer, smaller and easier to maintain program, with measured evidence | Running: CodeQL v4.39.7 (pull request 872), idle redraw fix (873), unsaved work kept after a crash (877), icons made once (878), check_animation in named steps (881), File menu save test (884); sandbox input in named steps in this pull request | - |
