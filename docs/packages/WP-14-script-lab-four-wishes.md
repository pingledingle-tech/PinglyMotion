ID: WP-14
Title: Script Lab: Several RLV Avatars, Ready Linkset Data, Quiet Scripts, log_types in Test Files
Status: done
Owner-approved: yes
Priority: 14
Reason: Four wishes from the Worker tool tests, started by the project owner on 3 Dec 2026 23:34 Oslo («start»). Built in the Script Lab sandbox first; `pinglyscript` gets them from the same code. Builds on WP-09 (objects that are rezzed and taken, PR 684) and the RLV work (PR 683). Gain: two users with locked HUDs can be tested at the same time, an object starts with its values without a helper script, an update box can lie still as in Second Life, and a log is small enough to read.

## Tasks

- [x] 1. Several avatars with RLV. An avatar of `avatars` with `"rlv": true` (or `"rlv"`, `"rlva"`) wears its own RLV viewer. The objects it owns send their `@` lines to it; its chat, touches, sitting and wearing are checked against its own restrictions and never against the owner's. The answer has `rlv_avatars`, and the expectations `restriction` and `no_restriction` take `avatar`.
- [x] 2. Linkset Data from the start. An `objects` entry can give `linkset_data` (names and text values); no `linkset_data` event is raised for it.
- [x] 3. A script that sits without running. `"running": false` on a script of an object, of an object item or of a one-script object starts it as a script that is not running, until another script sets it running with `llSetScriptState`.
- [x] 4. `log_types` in a pinglyscript test file keeps only the log lines of those types in what is printed; the expectations and the error findings still read the whole log.
- [x] 5. Tests in `tests/pinglyscript/wp14_*.json` run by `tests/test_pinglyscript.py` (exact lines, the error texts), every script checked with `pinglyscript check`; docs in `docs/CONTROL.md`, `docs/SCRIPT_CLI.md`, `docs/SCRIPT_LAB.md`.

## Limits

- A simulation, nothing is compared with Second Life. The built-in relay and `rlv_folders` belong to the owner's viewer only; the owner itself is not given `rlv`.
- A viewer is made per avatar of the run; a rezzed object is not worn, so it holds no restrictions for its owner (the project owner's rule: an RLV object is worn).
- `log_types` in a test file only shortens the printed log; it does not change a run.
