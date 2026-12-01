# Test av restraints og ground sit i Second Life

Dette er et lite testscript, ikke den ekte pose-HUD-en din. Det endrer ingenting i HUD-en din. Det svarer selv på fire spørsmål som fortsatt er åpne for ground sit og restraints (WP-04). Svarene kommer i lokal chat (bare du ser dem). Hele testen tar ca. 5 minutter.

Filen er `restraint_groundsit_test.lsl` i denne mappen. Scriptet skriver på engelsk. Under står hva ordene betyr.

## Før du starter

- RLV må være på i viewer. Hover-testen trenger RLVa (Firestorm med RLVa).
- Ha restraints klare, for eksempel Real Restraint, men ikke ta dem på ennå.

## Slik gjør du (ca. 5 minutter)

1. I Second Life: lag en boks på bakken (Bygg, Ny boks). Gi den navnet `Restraint-test`.
2. Åpne boksen, åpne fanen Innhold (Contents), og lag et nytt script. Slett alt som står i det, og lim inn hele `restraint_groundsit_test.lsl`. Trykk Lagre. Du skal se «Restraint and ground sit test ready» i lokal chat.
3. Ta boksen i inventory og ta den på som HUD (Høyreklikk, Ta på, eller velg et HUD-punkt). Den vises som en liten firkant på skjermen. Trykk på den for å få menyen.
4. Stå stille, uten restraints. Trykk **Baseline**. Det husker hvilke vanlige animasjoner du har.
5. Ta på restraints. Trykk **Status**. Du ser animasjoner, hva du har på deg og hvilke låser som er satt.
6. Trykk **Watch**. De neste 3 minuttene skriver scriptet hver gang en animasjon starter eller slutter, når tilstanden din endrer seg og når hovern endrer seg. Bruk restraints som vanlig: bli bundet, gå, knel.
7. Trykk **Sit ground**. Se om du sitter på bakken. Prøv så å reise deg selv. Du får vite hvor lenge det tok.
8. Trykk **Stand up** mens du sitter på bakken. Det prøver å reise deg med kommando.
9. Trykk **Hover test**. Hovern din endres noen sekunder og settes tilbake. Ikke trykk på pose-HUD-en din mens den kjører.
10. Kopier alle linjer som starter med `RESULTAT` fra lokal chat og lim dem inn i jobb-chatten.

Trykk **Stop** når som helst for å avslutte. Trykk **Help** for en kort huskeliste i chat.

## Hva svarene betyr

| Spørsmål | Hva du ser i chat |
|---|---|
| 1. Hvilke animasjoner spiller, og ser vi en fremmed? | `RESULTAT watch` og `RESULTAT foreign animations`. **NY** betyr at animasjonen ikke var med da du tok Baseline. Gange og vanlig animasjon kan også bli NY. |
| 2. Virker ground sit når du er låst? | `RESULTAT ground sit: YES` (ja), `PARTLY` (delvis) eller `NO` (nei). Dessuten `RESULTAT a sit lock is set` hvis en sit-lås finnes. |
| 3. Kommer du deg opp når du er bundet? | `RESULTAT leaving ground sit: YES` med antall sekunder, eller `NO` etter 30 sekunder. `RESULTAT @unsit=force` viser om kommandoen reiste deg. |
| 4. Overskriver restraints hovern? | `HOVER CHANGED: før -> etter` under Watch, og `RESULTAT hover overwritten: YES` eller `NO` i Hover test. |

Hver animasjon vises med de 8 første tegnene av nøkkelen (UUID). Samme animasjon har alltid samme tegn, så du kan se om den kommer tilbake.

## Hva scriptet ikke kan

- Det ser ikke prioriteten til en animasjon og ikke hvilket objekt som spiller den. Det går ikke i LSL. Firestorm Animation Explorer viser det.
- Det vet ikke sikkert at en NY animasjon kommer fra en restraint. Navnene på det du har på deg hjelper (`looks like a restraint` er bare en gjetning fra navnet).

## Hva Script Lab kunne teste

Scriptet er kjørt i PinglyMotions Script Lab (en sandkasse, ikke Second Life): det kompilerer, kjører, viser menyen, svarer på RLV-spørsmål og går gjennom hele hover-testen med riktig tekst. Sandkassen har ingen ekte avatar, så den kan ikke teste:

- at `@sitground=force` faktisk setter deg på bakken (sandkassen svarer «Standing»),
- ordet «Sitting on Ground» fra `llGetAnimation` (sandkassen kjenner bare «Standing» og «Sitting»),
- animasjoner fra restraints (listen er tom),
- hover: `@getheightoffset` svarer alltid 0 i sandkassen.

Derfor må du kjøre den i Second Life. Svarene dine er det som mangler.

Scriptet er skrevet for PinglyMotion og er GPL versjon 2 eller senere, som resten av prosjektet.

# Test av kommandoer i Kokua (WP-08)

Mål: finne ut hvilke av 25 RLV-kommandoer Kokua virkelig kjenner. Scriptet `kokua_commands_test.lsl` spør viewer om fem spørsmål og skriver `RESULTAT`-linjer i lokal chat. Tar 1 minutt.

1. Lag en boks, lag et nytt script i den og lim inn hele `kokua_commands_test.lsl`. Lagre.
2. Ta boksen på som HUD (eller la den ligge) og trykk på den.
3. Kopier alle `RESULTAT`-linjer til jobb-chatten. «No answer» betyr at viewer ikke kjenner kommandoen.
