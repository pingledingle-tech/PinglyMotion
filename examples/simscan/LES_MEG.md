# Pingle Sim Analyzer 1.2: en gratis HUD som viser hva som gjør en region treg eller rotete

*English: [README.md](README.md). Slik bygger du HUD-en i Second Life: [BYGG_HUD.md](BYGG_HUD.md).*

En HUD for Second Life som ser på objektene i en region, lager enkel statistikk og skriver en kort rapport du kan
lime inn i en KI, som så sier hva du bør rydde først. Gratis å bruke, kopiere, endre og gi bort (MIT-lisens,
[LICENSE.txt](LICENSE.txt); kreditt: Pingle).

**Den bare leser.** Den endrer, returnerer, sletter eller rører aldri noe i regionen. Alt den lærer, lagres inne i
HUD-en selv. Ingenting sendes ut av Second Life.

## Dette får du

- **Runder som dekker regionen.** Hvert 20. sekund ser HUD-en rundt deg. Fly rundt, eller trykk **Tur**: HUD-en
  flytter deg rolig gjennom 25 punkter i regionen og tilbake dit du startet (bare etter at du har sagt ja).
  **Tur, Høyder** besøker de 25 punktene i opptil 8 høyder du skriver (for eksempel `0 500 1500`), så også
  skybokser blir skannet; fly før du starter.
- **Alle teiger.** Land i Second Life er delt i ruter på 4 x 4 m, og den minste teigen er én slik rute (SL-wikien,
  «About Land»). Derfor spør HUD-en alle 64 x 64 rutene og finner hver teig, også små og smale. Den sjekker at
  teigenes areal blir hele regionen (65536 m²), og sier hvor mye som mangler når det ikke gjør det.
- **Et dekningskart** (8 x 8 ruter på 32 m), med hvilke høyder hver rute er skannet i (bånd på 64 m, fra bakken til
  4096 m), og per teig hvor mye av teigens land impact HUD-en har sett. Du vet alltid hvor komplette tallene er, og
  hvor (på bakken, i lufta, på hvilken teig) noe fortsatt ikke er sett.
- **17 sider** i menyen: Oversikt, Mest scripttid, Flest script, Mest minne, Eldst, Dubletter (samme navn og skaper),
  Eier ikke her (script som går for noen som ikke er i regionen), Avatarer (det folk har på seg, lagt sammen, uten
  navn), Dekning, Region (FPS og tidsforsinkelse, lavest/snitt/høyest, oppetid), Før/etter, Teiger (land impact sett
  per teig, minst sett først), Eiere, Vedlegg per avatar, Kjører/stoppet, Fasit, Hjelp.
- **Vedlegg per avatar** (side 14). For hver avatar i regionen: hvor mange ting den har på seg, scriptene i dem
  (kjørende av alle), kjørende script i HUD-ene og scripttiden, som A1, A2 ... med flest kjørende først. Bare tall:
  ingen navn eller nøkler lagres, og rekkefølgen endres ved hver måling.
- **Eier-modus** (side 13). Når du har teigeierens rettigheter (du eier teigen, eller du er estate-eier eller
  -forvalter), spør HUD-en Second Life om land impact for hver eier på hver teig, også der du aldri har vært
  (`llGetParcelPrimOwners`, 2 sekunder per teig). Siden viser eierne med mest land impact (som en kort hash, eller
  navn med **Navn: på**) og hvor mange teiger som svarte. Uten rettighetene svarer Second Life ingenting, og siden sier
  det.
- **Kjører og stoppet** (side 15). Kjørende og stoppede script i det HUD-en har sett, modellene (samme navn og skaper)
  med flest stoppede script, og script som kjører på avatarer, til å sammenligne med **Active Scripts** i vieweren.
- **Fasit-guide** (side 16, og hele guiden med **Vis i chat**): hvilket tall i vieweren som er hvilket (Active
  Scripts, Script Info og Region Memory, Top Scripts, regionens prims), og test B, fem minutter for regioneieren,
  som viser om stoppede script teller når regionen sier nei til å rezze.
- **Før og etter.** Trykk **Lagre før**, rydd, vent et par runder og se side 11.
- **Rapport til KI.** **Rapport, KI-rapport** skriver tallene i lokal chat (bare du ser den): en ferdig instruks til KI-en,
  summer, en linje om regionen og en om avatarene, og én linje per objekt med script eller eldre enn ett år. Kopier
  fra chat-historikken og lim inn i KI-en du vil. [AI_PROMPT.md](AI_PROMPT.md) har en lengre instruks.
