# SL measure format (version 1)

The one description of what the SL measure scripts write and print, for every tool and script that reads or
writes it. Python tools import [`slmformat.py`](slmformat.py) (`FIELDS`, `KINDS`, `FLAGS`, `MEM_FIELDS`,
`parse_lines`, `parse_extra`) instead of copying it. A change to the format raises `VERSION` in
`slm_logger.lsl` and in `slmformat.py` and is written here first.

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
