# LSL functions added by the WP-08 gap job

The sandbox ran 447 of the 529 functions in Linden Lab's `lsl-definitions` (MIT, see [LSL_DEFINITION_CHECK.md](LSL_DEFINITION_CHECK.md)).
This job added the 67 that were simply not built yet, in groups (1 to 4), one pull request per group. The last 15
(12 pathfinding and 3 god-mode functions) followed in groups 5 and 6 below, on 3 Dec 2026, so every function of the
definitions runs now. Questions for Second Life about the answers that are still guesses: `tools/firestorm/lsl_questions_pathfinding.lsl`
and `tools/firestorm/lsl_questions_misc.lsl` (`tools/firestorm/README.md`). Those 15 are the least certain answers of all: see the first lines of each of the two groups.

**How sure is each answer?** Nothing here has been run in real Second Life by us. Every answer is *simulated*: it follows
the `lsl-definitions` text and the Second Life wiki. Where the rezless project (MIT, Copyright (c) 2026 Five, see
[CREDITS.md](../CREDITS.md)) measured the same thing on the Second Life beta grid, the table says *rezless measured*; the
sandbox then follows that measurement and a test checks it. A simulated answer that real Second Life gives differently is
a bug: the rule of WP-07 ("Rule for who is right") applies, and the answer is fixed and tested.

The code is `src/scriptlab/lsl/builtins_gap.cpp`; the tests are `tests/tst_lslgap.cpp`. The sandbox records sound, material
and similar effects in the event log and plays nothing.

## Group 1: colour, notecards, protected data, link sound, materials (18)

| Function | What the sandbox does | Basis |
|---|---|---|
| `llLinear2sRGB`, `llsRGB2Linear` | the standard sRGB curve per component; a straight line below the knee, also for negative values | simulated |
| `llGetNotecardLineSync` | the line from the cache; `NAK` when no asynchronous read has cached the card yet; `EOF` past the end; a missing card says "Could not find notecard 'x'." on the debug channel and gives `NAK` | rezless measured (cache needed, message, `NAK`) |
| `llFindNotecardTextSync` | `[line, column, length, ...]`, line and column counted from 1; `start` skips matches; `count` 0 means 64; an invalid pattern gives `[]`; `[NAK]` when not cached | rezless measured (positions, `(`, `NAK`); empty matches are not counted: simulated |
| `llFindNotecardTextCount` | answers through `dataserver` with the number of matches (empty matches not counted) and caches the card | simulated; the invalid-pattern answer (0) is a guess |
| `llLinksetDataWriteProtected`, `ReadProtected`, `DeleteProtected` | a protected pair is read, changed and deleted only with its passphrase; the plain functions give `LINKSETDATA_EPROTECTED` (write, delete) or `""` (read); the pair's name is still listed; the event never carries a protected value | simulated; writing a protected value over a pair that exists unprotected gives `EPROTECTED` (a guess) |
| `llLinksetDataDeleteFound` (changed) | skips protected pairs and counts them as the second number | simulated |
| `llLinksetDataCountFound` | the number of names that match the pattern, protected ones included | simulated |
| `llLinkPlaySound`, `llLinkStopSound`, `llLinkAdjustSoundVolume`, `llLinkSetSoundQueueing`, `llLinkSetSoundRadius` | recorded per link, nothing is played | simulated |
| `llSetRenderMaterial`, `llSetLinkRenderMaterial`, `llGetRenderMaterial`, `llIsLinkGLTFMaterial` | a material is an inventory item (type material) or a key; get gives the item's name when it is in the inventory, else the key, and the null key for no material or a face past the last | rezless measured (null key); a name that is neither item nor key is refused with a debug line: a guess |

## Group 2: sky, sun, moon, day cycle, environment, ground textures (18)

The sandbox has one region and one parcel. The settings are canned values of a typical daylight sky with the shapes the
`lsl-definitions` tooltips describe; they are not measured. What a script sets is kept and read back. The sun and moon turn
with the region's clock (the day starts at noon, the day is 14400 seconds long, as `llGetSunDirection` already did).

