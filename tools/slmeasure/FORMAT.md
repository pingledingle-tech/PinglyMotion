# SL measure format (version 1, sim analyser lines version 1)

The one description of what the SL measure scripts write and print, for every tool and script that reads or
writes it. Python tools import [`slmformat.py`](slmformat.py) (`FIELDS`, `KINDS`, `FLAGS`, `MEM_FIELDS`,
`parse_lines`, `parse_extra`, and for the sim analyser `OBJECT_FIELDS`, `PARCEL_FIELDS`, `CELL_FIELDS`,
`REGION_FIELDS`, `parse_scan`, `scan_summary`) instead of copying it. A change to the logger's lines raises `VERSION`
in `slm_logger.lsl` and in `slmformat.py`; a change to the sim analyser lines raises `SCAN_VERSION` in
`slmformat.py` and `VERSION` in `examples/simscan/simscan_export.lsl`. Both are written here first.

## Lines in the chat

Every line starts with `SLM|`; a reader looks for `SLM|` anywhere in a line, so the time and object name that a
chat log puts in front do not matter, and several lines can come in one chat message (separated by line breaks).

| Line | Meaning |
|---|---|
| `SLM\|H\|<version>\|<tag>\|<fields>` | Start of a dump: the format version, the logger's tag and the column names (`FIELDS`). |
| `SLM\|R\|<tag>\|<row>` | One row, the columns below separated by commas. |
| `SLM\|M\|<tag>\|<name>\|<runs>\|<used>/<inner>/<free>;...` | A memory test result: one `used/inner/free` per run, oldest first. |
| `SLM\|X\|<tag>\|<name>\|<count>\|<used>/<inner>/<free>;...` | The same memory test measured after region crossings. |
| `SLM\|E\|<tag>\|<rows>\|<memory test lines>` | End of a dump. |

`<tag>` is the logger's name (`/9 tag`, else the object name), at most 24 characters without `, | ; ` or line breaks.
A memory test script says its own result once as `SLM|M|memtest|...` when its last run is done.

## The row (`FIELDS`)

`seq,unix,kind,region,x,y,z,speed,jump,fps,dil,agents,used,free,spmax,obj_ms,job_ms,gap_ms,ping_lost,sit,phys,riders,flags,extra`

| Column | What |
|---|---|
| `seq` | Row number in this logger, from 0; `/9 clear yes` starts again at 0. |
| `unix` | Seconds since 1970 (UTC), `llGetUnixTime`. |
| `kind` | One letter, see `KINDS` below. |
| `region` | The region's name (private: never in a public place). |
| `x`, `y`, `z` | Position in the region, metres, one decimal. |
| `speed` | m/s: the object, or what the wearer sits on. |
| `jump` | Metres between where the object is and where the last row's position and speed said it would be (empty in the first row). |
| `fps`, `dil` | The region's frame rate and time dilation. |
| `agents` | Avatars in the region. |
| `used`, `free` | `llGetUsedMemory`, `llGetFreeMemory` of the logger script. |
| `spmax` | `llGetSPMaxMemory` while the fixed job ran. |
| `obj_ms` | `OBJECT_SCRIPT_TIME` of the whole object, milliseconds. |
| `job_ms` | Real time the fixed job took, milliseconds. |
| `gap_ms` | How late the timer came (negative: early or restarted); empty when the row is not from the timer. |
| `ping_lost` | Link messages to `slm_pong.lsl` not answered since the last row; empty without a pong script. |
| `sit` | 1 when the wearer sits on something, or someone sits on the cart. |
| `phys` | 1 when the cart, or what the wearer sits on, is physical. |
| `riders` | Avatars sitting on it. |
| `flags` | Letters, see `FLAGS`: `B` in the burst after a crossing, `L` lost state, `M` region changed without an event. |
| `extra` | `key=value` pairs separated by `;` (read with `parse_extra`). |

`KINDS`: `B` script started, `R` rezzed, `A` attached, `D` detached, `S` measurement, `X` region crossing,
`T` teleport, `U` speed back after a crossing, `P` someone sat or stood, `V` stopped, `Z` region restarted,
`N` note, `C` log cleared.

Keys in `extra`: `B` has `life`, `prev_life`, `since_last_s` and the region keys; `X` and `T` have `from`, `n`,
`event_gap_ms`, `speed_before` and the region keys; `A` has `point`; `U` has `after_s`; `N` has `text`.
The region keys are `ver` (`sim_version`), `chan` (`sim_channel`), `prod` (`region_product_name`), `host`
(`simulator_hostname`), `start` (`region_start_time`), `limit` (`agent_limit`) and `idle` (`region_idle`, 1 when the region idles with nobody in it).

