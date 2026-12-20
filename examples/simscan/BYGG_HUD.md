# Slik bygger du Pingle Sim Analyzer i Second Life

Ett steg om gangen. Etter hvert steg står det hva du skal se. Du trenger et sted der du kan bygge (din egen tomt
eller en sandkasse). Hele HUD-en er én boks med fem skript.

Skriptene henter du her (åpne lenken, merk alt med Ctrl+A og kopier med Ctrl+C):

- Skanneren: <https://raw.githubusercontent.com/pingledingle-tech/PinglyMotion/main/examples/simscan/simscan_core.lsl>
- Menyen: <https://raw.githubusercontent.com/pingledingle-tech/PinglyMotion/main/examples/simscan/simscan_ui.lsl>
- Teigene: <https://raw.githubusercontent.com/pingledingle-tech/PinglyMotion/main/examples/simscan/simscan_land.lsl>
- Eksporten: <https://raw.githubusercontent.com/pingledingle-tech/PinglyMotion/main/examples/simscan/simscan_export.lsl>
- Folk-sidene: <https://raw.githubusercontent.com/pingledingle-tech/PinglyMotion/main/examples/simscan/simscan_people.lsl>

## 1. Lag boksen

Høyreklikk på bakken og velg **Build** (Bygg). Klikk på bakken én gang til.

**Du ser:** en trekasse står på bakken, og byggevinduet er åpent.

## 2. Gi den navn og størrelse

I byggevinduet, fanen **General**: skriv `Pingle Sim Analyzer` i **Name**.
Fanen **Object**: sett **Size** til `0.1`, `0.1`, `0.1`.

**Du ser:** en liten kasse.

## 3. Legg inn skanneren

Fanen **Content**: trykk **New Script**. Dobbeltklikk på `New Script`. Slett alt i vinduet (Ctrl+A, Delete),
lim inn skanneren (Ctrl+V) og trykk **Save**. Lukk vinduet. Høyreklikk skriptet i Content, velg **Rename** og
skriv `simscan_core`.

**Du ser:** «Compile successful, saving...» og så «Save complete» nederst i skriptvinduet.

## 4. Legg inn teigene, eksporten og folk-sidene

Gjør det samme med teig-skriptet (nytt navn `simscan_land`), eksport-skriptet (nytt navn `simscan_export`) og
folk-sidene (nytt navn `simscan_people`).

**Du ser:** «Save complete» for hvert av dem. Ingenting i chat ennå.

## 4b. Legg inn menyen

Gjør det samme med menyen: **New Script**, slett alt, lim inn, **Save**, gi nytt navn `simscan_ui`.

**Du ser:** i lokal chat: «Pingle Sim Analyzer 1.2 klar. Trykk på HUD-en for menyen.» Over kassen står det
«Pingle Sim Analyzer / pause, 0 objekter, 0 % dekket». I **Content** ligger nå fem skript.

## 5. Gjør den klar til å gi bort

Fanen **General**, under **Next owner can**: kryss av **Modify**, **Copy** og **Transfer**.

**Du ser:** tre kryss.

## 6. Ta den og ha den på som HUD

Lukk byggevinduet. Høyreklikk kassen og velg **Take** (Ta). Finn `Pingle Sim Analyzer` i Inventory (øverst under
Objects), høyreklikk og velg **Attach To HUD** > **Center**.

**Du ser:** en liten kasse midt på skjermen med teksten over seg. Trenger du den mindre eller et annet sted:
høyreklikk den, **Edit**, og flytt eller krymp den.

## 7. Prøv den

Klikk på HUD-en og trykk **Start**.

**Du ser:** en meny med teksten «[1/17] OVERSIKT». Etter et halvt minutt viser teksten over HUD-en at den skanner og
at tallet på objekter øker.

## 8. Gi den bort

Høyreklikk `Pingle Sim Analyzer` i Inventory og velg **Share**, eller dra den over på profilen til den som skal få
den. Du kan også legge den i en kasse til gratis utdeling.

**Du ser:** «Inventory offered to ...» i chat.

## Dersom noe går galt

- Står det en feil i skriptvinduet i steg 3 eller 4: du fikk ikke med hele teksten. Slett alt og lim inn på nytt.
- Kommer ikke «klar»-linja i steg 4: høyreklikk kassen, **Edit**, fanen **Content**, og sjekk at alle fem skriptene
  ligger der. Velg så **Build** > **Scripts** > **Reset Scripts**.
