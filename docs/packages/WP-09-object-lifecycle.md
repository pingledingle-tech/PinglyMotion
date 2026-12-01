ID: WP-09
Title: Object Lifecycle in the Sandbox (rez, take, copy, give)
Status: parked
Owner-approved: no
Priority: 9
Reason: Proposed by Pingle on 1 Dec 2026 after testing Worker-tool-for-SL and its item ideas: the sandbox can run every function, but an object cannot live on after it is rezzed, taken, copied or given. Waits for the project owner. Parked by the project owner on 1 Dec 2026 («Lagre wp  9 til senere med rapporten du har»); not started until the owner says start.

Estimate (size per task, risks, what is missing for RLV simulation; read from the code on 1 Dec 2026, guesses marked as guesses): [notes/WP-09-estimat.md](notes/WP-09-estimat.md).

## Tasks

- [ ] 1. A rezzed object runs. `llRezObject`, `llRezAtRoot` and `llRezObjectWithParams` make a new object in the world from the inventory item: its scripts, Linkset Data, name, description and permissions. Its scripts get `on_rez(start_param)` and not `state_entry` (as in Second Life for a script that already ran). `llGetStartString` gives `REZ_PARAM_STRING`. `llDetectedRezzer` and `llGetObjectDetails(OBJECT_REZZER_KEY)` name the rezzer. The new object has a new key.
- [ ] 2. An object item can carry contents. In a test file an `inventory` entry of type `object` can give `scripts` (files), `linkset_data` and `perms` (`next_owner`: copy, modify, transfer), and `creator`. Without them an item stays as today (a name only).
- [ ] 3. New inputs for what a person does: `take` (the object goes to the owner's inventory and stops; it keeps its Linkset Data and the state of its scripts), `rez` (from the owner's or an avatar's inventory, at a position: new key, `on_rez`), `copy` (shift-drag: only with copy permission; both objects keep the same Linkset Data), `give` (to an avatar of `avatars`: the item lands in that avatar's inventory).
- [ ] 4. A real owner change. `give` followed by `rez` by the receiver, `llGiveInventory` of an object to an avatar, and `llTransferOwnership` change the owner: `llGetOwner`, `llGetOwnerKey` and `llDetectedOwner` follow, every script gets `changed(CHANGED_OWNER)`, the next-owner permissions apply, and a no-copy item leaves the giver's inventory. Today `llTransferOwnership` is recorded only (known gap in LSL_GAP_FUNCTIONS.md).
- [ ] 5. `llDerezObject` with `DEREZ_TO_INVENTORY` puts the object back into the rezzer's inventory as an item with its contents; `llDie` and `DEREZ_DIE` remove it. A dead object finds nothing and is found by nothing (as today).
- [ ] 6. New expectations: `owner` (an object's owner at the end), `inventory` (an avatar or object holds an item, how many), `linkset_data` for a rezzed object by its name. New log entries: `take`, `rez` (from a person), `copy`, `give`, `owner_change`.
- [ ] 7. Tests in `tests/test_pinglyscript.py` and a scenario in `tests/pinglyscript/` for each part, written for Second Life behaviour first. Every answer labelled `simulated`; nothing is called live-verified.
- [ ] 8. A short question script for Second Life (as `tools/firestorm/lsl_questions.lsl`): rez, take, rez again, copy, reset and give a box with a Linkset Data value, and report the values in chat, so the sandbox can be compared with one real run.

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
