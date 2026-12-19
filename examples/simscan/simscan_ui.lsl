// Pingle Sim Analyzer 1.2 - menu, pages and report (simscan_ui.lsl)
// Free to use, copy, change and give away. Credit: Pingle. Licence: see LICENSE.txt.
//
// Reads only. Shows what simscan_core.lsl has stored in the HUD's own linkset data:
// pages in the menu, a short status over the HUD, and a report in local chat that only
// you can see, ready to paste into an AI. Nothing is sent out of Second Life.

integer CMD = 7100;
integer STATUS = 7101;
integer PAGES = 17;
// pages 12 to 16 are made by other scripts (room in memory): simscan_land.lsl the parcels, simscan_people.lsl the rest
list    MADE = ["land", "own", "att", "run", "guide"];
integer EXPORT = 7102;

integer gEn;            // 0 = norsk, 1 = English
integer gNames;         // 0 = owners as O1, O2 ...; 1 = names and keys
integer gPage;
integer gChan;
integer gListen;
integer gAsk;           // 1 = "yes, delete" menu, 2 = report or export, 3 = tour: ground or heights, 4 = heights text box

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
string  gShown;         // the text last shown of a page made by another script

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
    // objects already exported and taken out of the HUD still count (simscan_export.lsl keeps their sums)
    list x = llParseStringKeepNulls(llLinksetDataRead("xt"), ["|"], []);
    tObjects = llList2Integer(x, 0); tScripted = llList2Integer(x, 1); tScripts = llList2Integer(x, 2);
    tRunning = llList2Integer(x, 3); tUs = llList2Integer(x, 4); tMem = llList2Integer(x, 5);
    tLi = llList2Integer(x, 6); tOld = llList2Integer(x, 7);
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

// how many 32 m squares have had some of a height range in the sensor: bands are 64 m, bit b of the first
// mask is 64*b .. 64*b+64 m, the second mask goes on from 2048 m
string heights()
{
    list names = ["0-256", "256-1024", "1024-2048", "2048-4096"];
    list masks = [0xF, 0xFFF0, 0xFFFF0000, -1];
    list n = [0, 0, 0, 0];
    integer i;
    for (i = 0; i < 64; ++i)
    {
        list c = llParseStringKeepNulls(llLinksetDataRead("c:" + (string)i), ["|"], []);
        integer g;
        for (g = 0; g < 4; ++g)
        {
            integer m = llList2Integer(c, 1);
            if (g == 3) m = llList2Integer(c, 2);
            if (m & llList2Integer(masks, g)) n = llListReplaceList(n, [llList2Integer(n, g) + 1], g, g);
        }
    }
    string s = t("Høyde, ruter av 64:", "Height, squares of 64:");
    for (i = 0; i < 4; ++i) s += " " + llList2String(names, i) + " m " + llList2String(n, i);
    return s + "\n";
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
    s += "\n";
    if (llGetListLength(l) < 7) return s;
    // all land is found when the parcels' areas add up to the region's 256 x 256 m
    integer area = llList2Integer(l, 3);
    if (area >= 65536) s += t("Areal: alt funnet (65536 m²)\n", "Area: all found (65536 m²)\n");
    else s += t("Areal: ", "Area: ") + (string)area + "/65536 m², " + t("mangler ", "missing ")
        + (string)(65536 - area) + " m²\n";
    // what the parcels may hold, next to what the region says (region_max_prims and its object bonus)
    return s + t("Plass: teigene ", "Room: parcels ") + llList2String(l, 2) + t(", regionen ", ", region ")
        + llList2String(l, 4) + " x " + llGetSubString(llList2String(l, 5), 0, 3) + "\n";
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
            + (string)coverage() + " %. " + heights() + landLine() + full;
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
    if (gPage >= 11 && gPage <= 15)
    {
        // made by simscan_land.lsl or simscan_people.lsl, which answer "<name>page" when the page is new
        string made = llList2String(MADE, gPage - 11);
        llMessageLinked(LINK_SET, CMD, made + "page", NULL_KEY);
        gShown = llLinksetDataRead("pg:" + made);
        if (gShown == "") return head + "...";
        return head + gShown;
    }
    return head + t("HJELP\nLeser bare, endrer aldri noe. Fly rundt eller bruk Tur (også i høyder) til kartet er fullt. Side 13-16: eiere, vedlegg, kjører/stoppet, fasit. Rapport: KI-rapport eller Eksport (SLM-linjer). Alt i lokal chat som bare du ser.",
        "HELP\nReads only, never changes anything. Fly around or use Tour (also at heights) until the map is full. Pages 13-16: owners, worn, running/stopped, guide. Report: AI report or Export (SLM lines). All in local chat only you see.");
}