| Function | What the sandbox does | Basis |
|---|---|---|
| `llGetRegionSunRotation`, `llGetSunRotation` | the sun's rotation about the y axis for the region's clock; the parcel function gives a parcel's own `SKY_SUN` rotation first | the sun direction is the rotation applied to `<-1, 0, 0>`: rezless measured (`<0, 0.31095, 0, 0.95043>` gave `<-0.80662, 0, 0.59108>`); the clock model is simulated |
| `llGetRegionMoonRotation`, `llGetMoonRotation`, `llGetRegionMoonDirection`, `llGetMoonDirection`, `llGetRegionSunDirection` | the moon stands opposite the sun; the direction functions turn the rotation | rezless measured the moon opposite the sun; simulated otherwise. The new sun direction equals `llGetSunDirection` at every time (tested) |
| `llGetRegionTimeOfDay` | the same clock as `llGetTimeOfDay`, with the day length of the environment | rezless measured that the two read alike |
| `llGetDayLength`, `llGetRegionDayLength` | 14400 until `llReplaceEnvironment` changes it | simulated |
| `llGetDayOffset`, `llGetRegionDayOffset` | 57600 until `llReplaceEnvironment` changes it | simulated (the default is a guess) |
| `llGetEnvironment` | the values of each `SKY_*`, `WATER_*` and `ENVIRONMENT_DAYINFO` in the order asked; `[ENV_INVALID_RULE]` for an unknown parameter, `[ENV_NO_ENVIRONMENT]` for a position outside the region; a parcel position gives the parcel's own values first, then the region's | simulated (shapes from the tooltips, values canned) |
| `llSetEnvironment` | checks every rule, then applies all; an empty list clears the level; `ENV_INVALID_RULE`, `ENV_VALIDATION_FAIL` (wrong type or too few values; an integer stands for a float), `ENV_NO_PERMISSIONS` (the parcel belongs to someone else), `ENV_NO_ENVIRONMENT` | simulated |
| `llReplaceEnvironment` | takes a settings item (type setting) or a key, or clears; day length and offset are kept; track -1 to 4 | simulated; the settings asset itself is not read |
| `llSetAgentEnvironment`, `llReplaceAgentEnvironment` | only in an experience (`ENV_NOT_EXPERIENCE`), a disabled one is `ENV_NO_EXPERIENCE_LAND`, an avatar not in the region `ENV_INVALID_AGENT`, one that did not allow the experience `ENV_NO_EXPERIENCE_PERMISSION`; kept per avatar | simulated |
| `llSetGroundTexture` | the owner must manage the estate (not on mainland); checks the rule shapes (detail layers take a name or key, height ranges two floats, PBR scale and offset a vector, PBR rotation a float); gives `ENV_OK`, `ENV_NO_PERMISSIONS`, `ENV_INVALID_RULE` or `ENV_VALIDATION_FAIL` | simulated (the status values are a guess) |

## Group 3: sit, camera, parcel, experience, inventory, rez, RSA (24)

The sandbox has one avatar, one region and no other people. Where the real result depends on things the sandbox does not have,
the function records what it was asked and answers the most common case.

