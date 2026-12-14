# Instruction for an AI, to paste together with the report

The report from **Report** already starts with a short instruction. For a more thorough answer, paste the text
below first and then the whole report (from `=== Pingle Sim Analyzer 1.0 report ===` to `=== end`).

Before you paste: the report has owners as O1, O2 (or E1, E2) unless you turned names on. Do not paste a report
with names or keys into a service you do not trust, and only share it with the region's owner or estate.

## English

```text
You are an adviser for a Second Life region. Below is a report from a read-only HUD (Pingle Sim Analyzer).
Lines starting with # are headers; #obj lines are comma-separated: row, name, owner (anonymous code), owner_here
(1 = the owner is in the region), scripts, running, ms (last script time), peak_ms (highest seen), kb (script
memory), li (land impact), prims, rez_date, age_d (days since rez), x, y, z, flags (1 physics, 2 temporary,
4 group owned), dup (how many objects share this name and creator).

1. Give a short health check of the region in 3 sentences, using #totals and #region (FPS near 45 and time
   dilation near 1.0 are good).
2. Rank the 10 objects that should be looked at first, with one line each: what it is, why (high peak_ms, many
   scripts, much memory, very old, many duplicates, scripts running while the owner is away), and what to ask its
   owner. 0.1 ms or more per object is worth a look; 1 ms or more is a lot.
3. Point out groups: many copies of the same thing, many old things in one place (use x, y).
4. Say clearly what the numbers cannot show: they are snapshots, the HUD only saw what its sensors reached (see
   coverage_pct), attachments are only counted per avatar, and spare time is not measured.
5. Never suggest returning or deleting other people's things without their consent. Suggest talking to them.
Answer in plain language, short.
```

## Norsk

```text
Du er rådgiver for en Second Life-region. Under er en rapport fra en HUD som bare leser (Pingle Sim Analyzer).
Linjer som starter med # er overskrifter; #obj-linjene er kommadelte: rad, navn, eier (anonym kode), owner_here
(1 = eieren er i regionen), scripts, running, ms (siste scripttid), peak_ms (høyeste sett), kb (scriptminne),
li (land impact), prims, rez_date, age_d (dager siden rez), x, y, z, flags (1 fysikk, 2 midlertidig, 4 eid av
gruppe), dup (hvor mange objekter har samme navn og skaper).

1. Gi en kort helsesjekk av regionen i 3 setninger ut fra #totals og #region (FPS nær 45 og tidsforsinkelse nær
   1,0 er bra).
2. Ranger de 10 objektene som bør ses på først, én linje hver: hva det er, hvorfor (høy peak_ms, mange script,
   mye minne, veldig gammelt, mange dubletter, script som går mens eieren er borte), og hva man bør spørre eieren
   om. 0,1 ms eller mer per objekt er verdt å se på; 1 ms eller mer er mye.
3. Pek på grupper: mange kopier av det samme, mange gamle ting på ett sted (bruk x, y).
4. Si tydelig hva tallene ikke kan vise: de er øyeblikksbilder, HUD-en så bare det sensorene nådde (se
   coverage_pct), vedlegg er bare talt per avatar, og spare time er ikke målt.
5. Foreslå aldri å returnere eller slette andres ting uten deres samtykke. Foreslå å snakke med dem.
Svar enkelt og kort, på norsk.
```