## CSV files

A CSV file of rows has the header `tag,` + `FIELDS` (or `FIELDS` alone, then the tag comes from the file name or
`--tag`). Memory test files have `MEM_FIELDS`: `date,tag,when,name,run,used,inner,free`, where `when` is `start`
or `after_crossing`.

## Inside Second Life

| What | Value |
|---|---|
| Command channel | 9 (`CHANNEL` in the scripts) |
| Linkset Data | `slm:r<n>` rows (ring buffer of 500), `slm:seq`, `slm:first`, `slm:guard`, `slm:life`, `slm:last`, `slm:rate`, `slm:paused`, `slm:tag`; memory tests `slmm:<name>` and `slmx:<name>` (value `<name>\|<runs>\|<used>/<inner>/<free>;...`) |
| Link messages | -73930 ping, -73931 pong, -73932 HUD command, -73933 answer to the HUD |
| Answers to a HUD in another object | `llRegionSayTo` to that object on the command channel, text starting with `SLM` |

## Sim analyser lines

The Pingle Sim Analyzer HUD ([`examples/simscan/`](../../examples/simscan/README.md)) writes these with
`simscan_export.lsl`: from the menu (Report, then Export) and by itself when the HUD's linkset data is nearly full.
Lines are packed into chat messages of at most 1000 bytes (UTF-8), so one message may hold several lines; a reader
looks for `SLM|S` anywhere in a line, as above.

| Line | Meaning |
|---|---|
| `SLM\|SH\|<version>\|<tag>\|<export>\|<part>\|<OBJECT_FIELDS>` | Start of one part. `<version>` is `SCAN_VERSION` (now 2; 1 was Sim Analyzer 1.1, without `SA`, `SN` and `SW`); `<tag>` is `simscan`; `<export>` is the Unix time of the first export since the HUD was cleared; `<part>` counts the parts from 1. |
| `SLM\|SG\|<tag>\|<REGION_FIELDS>` | The region when the part was written. |
| `SLM\|SP\|<tag>\|<PARCEL_FIELDS>` | One parcel. |
| `SLM\|SC\|<tag>\|<CELL_FIELDS>` | One 32 m square of the coverage map. |
| `SLM\|SA\|<tag>\|<AVATAR_FIELDS>` | What one avatar in the region wears (version 2). Numbers only, never a name or a key. |
| `SLM\|SN\|<tag>\|<OWNER_PASS_FIELDS>` | The last owner pass (version 2): how many parcels were asked and how many answered. |
| `SLM\|SW\|<tag>\|<OWNER_FIELDS>` | One owner's land impact on one parcel, from that pass (version 2). |
| `SLM\|SO\|<tag>\|<OBJECT_FIELDS>` | One object. |
| `SLM\|SE\|<tag>\|<export>\|<part>\|<rows>\|<taken_out>` | End of the part: how many `SO` rows it has, and 1 when the objects were taken out of the HUD after it (a part written because the HUD was full). |

`OBJECT_FIELDS`: `key,name,owner,creator,parcel,x,y,z,scripts,running,time_us,peak_us,mem_kb,li,prims,rez_date,flags,first_round,last_round`

| Column | What |
|---|---|
| `key` | The object's key (UUID). It is the same in every export, so rows are joined by it, never by name and place. |
| `name` | The object's name, at most 32 characters; `\|` becomes `/` and `,` becomes `;`. |
| `owner`, `creator` | A hash, never a name or a key: the first 8 hex characters of SHA-256 of the HUD's salt (`cfg:salt`, a random text made once in the HUD and kept when it is cleared, new for a new owner) and the avatar's or group's key. The same person has the same hash in every export of the same HUD; `-` when unknown. |
| `parcel` | The parcel's number in this HUD (see `SP`); 0 when unknown. |
| `x`, `y`, `z` | Position in the region, whole metres. |
| `scripts`, `running` | `OBJECT_TOTAL_SCRIPT_COUNT`, `OBJECT_RUNNING_SCRIPT_COUNT`. |
| `time_us`, `peak_us` | `OBJECT_SCRIPT_TIME` in microseconds: the last reading and the highest the HUD saw. |
| `mem_kb` | `OBJECT_SCRIPT_MEMORY` / 1024. For Mono scripts this is what the scripts may use (64 KB each), not what they use (SL wiki, `OBJECT_SCRIPT_MEMORY`). |
| `li`, `prims` | `OBJECT_PRIM_EQUIVALENCE` (land impact), `OBJECT_PRIM_COUNT`. |
| `rez_date` | `YYYY-MM-DD` of `OBJECT_REZ_TIME`, empty when there is none. |
| `flags` | 1 physical, 2 temporary, 4 owned by its group. |
| `first_round`, `last_round` | The HUD's scan round when it first and last read the object (they start at 0 again after Clear). |

