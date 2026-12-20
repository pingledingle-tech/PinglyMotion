Status: Parkert, 1. des. 2026. Lagret sammen med WP-09, som eieren parkerte («Lagre wp  9 til senere med rapporten du har»). Opprinnelig status i notatet: Venter (estimat og mangelliste; WP-09 er ikke godkjent av eieren).

> **Om gjetninger:** Alt som er merket «Gjetning» eller «(gjetning)» nedenfor er anslag, ikke målt: alle tider og antall PR-er. Rekkefølgen A–E er et forslag. Resten er lest i koden på `main` (commit 56c4fc1) 1. des. 2026 og kan ha endret seg siden. Notatet er lagret uendret ellers.

# Estimat WP-09 og hva som mangler for RLV-simulering

Lest direkte: koden på main (commit 56c4fc1, 1. des. 09:54 UTC), docs/LSL_GAP_FUNCTIONS.md, docs/rezless/rlv-checklist.md, examples/sltests/, docs/packages/WP-07 og WP-08, åpne PR-er (ingen) og åpne saker på GitHub.
Gjetning: alle tider og antall PR-er. Merket "(gjetning)" der det gjelder.

## 1. WP-09: størrelse per oppgave

| Oppgave | Størrelse | Hvorfor (lest i koden) |
|---|---|---|
| 1. Rezzet objekt kjører (on_rez, ny nøkkel, REZ_PARAM_STRING, rezzer) | Stor | Objekter kan i dag bare legges til før kjøringen starter (`Sandbox::add`: "Objects can only be added before the run starts"). Rez lagrer bare en nøkkel i `GapState::rezzed`. Det finnes et forbilde: `applyLoads` setter inn nye script midt i en kjøring og flytter de andre plassene. `llGetStartString` gir alltid "" i dag. Taket var 16 objekter da (hevet til 256 objekter og 512 script 8. des. 2026, WP-08 punkt 25), og døde objekter blir liggende i lista og teller med. |
| 2. Objekt-element med innhold i testfil (scripts, linkset_data, perms, creator) | Liten–middels | `InventoryItem` (world.h) har i dag navn, type, nøkkel, notecard-linjer, creator og beskrivelse, men ikke script, Linkset Data eller rettigheter. Lesing av testfila er i control.cpp. Må komme før 1. |
| 3. Inputs take, rez, copy, give | Middels–stor | Ingen av dem finnes (inputtypene i control.cpp er chat, touch, dialog, attach, detach, sit, money osv.). "Take" som beholder script-tilstand kan gjøres ved å la objektet sove i lista. "Copy" som beholder tilstanden krever kopi av en hel tolker, og det finnes ingen slik funksjon i interp.h i dag. Det er det mest risikable stykket. |
| 4. Ekte eierbytte (llTransferOwnership, give + rez, CHANGED_OWNER, neste eiers rettigheter) | Stor, risikabel | Eieren er en fast nøkkel (`OWNER_KEY`, `ownerKey()` brukes rundt 39 steder). Avatarer har ingen inventory i dag: `giveInventory` til eieren svarer bare "given". RLV og `llOwnerSay` går bare til eierens viewer. Tillatelser (animasjon, kontroller) må nullstilles ved eierbytte. |
| 5. llDerezObject til inventory, llDie, DEREZ_DIE | Liten–middels | Finnes delvis: derez logger og fjerner nøkkelen. Blir lett når 1 og 3 finnes. |
| 6. Nye expectations (owner, inventory, linkset_data per rezzet objekt) og logglinjer | Liten–middels | expect.cpp har en fast navneliste; nye nøkler + dokumentasjon. |
| 7. Tester | Følger hver PR | Merk: `tests/test_pinglyscript.py` er bare en liten røyktest (207 linjer). De ekte sandkassetestene ligger i `tests/tst_lsl*.cpp`; en ny `tst_lslrez.cpp` passer bedre. Pluss et scenario i `tests/pinglyscript/`. |
| 8. Spørreskript for Second Life | Liten | Som `tools/firestorm/lsl_questions.lsl`. Må sjekkes med pinglyscript. Eierens kjøring er valgfri. |

Forslag til rekkefølge (gjetning: 5 PR-er, ca. 15–25 timer jobbtid i alt, sterk modell for B–D):
- A: oppgave 2 + expectations `inventory`/`owner` (lite, kan starte først).
- B: oppgave 1 + 5 (rez kjører, derez, die).
- C: oppgave 3 (take, rez, copy). Copy med script-tilstand kan deles ut som egen PR hvis den blir for stor.
- D: oppgave 4 + give (eierbytte, avatar-inventory).
- E: oppgave 8 + akseptansetesten med gulrot og serienummer.

