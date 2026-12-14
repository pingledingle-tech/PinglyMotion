# Pingle Sim Analyzer 1.0: a free HUD that shows what makes a region slow or cluttered

*Norsk: [LES_MEG.md](LES_MEG.md). How to build the HUD in Second Life: [BUILD.md](BUILD.md) (English) or [BYGG_HUD.md](BYGG_HUD.md) (norsk).*

A HUD for Second Life that looks at the objects of a region, keeps simple statistics and writes a short report
you can paste into an AI, which then tells you what to tidy up first. Free to use, copy, change and give away
(MIT licence, [LICENSE.txt](LICENSE.txt); credit: Pingle).

**It only reads.** It never changes, returns, deletes or touches anything in the region. Everything it learns is
kept inside the HUD itself. Nothing is sent out of Second Life.

## What you get

- **Rounds that cover the region.** Every 20 seconds the HUD scans around you. Fly around, or press **Tour**: the
  HUD moves you calmly through 25 points of the region and back to where you started (only after you say yes).
- **A coverage map** (8 x 8 squares of 32 m) and a number: how much of the region's land impact the HUD has seen,
  measured against what the parcels report. You always know how complete the numbers are.
- **12 pages** in the menu: Overview, Most script time, Most scripts, Most memory, Oldest, Duplicates (same name
  and creator), Owner not here (scripts running for someone who is not in the region), Avatars (what people wear,
  added up, no names), Coverage, Region (FPS and time dilation, lowest/average/highest, uptime), Before/after, Help.
- **Before and after.** Press **Save before**, tidy up, wait a few rounds and look at page 11.
- **Report for an AI.** **Report** writes the numbers in local chat (only you see it): a ready instruction for the
  AI, totals, region and avatar lines, and one line per object with scripts or older than a year. Copy it from
  your chat history and paste it into the AI of your choice. [AI_PROMPT.md](AI_PROMPT.md) has a longer instruction.
- **Light.** One small step every 5 seconds, a sensor round every 20 seconds, a few objects read per step.
- **Norwegian or English** with one button.

## Privacy

- Owners are shown as O1, O2 and so on. Press **Names: off** to switch to names (or keys for owners who are not
  in the region) only when you need them, and think before you share such a report.
- Avatars are only counted and added up; no avatar names or keys are kept.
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
- Attachments (what people wear) are never found by sensors; the Avatars page adds them up per person instead.
- It cannot see "spare time", "scripts run %" or physics time. Region/Estate > Debug > **Get Top Scripts**
  (for estate managers) is the complete list; this HUD is for everyone else, and for history and advice.
- Script time is a snapshot. The HUD keeps the highest value it saw for each object (peak) and the last one.
- The HUD's memory (Linkset Data, 128 KB) holds about 900 objects. When it is nearly full it stops keeping new
  objects without scripts, and the Coverage page says so.
- The scripts were run and checked in the Pingly LSL/RLV Script Checker's sandbox, a simulation. Script time is 0
  there and nobody is really moved, so real numbers and the tour have to be tried in Second Life.

## Files

| File | What |
|---|---|
| `simscan_core.lsl` | The scanner: sensors, object details, coverage, region samples, parcels, tour. |
| `simscan_ui.lsl` | The menu, the pages, the hover text and the report. |
| `tests/` | Test files for the Pingly LSL/RLV Script Checker (`pinglyscript suite .`). Not needed in Second Life. |
| `AI_PROMPT.md` | A longer instruction to paste into an AI together with the report. |
| `LATER.md` | Ideas for later versions. |

## Settings

The scanner script (`simscan_core.lsl`) starts with a few numbers you may change: `TICK` (seconds per step, 5), `SCAN_EVERY` (steps between
sensor rounds, 4), `BATCH` (objects read per step, 8). Bigger pauses make the HUD even lighter but slower.
The sensor limit of 32 is read from Linkset Data `cfg:max`, in case Linden Lab changes it again.
