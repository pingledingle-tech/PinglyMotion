ID: WP-09
Title: Object Lifecycle in the Sandbox (rez, take, copy, give)
Status: done
Owner-approved: yes
Priority: 9
Reason: Parts 1 and 2 (rez and die; take and rez again) were approved by the project owner on 3 Dec 2026 20:11 Oslo («ta del 1 og 2»), after a new estimate the same evening (about 3 to 5 pull requests, 6 to 10 hours, a guess); both are built in one pull request. Parts 3 (copy) and 4 (give and owner change) were approved on 5 Dec 2026 01:28 Oslo («Ta 1, 2 3, 4, 6 8», item 4 of the value list) and are built in one pull request. The Second Life question script was approved on 5 Dec 2026 07:37 Oslo («3»). Proposed by Pingle on 1 Dec 2026; parked by the owner on 1 Dec 2026 («Lagre wp  9 til senere med rapporten du har»).

Estimate (size per task, risks, what is missing for RLV simulation; read from the code on 1 Dec 2026, guesses marked as guesses): [notes/WP-09-estimat.md](notes/WP-09-estimat.md).

## Tasks approved on 3 Dec 2026 (parts 1 and 2)

Part 1, rez and die:

- [x] 1a. An object item can carry contents. In a test file an `inventory` entry of type `object` can give `scripts` (each with `name` and `source`, or `file` in a pinglyscript test file, and `link`), `linkset_data`, `prims`, `description`, `copy` (false: the item leaves the inventory when it is rezzed) and `state_entry`. Without `scripts` an item stays as before (a name only).
- [x] 1b. A rezzed object runs. `llRezObject`, `llRezAtRoot` and `llRezObjectWithParams` of an item with scripts make a new object in the world: a new key, the rezzer's owner, the item's Linkset Data, name and description. Its scripts get `on_rez(start_param)` without `state_entry` (as in Second Life for a script that already ran). `llGetStartParameter`, `llGetStartString` (`REZ_PARAM_STRING`), `llGetObjectDetails(OBJECT_REZZER_KEY)` and `llDetectedRezzer` answer for it.
- [x] 1c. It can delete itself. `llDie` in a rezzed object removes it (as for every object before), and `llDerezObject` with `DEREZ_DIE` from the rezzer removes it too.

Part 2, take and rez again:

- [x] 2a. A `take` input (the owner takes the object): it goes to the owner's inventory, its scripts stop running, and it keeps its Linkset Data and the state of its scripts (globals, state, listens, timer).
- [x] 2b. A `rez` input (the owner rezzes it again from the inventory): a new key, `on_rez(0)`, the same Linkset Data and script state.
- [x] 2c. `llDerezObject` with `DEREZ_TO_INVENTORY` puts a rezzed object back into the rezzer's inventory with its state; rezzing that item again brings the same object back with a new key.
- [x] 3. Tests in `tests/tst_lslrez.cpp` and a scenario in `tests/pinglyscript/`, written for Second Life behaviour first; every script checked with pinglyscript. Docs say plainly where the sandbox differs from Second Life. Every answer is `simulated`; nothing is called live-verified.

## Tasks approved on 5 Dec 2026 (parts 3 and 4)