| Function | What the sandbox does | Basis |
|---|---|---|
| `llGetLinkSitFlags`, `llSetLinkSitFlags` | a new prim reads 2; only bits in mask 0x36 can be set; bit 1 follows the sit target; `-1` reads 54 | rezless measured |
| `llSitOnLink` | records the request; the avatar is not moved | simulated |
| `llMapBeacon`, `llOpenFloater`, `llTargetedEmail`, `llRemoteLoadScript` | recorded only (`llTargetedEmail` takes the 20 s delay) | simulated |
| `llWorldPosToHUD` | camera at `<128,128,20>` looking along +x, 60 degree field of view, 16:9; needs `PERMISSION_TRACK_CAMERA` | simulated |
| `llGetVisualParams` | 0.0 for each asked parameter | simulated |
| `llSetParcelForSale` | needs permission 0x80000; the parcel's sale state is kept | simulated |
| `llGetAttachedListFiltered` | the wiki's filter: `FILTER_INCLUDE` points (may repeat; `ATTACH_ANY_HUD` is every HUD point; none: every point), HUDs only with `FILTER_FLAG_HUDS` in an experience that is on and that the avatar accepted; in attach order; `NOT FOUND` for an avatar not here. Guessed: the HUD is taken to have a script of the same experience, and an option pair the sandbox does not know is skipped (logged) | simulated (from the wiki) |
| `llClearExperience`, `llClearExperiencePermissions`, `llGetExperienceList`, `llSetExperienceKey` | experience state kept in the sandbox | simulated |
| `llGetInventoryAcquireTime` | a fixed time for each item | simulated |
| `llGiveAgentInventory` | each item is given like `llGiveInventory` (an avatar of the sandbox keeps the objects); the wiki's rules: no-copy items left out, no-transfer items left out unless the agent is the owner, missing items skipped without an error, `TRANSFER_NO_ITEMS` when nothing is left, `TRANSFER_BAD_ROOT` for an empty destination or more than four levels. Guessed: which system folders are refused (Trash, Lost And Found, Current Outfit, My Outfits, Received Items, Marketplace Listings, Inbox), and `TRANSFER_THROTTLE`/`TRANSFER_NO_PERMS` never come; the 3 s delay is kept | simulated (from the wiki) |
| `llTransferOwnership` | WP-09 part 4: the owner really changes (in place, `TRANSFER_FLAG_TAKE`, `TRANSFER_FLAG_COPY`), `changed(CHANGED_OWNER)`, next-owner permissions ([CONTROL.md](CONTROL.md), "Objects that are copied and given") | simulated |
| `llGetObjectLinkKey`, `llRezObjectWithParams`, `llDerezObject`, `llDetectedRezzer` | rez parameters are applied in the order given; a rezzed object knows its rezzer. WP-09: an item with scripts becomes a live object (new key, `on_rez`, `llGetStartString`); `DEREZ_DIE` deletes it and `DEREZ_TO_INVENTORY` puts it back into the rezzer with its state ([CONTROL.md](CONTROL.md), "Objects that are rezzed, taken and rezzed again") | simulated |
| `llSignRSA`, `llVerifyRSA` | real RSA (own big-integer code, PKCS#1 v1.5); algorithms sha1, sha224, sha256, sha384, sha512; PKCS#8 and PKCS#1 keys; a 512-bit key gives 88 characters for sha1/sha256 and an empty string for longer digests | rezless measured. The test keys are throwaway keys made for the tests |

## Group 4: damage, health, game controller (7)

There is no combat model and no controller. One shared world (WP-08 task 29, 8 Dec 2026): an avatar has one health for the whole region
(100 at the start, never below 0 or above 100), shared by every script of everything it wears; an object's health is its `PRIM_HEALTH`
(0 unless a script sets it), and `llDamage` never changes it. That follows the Second Life wiki (`PRIM_HEALTH`, `OBJECT_HEALTH`: "Damaging
an object ... will not directly affect its health") and the wiki's combat guide "Damageable Objects" (no death for objects). The events come
from `llDamage` and from the `damage` and `game_control` inputs ([CONTROL.md](CONTROL.md)). Nothing here was measured in Second Life;
the order of the events follows the `lsl-definitions` text. Real Second Life also needs a damage-enabled parcel; the sandbox assumes it is.

| Function | What the sandbox does | Basis |
|---|---|---|
| `llDamage` | one hit, shared by every script it reaches: on an object of the sandbox (this one or another; any of its prim keys), every script of it with `on_damage` gets `on_damage`, and hits that are still waiting for a script come in the same event (`num_detected` is their count, at most 16; the wiki: "the number of damage events pending", WP-08 task 33); when the last of them is done (or dropped it: a state change, a reset or a stop does not lose the damage) the damage is applied once and every script gets `final_damage(1)` with the damage as applied. On an avatar, the scripts of what it wears get the events and the avatar's health falls; at 0 every script of what it wears gets `on_death`, once; the avatar stays at 0 for 1 second and then has 100 again (region setting `restore_health`, on as in Second Life; the second is the sandbox's choice, while Second Life sends the avatar home), and it regains `health_regen_rate` (0.166667) points a second up to 100 (the combat guide "LSL Combat2"; healing starting at once after a hit is guessed). A negative amount heals an avatar, never above 100, and is not counted by the throttle (the wiki); an object's health does not change either way. On a seated avatar, the seat gets them. The wiki: when the source is worn by the avatar it hits or seats it, `on_damage` does not fire and only `final_damage` comes. At most 10 calls in 30 seconds per receiver (not counted: the avatar wearing the source, or sitting on it); more show `llDamage: too many damage requests for <key>: at most 10 in 30 seconds per receiver.` on `DEBUG_CHANNEL` and do nothing, so `no_errors` fails (the wiki; the text is the sandbox's own). `llDetectedKey`/`llDetectedName` are the source object, `llDetectedOwner` its owner (guessed). An unknown key or an amount of 0 does nothing | simulated; the wiki for the rules, guessed: when several scripts change one hit with `llAdjustDamage`, the last one to finish wins |
| `llAdjustDamage` | changes the amount of the event given by index, only inside `on_damage`; anywhere else it shows `llAdjustDamage can only be called in the on_damage event.` on `DEBUG_CHANNEL` (the wiki; the text is the sandbox's own) | simulated |
| `llDetectedDamage` | `[current damage, damage type, original damage]` inside `on_damage` and `final_damage`, `[]` elsewhere | simulated (the list order follows the tooltip) |
| `llGetHealth` | an avatar of the sandbox (any letter case): its health; an object or one of its prim keys: its `PRIM_HEALTH`, the same as `OBJECT_HEALTH` in `llGetObjectDetails`; 0.0 for any other key | the wiki; `OBJECT_HEALTH` of an avatar giving its health is the sandbox's choice |
| `llGetGameControlMode`, `llGetGameControlModeButtons`, `llGetGameControlModeAxes` | the state of the last `game_control` input of that avatar, the same for every script; 0, 0 and six zeros before any | simulated |

A sensor with `DAMAGEABLE` (0x20) finds objects with a script that has `on_damage` or `final_damage` (the `lsl-definitions`); avatars are not
marked, because the sandbox region has damage off in its flags. Known gaps: damage between different regions, a damage-disabled parcel,
`final_damage` gathering several hits (here each hit has its own), and the region settings `damage_limit`, `damage_throttle` and
`invulnerability_time` (0 in the sandbox, so they change nothing).

## Group 5: pathfinding (12), simulated on flat open ground

Second Life builds a navigation mesh (navmesh) from the region's terrain and objects, and a pathfinding character walks on it.
The sandbox has no navmesh and no obstacles: one flat region (the ground is `llGround`), every point of it is walkable and every
straight line is free, so a path is the straight line. The real behaviour around obstacles, slopes, character size, acceleration
and turning cannot be known without the real grid, so the sandbox does not pretend to model it. A walk that Second Life would bend
around a wall goes straight through it here.

**Measured by rezless** (on the Second Life beta grid, 31 Oct and 23 Nov 2026; the sandbox follows since 4 Dec 2026 and
`tests/tst_lslpathfinding.cpp` checks it): a call that needs a character on an object that is none shows the owner
"You must call llCreateCharacter before <name>." (`llExecCharacterCmd` names itself `llExecPathingCmd`), the script goes on and no
`path_update` comes; `llUpdateCharacter` and `llDeleteCharacter` on no character show nothing; only the scripts of the root prim
hear `path_update`, also when a child prim drives the character; a second `llCreateCharacter` starts from the defaults again but keeps
the radius and length; `llGetStaticPath` with a radius outside 0.125 to 5 m gives `[]`. Our own question script for Second Life is
`tools/firestorm/lsl_questions_pathfinding.lsl`.

A character moves only in the `step` input of the motion model ([CONTROL.md](CONTROL.md), "A simple motion model"), like every
other motion in the sandbox: a script that calls `llNavigateTo` and gets no `step` input stays where it is. A step moves the
character by its speed times `dt` (`min(CHARACTER_DESIRED_SPEED, CHARACTER_MAX_SPEED)`, default 6 m/s) at constant speed; the
acceleration, deceleration, turning, capsule size and avoidance settings are checked and kept, but do not change the walk. A
character is not pulled by gravity. The code is `src/scriptlab/lsl/pathfinding.cpp` and `builtins_gap.cpp`; the tests are
`tests/tst_lslpathfinding.cpp`.

| Function | What the sandbox does | Basis |
|---|---|---|
| `llCreateCharacter`, `llUpdateCharacter`, `llDeleteCharacter` | creates, changes and removes the character (`OBJECT_PATHFINDING_TYPE` reads 2, `OPT_CHARACTER`, while it exists); the options are `CHARACTER_*` pairs, a value outside its range is cut to it, `CHARACTER_LENGTH` is at least twice the radius plus 0.1 m; a wrong constant, type or list length writes a `debug` line and changes nothing; `llUpdateCharacter` on a non-character does nothing | ranges, defaults and the length rule from the definitions; a second `llCreateCharacter` resets the settings but keeps radius and length: rezless measured; cutting a value to its range and the debug line: guesses |
| `llNavigateTo` | walks in a straight line to the goal; `FORCE_DIRECT_PATH` is kept (a straight line anyway); a goal outside the region gives `path_update(PU_FAILURE_INVALID_GOAL)` at once (the region has no neighbour: `llEdgeOfWorld` is TRUE); `PU_SLOWDOWN_DISTANCE_REACHED` comes when the distance left is at most `speed² / (2 * CHARACTER_MAX_DECEL)`, then `PU_GOAL_REACHED` at the goal | event names from the definitions; the slowdown distance and the rule for invalid goals: guesses |
| `llPatrolPoints` | needs at least two vectors (else a `debug` line); walks the points in order and starts again at the first; `PATROL_PAUSE_AT_WAYPOINTS` is kept, there is no pause; raises nothing | the loop back to the first point, the missing pause and the missing events: guesses |
| `llWanderWithin` | walks to a random point of the box `origin ± dist` (inside the region, along x and y; the height stays the origin's), then to the next one; the points come from the sandbox's own number sequence, the same in every run; `WANDER_PAUSE_AT_WAYPOINTS` is kept, no pause; raises nothing | simulated; the choice of points and the missing events: guesses |
| `llPursue` | walks toward the key's position (an avatar or object of the sandbox) plus `PURSUIT_OFFSET`, and stops at the edge of the `PURSUIT_GOAL_TOLERANCE` circle (default 1 m, a guess; 0.25 to 10 m); `PU_GOAL_REACHED` comes once each time the character arrives; a key the sandbox does not know gives `PU_FAILURE_TARGET_GONE` at once and when it disappears later; `PURSUIT_INTERCEPT` and `PURSUIT_FUZZ_FACTOR` are kept, not used | simulated; the default tolerance and the repeated goal event: guesses |
| `llEvade` | walks straight away from the key's position (horizontally, inside 1 m of the region's edge); `PU_EVADE_SPOTTED` comes once at the start and `PU_EVADE_HIDDEN` never, because open ground has no corner to hide behind; an unknown key gives `PU_FAILURE_TARGET_GONE`; the option list is ignored | the missing hiding is a consequence of the model; the rest simulated |
| `llFleeFrom` | walks straight away from the position until the distance is reached, then `PU_GOAL_REACHED`; at the edge of the region before that, `PU_FAILURE_NO_VALID_DESTINATION`; a distance of 0 or less does nothing; the option list is ignored | event choice: guess |
| `llExecCharacterCmd` | `CHARACTER_CMD_STOP` and `CHARACTER_CMD_SMOOTH_STOP` end the walk (no event); `CHARACTER_CMD_JUMP` needs its height as the first option (else a `debug` line) and is only recorded, the character does not move up | simulated |
| `llGetClosestNavPoint` | the whole region is the navmesh, so the answer is the point cut into the region and put on the ground, as a one-element list; `[]` when that is farther away than `GCNP_RADIUS` (default 20 m, from the definitions); `GCNP_STATIC` and `CHARACTER_TYPE` are accepted and change nothing | simulated |
| `llGetStaticPath` | `[]` for a radius outside 0.125 to 5 m (rezless measured); else `[start, end, status]`: both points on the ground and `PU_GOAL_REACHED`; a start outside the region gives `[PU_FAILURE_INVALID_START]`, an end outside it `[PU_FAILURE_INVALID_GOAL]`, a bad parameter list `[PU_FAILURE_OTHER]`; the radius is not checked | the trailing status integer follows the definitions (which name the `PU_` codes as this function's result); the failure lists and the straight path: guesses |

A function that needs a character and finds none (no `llCreateCharacter`) does nothing and writes the `debug` line
"You must call llCreateCharacter before <name>." (rezless measured). Every pathfinding call writes one `pathfinding` log entry
that says what the sandbox did, and a `step` that moves a character writes `character` (the mode) and `path_update` (the
event types raised) into its entry. `path_update(integer type, list reserved)` is raised for every script in the root prim of the
character's object (rezless measured), the list is always empty.

## Group 6: god-mode functions (3)

Only an account with the god bit can use these three, and the sandbox owner never has it. Each call writes a `god_mode` log
entry that says so and does nothing: no object is rezzed, no permission changes. What Second Life itself does when a non-god
owner calls them (silence, a message or a script error) was not measured, so that part is a guess.

| Function | What the sandbox does | Basis |
|---|---|---|
| `llGodLikeRezObject`, `llSetInventoryPermMask`, `llSetObjectPermMask` | nothing, plus a `god_mode` log entry with the arguments | simulated; the definitions say only that the owner must have the god bit |