hover()
{
    list s = llParseStringKeepNulls(llLinksetDataRead("status"), ["|"], []);
    string what = t("pause", "paused");
    if (llList2Integer(s, 1) == 999) what = t("tur: tilbake", "tour: going back");
    else if (llList2Integer(s, 1)) what = t("tur ", "tour ") + llList2String(s, 1) + "/" + llList2String(s, 5);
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
    // a dialog's text must be under 512 bytes; the map's squares take 3 bytes each
    if (llStringLength(text) > 460) text = llGetSubString(text, 0, 456) + "...";
    while (llStringLength(llStringToBase64(text)) > 664) text = llGetSubString(text, 0, -14) + "...";
    llDialog(llGetOwner(), text, [t("Rapport", "Report"), t("Lagre før", "Save before"), t("Nullstill", "Clear"),
        t("◀ Side", "◀ Page"), t("Side ▶", "Page ▶"), t("Vis i chat", "Show in chat"),
        run, t("Runde nå", "Scan now"), t("Tur", "Tour"),
        names, "Norsk/English", t("Lukk", "Close")], gChan);
}

// starts the tour at the heights given (cfg:levels), and reads the parcels while it runs
tour(string levels)
{
    llLinksetDataWrite("cfg:levels", levels);
    llOwnerSay(t("Tur: HUD-en flytter deg rolig gjennom 25 punkter per høyde og tilbake hit. Si ja i vinduet som kommer. Trykk Stopp for å avbryte.",
        "Tour: the HUD moves you calmly through 25 points per height and back here. Say yes in the window that comes. Press Stop to end it."));
    llMessageLinked(LINK_SET, CMD, "tour", NULL_KEY);
    llMessageLinked(LINK_SET, CMD, "land", NULL_KEY);
}

snapshot()
{
    pass(0);
    llLinksetDataWrite("snap", llDumpList2String([tObjects, tScripted, tScripts, tRunning, tUs, tMem, tLi,
        llGetUnixTime()], "|"));
    llOwnerSay(t("Lagret «før». Rydd, vent et par runder, og se side 11.", "Saved \"before\". Tidy up, wait a few rounds, and look at page 11."));
}

// the AI report: the totals are made here, the long text and the rows by simscan_export.lsl (room in memory)
report()
{
    pass(0);
    regionCalc();
    list a = llParseStringKeepNulls(llLinksetDataRead("av"), ["|"], []);
    llLinksetDataWrite("rep:t", "#totals,objects,with_scripts,scripts,running,script_ms,memory_kb,li,old_365d,coverage_pct\n#totals,"
        + llDumpList2String([tObjects, tScripted, tScripts, tRunning, ms(tUs), tMem, tLi, tOld, coverage()], ","));
    llLinksetDataWrite("rep:r", "#region,fps_min,fps_avg,fps_max,td_min,td_avg,agents_max,samples,prod,start,limit\n#region," + llDumpList2String(
        [rFmin, rFavg, rFmax, two(rDmin), two(rDavg), rAmax, rN, llGetEnv("region_product_name"),
        llGetEnv("region_start_time"), llGetEnv("agent_limit")], ",")
        + "\n#avatars,count,running_scripts,script_ms,max_one_ms,max_one_kb\n#avatars,"
        + llList2String(a, 0) + "," + llList2String(a, 1) + "," + ms(llList2Integer(a, 2)) + ","
        + ms(llList2Integer(a, 3)) + "," + llList2String(a, 4));
    llMessageLinked(LINK_SET, EXPORT, "report", NULL_KEY);
}

