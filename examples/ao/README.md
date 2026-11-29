# Pingle AO (pose-HUD)

Den nye pose-HUD-en for Pingle (WP-04). Den er bygget for PinglyMotion og er ikke prøvd i Second Life ennå. Den er bare sjekket i Script Lab (sandkassen i PinglyMotion).

Filen er `pingle_ao.lsl` i denne mappen.

## Slik lager du den

1. Lag en boks i Second Life. Gi den navnet `Pingle AO`.
2. Legg animasjonene i boksens innhold (Contents). De må hete akkurat som posene: `Stand`, `Bundle`, `Kne`, `Kneel up`, `TT Bow`, `Doggie`, `Belly`, `Lay`, `Crawl`.
3. Lag et nytt script i boksen, slett alt i det og lim inn hele `pingle_ao.lsl`. Trykk Lagre.
4. Ta boksen på som HUD. Godta spørsmålet om tillatelse.
5. Trykk på HUD-en for menyen. RLV må være på i viewer.

Har HUD-en knapper (egne prims), kan en knapp hete som en pose, eller `Hover`. Da virker knappen uten meny.

## Hover

- Velg en pose. AO-en setter en startverdi for hover.
- Trykk **Hover**. Knappene `-5` til `+5` flytter hovern med en gang (centimeter).
- **Save** lagrer verdien for akkurat denne posen og dette antrekket.
- **Save outfit** flytter alle poser i antrekket like mye.
- **Clear** glemmer verdien du lagret for denne posen.

Alt lagres i AO-ens linkset data, så det blir med når du tar den av og på.

Scriptet er GPL versjon 2 eller senere, som resten av prosjektet.