- [x] Part 3, copy: a `copy` input (shift-drag with copy permission): a new key, the same Linkset Data and script state, no `on_rez`; a copyable object rezzed from an inventory leaves a copy behind; no-copy objects and items are refused or move.
- [x] Part 4, give and a real owner change: a `give` input between avatars, `llGiveInventory` of an object to an avatar, the `rez` input of another avatar, `llTransferOwnership` (in place, `TRANSFER_FLAG_TAKE`, `TRANSFER_FLAG_COPY`, `accepts_objects`), `changed(CHANGED_OWNER)`, permissions (`copy`, `modify`, `transfer`, `next_owner`) with next-owner permissions, avatar inventories in the answer, new expectations `owner` and `inventory`.
- [x] Tests in `tests/tst_lslgive.cpp` and the scenario `tests/pinglyscript/give.json` (a carrot with a serial is rezzed, taken, rezzed again, copied and given; the buyer's station accepts the serial once and refuses it the second time); every script checked with pinglyscript. Docs: [CONTROL.md](../CONTROL.md), "Objects that are copied and given". Every answer is `simulated`.

## The question script for Second Life (approved 5 Dec 2026)

Approved by the project owner on 5 Dec 2026 07:37 Oslo («3», item 3 of the job chat's parked list).

<<<<<<< HEAD
- [x] `tools/firestorm/lsl_questions_lifecycle.lsl`: a box that says, after each step by hand (touch, take and rez again, shift-copy, reset, rezzed by another object with a start parameter and `REZ_PARAM_STRING`, given to the owner's second avatar and rezzed there), whether its key, a global, its Linkset Data and its listen are kept. `lsl_questions_lifecycle.json` does the same steps in the sandbox, and `compare_lsl_chat.py --test` compares the two (`reference/lsl/known_lifecycle.txt` lists the sandbox's own documented difference). Tests in `tests/test_lslref.py`; steps for the owner in `docs/testing/next-beta.md`. Run by the project owner in Firestorm on 5 Dec 2026 (`reference/lsl/firestorm_lifecycle_2026-12-05.lslref`): take, rez again, reset and the give to a second avatar answer as the sandbox does (permissions and `changed(CHANGED_OWNER)` included). Two differences came out of it (a shift-copy restarts the copy's script in Second Life; an object rezzed from another object's contents keeps its script state); both are fixed in the sandbox, see the next section. The give step uses the owner's second avatar (the owner said on 5 Dec 2026 07:55 that there are two).

## The sandbox fixed after the Second Life run (approved 5 Dec 2026)

Approved by the project owner on 5 Dec 2026 08:29 Oslo («ok FIKS DETTE»), after the run in Firestorm. The owner's recorded lines are the truth.

- [x] Shift-copy: the copy (the new key) starts its scripts again at once: `state_entry`, globals at their starting values, no listens, timer or permissions, Linkset Data kept, no `on_rez`; the object dragged on keeps its state. The `copied` log entry has `state` `restarted`.
- [x] An object the owner took and dropped into another object (a `drop` input with `"item_type": "object"` takes it from the owner's inventory with its state) keeps its state when that object rezzes it: `on_rez(start_param)`, globals and listens kept, `REZ_PARAM_STRING` given.
- [x] Tests replay the owner's measured values: `tests/test_lslref.py` compares `reference/lsl/firestorm_lifecycle_2026-12-05.lslref` with the sandbox (the `rez_object_*` answers are now SAME, no unresolved line is left in `known_lifecycle.txt`), and `tests/tst_lslgive.cpp` (`copyRestartsScripts`, `dropFromInventoryKeepsState`). Docs: [CONTROL.md](../CONTROL.md).
=======
- [x] `tools/firestorm/lsl_questions_lifecycle.lsl`: a box that says, after each step by hand (touch, take and rez again, shift-copy, reset, rezzed by another object with a start parameter and `REZ_PARAM_STRING`, given to the owner's second avatar and rezzed there), whether its key, a global, its Linkset Data and its listen are kept. `lsl_questions_lifecycle.json` does the same steps in the sandbox, and `compare_lsl_chat.py --test` compares the two (`reference/lsl/known_lifecycle.txt` lists the sandbox's own documented difference). Tests in `tests/test_lslref.py`; steps for the owner in `docs/testing/next-beta.md`. Run by the project owner in Firestorm on 5 Dec 2026 (`reference/lsl/firestorm_lifecycle_2026-12-05.lslref`): take, rez again, reset and the give to a second avatar answer as the sandbox does (permissions and `changed(CHANGED_OWNER)` included). Two differences are open in `reference/lsl/known_lifecycle.txt`: a shift-copy restarts the script of one box in Second Life (the sandbox keeps its state), and an object rezzed from another object's contents keeps its script state in Second Life (the sandbox starts it fresh). Fixing the sandbox is not approved yet. The give step uses the owner's second avatar (the owner said on 5 Dec 2026 07:55 that there are two).
>>>>>>> origin/main

## The first plan (1 Dec 2026, kept for reference)

1. A rezzed object runs (now 1b). 2. An object item can carry contents (now 1a). 3. Inputs take, rez, copy, give (take and rez are 2a and 2b; copy and give are parked). 4. A real owner change (parked). 5. `llDerezObject` and `llDie` (now 1c and 2c). 6. New expectations and log entries (the `take` and `rezzed` log entries come with parts 1 and 2; `owner` and `inventory` are parked with part 4). 7. Tests (now 3). 8. The question script (parked).

## Background

### Why (experience from Worker-tool-for-SL, 29 Nov to 1 Dec 2026)

Work in Worker-tool-for-SL showed the same gap again and again. Every time, the owner had to rez boxes by hand in Second Life to test something the sandbox could not show:

- Items with a serial number. The plan for unique items (a carrot that cannot be copied or used twice) needs a station to rez an item with a serial number (`REZ_PARAM_STRING`), the item to keep it in Linkset Data, and a buyer or ATM to check it once. Today the rezzed item is only a key in the log, so none of this runs. `SerialTest.lsl` (rez, take, rez again, copy, give, report the serial) had to go to Second Life.
- Physical goods experiment. A gold or diamond item offers itself to a buyer station when rezzed, checks the buyer's creator, and deletes itself before the buyer pays. None of the item's side can run in the sandbox today.
- Server rezzed again with a new key. Stations find the server by themselves (same owner), also after the server was taken and rezzed with a new UUID. That was tested by hand in Second Life on 29 Nov; the sandbox cannot take and rez.
- Selling the product. The Player HUD finds the server by creator. When the tool is sold, the buyer owns the server and the creator made the HUD. Testing that needs an object with one creator and another owner, and a real owner change.
- No second avatar. The owner has no alt. Transfer between avatars and money tests wait. A `give` to an avatar of `avatars` with a real owner change would let the sandbox cover the logic.
- Built objects. `HudLayout.lsl` builds 33 prims and `BoardLayout.lsl` 97. Building, taking and rezzing such an object again is daily work in Second Life.
- AnaFin. AnaFin resets its Linkset Data when the object changes owner. A real owner change would test that path.

### How (from the code, 1 Dec 2026)

The sandbox already runs several objects with scripts side by side (`objects` in a test file; `Sandbox::Object` in `src/scriptlab/lsl/sandbox.h` holds `LinksetData data`, `Inventory inventory`, `dead`, owner in `spec`). Rezzing today stores only a key in `GapState::rezzed` and logs it (`builtins_gap.cpp`, `Fn::RezObjectWithParams`; `builtins_object.cpp` for `llRezObject`). `llTransferOwnership` logs and returns `TRANSFER_OK` without a change.

The proposal builds on that: a rez appends a new `Object` made from the item's contents, inside the existing limit of 16 objects; take and derez turn an object back into an item that keeps `LinksetData` and script state. Not small: it touches the object list, keys, owners and the event queue. A first look at the code is part 1.

## Limits

- Second Life facts come from the wiki and the guide in Worker-tool-for-SL (Linkset Data survives script reset, transfer and copying; an object gets a new key when rezzed; a script does not run while the object is in an inventory; a worn object cannot `llDie`). Where the wiki says nothing, the sandbox makes a documented choice and part 8 checks it.
- Not in this package: inventory of avatars beyond what a test gives, coalesced objects, no-copy rules for scripts inside objects, Experiences and land rules for rezzing beyond the 10 m limit that exists today.

## Acceptance

- A test where a station rezzes a carrot with a serial number, the carrot stores it, the owner takes and rezzes it again, makes a copy, and gives it to a second avatar: the log shows new keys, the same serial, `on_rez` each time, the new owner, and `changed(CHANGED_OWNER)`.
- A buyer station refuses the copy the second time it is handed in.
- `python3 tests/run_all.py` in Worker-tool-for-SL stays green, and its known gaps that depend on this can be closed.
