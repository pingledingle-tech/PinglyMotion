// Pingle Sim Analyzer 1.2 - avatars, owners, running/stopped and the guide (simscan_people.lsl)
// Free to use, copy, change and give away. Credit: Pingle. Licence: see LICENSE.txt.
//
// Reads only. Makes four pages of the menu (the menu script has no room left for them) and answers "guide":
//   att    what each avatar in the region wears: llGetAttachedList gives the worn objects of an avatar in the same
//          region, never its HUDs (SL wiki, llGetAttachedList). Numbers only, as A1, A2 ... with the most running
//          scripts first: no name or key of anyone is kept.
//   own    owner mode: llGetParcelPrimOwners on every parcel simscan_land.lsl found gives the land impact of each
//          owner's objects there, also where the HUD has never been. Second Life answers only to someone with the
//          parcel owner's rights (the owner, the estate owner or a manager, or the group with the right): to anyone
//          else the answer is an empty list. Each call waits 2 seconds (SL wiki, llGetParcelPrimOwners).
//   run    running against stopped scripts, and the models with the most stopped scripts
//   guide  where the true numbers are in the viewer, and the test that shows whether stopped scripts count
//
// Linkset data written (all inside this HUD):
//   va        avatars: unix|count|rows|worn|running|hud_running (the last three for every avatar); a row is worn,scripts,running,hud_scripts,hud_running,time_us,mem_kb,max_one
//             (rows joined by ";", most running first, at most 40); vme = the wearer's own row number (1 = first)
//   w:<n>     owners on parcel n (the n of L:<n>): hash:li,hash:li ...
//   W:<hash>  that owner's land impact on all parcels read: li|parcels
//   h:<hash>  that owner's key, only to show names when the menu's Names is on (never exported)
//   own       the owner pass: parcels|read|denied|owners|li|unix
//   s:<id>    for a moment while the running/stopped page is made: stopped|copies|name per model
//   pg:att, pg:own, pg:run, pg:guide   the pages, asked for with "attpage", "ownpage", "runpage", "guidepage"

integer CMD = 7100;        // link message from the menu or the scanner
integer STATUS = 7101;     // link message to the menu script
integer ROWS = 40;         // avatars kept in va
integer SHOW = 6;          // rows on a page
integer AGE = 300;         // seconds before the owner pass is made again when its page is opened

integer gLast;             // unix time of the last avatar reading
list    gParcels;          // the owner pass: the L:<n> keys still to ask
integer gTotal;            // parcels in this pass
integer gRead;
integer gDenied;
integer gWant;             // TRUE: start the owner pass when simscan_land.lsl has read the parcels
vector  gCorner;           // the region of the owner pass
integer gLi;               // land impact of every owner on the parcels read in this pass

string t(string no, string en) { if ((integer)llLinksetDataRead("cfg:lang")) return en; return no; }

// the same short owner hash as simscan_land.lsl and simscan_export.lsl
string hash(key k)
{
    if (k == NULL_KEY) return "-";
    string salt = llLinksetDataRead("cfg:salt");
    if (salt == "")
    {
        salt = llSHA256String((string)llGenerateKey() + (string)llFrand(1.0e9) + (string)llGetUnixTime());
        llLinksetDataWrite("cfg:salt", salt);
    }
    return llGetSubString(llSHA256String(salt + (string)k), 0, 7);
}

string ms(integer us)
{
    string s = (string)(us / 1000) + ".";
    string f = (string)(1000 + us % 1000);
    return s + llGetSubString(f, 1, 3);
}

// one decimal of a share: part of all, in per cent
string pct(integer part, integer all)
{
    if (all <= 0) return "0";
    integer p = part * 1000 / all;
    return (string)(p / 10) + "." + (string)(p % 10);
}

pageDone(string name, string text)
{
    llLinksetDataWrite("pg:" + name, text);
    llMessageLinked(LINK_SET, STATUS, name + "page", NULL_KEY);
}

// ---- V5: what every avatar wears, numbers only ----

