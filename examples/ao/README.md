# Pingle AO (pose-HUD)

Den nye pose-HUD-en for Pingle (WP-04). Den er bygget for PinglyMotion og er ikke prøvd i Second Life ennå. Den er bare sjekket i Script Lab (sandkassen i PinglyMotion).

Filen er `pingle_ao.lsl` i denne mappen.

## Slik lager du den

1. Lag en boks i Second Life. Gi den navnet `Pingle AO`.
2. Legg animasjonene i boksens innhold (Contents). De må hete akkurat som posene: `Stand`, `Bundle`, `Kne`, `Kneel up`, `TT Bow`, `Doggie`, `Belly`, `Lay`, `Crawl`, kryp-animasjonen `Crawl walk` og nakkelaget `Neck`. Hver har en `.anim`-fil i denne mappen (last opp i Second Life med akkurat det navnet) og en `.dingle`-fil å åpne i PinglyMotion.
3. Lag et nytt script i boksen, slett alt i det og lim inn hele `pingle_ao.lsl`. Trykk Lagre.
4. Ta boksen på som HUD. Godta spørsmålet om tillatelse.
5. Trykk på HUD-en for menyen. RLV må være på i viewer.

Har HUD-en knapper (egne prims), kan en knapp hete som en pose, eller `Hover`. Da virker knappen uten meny.

## Animasjonene

- `Kne.anim` og `Kne B.anim` er Kne-posen laget i PinglyMotion: du sitter på knærne med rumpa mot hælene og hendene på lårene. `Kne` har knærne sammen, `Kne B` har dem fra hverandre. Last opp den du liker best (Bygg, Last opp, Animasjon), gi den navnet `Kne` og legg den i AO-en. Prioritet 4, går i loop.
- `.dingle`-filene er de samme posene, til å åpne og endre i PinglyMotion.
- Startverdien for hover i Kne er -0.3 cm (regnet ut av PinglyMotion med standardkroppen). Juster med **Hover** og **Save**.
- `Crawl walk.anim` er krypingen, laget i PinglyMotion: på hender og knær, høyre hånd og venstre kne sammen, på stedet (Second Life flytter deg fremover). Last den opp med navnet `Crawl walk` og legg den i AO-en. Prioritet 4, går i loop.
- Alle posene er laget i PinglyMotion og målt der (gulvkontakt, kropp gjennom kropp, balanse): de ligger på gulvet med startverdi hover nær 0 (PinglyMotions `suggest_hover`, standardkroppen). Prioritet 4, går i loop, 0,3 sekunder myk start og slutt. Ingen er prøvd i Second Life. Posene er min tolkning av navnene, så si fra hva som er feil:
  - `Stand`: står rolig med en liten pustebevegelse (2 sekunder).
  - `Bundle`: sitter sammenkrøpet på gulvet med knærne opp og armene rundt dem.
  - `Kneel up`: står på knærne med rett overkropp og hendene på lårene.
  - `TT Bow`: sitter på hælene og bukker dypt med armene fram mot gulvet.
  - `Doggie`: på alle fire med hodet opp og knærne litt fra hverandre.
  - `Crawl`: på alle fire, rett rygg. Samme høyde som `Crawl walk`, så overgangen mellom dem er jevn.
  - `Belly`: ligger på magen med hodet løftet og armene fram.
  - `Lay`: ligger på ryggen med armene langs siden.
- `Neck` er et lag (prioritet 5, bare nakke og hode, 3 sekunder): AO-en spiller det oppå `Doggie`, `Belly` og `Crawl` så hodet ser framover. Det stopper med alle andre poser og med Reset. Listen heter `NECK_POSES` øverst i scriptet. Det gamle `neck_0` kjenner jeg ikke, så dette er nytt.
- Start-hover for hver pose står i `BASE` øverst i scriptet. De gamle håndmålte tallene hørte til andre animasjoner og gjelder ikke her. Juster med **Hover** og **Save**.

## Ground sit

- Gulvposene (Bundle, Kne, Kneel up, TT Bow, Doggie, Belly, Lay) spilles som ground sit: AO-en setter deg på bakken med RLV og posen erstatter «Sitting on Ground».
- Stand og Crawl spilles stående: posen erstatter Standing og Turning.
- Velger du en stående pose etter en gulvpose, reiser AO-en deg opp. Sitter du på noe (en stol, en møbel), gjør den ikke det.
- Står du i en gulvpose og trykker en gå-tast, reiser AO-en deg opp og du kryper (animasjonen `Crawl walk`). Slipper du tasten, setter den deg ned i posen igjen etter et halvt sekund.
- Kryp-hovern er hovern til posen Crawl. Juster den i Crawl-posen med **Hover** og **Save**.
- Har du på deg noe med `restraint`, `cuff`, `shackle`, `rope`, `bind` eller `hogtie` i navnet, setter AO-en deg bare ned. Den spiller ikke sin egen animasjon, setter ingen hover og kryper ikke. Da bestemmer restraints. Listen står øverst i scriptet (`RESTRAINT_WORDS`), og `RESTRAINT_CHECK = FALSE` slår det av.
- Bytt for én pose: velg posen, trykk **Setup**, så **Ground sit** eller **Standing**. Valget lagres i AO-en.

## Antrekk

- Trykk **Setup**, så **Outfit**. Velg antrekket du har på deg. AO-en bruker hovern som er lagret for det antrekket.
- **New outfit**: skriv et navn (høyst 20 tegn, ikke `:` eller `|`). Det nye antrekket blir valgt med en gang.
- **Remove**: fjerner et antrekk og hovern som er lagret for det. `Standard` kan ikke fjernes.
- Høyst 9 antrekk. AO-en kan ikke se hva du har på deg, så du må velge selv. En antrekks-prim som sier fra av seg selv kommer kanskje senere.

## Hover

- Velg en pose. AO-en setter en startverdi for hover.
- Trykk **Hover**. Knappene `-5` til `+5` flytter hovern med en gang (centimeter).
- **Save** lagrer verdien for akkurat denne posen og dette antrekket.
- **Save outfit** flytter alle poser i antrekket like mye.
- **Clear** glemmer verdien du lagret for denne posen.

- Sitter du på noe (en stol, en møbel), sender AO-en ingen hover. Da bestemmer møbelet. Når du reiser deg, setter AO-en hovern for posen igjen (innen ca. 2 sekunder).

Alt lagres i AO-ens linkset data, så det blir med når du tar den av og på.

Scriptet er GPL versjon 2 eller senere, som resten av prosjektet.
