# Roadmap

The order of the work and one status word for each step. Nothing else: no build history. Order confirmed by the project owner on 22 November 2026, 12:19 («Ja»).

Where the details are: running work is the open pull requests; what a job did is the report comment on its merged pull request; work packages and status live in [STATUS.md](STATUS.md) and `docs/packages/`; the owner's beta tests live in [testing/next-beta.md](testing/next-beta.md); what the program is for is [PRODUCT.md](PRODUCT.md); decisions and reasons are in [DECISIONS.md](DECISIONS.md).

**Rule:** a job changes this file only when the order or the status word of a step changes, never to log what was built (`CLAUDE.md`, "While you work").

Status words (six, each with a short reason, the project owner, 24 Nov 2026, 23:00): done, running, next, waiting, parked, dropped.

## Order

| # | Step | Status | Details |
|---|---|---|---|
| 1 | GitHub setup and process (stable tests, `auto-merge` label, process review) | done, merged; the work packages in `docs/packages/` replaced the old jobs list and the old test list | [DEV.md](DEV.md), [DECISIONS.md](DECISIONS.md), "Working method and repository", [STATUS.md](STATUS.md) |
| 2 | RLV tool (Script Lab): functions, lint, whole-tool tests, the panel as in the mockup. The panel and parts A to G are built, and the study of the OpenCollar scripts with «improve a finished setup» was built on 25 Nov 2026 (the project owner, 23 and 24 Nov 2026) | done, merged | [SCRIPT_LAB.md](SCRIPT_LAB.md), [SCRIPT_LAB_PLAN.md](SCRIPT_LAB_PLAN.md), [UX_DECISIONS.md](UX_DECISIONS.md) 6d |
| 3 | Website: text and content, the download page, the front page in six languages, the Pingly LSL/RLV Script Checker page | done, merged; later website changes are small jobs of their own and touch only website files | [index.html](index.html), [download.html](download.html), [pinglyscript.html](pinglyscript.html) |
| 4 | New UX design in the rest of the program, built step by step from the clickable mockup, including the UX direction of 24 Nov 2026 (windows, helper mode, beginner animation view). The old Tools and Options menus were removed on 24 Nov 2026 ([UX_DECISIONS.md](UX_DECISIONS.md) 6h) | done, merged; no open pull request | [UX_DECISIONS.md](UX_DECISIONS.md), `docs/DESIGN_CHARTER.md`, `docs/DESIGN_SYSTEM.md`, [DECISIONS.md](DECISIONS.md) |
| 5 | Easing per joint (issue 11) | done, merged | [EASING.md](EASING.md) |
| 6 | Reference library browser (issue 19) and two figures in one scene | done, merged (an optional look test is on the test list) | [UX_DECISIONS.md](UX_DECISIONS.md) 6l, 6m |
| 7 | Teaching texts (issue 54), once the texts are stable. Most of it is built (the project owner, 24 Nov 2026, 22:55; see [TEACHING.md](TEACHING.md)) | waiting, the rest needs the texts to be stable | [TEACHING.md](TEACHING.md) |
| 8 | Translations and the language choice in Settings (the plumbing is built, no translation exists). Ideas added 29 Nov 2026: Japanese and Chinese (Simplified and Traditional) | parked, the texts must be stable first or everything is translated twice | [TRANSLATION.md](TRANSLATION.md) |
| 9 | Pingly LSL/RLV Script Checker, command `pinglyscript` (check and run LSL scripts and RLV lines in the Script Lab sandbox; the Linux and Windows downloads, VS Code tasks) | done for what the project owner approved (WP-08); waiting for the owner: comparing the sandbox with real Second Life and the upkeep part | [SCRIPT_CLI.md](SCRIPT_CLI.md), [VSCODE.md](VSCODE.md), [packages/WP-08-script-test-cli.md](packages/WP-08-script-test-cli.md) |
| 10 | Signed updates: the program installs a new version only when it is signed with the project's own key | done, merged; release `v0.3.0-beta.3` (29 Nov 2026) is the first signed one, the in-program update can be tried from the release after it | [RELEASE_SIGNING.md](RELEASE_SIGNING.md), [packages/WP-03-audit-release-cleanup.md](packages/WP-03-audit-release-cleanup.md) |
| 11 | Blender meshes as props, in the program and in the Script Lab: simple meshes (A1, B1), meshes that bend with the skeleton (A2) and scripts that see a prim as a mesh (B2) | done: A1 and B1 merged on 3 Dec 2026; A2 and B2 approved by the project owner on 3 Dec 2026 21:32 and done with their pull request | [packages/WP-10-mesh-props.md](packages/WP-10-mesh-props.md) |
| 12 | Custom 10-pose AO and HUD project (WP-04) | done: the script tasks, the crawl, all poses and the neck layer are merged (pull request 689); the outfit prim was tested by the project owner on 3 Dec 2026; the owner's look in Second Life is optional | [packages/WP-04-pingle-ao.md](packages/WP-04-pingle-ao.md) |
| 13 | Object lifecycle in the sandbox (rez, take, copy, give; WP-09) | done (parts 1 and 2 started by the project owner on 3 Dec 2026, parts 3 and 4, copy and give, on 5 Dec 2026); the Second Life question script stays parked | [packages/WP-09-object-lifecycle.md](packages/WP-09-object-lifecycle.md) |
| 14 | Layered animations: a small motion on top of a dance, previewed together and exported as a layer (WP-11) | done, merged on 3 Dec 2026 (started by the project owner 3 Dec 2026 19:05, «1 og 2 start») | [packages/WP-11-layered-animations.md](packages/WP-11-layered-animations.md) |
| 15 | Foot lock in the import window and Edit > Keep the feet still (WP-12) | done, merged on 3 Dec 2026 (same start as step 14) | [packages/WP-12-foot-lock.md](packages/WP-12-foot-lock.md) |
| 16 | Two-way Aurora link: take the pose from Aurora, and play the whole animation in Aurora (WP-13); it needs our own Aurora build, not an Aurora feature | done, merged on 3 Dec 2026 (started by the project owner 3 Dec 2026 19:55, «C, begge kan gi verdi når man tilpasser») | [packages/WP-13-aurora-two-way.md](packages/WP-13-aurora-two-way.md), [AURORA_LINK.md](AURORA_LINK.md) |
| 17 | Four Script Lab wishes from the Worker tool tests: RLV per avatar, ready Linkset Data, quiet scripts, `log_types` (WP-14); later the sandbox follows Firestorm's RLVa source and the differences found in Firestorm were fixed (WP-08 5b) | done, merged on 4 Dec 2026 (WP-14 started by the project owner 3 Dec 2026 23:34, «start») | [packages/WP-14-script-lab-four-wishes.md](packages/WP-14-script-lab-four-wishes.md), [packages/WP-08-script-test-cli.md](packages/WP-08-script-test-cli.md) |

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
| Convert level 2, Lua in the tool | running: SLua checked and run in the script checker (WP-20, approved by the project owner on 5 Dec 2026, [packages/WP-20-slua-checker.md](packages/WP-20-slua-checker.md)) |