avatars()
{
    list a = llGetAgentList(AGENT_LIST_REGION, []);
    integer n = llGetListLength(a);
    list rows;                  // [running worn + hud, row text, 1 when it is the wearer], at most ROWS, most first
    integer seen;
    integer allWorn;
    integer allRunning;
    integer allHud;
    integer i;
    for (i = 0; i < n; ++i)
    {
        key k = llList2Key(a, i);
        list w = llGetAttachedList(k);
        if (llList2String(w, 0) != "NOT FOUND")
        {
            integer worn = llGetListLength(w);
            integer scripts;
            integer running;
            integer one;
            integer j;
            for (j = 0; j < worn; ++j)
            {
                list d = llGetObjectDetails(llList2Key(w, j), [OBJECT_TOTAL_SCRIPT_COUNT, OBJECT_RUNNING_SCRIPT_COUNT]);
                scripts += llList2Integer(d, 0);
                running += llList2Integer(d, 1);
                if (llList2Integer(d, 0) > one) one = llList2Integer(d, 0);
            }
            // the avatar itself counts every script it wears, HUDs too: the rest are in its HUDs
            list v = llGetObjectDetails(k, [OBJECT_TOTAL_SCRIPT_COUNT, OBJECT_RUNNING_SCRIPT_COUNT,
                OBJECT_SCRIPT_TIME, OBJECT_SCRIPT_MEMORY]);
            integer hudScripts = llList2Integer(v, 0) - scripts;
            integer hudRunning = llList2Integer(v, 1) - running;
            if (hudScripts < 0) hudScripts = 0;
            if (hudRunning < 0) hudRunning = 0;
            ++seen;
            allWorn += worn;
            allRunning += running;
            allHud += hudRunning;
            // kept in order while reading, so a full region (100 avatars and more) never needs a copy of every row
            integer at;
            while (at < llGetListLength(rows) && llList2Integer(rows, at) >= running + hudRunning) at += 3;
            if (at < ROWS * 3)
            {
                rows = llListInsertList(rows, [running + hudRunning, llDumpList2String([worn, scripts, running,
                    hudScripts, hudRunning, (integer)(llList2Float(v, 2) * 1000000.0), llList2Integer(v, 3) / 1024, one],
                    ","), k == llGetOwner()], at);
                if (llGetListLength(rows) > ROWS * 3) rows = llList2List(rows, 0, ROWS * 3 - 1);
            }
        }
    }
    list out;
    integer me;
    for (i = 0; i < llGetListLength(rows); i += 3)
    {
        out += [llList2String(rows, i + 1)];
        if (llList2Integer(rows, i + 2)) me = i / 3 + 1;
    }
    gLast = llGetUnixTime();
    llLinksetDataWrite("va", (string)gLast + "|" + (string)seen + "|" + llDumpList2String(out, ";")
        + "|" + (string)allWorn + "|" + (string)allRunning + "|" + (string)allHud);
    llLinksetDataWrite("vme", (string)me);
}

attPage()
{
    avatars();
    list va = llParseStringKeepNulls(llLinksetDataRead("va"), ["|"], []);
    list rows = llParseString2List(llList2String(va, 2), [";"], []);
    integer me = (integer)llLinksetDataRead("vme");
    string top;
    integer i;
    for (i = 0; i < llGetListLength(rows) && i < SHOW; ++i)
    {
        list r = llParseStringKeepNulls(llList2String(rows, i), [","], []);
        top += "\nA" + (string)(i + 1) + " " + llList2String(r, 0) + t(" vedl, ", " worn, ")
            + llList2String(r, 2) + "/" + llList2String(r, 1) + " script, HUD " + llList2String(r, 4) + ", "
            + ms(llList2Integer(r, 5)) + " ms";
        if (i + 1 == me) top += t(" (deg)", " (you)");
    }
    pageDone("att", t("VEDLEGG PER AVATAR (flest kjørende først)\n", "WORN PER AVATAR (most running first)\n")
        + t("Avatarer ", "Avatars ") + llList2String(va, 1) + t(", vedlegg ", ", worn ") + llList2String(va, 3) + "\n"
        + t("Kjører: ", "Running: ") + llList2String(va, 4) + t(" i vedlegg, ", " worn, ") + llList2String(va, 5)
        + t(" i HUD-er", " in HUDs")
        + top + "\n" + t("(bare tall, ingen navn)", "(numbers only, no names)"));
}

