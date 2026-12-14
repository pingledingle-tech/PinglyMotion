// Pingle Sim Analyzer 1.0 - menu, pages and report (simscan_ui.lsl)
// Free to use, copy, change and give away. Credit: Pingle. Licence: see LICENSE.txt.
//
// Reads only. Shows what simscan_core.lsl has stored in the HUD's own linkset data:
// pages in the menu, a short status over the HUD, and a report in local chat that only
// you can see, ready to paste into an AI. Nothing is sent out of Second Life.

integer CMD = 7100;
integer STATUS = 7101;
integer PAGES = 12;

integer gEn;            // 0 = norsk, 1 = English
integer gNames;         // 0 = owners as O1, O2 ...; 1 = names and keys
integer gPage;
integer gChan;
integer gListen;
integer gAsk;           // 1 = waiting for "yes, delete" in the confirm menu

// totals from the last pass over all objects
integer tObjects;
integer tScripted;
integer tScripts;
integer tRunning;
integer tUs;
integer tMem;
integer tLi;
integer tOld;
list    gTopVal;
list    gTopTxt;
list    gOwnerSeen;     // [owner#, 1 here / 0 not here] while a pass runs

string t(string no, string en) { if (gEn) return en; return no; }

string ms(integer us)
{
    // microseconds to milliseconds with three decimals
    string s = (string)(us / 1000) + ".";
    string f = (string)(1000 + us % 1000);
    return s + llGetSubString(f, 1, 3);
}

string kb(integer k)
{
    if (k < 10240) return (string)k + " KB";
    return (string)(k / 1024) + " MB";
}

