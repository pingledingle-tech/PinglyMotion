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
| 8 | Translations and the language choice in Setup: the program comes in English, Japanese and Simplified Chinese since 7 Dec 2026 (first drafts, not checked by a native speaker; the project owner said «1 Ja» on 7 Dec 2026) | done, merged (WP-35); Traditional Chinese and other languages stay parked | [TRANSLATION.md](TRANSLATION.md), [packages/WP-35-program-languages.md](packages/WP-35-program-languages.md) |
| 9 | Pingly LSL/RLV Script Checker, command `pinglyscript` (check and run LSL scripts and RLV lines in the Script Lab sandbox; the Linux and Windows downloads, VS Code tasks) | done for what the project owner approved (WP-08); waiting for the owner: comparing the sandbox with real Second Life and the upkeep part | [SCRIPT_CLI.md](SCRIPT_CLI.md), [VSCODE.md](VSCODE.md), [packages/WP-08-script-test-cli.md](packages/WP-08-script-test-cli.md) |
| 10 | Signed updates: the program installs a new version only when it is signed with the project's own key | done, merged; release `v0.3.0-beta.3` (29 Nov 2026) is the first signed one, the in-program update can be tried from the release after it | [RELEASE_SIGNING.md](RELEASE_SIGNING.md), [packages/WP-03-audit-release-cleanup.md](packages/WP-03-audit-release-cleanup.md) |
| 11 | Blender meshes as props, in the program and in the Script Lab: simple meshes (A1, B1), meshes that bend with the skeleton (A2) and scripts that see a prim as a mesh (B2) | done: A1 and B1 merged on 3 Dec 2026; A2 and B2 approved by the project owner on 3 Dec 2026 21:32 and done with their pull request | [packages/WP-10-mesh-props.md](packages/WP-10-mesh-props.md) |
| 12 | Custom 10-pose AO and HUD project (WP-04) | done: the script tasks, the crawl, all poses and the neck layer are merged (pull request 689); the outfit prim was tested by the project owner on 3 Dec 2026; the owner's look in Second Life is optional | [packages/WP-04-pingle-ao.md](packages/WP-04-pingle-ao.md) |
| 13 | Object lifecycle in the sandbox (rez, take, copy, give; WP-09) | done (parts 1 and 2 started by the project owner on 3 Dec 2026, parts 3 and 4, copy and give, on 5 Dec 2026); the Second Life question script stays parked | [packages/WP-09-object-lifecycle.md](packages/WP-09-object-lifecycle.md) |
| 14 | Layered animations: a small motion on top of a dance, previewed together and exported as a layer (WP-11) | done, merged on 3 Dec 2026 (started by the project owner 3 Dec 2026 19:05, «1 og 2 start») | [packages/WP-11-layered-animations.md](packages/WP-11-layered-animations.md) |
| 15 | Foot lock in the import window and Edit > Keep the feet still (WP-12) | done, merged on 3 Dec 2026 (same start as step 14) | [packages/WP-12-foot-lock.md](packages/WP-12-foot-lock.md) |
| 16 | Two-way Aurora link: take the pose from Aurora, and play the whole animation in Aurora (WP-13); it needs our own Aurora build, not an Aurora feature | done, merged on 3 Dec 2026 (started by the project owner 3 Dec 2026 19:55, «C, begge kan gi verdi når man tilpasser») | [packages/WP-13-aurora-two-way.md](packages/WP-13-aurora-two-way.md), [AURORA_LINK.md](AURORA_LINK.md) |
| 17 | Four Script Lab wishes from the Worker tool tests: RLV per avatar, ready Linkset Data, quiet scripts, `log_types` (WP-14); later the sandbox follows Firestorm's RLVa source and the differences found in Firestorm were fixed (WP-08 5b) | done, merged on 4 Dec 2026 (WP-14 started by the project owner 3 Dec 2026 23:34, «start») | [packages/WP-14-script-lab-four-wishes.md](packages/WP-14-script-lab-four-wishes.md), [packages/WP-08-script-test-cli.md](packages/WP-08-script-test-cli.md) |
| 18 | Script Lab on the web: its own page to write, check and run LSL in the browser (WP-15), AI help there with every answer checked (WP-22) and a moving figure (WP-28) | done, merged 4 and 5 Dec 2026 | [packages/WP-15-script-lab-web.md](packages/WP-15-script-lab-web.md), [packages/WP-22-script-lab-ai-help.md](packages/WP-22-script-lab-ai-help.md), [packages/WP-28-script-lab-web-figure.md](packages/WP-28-script-lab-web-figure.md) |
| 19 | Text to motion on the user's own PC: combine clips, better search, a recipe (WP-16) | done, merged 4 Dec 2026 | [packages/WP-16-text-to-motion.md](packages/WP-16-text-to-motion.md) |
| 20 | LSL templates for pose balls and furniture (WP-17) | done, merged | [packages/WP-17-sit-templates.md](packages/WP-17-sit-templates.md) |
| 21 | The website shows the work: library page with 631 clips (WP-18), moving figures on the front page (WP-24), share an animation as a link (WP-25), the program in the browser (WP-05) | done, merged 5 Dec 2026 | [packages/WP-18-library-page.md](packages/WP-18-library-page.md), [packages/WP-24-front-page-figures.md](packages/WP-24-front-page-figures.md), [packages/WP-25-share-link.md](packages/WP-25-share-link.md) |
| 22 | Two figures held together, a hand locked to the other figure (WP-19) | done, merged 5 Dec 2026 | [packages/WP-19-two-figures-held.md](packages/WP-19-two-figures-held.md) |
| 23 | SLua in the script checker (WP-20) | done, merged 5 Dec 2026 | [packages/WP-20-slua-checker.md](packages/WP-20-slua-checker.md) |
| 24 | More from the Aurora link: joints on and off while the rest plays (WP-21), the body shape of your own avatar (WP-26); our own Aurora build, not an Aurora feature | done, merged 5 Dec 2026 | [packages/WP-21-joints-on-off.md](packages/WP-21-joints-on-off.md), [packages/WP-26-aurora-body-shape.md](packages/WP-26-aurora-body-shape.md) |
| 25 | BPM help for dances, a beat grid on the timeline (WP-23) | done, merged 5 Dec 2026 | [packages/WP-23-beat-help.md](packages/WP-23-beat-help.md) |
| 26 | Bento face: ready-made expressions, the Face tab, blink and look at the camera (WP-27) | done, merged 5 Dec 2026 | [packages/WP-27-bento-face.md](packages/WP-27-bento-face.md) |
| 27 | Press every menu button in one go (menu crawler) and every window size, Play always in view (WP-29 and WP-34) | done, merged 5 Dec 2026 | [packages/WP-29-menu-crawler.md](packages/WP-29-menu-crawler.md), [packages/WP-34-window-sizes.md](packages/WP-34-window-sizes.md) |
| 28 | Shared pose library, poses from users under CC0 (WP-30) | parked by the project owner on 10 Dec 2026 after part 1 (the checker, merged); part 2 is a draft pull request | [packages/WP-30-shared-pose-library.md](packages/WP-30-shared-pose-library.md) |
| 29 | Video to animation (WP-31) | parked by the project owner on 5 Dec 2026: part 1, the measured test, said stop | [packages/WP-31-video-to-animation.md](packages/WP-31-video-to-animation.md) |
| 30 | Posing Animesh with the live link (WP-32) | done, the project owner said OK on 10 Dec 2026 | [packages/WP-32-animesh-posing.md](packages/WP-32-animesh-posing.md) |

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
| Convert level 2, Lua in the tool | done: SLua is checked and run in the script checker, in the Script Lab and on its web page (WP-20, approved by the project owner on 5 Dec 2026, merged the same day, [packages/WP-20-slua-checker.md](packages/WP-20-slua-checker.md)) |