// ---- V7: owner mode ----

ownBegin()
{
    gWant = FALSE;
    gParcels = llLinksetDataFindKeys("^L:", 0, 0);
    gTotal = llGetListLength(gParcels);
    gRead = 0;
    gDenied = 0;
    gLi = 0;
    gCorner = llGetRegionCorner();
    llLinksetDataDeleteFound("^w:", "");
    llLinksetDataDeleteFound("^W:", "");
    llLinksetDataDelete("own");
    if (gParcels == []) { ownDone(); return; }
    llSetTimerEvent(0.5);
    ownPage();
}

// one parcel per tick: Second Life waits 2 seconds in every llGetParcelPrimOwners
ownStep()
{
    // Clear (the parcels are gone) or a new region (other parcels) ends the pass; checked here as well as in the
    // events, because a pass keeps this script busy and those events may wait behind it
    if (llLinksetDataRead("land") == "" || llGetRegionCorner() != gCorner)
    {
        ownStop();
        return;
    }
    string id = llList2String(gParcels, 0);
    gParcels = llDeleteSubList(gParcels, 0, 0);
    list p = llParseStringKeepNulls(llLinksetDataRead(id), ["|"], []);
    if (llGetListLength(p) >= 5)
    {
        list o = llGetParcelPrimOwners(<llList2Float(p, 0), llList2Float(p, 1), 0>);
        if (o == [] && llList2Integer(p, 3) > 0) ++gDenied;      // objects there but no answer: no rights
        else
        {
            ++gRead;
            list w;
            integer i;
            for (i = 0; i < llGetListLength(o); i += 2)
            {
                string h = hash(llList2Key(o, i));
                integer li = llList2Integer(o, i + 1);
                // every owner's sum over the parcels lives in the linkset data, so many owners never fill the script
                list now = llParseStringKeepNulls(llLinksetDataRead("W:" + h), ["|"], []);
                llLinksetDataWrite("W:" + h, (string)(llList2Integer(now, 0) + li) + "|" + (string)(llList2Integer(now, 1) + 1));
                llLinksetDataWrite("h:" + h, llList2String(o, i));
                w += [h + ":" + (string)li];
                gLi += li;
            }
            if (w != []) llLinksetDataWrite("w:" + llGetSubString(id, 2, -1), llDumpList2String(w, ","));
        }
    }
    if (gParcels == []) ownDone();
}

ownStop()
{
    gParcels = [];
    gWant = FALSE;
    llSetTimerEvent(60.0);
}

ownDone()
{
    llSetTimerEvent(60.0);
    llLinksetDataWrite("own", llDumpList2String([gTotal, gRead, gDenied, llLinksetDataCountFound("^W:"), gLi,
        llGetUnixTime()], "|"));
    ownPage();
}