integer daysFromCivil(integer y, integer m, integer d)
{
    if (m <= 2) y -= 1;
    integer era = y / 400;
    integer yoe = y - era * 400;
    integer mp = (m + 9) % 12;
    integer doy = (153 * mp + 2) / 5 + d - 1;
    integer doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

integer dayOf(string date)
{
    if (llStringLength(date) < 10) return -1;
    return daysFromCivil((integer)llGetSubString(date, 0, 3), (integer)llGetSubString(date, 5, 6),
        (integer)llGetSubString(date, 8, 9));
}

integer today() { return dayOf(llGetDate()); }

// days since the rez date, or -1 when the object has no rez date (then it is never "old")
integer ageOf(string date, integer now)
{
    integer d = dayOf(date);
    if (d < 0) return -1;
    return now - d;
}

string who(integer n)
{
    if (n == 0) return "-";
    if (!gNames) return t("E", "O") + (string)n;
    key k = (key)llLinksetDataRead("p:" + (string)n);
    string name = llKey2Name(k);
    if (name == "") return (string)k;
    return name;
}

integer ownerHere(integer n)
{
    integer i = llListFindList(gOwnerSeen, [n]);
    if (i != -1) return llList2Integer(gOwnerSeen, i + 1);
    key k = (key)llLinksetDataRead("p:" + (string)n);
    integer here = (llGetAgentSize(k) != ZERO_VECTOR);
    gOwnerSeen += [n, here];
    return here;
}

top(integer value, string text)
{
    if (value <= 0) return;
    integer i;
    integer n = llGetListLength(gTopVal);
    while (i < n && llList2Integer(gTopVal, i) >= value) ++i;
    if (i >= 5) return;
    gTopVal = llListInsertList(gTopVal, [value], i);
    gTopTxt = llListInsertList(gTopTxt, [text], i);
    if (n >= 5)
    {
        gTopVal = llDeleteSubList(gTopVal, 5, -1);
        gTopTxt = llDeleteSubList(gTopTxt, 5, -1);
    }
}

string at(list o)
{
    return "<" + llList2String(o, 3) + "," + llList2String(o, 4) + "," + llList2String(o, 5) + ">";
}

// one pass over every stored object: totals, and the top 5 for the page
pass(integer page)
{
    tObjects = 0; tScripted = 0; tScripts = 0; tRunning = 0; tUs = 0; tMem = 0; tLi = 0; tOld = 0;
    gTopVal = []; gTopTxt = []; gOwnerSeen = [];
    integer now = today();
    integer start;
    list ks = llLinksetDataFindKeys("^o:", 0, 40);
    while (llGetListLength(ks))
    {
        integer i;
        integer n = llGetListLength(ks);
        for (i = 0; i < n; ++i)
        {
            list o = llParseStringKeepNulls(llLinksetDataRead(llList2String(ks, i)), ["|"], []);
            integer scripts = llList2Integer(o, 6);
            integer peak = llList2Integer(o, 9);
            integer age = ageOf(llList2String(o, 13), now);
            ++tObjects;
            if (scripts) ++tScripted;
            tScripts += scripts;
            tRunning += llList2Integer(o, 7);
            tUs += llList2Integer(o, 8);
            tMem += llList2Integer(o, 10);
            tLi += llList2Integer(o, 11);
            if (age >= 365) ++tOld;
            string name = llList2String(o, 0);
            if (page == 1) top(peak, ms(peak) + " ms  " + name + " " + at(o));
            else if (page == 2) top(scripts, (string)scripts + " (" + llList2String(o, 7) + ")  " + name + " " + at(o));
            else if (page == 3) top(llList2Integer(o, 10), llList2String(o, 10) + " KB  " + name + " " + at(o));
            else if (page == 4) top(age + 1, (string)age + t(" d  ", " d  ") + name + " " + at(o));
            else if (page == 6 && scripts && !(llList2Integer(o, 14) & 4) && !ownerHere(llList2Integer(o, 1)))
                top(peak + 1, ms(peak) + " ms  " + name + " (" + who(llList2Integer(o, 1)) + ")");
        }
        start += n;
        ks = llLinksetDataFindKeys("^o:", start, 40);
    }
}

string tops()
{
    if (gTopTxt == []) return t("(ingen ennå)", "(none yet)");
    integer i;
    string s;
    for (i = 0; i < llGetListLength(gTopTxt); ++i) s += (string)(i + 1) + ". " + llList2String(gTopTxt, i) + "\n";
    return s;
}

integer coverage()
{
    integer i;
    integer c;
    for (i = 0; i < 64; ++i) if ((integer)llLinksetDataRead("c:" + (string)i)) ++c;
    return c * 100 / 64;
}

string landLine()
{
    list l = llParseStringKeepNulls(llLinksetDataRead("land"), ["|"], []);
    if (llGetListLength(l) < 3) return t("Teiger: ikke lest ennå\n", "Parcels: not read yet\n");
    integer used = llList2Integer(l, 1);
    string s = t("Teiger: ", "Parcels: ") + llList2String(l, 0) + ", LI " + (string)used + "/" + llList2String(l, 2);
    if (used > 0)
    {
        integer seen = tLi * 100 / used;
        if (seen > 100) seen = 100;
        s += t(", sett ", ", seen ") + (string)seen + " %";
    }
    return s + "\n";
}

integer rN;
integer rFmin;
integer rFavg;
integer rFmax;
float   rDmin;
float   rDavg;
integer rAmax;

regionCalc()
{
    integer i;
    float fsum;
    float dsum;
    rN = 0; rFmin = 999; rFmax = 0; rDmin = 9.0; rAmax = 0;
    for (i = 0; i < 24; ++i)
    {
        list r = llParseStringKeepNulls(llLinksetDataRead("r:" + (string)i), ["|"], []);
        if (llGetListLength(r) >= 4)
        {
            integer f = llRound(llList2Float(r, 0));
            float d = llList2Float(r, 1);
            ++rN; fsum += f; dsum += d;
            if (f < rFmin) rFmin = f;
            if (f > rFmax) rFmax = f;
            if (d < rDmin) rDmin = d;
            if (llList2Integer(r, 2) > rAmax) rAmax = llList2Integer(r, 2);
        }
    }
    if (rN) { rFavg = llRound(fsum / rN); rDavg = dsum / rN; }
}

string two(float f) { return llGetSubString((string)f, 0, 3); }

string regionLine()
{
    regionCalc();
    if (rN == 0) return t("Ingen målinger ennå\n", "No samples yet\n");
    return "FPS " + (string)rFmin + "/" + (string)rFavg + "/" + (string)rFmax
        + " (min/" + t("snitt", "avg") + "/max)\nTD " + two(rDmin) + "/" + two(rDavg)
        + t("  avatarer maks ", "  avatars max ") + (string)rAmax
        + "\n" + t("Målinger: ", "Samples: ") + (string)rN + "\n";
}

string summary()
{
    return (string)tObjects + t(" objekter, ", " objects, ") + (string)tScripted + t(" med script\n", " with scripts\n")
        + t("Script: ", "Scripts: ") + (string)tRunning + "/" + (string)tScripts + t(" kjører\n", " running\n")
        + t("Scripttid: ", "Script time: ") + ms(tUs) + " ms\n"
        + t("Minne: ", "Memory: ") + kb(tMem) + "\nLI " + (string)tLi + "\n";
}

string pageText()
{
    string head = "[" + (string)(gPage + 1) + "/" + (string)PAGES + "] ";
    if (gPage == 0)
    {
        pass(0);
        return head + t("OVERSIKT\n", "OVERVIEW\n") + summary()
            + t("Dekket: ", "Covered: ") + (string)coverage() + " %, " + t("runder ", "rounds ")
            + (string)((integer)llLinksetDataRead("round")) + "\n" + landLine();
    }
    if ((gPage >= 1 && gPage <= 4) || gPage == 6)
    {
        pass(gPage);
        list titles = [t("MEST SCRIPTTID (høyeste)", "MOST SCRIPT TIME (peak)"), t("FLEST SCRIPT", "MOST SCRIPTS"),
            t("MEST MINNE", "MOST MEMORY"), t("ELDST (dager siden rez)", "OLDEST (days since rez)"), "",
            t("EIER IKKE HER (script)", "OWNER NOT HERE (scripts)")];
        return head + llList2String(titles, gPage - 1) + "\n" + tops();
    }
    if (gPage == 5)
    {
        gTopVal = []; gTopTxt = [];
        integer start;
        list ks = llLinksetDataFindKeys("^d:", 0, 40);
        while (llGetListLength(ks))
        {
            integer i;
            for (i = 0; i < llGetListLength(ks); ++i)
            {
                list d = llParseStringKeepNulls(llLinksetDataRead(llList2String(ks, i)), ["|"], []);
                if (llList2Integer(d, 0) >= 2) top(llList2Integer(d, 0), llList2String(d, 0) + " x " + llList2String(d, 1));
            }
            start += llGetListLength(ks);
            ks = llLinksetDataFindKeys("^d:", start, 40);
        }
        return head + t("DUBLETTER (samme navn og skaper)\n", "DUPLICATES (same name and creator)\n") + tops();
    }
    if (gPage == 7)
    {
        list a = llParseStringKeepNulls(llLinksetDataRead("av"), ["|"], []);
        if (llGetListLength(a) < 5) return head + t("AVATARER\nIkke målt ennå", "AVATARS\nNot measured yet");
        return head + t("AVATARER (det de har på seg)\n", "AVATARS (what they wear)\n")
            + t("Antall: ", "Count: ") + llList2String(a, 0) + "\n"
            + t("Script som kjører: ", "Running scripts: ") + llList2String(a, 1) + "\n"
            + t("Scripttid sum: ", "Script time total: ") + ms(llList2Integer(a, 2)) + " ms\n"
            + t("Høyeste én avatar: ", "Highest one avatar: ") + ms(llList2Integer(a, 3)) + " ms, "
            + llList2String(a, 4) + " KB\n" + t("(ingen navn lagres)", "(no names are kept)");
    }
    if (gPage == 8)
    {
        pass(0);
        string map;
        integer row;
        for (row = 7; row >= 0; --row)
        {
            integer col;
            for (col = 0; col < 8; ++col)
            {
                integer c = (integer)llLinksetDataRead("c:" + (string)(col + row * 8));
                if (c == 2) map += "▣";
                else if (c == 1) map += "■";
                else map += "□";
            }
            map += "\n";
        }
        string full = "";
        if (llLinksetDataRead("full") == "1") full = t("HUD-minnet er fullt: nye objekter uten script lagres ikke\n", "HUD memory full: new objects without scripts are not kept\n");
        return head + t("DEKNING (nord opp, 32 m ruter)\n", "COVERAGE (north up, 32 m squares)\n") + map
            + t("■ skannet  ▣ tett, kan skjule mer  □ ikke ennå\n", "■ scanned  ▣ dense, may hide more  □ not yet\n")
            + (string)coverage() + " %. " + landLine() + full;
    }
    if (gPage == 9)
    {
        integer up = llGetUnixTime() - (integer)llGetEnv("region_start_time");
        return head + "REGION\n" + regionLine() + llGetEnv("region_product_name") + ", "
            + t("oppe ", "up ") + (string)(up / 86400) + t(" d, plass til ", " d, room for ")
            + llGetEnv("agent_limit") + t(" avatarer", " avatars");
    }
    if (gPage == 10)
    {
        pass(0);
        list s = llParseStringKeepNulls(llLinksetDataRead("snap"), ["|"], []);
        if (llGetListLength(s) < 7) return head + t("FØR/ETTER\nTrykk «Lagre før» før du rydder, og se her etterpå.",
            "BEFORE/AFTER\nPress \"Save before\" before you tidy up, and look here afterwards.");
        list now = [tObjects, tScripted, tScripts, tRunning, tUs, tMem, tLi];
        list names = [t("Objekter", "Objects"), t("Med script", "With scripts"), t("Script", "Scripts"),
            t("Kjører", "Running"), t("Scripttid us", "Script time us"), t("Minne KB", "Memory KB"), "LI"];
        string out = head + t("FØR -> NÅ\n", "BEFORE -> NOW\n");
        integer i;
        for (i = 0; i < 7; ++i)
        {
            integer b = llList2Integer(s, i);
            integer n = llList2Integer(now, i);
            string sign = "";
            if (n > b) sign = "+";
            out += llList2String(names, i) + ": " + (string)b + " -> " + (string)n + " (" + sign + (string)(n - b) + ")\n";
        }
        return out;
    }
    return head + t("HJELP\nLeser bare, endrer aldri noe. Fly rundt eller bruk Tur til kartet er fullt. Rapport skriver tall i lokal chat som bare du ser. Se bruksanvisningen.",
        "HELP\nReads only, never changes anything. Fly around or use Tour until the map is full. Report writes numbers in local chat only you see. See the manual.");
}

hover()
{
    list s = llParseStringKeepNulls(llLinksetDataRead("status"), ["|"], []);
    string what = t("pause", "paused");
    if (llList2Integer(s, 1) == 99) what = t("tur: tilbake", "tour: going back");
    else if (llList2Integer(s, 1)) what = t("tur ", "tour ") + llList2String(s, 1) + "/25";
    else if (llList2Integer(s, 0)) what = t("skanner", "scanning");
    llSetText("Pingle Sim Analyzer\n" + what + ", " + (string)llLinksetDataCountFound("^o:")
        + t(" objekter, ", " objects, ") + (string)coverage() + t(" % dekket", " % covered"), <0.6, 0.9, 1.0>, 1.0);
}

menu()
{
    if (gListen) llListenRemove(gListen);
    gChan = -1 - (integer)llFrand(1000000000.0);
    gListen = llListen(gChan, "", llGetOwner(), "");
    llSetTimerEvent(120.0);
    string run = t("Start", "Start");
    if ((integer)llLinksetDataRead("run")) run = t("Stopp", "Stop");
    string names = t("Navn: av", "Names: off");
    if (gNames) names = t("Navn: på", "Names: on");
    string text = pageText();
    if (llStringLength(text) > 460) text = llGetSubString(text, 0, 456) + "...";
    llDialog(llGetOwner(), text, [t("Rapport", "Report"), t("Lagre før", "Save before"), t("Nullstill", "Clear"),
        t("◀ Side", "◀ Page"), t("Side ▶", "Page ▶"), t("Vis i chat", "Show in chat"),
        run, t("Runde nå", "Scan now"), t("Tur", "Tour"),
        names, "Norsk/English", t("Lukk", "Close")], gChan);
}

snapshot()
{
    pass(0);
    llLinksetDataWrite("snap", llDumpList2String([tObjects, tScripted, tScripts, tRunning, tUs, tMem, tLi,
        llGetUnixTime()], "|"));
    llOwnerSay(t("Lagret «før». Rydd, vent et par runder, og se side 11.", "Saved \"before\". Tidy up, wait a few rounds, and look at page 11."));
}

send(string block)
{
    llOwnerSay(block);
    llSleep(0.3);
}

report()
{
    pass(0);
    integer now = today();
    list a = llParseStringKeepNulls(llLinksetDataRead("av"), ["|"], []);
    send("=== Pingle Sim Analyzer 1.0 report ===\n" + t(
        "KI: Du er en hjelpsom rådgiver for en Second Life-region. Under er tall fra en HUD som bare leser. Ranger de 10 objektene som bør ses på først for mindre lag og rot, med kort grunn for hver (høy scripttid, mange script, mye minne, gammelt og glemt, dubletter, eier ikke her). Si hva som er usikkert: tallene er et øyeblikksbilde, vedlegg og spare time er ikke med. Foreslå aldri å slette andres ting uten eierens samtykke. Svar på norsk, enkelt.",
        "AI: You are a helpful adviser for a Second Life region. Below are numbers from a read-only HUD. Rank the 10 objects to look at first for less lag and clutter, with a short reason for each (high script time, many scripts, much memory, old and forgotten, duplicates, owner not here). Say what is uncertain: the numbers are a snapshot, attachments and spare time are not included. Never suggest deleting other people's things without the owner's consent. Answer in plain English."));
    send("#totals,objects,with_scripts,scripts,running,script_ms,memory_kb,li,old_365d,coverage_pct\n#totals,"
        + llDumpList2String([tObjects, tScripted, tScripts, tRunning, ms(tUs), tMem, tLi, tOld, coverage()], ","));
    regionCalc();
    send("#region,fps_min,fps_avg,fps_max,td_min,td_avg,agents_max,samples,prod,start,limit\n#region," + llDumpList2String(
        [rFmin, rFavg, rFmax, two(rDmin), two(rDavg), rAmax, rN, llGetEnv("region_product_name"),
        llGetEnv("region_start_time"), llGetEnv("agent_limit")], ",")
        + "\n#avatars,count,running_scripts,script_ms,max_one_ms,max_one_kb\n#avatars,"
        + llList2String(a, 0) + "," + llList2String(a, 1) + "," + ms(llList2Integer(a, 2)) + ","
        + ms(llList2Integer(a, 3)) + "," + llList2String(a, 4));
    string block = "#obj,name,owner,owner_here,scripts,running,ms,peak_ms,kb,li,prims,rez_date,age_d,x,y,z,flags,dup";
    integer rows;
    integer start;
    list ks = llLinksetDataFindKeys("^o:", 0, 30);
    while (llGetListLength(ks) && rows < 250)
    {
        integer i;
        for (i = 0; i < llGetListLength(ks) && rows < 250; ++i)
        {
            list o = llParseStringKeepNulls(llLinksetDataRead(llList2String(ks, i)), ["|"], []);
            integer age = ageOf(llList2String(o, 13), now);
            if (llList2Integer(o, 6) > 0 || age >= 365)
            {
                ++rows;
                integer here = 1;
                if (!(llList2Integer(o, 14) & 4)) here = ownerHere(llList2Integer(o, 1));
                list d = llParseStringKeepNulls(llLinksetDataRead("d:" + llList2String(o, 17)), ["|"], []);
                string line = llDumpList2String([rows, llDumpList2String(llParseStringKeepNulls(llList2String(o, 0), [","], []), ";"),
                    who(llList2Integer(o, 1)), here, llList2String(o, 6), llList2String(o, 7), ms(llList2Integer(o, 8)),
                    ms(llList2Integer(o, 9)), llList2String(o, 10), llList2String(o, 11), llList2String(o, 12),
                    llList2String(o, 13), age, llList2String(o, 3), llList2String(o, 4), llList2String(o, 5),
                    llList2String(o, 14), llList2Integer(d, 0)], ",");
                if (llStringLength(block) + llStringLength(line) > 900) { send(block); block = ""; }
                else block += "\n";
                block += line;
            }
        }
        start += llGetListLength(ks);
        ks = llLinksetDataFindKeys("^o:", start, 30);
    }
    send(block + "\n#flags: 1 physics, 2 temporary, 4 group owned; dup = copies with same name and creator\n=== end ("
        + (string)rows + " rows) ===");
}

clearAll()
{
    llMessageLinked(LINK_SET, CMD, "reset", NULL_KEY);
    gPage = 0;
    string most = llLinksetDataRead("cfg:max");
    llLinksetDataReset();
    llLinksetDataWrite("cfg:lang", (string)gEn);
    llLinksetDataWrite("cfg:names", (string)gNames);
    if (most != "") llLinksetDataWrite("cfg:max", most);
    llOwnerSay(t("Alt HUD-en hadde lagret er slettet (bare i HUD-en).", "Everything the HUD had stored is deleted (only in the HUD)."));
}

default
{
    state_entry()
    {
        gEn = (integer)llLinksetDataRead("cfg:lang");
        gNames = (integer)llLinksetDataRead("cfg:names");
        hover();
        llOwnerSay(t("Pingle Sim Analyzer 1.0 klar. Trykk på HUD-en for menyen. Den leser bare og endrer aldri noe.",
            "Pingle Sim Analyzer 1.0 ready. Touch the HUD for the menu. It reads only and never changes anything."));
    }

    changed(integer c)
    {
        if (c & CHANGED_OWNER) llResetScript();
    }

    touch_start(integer n)
    {
        if (llDetectedKey(0) != llGetOwner()) return;
        gAsk = 0;
        menu();
    }

    link_message(integer from, integer num, string msg, key id)
    {
        if (num != STATUS) return;
        if (msg == "region") llOwnerSay(t("Ny region: skanningen stoppet. Trykk Nullstill før du starter her.",
            "New region: scanning stopped. Press Clear before you start here."));
        hover();
    }

    listen(integer ch, string name, key id, string msg)
    {
        if (gAsk)
        {
            gAsk = 0;
            if (msg == t("Ja, slett", "Yes, delete")) clearAll();
            hover();
            menu();
            return;
        }
        if (msg == t("Lukk", "Close")) { llListenRemove(gListen); gListen = 0; return; }
        if (msg == "Start") llMessageLinked(LINK_SET, CMD, "on", NULL_KEY);
        else if (msg == t("Stopp", "Stop")) llMessageLinked(LINK_SET, CMD, "off", NULL_KEY);
        else if (msg == t("Runde nå", "Scan now")) llMessageLinked(LINK_SET, CMD, "scan", NULL_KEY);
        else if (msg == t("Tur", "Tour"))
        {
            llOwnerSay(t("Tur: HUD-en flytter deg rolig gjennom 25 punkter i regionen og tilbake hit. Si ja i vinduet som kommer. Trykk Stopp for å avbryte.",
                "Tour: the HUD moves you calmly through 25 points of the region and back here. Say yes in the window that comes. Press Stop to end it."));
            llMessageLinked(LINK_SET, CMD, "tour", NULL_KEY);
            llMessageLinked(LINK_SET, CMD, "land", NULL_KEY);
            return;
        }
        else if (msg == t("Side ▶", "Page ▶")) gPage = (gPage + 1) % PAGES;
        else if (msg == t("◀ Side", "◀ Page")) gPage = (gPage + PAGES - 1) % PAGES;
        else if (msg == t("Vis i chat", "Show in chat")) llOwnerSay("\n" + pageText());
        else if (msg == t("Rapport", "Report")) report();
        else if (msg == t("Lagre før", "Save before")) snapshot();
        else if (msg == t("Nullstill", "Clear"))
        {
            gAsk = 1;
            llDialog(llGetOwner(), t("Slette alt HUD-en har lagret? Det gjelder bare tallene i HUD-en, ingenting i regionen.",
                "Delete everything the HUD has stored? Only the numbers in the HUD, nothing in the region."),
                [t("Ja, slett", "Yes, delete"), t("Nei", "No")], gChan);
            return;
        }
        else if (msg == t("Navn: av", "Names: off") || msg == t("Navn: på", "Names: on"))
        {
            gNames = !gNames;
            llLinksetDataWrite("cfg:names", (string)gNames);
            if (gNames) llOwnerSay(t("Navn på: rapport og sider viser eiernes navn eller nøkler. Del da rapporten bare med omhu.",
                "Names on: report and pages show owners' names or keys. Share the report with care."));
        }
        else if (msg == "Norsk/English")
        {
            gEn = !gEn;
            llLinksetDataWrite("cfg:lang", (string)gEn);
        }
        hover();
        menu();
    }

    timer()
    {
        llSetTimerEvent(0.0);
        if (gListen) llListenRemove(gListen);
        gListen = 0;
    }
}