A change to a parser or the control commands needs a green fuzz run.

## Web version

Decided by the project owner on 24 Nov 2026, 12:10. New code is web-ready ([DEV.md](DEV.md), "Web-ready code"); the decision is in [DECISIONS.md](DECISIONS.md), Technology, 24 Nov 2026. Status: done (WP-05). The real program runs on the website at app/, opened from the front page's "Try it in your browser" (pull request 734, 5 Dec 2026, after the project owner read the texts); opening, saving, importing and exporting work through the browser's upload and download (pull request 722). The Script Lab has its own web page with SLua and AI help ([WP-15](packages/WP-15-script-lab-web.md), [WP-20](packages/WP-20-slua-checker.md), [WP-22](packages/WP-22-script-lab-ai-help.md)). The Aurora link, Script Lab Live folders and AI folders need the desktop program ([packages/WP-05-web-and-slua.md](packages/WP-05-web-and-slua.md)).

## Parked, later and not doing

Face (Bento face joints) is done (step 26). A neutral body and proposing the Aurora link to the Aurora team are later and not planned (the link itself, in both directions, is step 16). Windows code signing (issue 146) is prepared but off, in a draft pull request, and parked by the project owner on 5 Dec 2026 («signering må på vent»). The reasons and the "not doing" list are in [DECISIONS.md](DECISIONS.md), "Later, parked and not doing".
