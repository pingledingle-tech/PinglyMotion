// Pingle Sim Analyzer 1.2 - parcels (simscan_land.lsl)
// Free to use, copy, change and give away. Credit: Pingle. Licence: see LICENSE.txt.
//
// Reads only. Finds every parcel of the region and how much it holds, and checks the sum.
// Land in Second Life is divided into 4 x 4 m units and the smallest parcel is one unit (16 square metres)
// (SL wiki "About Land", "Joining and subdividing land"), so asking one point in the middle of every
// unit, 64 x 64 = 4096 points, finds every parcel. The areas found must add up to the region's
// 65536 square metres; when they do not, the page says how much is missing.
//
// Linkset data written (all inside this HUD):
//   l:<parcel key> -> n, "ln" = how many numbers are given (simscan_core.lsl gives the same numbers)
//   L:<n>     parcel n: x|y|area|li_total|li_max|owner|flags   (x, y = the first 4 m unit found; owner = a short
//             hash, never a name or key; flags 1 = group owned)
//   land      parcels|li_used|li_max|area_found|region_max_prims|object_bonus|whole (1 = 65536 square metres found)|unix
//   cfg:salt  a random text made once, so the owner hash is the same in every export of this HUD
//   pg:land   the menu's parcels page (asked for with "landpage"): LI seen per parcel against the parcel's LI

integer CMD = 7100;        // link message from the menu or the scanner: "land", "reset"
integer STATUS = 7101;     // link message to the menu script
integer PER_TICK = 256;    // points asked per tick: 16 ticks for the whole region
float   TICK = 2.0;

integer gStep = -1;        // -1 idle, 0..4095 next 4 m unit
integer gLi;
integer gMax;
integer gArea;
list    gSeen;             // parcel numbers found in this pass

// the same short owner hash as simscan_export.lsl: 8 hex characters of SHA-256 of a local salt and the key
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

integer number(string id)
{
    string n = llLinksetDataRead("l:" + id);
    if (n != "") return (integer)n;
    integer c = (integer)llLinksetDataRead("ln") + 1;
    llLinksetDataWrite("ln", (string)c);
    llLinksetDataWrite("l:" + id, (string)c);
    return c;
}

string t(string no, string en) { if ((integer)llLinksetDataRead("cfg:lang")) return en; return no; }

// the parcels page: for each parcel the LI of the objects the HUD saw on it (also those already exported, xl:<n>)
// against the parcel's LI; the five with the most not seen first, because they hold what the HUD has not found
page()
{
    list l = llParseStringKeepNulls(llLinksetDataRead("land"), ["|"], []);
    string out = t("TEIGER (sett LI / teigens LI)\n", "PARCELS (LI seen / the parcel's LI)\n");
    if (llGetListLength(l) < 7) out += t("Ikke lest ennå: trykk Start eller Tur.", "Not read yet: press Start or Tour.");
    else
    {
        integer parcels = (integer)llLinksetDataRead("ln");
        list seen;
        integer i;
        for (i = 1; i <= parcels; ++i) seen += [(integer)llLinksetDataRead("xl:" + (string)i)];
        integer start;
        list ks = llLinksetDataFindKeys("^o:", 0, 40);
        while (llGetListLength(ks))
        {
            for (i = 0; i < llGetListLength(ks); ++i)
            {
                list o = llParseStringKeepNulls(llLinksetDataRead(llList2String(ks, i)), ["|"], []);
                integer n = llList2Integer(o, 18) - 1;
                if (n >= 0 && n < parcels)
                    seen = llListReplaceList(seen, [llList2Integer(seen, n) + llList2Integer(o, 11)], n, n);
            }
            start += llGetListLength(ks);
            ks = llLinksetDataFindKeys("^o:", start, 40);
        }
        integer whole;
        integer some;
        integer none;
        list top;                      // [not seen, text] for the five with the most not seen
        ks = llLinksetDataFindKeys("^L:", 0, 0);
        for (i = 0; i < llGetListLength(ks); ++i)
        {
            integer n = (integer)llGetSubString(llList2String(ks, i), 2, -1);
            list p = llParseStringKeepNulls(llLinksetDataRead(llList2String(ks, i)), ["|"], []);
            integer li = llList2Integer(p, 3);
            integer s = llList2Integer(seen, n - 1);
            if (s > li) s = li;
            if (s >= li) ++whole;
            else if (s > 0) ++some;
            else ++none;
            if (li > s)
            {
                integer at = 0;
                while (at < llGetListLength(top) && llList2Integer(top, at) >= li - s) at += 2;
                top = llListInsertList(top, [li - s, t("T", "P") + (string)n + " <" + llList2String(p, 0) + ","
                    + llList2String(p, 1) + "> " + (string)s + "/" + (string)li + " LI, " + llList2String(p, 2)
                    + " m²"], at);
                if (llGetListLength(top) > 10) top = llList2List(top, 0, 9);
            }
        }
        integer area = llList2Integer(l, 3);
        out += t("Teiger ", "Parcels ") + llList2String(l, 0) + ", LI " + llList2String(l, 1) + "/" + llList2String(l, 2) + "\n";
        if (area >= 65536) out += t("Areal: alt funnet (65536 m²)\n", "Area: all found (65536 m²)\n");
        else out += t("Areal: ", "Area: ") + (string)area + "/65536 m², " + t("mangler ", "missing ")
            + (string)(65536 - area) + " m²\n";
        out += t("Alt sett ", "All seen ") + (string)whole + t(", delvis ", ", partly ") + (string)some
            + t(", ingenting ", ", nothing ") + (string)none + "\n" + t("Mest ikke sett:", "Most not seen:");
        if (top == []) out += t(" ingen", " none");
        for (i = 0; i < llGetListLength(top); i += 2)
            out += "\n" + (string)(i / 2 + 1) + ". " + llList2String(top, i + 1);
    }
    llLinksetDataWrite("pg:land", out);
    llMessageLinked(LINK_SET, STATUS, "landpage", NULL_KEY);
}