`PARCEL_FIELDS`: `n,parcel_key,x,y,area,li_total,li_max,owner,group_owned`. `n` is the number the objects' `parcel`
column uses (it starts at 1 again after Clear, so a reader joins parcels by `parcel_key`); `x`, `y` are the middle
of the first 4 x 4 m unit of the parcel found; `area` is `PARCEL_DETAILS_AREA` in square metres; `li_total` is
`llGetParcelPrimCount(..., PARCEL_COUNT_TOTAL, FALSE)`, `li_max` is `llGetParcelMaxPrims(..., FALSE)`; `owner` is
a hash as above; `group_owned` is 1 when the parcel is deeded to its group.

`CELL_FIELDS`: `cell,state,bands_low,bands_high`. `cell` is 0 to 63, `x / 32 + 8 * (y / 32)`; `state` is 1 when a
scan saw the whole square, 2 when a scan there was full (it found as many objects as a sensor can give, 32 since
March 2024) so more can hide; `bands_low` has bit `b` set when the height `64 * b` to `64 * b + 64` metres was all
inside the sensor at the square's middle (0 to 2047 m), `bands_high` the same from 2048 to 4095 m.

`REGION_FIELDS`: `unix,product,region_max_prims,object_bonus,parcels,li_total,li_max,area_found,whole,round,gone`:
the time, `llGetEnv` `region_product_name` (commas become spaces), `region_max_prims` and `region_object_bonus`,
then the HUD's last parcel pass (number of parcels, their LI in use, their room, their areas added up, and 1 when
that is the region's 65536 square metres), its scan round and how many objects it saw leave.

How the HUD finds every parcel: land is divided into 4 x 4 m units and the smallest parcel is one unit, 16 square
metres (SL wiki, "About Land"), so `simscan_land.lsl` asks the middle of each of the 64 x 64 units. A parcel's room
is the region's land impact times its share of the region's area, times the object bonus (Linden Lab knowledge base,
"Managing parcel objects"); the HUD shows its sum next to `region_max_prims` and the bonus without calling them equal.

`AVATAR_FIELDS`: `rank,worn,scripts,running,hud_scripts,hud_running,time_us,mem_kb,max_one,unix`, written by
`simscan_people.lsl` (Sim Analyzer 1.2). `rank` is 1 for the avatar with the most running scripts (worn and HUDs
together); the HUD shows it as A1, A2 ... and the rank changes from one reading to the next, so it never follows a
person. `worn` is the number of objects `llGetAttachedList` gives (worn objects, never HUDs; SL wiki,
`llGetAttachedList`); `scripts` and `running` are `OBJECT_TOTAL_SCRIPT_COUNT` and `OBJECT_RUNNING_SCRIPT_COUNT` of
those added up; `hud_scripts` and `hud_running` are the avatar's own counts (every script it wears) minus them, so
what runs in its HUDs; `time_us` and `mem_kb` are the avatar's `OBJECT_SCRIPT_TIME` (microseconds) and
`OBJECT_SCRIPT_MEMORY` / 1024, HUDs included; `max_one` is the most scripts in one worn object; `unix` is the time of
the reading. At most the 40 avatars with the most running scripts are kept. That an avatar's own count includes its
HUDs is believed from the SL wiki's wording, not measured in Second Life.

`OWNER_PASS_FIELDS`: `parcels,read,denied,owners,li,unix`. Owner mode asks `llGetParcelPrimOwners` on every parcel
found (`SP`); Second Life answers only to someone with the parcel owner's rights (the owner, the estate owner or a
manager) and waits 2 seconds per call (SL wiki). `read` parcels answered, `denied` parcels with objects gave no
answer, `owners` and `li` are the distinct owners and their land impact added up, `unix` the end of the pass.

`OWNER_FIELDS`: `parcel,owner,li`: the parcel's number as in `SP`, the owner's hash as in `SO`, and the land impact
of that owner's objects on that parcel as Second Life counts it there.

`parse_scan` joins several exports, also from several chat logs: a part seen twice (the same tag, export and part)
is counted once; an object's row comes from the newest part that has it; a parcel by its key; the coverage of all
parts together (a square scanned whole beats a full one, the height bands add up). A part without its `SE` line, or
with fewer rows than `SE` says, is marked not complete. `avatars` holds the `SA` rows of the newest reading,
`owner_pass` the newest `SN` row and `owners` (`{parcel key: {owner hash: li}}`) the `SW` rows of the part with that
pass; `scan_summary` adds them up (`stopped`, `worn_running`, `hud_running`, `owners`, `owners_li`).
