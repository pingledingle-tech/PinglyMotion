# LSL functions added by the WP-08 gap job

The sandbox ran 447 of the 529 functions in Linden Lab's `lsl-definitions` (MIT, see [LSL_DEFINITION_CHECK.md](LSL_DEFINITION_CHECK.md)).
This job adds the 67 that were simply not built yet, in groups, one pull request per group. Pathfinding (12) and
god-mode functions (3) stay out on purpose.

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
| `llGetAttachedListFiltered` | the filter is not applied | simulated (known gap) |
| `llClearExperience`, `llClearExperiencePermissions`, `llGetExperienceList`, `llSetExperienceKey` | experience state kept in the sandbox | simulated |
| `llGetInventoryAcquireTime` | a fixed time for each item | simulated |
| `llGiveAgentInventory`, `llTransferOwnership` | recorded only; ownership does not change | simulated (known gap) |
| `llGetObjectLinkKey`, `llRezObjectWithParams`, `llDerezObject`, `llDetectedRezzer` | rez parameters are applied in the order given; a rezzed object knows its rezzer. WP-09: an item with scripts becomes a live object (new key, `on_rez`, `llGetStartString`); `DEREZ_DIE` deletes it and `DEREZ_TO_INVENTORY` puts it back into the rezzer with its state ([CONTROL.md](CONTROL.md), "Objects that are rezzed, taken and rezzed again") | simulated |
| `llSignRSA`, `llVerifyRSA` | real RSA (own big-integer code, PKCS#1 v1.5); algorithms sha1, sha224, sha256, sha384, sha512; PKCS#8 and PKCS#1 keys; a 512-bit key gives 88 characters for sha1/sha256 and an empty string for longer digests | rezless measured. The test keys are throwaway keys made for the tests |

## Group 4: damage, health, game controller (7)

There is no combat model and no controller. The sandbox keeps a health number (100 at the start, never below 0) per avatar and object and raises
the events from the `damage` and `game_control` inputs ([CONTROL.md](CONTROL.md)). Nothing here was measured in Second Life, so every row is simulated;
the order of the events follows the `lsl-definitions` text. Real Second Life also needs a damage-enabled parcel; the sandbox assumes it is.

| Function | What the sandbox does | Basis |
|---|---|---|
| `llDamage` | on this object (or on its wearer for an attachment): `on_damage(1)`, then the health falls, then `final_damage(1)`; a rezzed object or the owner avatar only loses health (their scripts get no event here); an unknown key or an amount of 0 or less does nothing | simulated |
| `llAdjustDamage` | changes the amount of the event given by index, only inside `on_damage` | simulated |
| `llDetectedDamage` | `[current damage, damage type, original damage]` inside `on_damage` and `final_damage`, `[]` elsewhere | simulated (the list order follows the tooltip) |
| `llGetHealth` | 100.0 until damaged for the owner, this object and objects it rezzed; 0.0 for any other key | simulated |
| `llGetGameControlMode`, `llGetGameControlModeButtons`, `llGetGameControlModeAxes` | the state of the last `game_control` input; 0, 0 and six zeros before any | simulated |

Known gaps: damage for a script in another object, respawn after `on_death`, objects dying at health 0, and a damage-disabled parcel.
