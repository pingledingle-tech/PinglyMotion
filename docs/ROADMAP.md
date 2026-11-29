# Roadmap

The order of the work and one status word for each step. Nothing else: no build history. Order confirmed by the project owner on 22 November 2026, 12:19 («Ja»).

Where the details are: running work is the open pull requests; what a job did is the report comment on its merged pull request; work packages and status live in [STATUS.md](STATUS.md) and `docs/packages/`; the owner's beta tests live in [testing/next-beta.md](testing/next-beta.md); what the program is for is [PRODUCT.md](PRODUCT.md); decisions and reasons are in [DECISIONS.md](DECISIONS.md).

**Rule:** a job changes this file only when the order or the status word of a step changes, never to log what was built (`CLAUDE.md`, "While you work").

Status words (six, each with a short reason, the project owner, 24 Nov 2026, 23:00): done, running, next, waiting, parked, dropped.

## Order

| # | Step | Status | Details |
|---|---|---|---|
| 1 | GitHub setup and process (stable tests, `auto-merge` label, process review) | next, approved, starts when the queue runs | [DEV.md](DEV.md), [DECISIONS.md](DECISIONS.md), "Working method and repository" |
| 2 | RLV tool (Script Lab): functions, lint, whole-tool tests, the panel as in the mockup. Takes priority over step 4 (the project owner, 23 Nov 2026). The panel and parts A to G are built; «improve a finished setup» (Script Lab plan) waits for a study of the OpenCollar scripts (the project owner, 24 Nov 2026, 22:19) | waiting, approved 24 Nov 2026 but a study of the OpenCollar scripts comes first | [SCRIPT_LAB.md](SCRIPT_LAB.md), [SCRIPT_LAB_PLAN.md](SCRIPT_LAB_PLAN.md), [UX_DECISIONS.md](UX_DECISIONS.md) 6d |
| 3 | Website: text and content, the download page (issue 147); runs in parallel, touches only website files; no open pull request now, the website chat starts its jobs | parked, the website chat owns its text jobs and none is open | issue 147 |
| 4 | New UX design in the rest of the program, built step by step from the clickable mockup, including the UX direction of 24 Nov 2026 (windows, helper mode, beginner animation view). The final check runs; the old Tools and Options menus are still to be removed ([UX_DECISIONS.md](UX_DECISIONS.md) 6h) | running, has open pull requests | [UX_DECISIONS.md](UX_DECISIONS.md), `docs/DESIGN_CHARTER.md`, `docs/DESIGN_SYSTEM.md`, [DECISIONS.md](DECISIONS.md) |
| 5 | Easing per joint (issue 11) | done, merged | [EASING.md](EASING.md) |
| 6 | Reference library browser (issue 19) and two figures in one scene | done, merged (an optional look test is on the test list) | [UX_DECISIONS.md](UX_DECISIONS.md) 6l, 6m |
| 7 | Teaching texts (issue 54), once the texts are stable. Most of it is built (the project owner, 24 Nov 2026, 22:55; see [TEACHING.md](TEACHING.md)) | waiting, the rest needs the texts to be stable | [TEACHING.md](TEACHING.md) |
| 8 | Translations and the language choice in Settings (the plumbing is built, no translation exists). Ideas added 29 Nov 2026: Japanese and Chinese (Simplified and Traditional) | parked, the texts must be stable first or everything is translated twice | [TRANSLATION.md](TRANSLATION.md) |

## Script Lab: folder, editor, converter

Order of the track (the project owner, 23 Nov 2026). Details in [SCRIPT_LAB.md](SCRIPT_LAB.md); converter rules in [SLUA_RULES.md](SLUA_RULES.md).

| Part | Status |
|---|---|
| A. Definition check against Linden Lab's lists | done |
| B. The folder is the object (core) | done |
| C. RLV type check | done |
| D. The panel (tree, Live page, maker guide) | done |
| E. Props as prims, menus, record and replay, who talks to whom, chain lines, the player | done |
| F. The editor in our own text box (F1, F2, F3) | done |
| R3 and R4. The editor uses the RLV table | done |
| G. Convert LSL to SLua, level 1 (library; a Convert to SLua button in the editor since 25 Nov) | done |
| Lua engine trial build (SLua behind the build option `PINGLYMOTION_LUA`; nothing in the program uses it, [DEV.md](DEV.md), "The Lua engine trial build") | done |
| Convert level 2, Lua in the tool | waiting, the owner chooses after the trial jobs (jobs list, queue 2; [DECISIONS.md](DECISIONS.md), "Lua comes last") |

A change to a parser or the control commands needs a green fuzz run.

## Web version

Decided, time not set (the project owner, 24 Nov 2026, 12:10). New code is web-ready ([DEV.md](DEV.md), "Web-ready code"); the decision is in [DECISIONS.md](DECISIONS.md), Technology, 24 Nov 2026. The trial build (queue 2 of the jobs list, the project owner, 24 Nov 2026, 23:20 and 23:32) is done: it compiles, links and starts in a browser, but the window is not drawn yet, because the 3D view is a `QOpenGLWidget`, which Qt for WebAssembly does not support ([DEV.md](DEV.md), "The web trial build"). Status: waiting, the rest of web (the 3D view without `QOpenGLWidget`, open and save by upload and download, publishing) is for the owner to choose.

## Parked, later and not doing

Face (Bento face joints) is parked. A neutral body, Windows code signing (issue 146) and the Aurora track are later and not planned. The reasons and the "not doing" list are in [DECISIONS.md](DECISIONS.md), "Later, parked and not doing".