Risiko: plassnumrene til script flyttes når objekter settes inn midt i kjøringen; kopi av tolker-tilstand; eierbytte berører RLV, tillatelser og lyttere; taket på 16 objekter (nå 256) fylles fort med kopier og døde objekter.

## 2. Hva mangler for å simulere RLV-skripting

Det som finnes (lest): RLV-kjernen (port av RLVa-regler) holder restriksjoner per objekt, @clear, @getstatus, @version*, @notify, @getcommand; @getsitid og @getattach svarer fra sandkassens avatar; @setdebug/@setenv lagres. Innebygd relay (ORG core, protokoll 1.100) med auto/deny/ask, !release, ping. `.rlvtest`-scenarier. Merkene er `source-checked` (sammenlignet med RLVa-kilde og wiki) og `simulated`. Ingenting er live-verified.

Mangler (lest i koden):
1. Force-kommandoer blir bare godtatt, ikke utført: rlvstate.cpp svarer "accepted; force commands are not carried out in the sandbox". Det gjelder @sit:<uuid>=force, @unsit=force, @sitground=force, @attach/@detach=force, @remoutfit, @tpto, @adjustheight=force. Derfor kommer ingen sit-, attach- eller changed-eventer etterpå.
2. Restriksjoner stopper ikke inputs: jeg fant ingen sjekk i sandbox.cpp som lar @detach=n stoppe en detach-input, @unsit=n stoppe stand, @sendchat/@redirchat endre chat, eller @touchfar stoppe touch. (Lest med søk; ikke 100 % sikkert at ingen annen vei finnes.)
3. Inventory-spørsmål svarer tomt: @getinv, @getinvworn, @findfolder, @getpath. Det finnes ingen #RLV-mappe, så meny for outfits og mapper i collars kan ikke testes.
4. Faste svar: @getoutfit (fast klesliste), @getgroup "none", @getheightoffset "0" (viktig for hover og @adjustheight i AO-en), @getcam_zoommin "1".
5. Bare eieren har en viewer: en felle eller relay som brukes av en annen avatar kan ikke simuleres. Relay: !handover og !who blir avvist; bare ORG core, ingen andre x-tensions.
6. Animasjoner: llGetAnimation kjenner bare Standing og Sitting (ikke "Sitting on Ground"); lista over animasjoner fra restraints er tom (examples/sltests/README.md).
7. Relogg: ingen input for relogg (alle restriksjoner borte, vedlegg får on_rez og må sende på nytt). (Lest: ingen "relog" i control.cpp.)
8. Ikke sjekket mot ekte viewer: svartid fra viewer, grensen 1023 byte per svar (fra Aurora, ikke bekreftet i SL), og hvilke 25 kommandoer Kokua kjenner (venter på eierens Kokua-test).

## 3. Det vi har glemt (lest)

- To valgfrie tester i Second Life venter på eieren: Kokua-kommandotesten (`examples/sltests/kokua_commands_test.lsl`, ca. 1 minutt) og restraint/ground sit-testen (`restraint_groundsit_test.lsl`, ca. 5 minutter). Pluss Firestorm-kjøringen av `lsl_questions.lsl` (WP-08 del 5b, samme punkt i WP-07).
- F2 og F5 fra Script Lab-testrapporten er bygget slik rapporten foreslo, men ikke sjekket mot Second Life: hvert script har egen llFrand-rekke. (llRegionSayTo mellom primer følger nå Second Life-wikien: hver prim har egen nøkkel, og en melding når bare den primen; WP-08 oppgave 21, 7. des. 2026.) Passer i spørreskriptet til WP-09 del 8.
- Kjente hull i LSL_GAP_FUNCTIONS.md: llGiveAgentInventory og llTransferOwnership bare logget (WP-09 dekker dem); llGetAttachedListFiltered bruker ikke filteret; llMapBeacon, llOpenFloater, llTargetedEmail, llRemoteLoadScript bare logget; skade på script i et annet objekt, respawn etter on_death, objekter som dør ved helse 0, parsell uten skade. 15 funksjoner kjøres ikke med vilje: 12 pathfinding og 3 god-mode.
- Seks åpne saker om sandkassen fra Worker-tool-testing (ingen jobb tatt): unset key mot NULL_KEY; testfil avviser `rlv` og `log_types` selv om SCRIPT_CLI.md sier alt virker; llDetectedPos(0) er null-vektor ved touch (avstandssjekker feiler alltid); en avvist dialog-input gir likevel grønn test; tomt llTextBox-svar avvises; Linux-filen til pinglyscript starter ikke på glibc 2.41. Pluss forslag om en menyknapp-krabber.
- To av disse (touch-posisjon og avvist input som gir grønt) bør gjøres før WP-09, fordi akseptansetesten med stasjoner og knapper ellers kan gi feil grønt.
- WP-09 avhenger av WP-08 (sandkassen og CLI-en); ingen åpne PR-er nå.
