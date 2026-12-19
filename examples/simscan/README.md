# Pingle Sim Analyzer 1.2: a free HUD that shows what makes a region slow or cluttered

*Norsk: [LES_MEG.md](LES_MEG.md). How to build the HUD in Second Life: [BUILD.md](BUILD.md) (English) or [BYGG_HUD.md](BYGG_HUD.md) (norsk).*

A HUD for Second Life that looks at the objects of a region, keeps simple statistics and writes a short report
you can paste into an AI, which then tells you what to tidy up first. Free to use, copy, change and give away
(MIT licence, [LICENSE.txt](LICENSE.txt); credit: Pingle).

**It only reads.** It never changes, returns, deletes or touches anything in the region. Everything it learns is
kept inside the HUD itself. Nothing is sent out of Second Life.

## What you get

- **Rounds that cover the region.** Every 20 seconds the HUD scans around you. Fly around, or press **Tour**: the
  HUD moves you calmly through 25 points of the region and back to where you started (only after you say yes).
  **Tour, Heights** visits the 25 points at up to 8 heights you type (for example `0 500 1500`), so skyboxes are
  scanned too; fly before you start it.
- **Every parcel.** Land in Second Life is divided into 4 x 4 m units and the smallest parcel is one unit (SL wiki,
  "About Land"), so the HUD asks all 64 x 64 units and finds every parcel, also small and narrow ones. It checks that
  the parcels' areas add up to the whole region (65536 m²) and says how much is missing when they do not.
- **A coverage map** (8 x 8 squares of 32 m), with the heights each square was scanned at (64 m bands, ground to
  4096 m), and per parcel how much of its land impact the HUD has seen. You always know how complete the numbers are,
  and where (on the ground, in the sky, on which parcel) something is still unseen.
- **17 pages** in the menu: Overview, Most script time, Most scripts, Most memory, Oldest, Duplicates (same name
  and creator), Owner not here (scripts running for someone who is not in the region), Avatars (what people wear,
  added up, no names), Coverage, Region (FPS and time dilation, lowest/average/highest, uptime), Before/after,
  Parcels (land impact seen per parcel, the least seen first), Owners, Worn per avatar, Running/stopped, Guide, Help.
- **Worn per avatar** (page 14). For every avatar in the region: how many objects it wears, their scripts (running
  of all), the running scripts in its HUDs and its script time, as A1, A2 ... with the most running first. Numbers
  only: no names or keys are kept, and the order changes with every reading.
- **Owner mode** (page 13). When you have the parcel owner's rights (you own the parcel, or you are the estate owner
  or a manager), the HUD asks Second Life for the land impact of every owner on every parcel, also where you have
  never been (`llGetParcelPrimOwners`, 2 seconds per parcel). The page shows the owners with the most land impact
  (as a short hash, or names with **Names: on**) and how many parcels answered. Without the rights Second Life
  answers nothing, and the page says so.
- **Running and stopped** (page 15). Running and stopped scripts of what the HUD has seen, the models (same name and
  creator) with the most stopped scripts, and the scripts running on avatars, to compare with the viewer's
  **Active Scripts**.