ownPage()
{
    string out = t("EIERE (eier-modus, LI per eier)\n", "OWNERS (owner mode, LI per owner)\n");
    if (gParcels != [])
    {
        pageDone("own", out + t("Leser teig ", "Reading parcel ") + (string)(gRead + gDenied + 1) + t(" av ", " of ")
            + (string)gTotal + t(" (2 s hver) ...", " (2 s each) ..."));
        return;
    }
    if (gWant)
    {
        pageDone("own", out + t("Leser teigene først ...", "Reading the parcels first ..."));
        return;
    }
    list own = llParseStringKeepNulls(llLinksetDataRead("own"), ["|"], []);
    out += t("Teiger lest ", "Parcels read ") + llList2String(own, 1) + "/" + llList2String(own, 0)
        + t(", uten rett ", ", no rights ") + llList2String(own, 2) + "\n";
    if (llList2Integer(own, 1) == 0)
    {
        pageDone("own", out + t("Ingen svar: bare teigens eier, estate-eier eller -forvalter får svar. Bruk Start og Tur.",
            "No answer: only the parcel's owner, the estate owner or a manager gets one. Use Start and Tour."));
        return;
    }
    out += t("Eiere ", "Owners ") + llList2String(own, 3) + ", LI " + llList2String(own, 4);
    // the owners with the most land impact: [li, hash, parcels], at most SHOW
    list top;
    integer start;
    integer i;
    list ks = llLinksetDataFindKeys("^W:", 0, 40);
    while (llGetListLength(ks))
    {
        for (i = 0; i < llGetListLength(ks); ++i)
        {
            list v = llParseStringKeepNulls(llLinksetDataRead(llList2String(ks, i)), ["|"], []);
            integer li = llList2Integer(v, 0);
            integer at;
            while (at < llGetListLength(top) && llList2Integer(top, at) >= li) at += 3;
            if (at < SHOW * 3)
            {
                top = llListInsertList(top, [li, llGetSubString(llList2String(ks, i), 2, -1), llList2Integer(v, 1)], at);
                if (llGetListLength(top) > SHOW * 3) top = llList2List(top, 0, SHOW * 3 - 1);
            }
        }
        start += llGetListLength(ks);
        ks = llLinksetDataFindKeys("^W:", start, 40);
    }
    integer names = (integer)llLinksetDataRead("cfg:names");
    string mine = hash(llGetOwner());
    for (i = 0; i < llGetListLength(top); i += 3)
    {
        string h = llList2String(top, i + 1);
        string shown = h;
        if (names)
        {
            string name = llKey2Name((key)llLinksetDataRead("h:" + h));
            if (name != "") shown = name;
        }
        out += "\n" + (string)(i / 3 + 1) + ". " + shown + " " + llList2String(top, i) + " LI, " + llList2String(top, i + 2);
        if (llList2Integer(top, i + 2) == 1) out += t(" teig", " parcel");
        else out += t(" teiger", " parcels");
        if (h == mine) out += t(" (deg)", " (you)");
    }
    pageDone("own", out);
}

ownAsk()
{
    if (gParcels != [] || gWant) { ownPage(); return; }
    list own = llParseStringKeepNulls(llLinksetDataRead("own"), ["|"], []);
    if (llGetListLength(own) >= 6 && llGetUnixTime() - llList2Integer(own, 5) < AGE) { ownPage(); return; }
    if (llLinksetDataRead("land") == "")
    {
        gWant = TRUE;
        llMessageLinked(LINK_SET, CMD, "land", NULL_KEY);     // simscan_land.lsl answers "land" when it is done
        ownPage();
        return;
    }
    ownBegin();
}

// ---- V8: running and stopped scripts ----

