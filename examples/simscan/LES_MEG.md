# Pingle Sim Analyzer 1.0: en gratis HUD som viser hva som gjør en region treg eller rotete

*English: [README.md](README.md). Slik bygger du HUD-en i Second Life: [BYGG_HUD.md](BYGG_HUD.md).*

En HUD for Second Life som ser på objektene i en region, lager enkel statistikk og skriver en kort rapport du kan
lime inn i en KI, som så sier hva du bør rydde først. Gratis å bruke, kopiere, endre og gi bort (MIT-lisens,
[LICENSE.txt](LICENSE.txt); kreditt: Pingle).

**Den bare leser.** Den endrer, returnerer, sletter eller rører aldri noe i regionen. Alt den lærer, lagres inne i
HUD-en selv. Ingenting sendes ut av Second Life.

## Dette får du

- **Runder som dekker regionen.** Hvert 20. sekund ser HUD-en rundt deg. Fly rundt, eller trykk **Tur**: HUD-en
  flytter deg rolig gjennom 25 punkter i regionen og tilbake dit du startet (bare etter at du har sagt ja).
- **Et dekningskart** (8 x 8 ruter på 32 m) og et tall: hvor mye av regionens land impact HUD-en har sett, målt mot
  det teigene oppgir. Du vet alltid hvor komplette tallene er.
- **12 sider** i menyen: Oversikt, Mest scripttid, Flest script, Mest minne, Eldst, Dubletter (samme navn og skaper),
  Eier ikke her (script som går for noen som ikke er i regionen), Avatarer (det folk har på seg, lagt sammen, uten
  navn), Dekning, Region (FPS og tidsforsinkelse, lavest/snitt/høyest, oppetid), Før/etter, Hjelp.
- **Før og etter.** Trykk **Lagre før**, rydd, vent et par runder og se side 11.
- **Rapport til KI.** **Rapport** skriver tallene i lokal chat (bare du ser den): en ferdig instruks til KI-en,
  summer, en linje om regionen og en om avatarene, og én linje per objekt med script eller eldre enn ett år. Kopier
  fra chat-historikken og lim inn i KI-en du vil. [AI_PROMPT.md](AI_PROMPT.md) har en lengre instruks.
- **Lett.** Ett lite steg hvert 5. sekund, en sensorrunde hvert 20. sekund, noen få objekter lest per steg.
- **Norsk eller engelsk** med én knapp.

## Personvern

- Eiere vises som E1, E2 og så videre. Trykk **Navn: av** for å få navn (eller nøkler for eiere som ikke er i
  regionen) bare når du trenger det, og tenk deg om før du deler en slik rapport.
- Avatarer blir bare talt og lagt sammen; ingen navn eller nøkler lagres.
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
- Vedlegg (det folk har på seg) finnes aldri av sensorer; siden Avatarer legger dem sammen per person i stedet.
- Den ser ikke «spare time», «scripts run %» eller fysikktid. Region/Estate > Debug > **Get Top Scripts** (for
  estate-forvaltere) er den komplette lista; denne HUD-en er for alle andre, og for historikk og råd.
- Scripttid er et øyeblikksbilde. HUD-en tar vare på den høyeste verdien den har sett for hvert objekt og den siste.
- HUD-ens minne (Linkset Data, 128 KB) rommer omtrent 900 objekter. Når det er nesten fullt, slutter den å ta
  vare på nye objekter uten script, og siden Dekning sier fra.
- Skriptene er kjørt og sjekket i sandkassen til Pingly LSL/RLV Script Checker, en simulering. Scripttid er 0 der og
  ingen blir flyttet på ordentlig, så ekte tall og turen må prøves i Second Life.

## Innstillinger

Skannerskriptet (`simscan_core.lsl`) starter med noen tall du kan endre: `TICK` (sekunder per steg, 5), `SCAN_EVERY` (steg mellom
sensorrunder, 4), `BATCH` (objekter lest per steg, 8). Lengre pauser gjør HUD-en enda lettere, men tregere.
