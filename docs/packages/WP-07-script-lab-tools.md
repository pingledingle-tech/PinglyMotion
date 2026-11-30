ID: WP-07
Title: Script Lab Tools
Status: running
Owner-approved: yes
Priority: 7
Reason: The project owner approved WP-07 on 28 Nov 2026 18:00 Oslo: «WP-04 og WP-07 kan kjøres i den rekkefølgen som er mest effektiv og hensiktsmessig». save_script is merged; the reply length in bytes, avatar state and external chains run one pull request at a time; the reference answers for the LSL interpreter wait for the project owner to run a Firestorm script.

## Tasks

- [x] Add `save_script` control command to write `.lsl` files inside the watched Script Lab folder (former job 34; pull request 569; new notice line AI-04 approved by the owner 28 Nov 2026 21:21 Oslo)
- [x] Support chains/leashes attached to an external object outside the watched object (former job 35; drawn to an anchor point in front of the figure, the real place of the outside object is not looked up)
- [x] Keep avatar state consistent between LSL and RLV (found in the external review of 26 Nov; was in no package; `@getsitid` and `@getattach` follow the sandbox while scripts run; `@getoutfit`, `@getgroup`, `@getinv` and `#RLV` stay for later)
- [ ] Reference answers from Second Life for the LSL interpreter (the RLV part is done: pull request 524, `.rlvref` files, runner `pinglymotion_rlvref`, Firestorm question script in `tools/firestorm/`)
- [x] Command-line tool `pinglyscript` without a window: check one script, run one script in the sandbox with a JSON test file and expectations, check RLV lines, run `.rlvtest` scenarios; plain answers with file, line and code for an AI ([SCRIPT_CLI.md](../SCRIPT_CLI.md); approved by the project owner on 30 Nov 2026: «1 og 2, bygg på det vi har»; packing it into the release, a ready GitHub workflow, result labels, comparing with Second Life and SLua are not part of it)
- [x] Check `src/scriptlab/rlvstate.cpp` and `World::clip` count reply length in bytes, not characters, and cut without splitting a character (found in the external review; the limit is 1023 bytes in Aurora, still to confirm in Second Life; pull request 573)

## Background

### save_script (former job 34)

One new control command, `save_script`, writes a `.lsl` file into the folder Script Lab watches. When the file is written, the program checks and runs it by itself about 0.3 seconds later, exactly as when the user presses Ctrl+S.

Why: the project owner, 26 Nov 2026: "But if I have nothing. And prompt my way to something big". Today the AI can save animation itself (`save_file` writes `.dingle` and `.bvh` in the PinglyMotion folder) but not scripts; `lab_watch` only reads. A user who starts with nothing and does not use git only has copy and paste: fine for one script, tiring for an object with nine, like Gear set. Value: the AI can build a whole RLV tool from nothing while the user watches it appear and run, with no git and no copying. That makes the whole way of working available to people other than the owner.

How: new command in `src/controlapi.cpp`, with an entry in `tools/mcp/commands.json`. Arguments: `path` (file name or relative path under the watched folder) and `text` (the script text). Without a watched folder the command answers that no folder is set and writes nothing. It answers what was written and lets the ordinary folder watch do the rest; the result is read as before with `lab_result`. Optional `replace: true` overwrites a file the AI made in the same session; without it an existing file is not replaced, as `save_file` does today.

Security (a new write surface, so the most important part; the audit R1a looked especially for path traversal): only under the watched folder; no absolute paths, no `..`, no symlinks out of the folder; only the extension `.lsl`; a limit on file size and on files per session; never writes in the repository or elsewhere on disk. Model: strong.

Tests (exact answers): the file is written and holds what was sent; the watch runs the script afterwards and `lab_result` shows the run; refused: absolute path, `..` in the path, symlink out of the folder, any extension but `.lsl`, too large a file, existing file without `replace`, no watched folder set; Windows line breaks are kept, as the editor does today. Rules: a change to the control commands needs a green fuzz run before merge (`CLAUDE.md`); documentation in the same pull request (`docs/CONTROL.md`, `tools/mcp/commands.json`, the Live page section in `docs/SCRIPT_LAB.md`); technical job, so it merges itself when all required checks are green. Size estimate (not measured): one job, about 200–300 thousand tokens, about an hour, mostly waiting for the checks. Not in this job: writing whole folders or multi-prim object folders at once, and filling the editor without saving; both can come later if this proves enough in practice.

### Avatar state between LSL and RLV

The sandbox knows who sits and what is attached, but `rlvstate.cpp` answers with fixed values (for example `@getsitid` is always the null key). A collar attached at the neck gets "0" on `@getattach:neck`. The finding is an inconsistency, not a protocol error: the fixed answers (`@getsitid`, `@getgroup`, `@getattach`, `@getoutfit`, `@getinv`) are deliberate and documented. Solution: a small interface in `RlvState` that the sandbox fills (sitting on what, attached where); without a sandbox the fixed answers stay; later `#RLV` as a subfolder in the object folder. Value: realistic answers; outfit and attachment menus in OpenCollar become testable. Test: `lsl_run` with a seated avatar and an attached object. Overlaps with work on login/logout and delayed RLV answers in the same area: check `gh pr list` first.

### Reference answers for the LSL interpreter

The RLV part (package B of the quality plan) is merged. What is left is the same idea for the LSL interpreter: a Firestorm script the project owner can run (optional, about 5 minutes, one click at a time) whose chat output is turned into reference files, with date and viewer version and credit in `CREDITS.md`, compared against the sandbox; known differences kept in one list with three states (fixed, deliberate, unresolved). No money and no real actions, only questions.

### Other findings from the external review of 26 Nov (not in any task yet)

- Who hears an RLV answer and `@notify`: the answer goes only to the script that sent it and notify covers only its own object (documented in `docs/SCRIPT_LAB.md`, test `notifyOnlyForItsOwnObject`). Whether in Second Life all listeners hear the answer is not verified. The RLVa source must be read first (Pinglestorm). If confirmed: send through the sandbox chat with the avatar as sender, notify sees all objects, old behaviour behind an option.
- `@clear` and `@notify` format: a full `@clear` removes notify first so nothing is reported; otherwise one "/rule=y" per rule. Read the RLVa source; fix or document.
- Levels of confidence for RLV/RLVa behaviour: in the table / checked against code / confirmed in Second Life.
- Updating the branch from main before merge is the project owner's setting to choose; main was red for 72 minutes on 25 Nov.
- LSL coverage report: `lsl_definition_check.py` could get columns "has test" and "confirmed in Second Life".
- Rule for who is right: real Second Life first, then RLVa code, then the wiki. New bugs get a test before they are fixed.