begin()
{
    gStep = 0;
    gLi = 0;
    gMax = 0;
    gArea = 0;
    gSeen = [];
    llSetTimerEvent(TICK);
}

step()
{
    integer end = gStep + PER_TICK;
    for (; gStep < end && gStep < 4096; ++gStep)
    {
        vector p = <(gStep % 64) * 4 + 2, (gStep / 64) * 4 + 2, 0>;
        list d = llGetParcelDetails(p, [PARCEL_DETAILS_ID, PARCEL_DETAILS_AREA, PARCEL_DETAILS_OWNER,
            PARCEL_DETAILS_GROUP]);
        string id = llList2String(d, 0);
        if (id != "")
        {
            integer n = number(id);
            if (llListFindList(gSeen, [n]) == -1)
            {
                gSeen += [n];
                integer li = llGetParcelPrimCount(p, PARCEL_COUNT_TOTAL, FALSE);
                integer most = llGetParcelMaxPrims(p, FALSE);
                integer area = llList2Integer(d, 1);
                key owner = llList2Key(d, 2);
                gLi += li;
                gMax += most;
                gArea += area;
                llLinksetDataWrite("L:" + (string)n, llDumpList2String([(integer)p.x, (integer)p.y, area, li, most,
                    hash(owner), owner == llList2Key(d, 3)], "|"));
            }
        }
    }
    if (gStep < 4096) return;
    // the pass is done: parcels that are gone (joined) lose their line
    list ks = llLinksetDataFindKeys("^L:", 0, 0);
    integer i;
    for (i = 0; i < llGetListLength(ks); ++i)
        if (llListFindList(gSeen, [(integer)llGetSubString(llList2String(ks, i), 2, -1)]) == -1)
            llLinksetDataDelete(llList2String(ks, i));
    llLinksetDataWrite("land", llDumpList2String([llGetListLength(gSeen), gLi, gMax, gArea,
        (integer)llGetEnv("region_max_prims"), llGetEnv("region_object_bonus"), gArea >= 65536,
        llGetUnixTime()], "|"));
    gStep = -1;
    gSeen = [];
    llSetTimerEvent(0.0);
    llMessageLinked(LINK_SET, STATUS, "land", NULL_KEY);
}

default
{
    state_entry()
    {
        hash(llGetOwner());     // makes the salt when there is none yet
    }

    changed(integer c)
    {
        // a new owner gets a new salt, so the hashes of the old owner's exports cannot be matched
        if (c & CHANGED_OWNER)
        {
            llLinksetDataDelete("cfg:salt");
            llResetScript();
        }
        if (c & CHANGED_REGION)
        {
            gStep = -1;
            llSetTimerEvent(0.0);
        }
    }

    link_message(integer from, integer num, string msg, key id)
    {
        if (num != CMD) return;
        if (msg == "land" && gStep < 0) begin();
        else if (msg == "landpage") page();
        else if (msg == "reset")
        {
            gStep = -1;
            gSeen = [];
            llSetTimerEvent(0.0);
        }
    }

    timer()
    {
        if (gStep >= 0) step();
        else llSetTimerEvent(0.0);
    }
}