A change to a parser or the control commands needs a green fuzz run.

## Web version

Decided, time not set (the project owner, 24 Nov 2026, 12:10). New code is web-ready ([DEV.md](DEV.md), "Web-ready code"); the decision is in [DECISIONS.md](DECISIONS.md), Technology, 24 Nov 2026. The trial build (the project owner, 24 Nov 2026, 23:20 and 23:32) compiles, links and starts in a browser. On 4 Dec 2026 the project owner approved the web part of WP-05 and it was built: a web 3D trial (pull request 688) and the whole main window drawn in the browser with the 3D view as a plain widget (pull request 692, [DEV.md](DEV.md), "The web trial build"). The page is a manual test build (workflow `web.yml`), not published. Status: waiting, what is left (using the window in a real browser, open and save by upload and download, publishing) needs a person to try it and the owner to choose ([packages/WP-05-web-and-slua.md](packages/WP-05-web-and-slua.md)). SLua is not approved.

## Parked, later and not doing

Face (Bento face joints) was started by the project owner on 5 Dec 2026 ([WP-27](packages/WP-27-bento-face.md)). A neutral body, Windows code signing (issue 146) and proposing the Aurora link to the Aurora team are later and not planned (the link itself, in both directions, is step 16). The reasons and the "not doing" list are in [DECISIONS.md](DECISIONS.md), "Later, parked and not doing".