runPage()
{
    // objects already exported and taken out of the HUD count in the totals (xt), not per model
    list x = llParseStringKeepNulls(llLinksetDataRead("xt"), ["|"], []);
    integer scripts = llList2Integer(x, 2);
    integer running = llList2Integer(x, 3);
    // stopped scripts per model (same name and creator, the d: id of simscan_core.lsl) are added up in s:<id>,
    // in the linkset data, so a region full of stopped scripts never fills this script
    llLinksetDataDeleteFound("^s:", "");
    integer start;
    integer i;
    list ks = llLinksetDataFindKeys("^o:", 0, 40);
    while (llGetListLength(ks))
    {
        for (i = 0; i < llGetListLength(ks); ++i)
        {
            list o = llParseStringKeepNulls(llLinksetDataRead(llList2String(ks, i)), ["|"], []);
            integer s = llList2Integer(o, 6);
            integer r = llList2Integer(o, 7);
            scripts += s;
            running += r;
            if (s > r)
            {
                string id = "s:" + llList2String(o, 17);
                list m = llParseStringKeepNulls(llLinksetDataRead(id), ["|"], []);
                llLinksetDataWrite(id, (string)(llList2Integer(m, 0) + s - r) + "|" + (string)(llList2Integer(m, 1) + 1)
                    + "|" + llList2String(o, 0));
            }
        }
        start += llGetListLength(ks);
        ks = llLinksetDataFindKeys("^o:", start, 40);
    }
    list top;                  // [stopped, copies, name], at most 5, most first
    ks = llLinksetDataFindKeys("^s:", 0, 0);
    for (i = 0; i < llGetListLength(ks); ++i)
    {
        list m = llParseStringKeepNulls(llLinksetDataRead(llList2String(ks, i)), ["|"], []);
        integer at;
        while (at < llGetListLength(top) && llList2Integer(top, at) >= llList2Integer(m, 0)) at += 3;
        if (at < 15)
        {
            top = llListInsertList(top, [llList2Integer(m, 0), llList2Integer(m, 1), llList2String(m, 2)], at);
            if (llGetListLength(top) > 15) top = llList2List(top, 0, 14);
        }
    }
    llLinksetDataDeleteFound("^s:", "");
    integer stopped = scripts - running;
    string out = t("KJØRER / STOPPET\n", "RUNNING / STOPPED\n") + t("Kjører ", "Running ") + (string)running
        + t(", stoppet ", ", stopped ") + (string)stopped + t(" av ", " of ") + (string)scripts + " (" + pct(stopped, scripts) + " %)\n";
    list av = llParseStringKeepNulls(llLinksetDataRead("av"), ["|"], []);
    if (llGetListLength(av) >= 2) out += t("Pluss på avatarer: ", "Plus on avatars: ") + llList2String(av, 1)
        + t(" kjører\n", " running\n");
    out += t("Stoppet per modell:", "Stopped per model:");
    if (top == []) out += t(" ingen", " none");
    for (i = 0; i < llGetListLength(top); i += 3)
    {
        out += "\n" + (string)(i / 3 + 1) + ". " + llList2String(top, i) + t(" i ", " in ") + llList2String(top, i + 1);
        if (llList2Integer(top, i + 1) == 1) out += t(" kopi  ", " copy  ");
        else out += t(" kopier  ", " copies  ");
        out += llList2String(top, i + 2);
    }
    pageDone("run", out + t("\nActive Scripts teller bare kjørende. Om stoppede teller når regionen nekter å rezze, er ukjent: se Fasit-siden.",
        "\nActive Scripts counts running ones only. Whether stopped ones count when the region refuses a rez is unknown: see the Guide page."));
}

// ---- V9: the guide to the true numbers ----

guidePage()
{
    pageDone("guide", t("FASIT-GUIDE\nHUD-en gir et minimum. Fasit står i vieweren:\n- Active Scripts (Ctrl+Shift+1): kjørende, også vedlegg\n- Script Info, Region Memory (estate)\n- Top Scripts (Region/Estate, Debug)\n- Test B: teller stoppede script?\nTrykk «Vis i chat» for hele guiden.",
        "TRUE-NUMBERS GUIDE\nThe HUD gives a minimum. The true numbers are in the viewer:\n- Active Scripts (Ctrl+Shift+1): running, attachments too\n- Script Info, Region Memory (estate)\n- Top Scripts (Region/Estate, Debug)\n- Test B: do stopped scripts count?\nPress \"Show in chat\" for the whole guide."));
}

say(string s)
{
    llOwnerSay(s);
    llSleep(0.2);
}