- **Eksport for store regioner.** **Rapport, Eksport** skriver hvert lagret objekt, hver teig og hver dekningsrute,
  det avatarene har på seg og eier-modusen som `SLM|S…`-linjer i lokal chat ([FORMAT.md](../../tools/slmeasure/FORMAT.md), «Sim analyser lines»). Ha
  chatloggen på. Når HUD-ens minne er nesten fullt, eksporterer den selv og lager plass, så en stor region kan måles i
  én økt; sidene teller fortsatt med det som er eksportert. Hver objektrad har objektets nøkkel, så
  [`slmformat.py`](../../tools/slmeasure/slmformat.py) (`parse_scan`) slår sammen flere eksporter uten doble rader,
  også når samme eksport er lagret to ganger.
- **Lett.** Ett lite steg hvert 5. sekund, en sensorrunde hvert 20. sekund, noen få objekter lest per steg.
- **Norsk eller engelsk** med én knapp.

## Personvern

- I eksporten er eiere og skapere en kort hash (8 tegn) laget av et tilfeldig salt som ligger i din HUD og eierens
  nøkkel: samme eier får samme hash i alle eksporter fra din HUD, og hashen er aldri et navn eller en nøkkel. En ny
  eier av HUD-en får nytt salt.
- Eiere vises som E1, E2 og så videre. Trykk **Navn: av** for å få navn (eller nøkler for eiere som ikke er i
  regionen) bare når du trenger det, og tenk deg om før du deler en slik rapport.
- Avatarer blir bare talt, lagt sammen og nummerert A1, A2 ... etter kjørende script for én måling; ingen navn eller
  nøkler lagres.
- Eier-modus lagrer hver eiers nøkkel inne i HUD-en bare for å vise navn når du slår **Navn** på; eksporten har bare
  hashen.
- Regionens navn står ikke i rapporten.
- **Nullstill** sletter alt HUD-en har lagret (bare i HUD-en).

## Bruk den bare der du har lov

På en region du ikke eier eller styrer: spør regioneieren eller estate først, og del det du finner bare med dem.
HUD-en leser bare det et hvilket som helst script kan lese, men en liste over andres ting skal likevel behandles
med omtanke.

## Det den ikke kan se (ærlige grenser)

- Second Life har ingen scriptfunksjon som lister alle objekter i en region. HUD-en finner objekter med sensorer:
  96 m rundt deg og høyst de 32 nærmeste per skann. En rute tegnet som ▣ hadde et fullt skann: det kan finnes mer
  der. Gå nærmere og skann igjen. Svært høye skybokser ses bare når du er der oppe selv.
- Vedlegg (det folk har på seg) finnes aldri av sensorer; sidene Avatarer og Vedlegg per avatar leser dem per person
  i stedet (`llGetAttachedList` og avatarens egen script-telling, så HUD-er er resten; at avatarens telling har med
  HUD-ene er tolket fra SL-wikien, ikke målt i Second Life ennå).
- Eier-modus krever teigeierens rettigheter; hvem som får svar er hentet fra SL-wikien og må prøves i Second Life.
  HUD-en vet aldri om en teig uten objekter ville svart, så den telles som lest.
- Om stoppede script teller mot regionens grense for å rezze, står ingen steder (test B i guiden finner det ut).
  HUD-en viser kjørende og stoppet hver for seg og gjetter ikke.
- Den ser ikke «spare time», «scripts run %» eller fysikktid. Region/Estate > Debug > **Get Top Scripts** (for
  estate-forvaltere) er den komplette lista; denne HUD-en er for alle andre, og for historikk og råd.
- Scripttid er et øyeblikksbilde. HUD-en tar vare på den høyeste verdien den har sett for hvert objekt og den siste.
- HUD-ens minne (Linkset Data, 128 KB) rommer omtrent 900 objekter. Når det er nesten fullt, skriver eksport-skriptet
  de lagrede objektene til chat og tar dem ut av HUD-en (det beholder et merke på 8 tegn per objekt, så de ikke leses
  igjen). Topplistene viser da bare det som er lest siden; summene og teigsiden teller fortsatt alt.
- Teigenes plass vises ved siden av `region_max_prims` og regionens object bonus. Linden Lab sier at en teigs plass er
  regionens land impact ganger teigens andel av arealet, ganger bonusen; at `region_max_prims` alltid er den land
  impacten er ikke vist, så HUD-en viser begge tallene og kaller dem ikke like.
- En tur i høyder trenger en avatar som flyr; om avataren fortsatt flyr etter hver teleport er ikke sjekket i Second
  Life ennå. Punkter HUD-en ikke nådde, telles som hoppet over.
- Skriptene er kjørt og sjekket i sandkassen til Pingly LSL/RLV Script Checker, en simulering. Scripttid er 0 der og
  ingen blir flyttet på ordentlig, så ekte tall og turen må prøves i Second Life.

## Innstillinger

Skannerskriptet (`simscan_core.lsl`) starter med noen tall du kan endre: `TICK` (sekunder per steg, 5), `SCAN_EVERY` (steg mellom
sensorrunder, 4), `BATCH` (objekter lest per steg, 8). Lengre pauser gjør HUD-en enda lettere, men tregere.