- **Guide to the true numbers** (page 16, and the whole guide with **Show in chat**): which number in the viewer is
  which (Active Scripts, Script Info and Region Memory, Top Scripts, the region's prims), and test B, five minutes
  for the region owner, that shows whether stopped scripts count when the region says no to a rez.
- **Before and after.** Press **Save before**, tidy up, wait a few rounds and look at page 11.
- **Report for an AI.** **Report, AI report** writes the numbers in local chat (only you see it): a ready
  instruction for the AI, totals, region and avatar lines, and one line per object with scripts or older than a
  year. Copy it from your chat history and paste it into the AI of your choice. [AI_PROMPT.md](AI_PROMPT.md) has a
  longer instruction.
- **Export for big regions.** **Report, Export** writes every stored object, parcel and coverage square, what avatars
  wear and the owner pass as `SLM|S…` lines in local chat ([FORMAT.md](../../tools/slmeasure/FORMAT.md), "Sim analyser lines"). Keep your chat log on.
  When the HUD's memory is nearly full it exports by itself and makes room, so a big region can be measured in one
  session: the pages still count what was exported. Each object row has the object's key, so
  [`slmformat.py`](../../tools/slmeasure/slmformat.py) (`parse_scan`) joins several exports without double rows,
  also when the same export was saved twice.
- **Light.** One small step every 5 seconds, a sensor round every 20 seconds, a few objects read per step.
- **Norwegian or English** with one button.

## Privacy

- In the export, owners and creators are a short hash (8 characters) made from a random salt kept in your HUD and
  the owner's key: the same owner has the same hash in every export of your HUD, and the hash is never a name or a
  key. A new owner of the HUD gets a new salt.
- Owners are shown as O1, O2 and so on. Press **Names: off** to switch to names (or keys for owners who are not
  in the region) only when you need them, and think before you share such a report.
- Avatars are only counted, added up, and numbered A1, A2 ... by running scripts for one reading; no avatar names
  or keys are kept.
- Owner mode keeps each owner's key inside the HUD only to show names when you turn **Names** on; the export has
  only the hash.
- The region's name is not in the report.
- **Clear** deletes everything the HUD has stored (only in the HUD).

## Use it only where you may

Using the HUD on a region you do not own or manage: ask the region owner or the estate first, and share what you
find only with them. The HUD reads only what any resident's script can read, but a list of other people's
things is still something to handle with care.

## What it cannot see (honest limits)

- Second Life has no script function that lists all objects of a region. The HUD finds objects with sensors:
  96 m around you and at most the 32 nearest per scan. A square drawn as ▣ had a full scan: there may be more
  there. Move closer and scan again. Very high skyboxes are only seen when you are up there too.
- Attachments (what people wear) are never found by sensors; the Avatars and Worn per avatar pages read them per
  person instead (`llGetAttachedList` and the avatar's own script count, so HUDs are counted as the rest; that an
  avatar's count includes its HUDs is believed from the SL wiki, not yet measured in Second Life).
- Owner mode needs the parcel owner's rights; who gets an answer is taken from the SL wiki and still has to be
  tried in Second Life. The HUD never knows whether a parcel without objects would have answered, so it counts it
  as read.
- Whether stopped scripts count toward a region's limit for rezzing is written nowhere (the guide's test B finds
  out). The HUD shows running and stopped apart and does not guess.
- It cannot see "spare time", "scripts run %" or physics time. Region/Estate > Debug > **Get Top Scripts**
  (for estate managers) is the complete list; this HUD is for everyone else, and for history and advice.
- Script time is a snapshot. The HUD keeps the highest value it saw for each object (peak) and the last one.
- The HUD's memory (Linkset Data, 128 KB) holds about 900 objects. When it is nearly full the export script writes
  the stored objects to chat and takes them out of the HUD (it keeps a mark of 8 characters per object so it does
  not read them again). The top lists then only show the objects read since; the totals and the parcels page still
  count all.
- The parcels' room is shown next to `region_max_prims` and the region's object bonus. Linden Lab says a parcel's
  room is the region's land impact times its share of the area, times the bonus; whether `region_max_prims` is
  always that land impact is not proven, so the HUD shows both numbers and does not call them equal.
- A tour at heights needs a flying avatar; whether an avatar keeps flying after each teleport is not yet checked
  in Second Life. Points the HUD could not reach are counted as skipped.
- The scripts were run and checked in the Pingly LSL/RLV Script Checker's sandbox, a simulation. Script time is 0
  there and nobody is really moved, so real numbers and the tour have to be tried in Second Life.

## Files

| File | What |
|---|---|
| `simscan_core.lsl` | The scanner: sensors, object details, coverage and heights, region samples, tour. |
| `simscan_ui.lsl` | The menu, the pages and the hover text. |
| `simscan_land.lsl` | Every parcel (4 x 4 m grid), the area and room check, the parcels page. |
| `simscan_export.lsl` | The AI report and the export as SLM lines, also by itself when the HUD is full. |
| `simscan_people.lsl` | Worn per avatar, owner mode, running/stopped and the guide (pages 13 to 16). |
| `tests/` | Test files for the Pingly LSL/RLV Script Checker (`pinglyscript suite .`). Not needed in Second Life. |
| `AI_PROMPT.md` | A longer instruction to paste into an AI together with the report. |
| `LATER.md` | Ideas for later versions. |

## Settings

The scanner script (`simscan_core.lsl`) starts with a few numbers you may change: `TICK` (seconds per step, 5), `SCAN_EVERY` (steps between
sensor rounds, 4), `BATCH` (objects read per step, 8). Bigger pauses make the HUD even lighter but slower.
The sensor limit of 32 is read from Linkset Data `cfg:max`, in case Linden Lab changes it again.