guide()
{
    say(t("FASIT-GUIDE 1/3: hvilket tall er hvilket\n"
        + "- Statistikk (Ctrl+Shift+1), Simulator: «Active Scripts» er script som KJØRER i regionen nå, også i vedlegg og HUD-er på avatarene. Stoppede script er ikke med (Linden: Statistics Bar Guide).\n"
        + "- HUD-en ser bare objekter innen 96 m av deg, 32 per skann, og regner ikke himmelen før du tar Tur i høyder. Tallene er et minimum, ikke fasit.\n"
        + "- Minne fra Mono-script er taket (64 KB hver), ikke det de bruker (SL wiki, OBJECT_SCRIPT_MEMORY).",
        "TRUE-NUMBERS GUIDE 1/3: which number is which\n"
        + "- Statistics (Ctrl+Shift+1), Simulator: \"Active Scripts\" is the scripts RUNNING in the region now, also in attachments and HUDs of avatars. Stopped scripts are not in it (Linden: Statistics Bar Guide).\n"
        + "- The HUD sees only objects within 96 m of you, 32 per scan, and not the sky before a Tour at heights. Its numbers are a minimum, not the truth.\n"
        + "- Memory of Mono scripts is the limit (64 KB each), not what they use (SL wiki, OBJECT_SCRIPT_MEMORY)."));
    say(t("FASIT-GUIDE 2/3: fasit i vieweren\n"
        + "- About Land (Teig-detaljer) > General > Script Info: minne per objekt med eier og teig. Estate-eier eller -forvalter kan velge Region Memory og se hele regionen. Antall script i et Mono-objekt er omtrent KB / 64.\n"
        + "- Region/Estate > Debug > Top Scripts: script-TID per objekt (snitt av 30 min), ikke antall.\n"
        + "- Region/Estate > Region: prims brukt og maks for hele regionen. Sammenlign med Teiger-siden her.",
        "TRUE-NUMBERS GUIDE 2/3: the truth in the viewer\n"
        + "- About Land (Parcel Details) > General > Script Info: memory per object with owner and parcel. An estate owner or manager can pick Region Memory and see the whole region. The number of scripts in a Mono object is about KB / 64.\n"
        + "- Region/Estate > Debug > Top Scripts: script TIME per object (30 minute average), not a count.\n"
        + "- Region/Estate > Region: prims used and the most for the whole region. Compare with the Parcels page here."));
    say(t("FASIT-GUIDE 3/3: teller stoppede script? (test B, 5 min, for regioneier)\n"
        + "Ingen kilde sier om grensen for å rezze teller stoppede script. Når «too many scripts» kommer:\n"
        + "1. Les Active Scripts.\n2. Velg ett av DINE EGNE objekter med mange script. Build > Scripts > Set Scripts to Not Running in Selection.\n"
        + "3. Prøv å rezze igjen. Går det nå, teller grensen bare kjørende script.\n4. Sett dem til Running igjen (samme meny).\n"
        + "Test D: les Active Scripts med mange og med nesten ingen besøkende. Forskjellen er vedlegg.",
        "TRUE-NUMBERS GUIDE 3/3: do stopped scripts count? (test B, 5 min, for the region owner)\n"
        + "No source says whether the limit for rezzing counts stopped scripts. When \"too many scripts\" comes:\n"
        + "1. Read Active Scripts.\n2. Select one of YOUR OWN objects with many scripts. Build > Scripts > Set Scripts to Not Running in Selection.\n"
        + "3. Try to rez again. If it works now, the limit counts running scripts only.\n4. Set them to Running again (same menu).\n"
        + "Test D: read Active Scripts with many and with hardly any visitors. The difference is attachments."));
}

default
{
    state_entry()
    {
        llSetTimerEvent(60.0);
    }

    changed(integer c)
    {
        if (c & CHANGED_OWNER) llResetScript();
        if (c & CHANGED_REGION) ownStop();    // the parcels of the old region are not here
    }

    link_message(integer from, integer num, string msg, key id)
    {
        if (num == STATUS && msg == "land" && gWant) ownBegin();
        if (num != CMD) return;
        if (msg == "attpage") attPage();
        else if (msg == "ownpage") ownAsk();
        else if (msg == "runpage") runPage();
        else if (msg == "guidepage") guidePage();
        else if (msg == "guide") guide();
        else if (msg == "reset") ownStop();
    }

    timer()
    {
        if (gParcels != []) { ownStep(); return; }
        llSetTimerEvent(60.0);
        // while the HUD scans, the avatars are read once a minute, so an export has them
        if ((integer)llLinksetDataRead("run") && llGetUnixTime() - gLast >= 55) avatars();
    }
}