clearAll()
{
    llMessageLinked(LINK_SET, CMD, "reset", NULL_KEY);
    gPage = 0;
    string most = llLinksetDataRead("cfg:max");
    string salt = llLinksetDataRead("cfg:salt");      // kept, so the owner hashes stay the same after Clear
    string levels = llLinksetDataRead("cfg:levels");
    llLinksetDataReset();
    if (salt != "") llLinksetDataWrite("cfg:salt", salt);
    if (levels != "") llLinksetDataWrite("cfg:levels", levels);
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
        llOwnerSay(t("Pingle Sim Analyzer 1.2 klar. Trykk på HUD-en for menyen. Den leser bare og endrer aldri noe.",
            "Pingle Sim Analyzer 1.2 ready. Touch the HUD for the menu. It reads only and never changes anything."));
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
        if (llGetSubString(msg, -4, -1) == "page")
        {
            // show a page made by another script at once when it is open in the menu and has changed
            string made = llList2String(MADE, gPage - 11);
            if (gPage >= 11 && gPage <= 15 && msg == made + "page" && gListen && llLinksetDataRead("pg:" + made) != gShown) menu();
            return;
        }
        if (msg == "region") llOwnerSay(t("Ny region: skanningen stoppet. Trykk Nullstill før du starter her.",
            "New region: scanning stopped. Press Clear before you start here."));
        hover();
    }

    listen(integer ch, string name, key id, string msg)
    {
        if (gAsk)
        {
            integer ask = gAsk;
            gAsk = 0;
            if (ask == 1 && msg == t("Ja, slett", "Yes, delete")) clearAll();
            else if (ask == 2 && msg == t("KI-rapport", "AI report")) report();
            else if (ask == 2 && msg == t("Eksport", "Export"))
            {
                llOwnerSay(t("Eksport: SLM-linjer i chat som bare du ser. Lagre dem med chatloggen.",
                    "Export: SLM lines in chat only you see. Keep them with the chat log."));
                llMessageLinked(LINK_SET, EXPORT, "all", NULL_KEY);
            }
            else if (ask == 3 && msg == t("Bakken", "Ground")) { tour("0"); return; }
            else if (ask == 3 && msg == t("Høyder", "Heights"))
            {
                gAsk = 4;
                llTextBox(llGetOwner(), t("Høyder i meter, med mellomrom, høyst 8. 0 = nær bakken. Eksempel: 0 500 1500. Fly først når en høyde er i lufta.",
                    "Heights in metres, with spaces, at most 8. 0 = near the ground. Example: 0 500 1500. Fly first when a height is in the air."), gChan);
                return;
            }
            else if (ask == 4) { tour(msg); return; }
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
            gAsk = 3;
            llDialog(llGetOwner(), t("Tur langs bakken, eller i flere høyder (himmelen)?", "Tour along the ground, or at several heights (the sky)?"),
                [t("Bakken", "Ground"), t("Høyder", "Heights"), t("Avbryt", "Cancel")], gChan);
            return;
        }
        else if (msg == t("Side ▶", "Page ▶")) gPage = (gPage + 1) % PAGES;
        else if (msg == t("◀ Side", "◀ Page")) gPage = (gPage + PAGES - 1) % PAGES;
        else if (msg == t("Vis i chat", "Show in chat"))
        {
            if (gPage == 15) llMessageLinked(LINK_SET, CMD, "guide", NULL_KEY);    // the whole guide, longer than a page
            else llOwnerSay("\n" + pageText());
        }
        else if (msg == t("Rapport", "Report"))
        {
            gAsk = 2;
            llDialog(llGetOwner(), t("KI-rapport: tall og råd-tekst til en KI. Eksport: alle rader som SLM-linjer til leseren slmformat.py.",
                "AI report: numbers and a prompt for an AI. Export: every row as SLM lines for the reader slmformat.py."),
                [t("KI-rapport", "AI report"), t("Eksport", "Export"), t("Avbryt", "Cancel")], gChan);
            return;
        }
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
