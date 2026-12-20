// Pingle Sim Analyzer 1.2 - export (simscan_export.lsl)
// Free to use, copy, change and give away. Credit: Pingle. Licence: see LICENSE.txt.
//
// Reads only. Writes what the HUD has stored as SLM lines in local chat that only you see
// (format: tools/slmeasure/FORMAT.md in the PinglyMotion repository, "Sim analyser lines").
// Save them with the viewer's chat log; slmformat.py reads them and joins several exports.
//
// "report" (the menu's AI report): the numbers and a text for an AI, as in version 1.0.
// "all"   (the menu's Export): every stored object, the parcels and the coverage, as one part; the HUD keeps them.
// "flush" (the scanner, when the HUD's memory is nearly full): the same, and then the objects are taken out of
//         the HUD. A short mark x:<first 8 characters of the key> stays, so they are not read again, and their
//         numbers are added to "xt" and "xl:<parcel>" so the pages still count them.
//
// Every object row has the object's key, so rows from several exports can be joined without guessing.
// Owners and creators are a short hash (8 hex characters of SHA-256 of a salt made in this HUD and the key):
// the same person has the same hash in every export of this HUD, and the hash is never a name or a key.
//
// Linkset data: xid (export id: the time of the first export since Clear), xp (parts written), xt, xl:<n>, x:<8 hex>

integer STATUS = 7101;
integer EXPORT = 7102;
string  VERSION = "2";       // the version of the sim analyser lines in FORMAT.md (2: SA, SW and SN lines added)
string  TAG = "simscan";
integer CHUNK = 1000;      // bytes in one chat message (a message holds at most 1024)

string  gOut;              // lines waiting to be said

// bytes of a text in UTF-8 (names can hold letters that take 2-4 bytes)
integer bytes(string s)
{
    string b = llStringToBase64(s);
    integer n = llStringLength(b) / 4 * 3;
    if (llGetSubString(b, -2, -1) == "==") n -= 2;
    else if (llGetSubString(b, -1, -1) == "=") n -= 1;
    return n;
}

line(string s)
{
    if (gOut != "" && bytes(gOut) + bytes(s) + 1 > CHUNK)
    {
        llOwnerSay(gOut);
        llSleep(0.2);
        gOut = "";
    }
    if (gOut != "") gOut += "\n";
    gOut += s;
}

done()
{
    if (gOut != "") llOwnerSay(gOut);
    gOut = "";
}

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

string person(integer n)
{
    if (n <= 0) return "-";
    return hash((key)llLinksetDataRead("p:" + (string)n));
}

integer daysFromCivil(integer y, integer m, integer d)
{
    if (m <= 2) y -= 1;
    integer era = y / 400;
    integer yoe = y - era * 400;
    integer doy = (153 * ((m + 9) % 12) + 2) / 5 + d - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

integer dayOf(string date)
{
    if (llStringLength(date) < 10) return -1;
    return daysFromCivil((integer)llGetSubString(date, 0, 3), (integer)llGetSubString(date, 5, 6),
        (integer)llGetSubString(date, 8, 9));
}

addTo(string k, list add)
{
    list now = llParseStringKeepNulls(llLinksetDataRead(k), ["|"], []);
    integer i;
    for (i = 0; i < llGetListLength(add); ++i)
        now = llListReplaceList(now, [llList2Integer(now, i) + llList2Integer(add, i)], i, i);
    llLinksetDataWrite(k, llDumpList2String(now, "|"));
}

export(integer takeOut)
{
    integer part = (integer)llLinksetDataRead("xp") + 1;
    llLinksetDataWrite("xp", (string)part);
    string xid = llLinksetDataRead("xid");
    if (xid == "")
    {
        xid = (string)llGetUnixTime();
        llLinksetDataWrite("xid", xid);
    }
    line("SLM|SH|" + VERSION + "|" + TAG + "|" + xid + "|" + (string)part + "|key,name,owner,creator,parcel,x,y,z,"
        + "scripts,running,time_us,peak_us,mem_kb,li,prims,rez_date,flags,first_round,last_round");
    list l = llParseStringKeepNulls(llLinksetDataRead("land"), ["|"], []);
    line("SLM|SG|" + TAG + "|" + llDumpList2String([llGetUnixTime(), llDumpList2String(llParseStringKeepNulls(
        llGetEnv("region_product_name"), [",", "|"], []), " "), llGetEnv("region_max_prims"),
        llGetEnv("region_object_bonus"), llList2String(l, 0), llList2String(l, 1), llList2String(l, 2),
        llList2String(l, 3), llList2String(l, 6), llLinksetDataRead("round"), llLinksetDataRead("gone")], ","));
    integer i;
    // parcels: their number in this HUD and their key, so exports from before and after a Clear can be joined
    list ks = llLinksetDataFindKeys("^l:", 0, 0);
    for (i = 0; i < llGetListLength(ks); ++i)
    {
        string n = llLinksetDataRead(llList2String(ks, i));
        string p = llLinksetDataRead("L:" + n);
        if (p != "") line("SLM|SP|" + TAG + "|" + n + "," + llGetSubString(llList2String(ks, i), 2, -1) + ","
            + llDumpList2String(llParseStringKeepNulls(p, ["|"], []), ","));
    }
    for (i = 0; i < 64; ++i)
    {
        string c = llLinksetDataRead("c:" + (string)i);
        if (c != "")
        {
            list v = llParseStringKeepNulls(c, ["|"], []);
            line("SLM|SC|" + TAG + "|" + (string)i + "," + (string)llList2Integer(v, 0) + ","
                + (string)llList2Integer(v, 1) + "," + (string)llList2Integer(v, 2));
        }
    }
    // what avatars wear (simscan_people.lsl): numbers only, ranked, the time of the reading last
    list va = llParseStringKeepNulls(llLinksetDataRead("va"), ["|"], []);
    list worn = llParseString2List(llList2String(va, 2), [";"], []);
    for (i = 0; i < llGetListLength(worn); ++i)
        line("SLM|SA|" + TAG + "|" + (string)(i + 1) + "," + llList2String(worn, i) + "," + llList2String(va, 0));
    // owner mode (simscan_people.lsl): the pass, then the land impact of every owner on every parcel read
    string own = llLinksetDataRead("own");
    if (own != "") line("SLM|SN|" + TAG + "|" + llDumpList2String(llParseStringKeepNulls(own, ["|"], []), ","));
    ks = llLinksetDataFindKeys("^w:", 0, 0);
    for (i = 0; i < llGetListLength(ks); ++i)
    {
        list w = llParseString2List(llLinksetDataRead(llList2String(ks, i)), [","], []);
        integer j;
        for (j = 0; j < llGetListLength(w); ++j)
            line("SLM|SW|" + TAG + "|" + llGetSubString(llList2String(ks, i), 2, -1) + ","
                + llDumpList2String(llParseStringKeepNulls(llList2String(w, j), [":"], []), ","));
    }
    integer rows;
    integer today = dayOf(llGetDate());
    list t = [0, 0, 0, 0, 0, 0, 0, 0];
    integer start;
    ks = llLinksetDataFindKeys("^o:", 0, 20);
    while (llGetListLength(ks))
    {
        integer n = llGetListLength(ks);
        for (i = 0; i < n; ++i)
        {
            string id = llList2String(ks, i);
            list o = llParseStringKeepNulls(llLinksetDataRead(id), ["|"], []);
            if (llGetListLength(o) < 17 || !takeOut) ++start;    // kept: the next page starts after it
            if (llGetListLength(o) >= 17)
            {
                ++rows;
                line("SLM|SO|" + TAG + "|" + llDumpList2String([llGetSubString(id, 2, -1),
                    llDumpList2String(llParseStringKeepNulls(llList2String(o, 0), [","], []), ";"),
                    person(llList2Integer(o, 1)), person(llList2Integer(o, 2)), llList2Integer(o, 18),
                    llList2String(o, 3), llList2String(o, 4), llList2String(o, 5), llList2String(o, 6),
                    llList2String(o, 7), llList2String(o, 8), llList2String(o, 9), llList2String(o, 10),
                    llList2String(o, 11), llList2String(o, 12), llList2String(o, 13), llList2String(o, 14),
                    llList2String(o, 15), llList2String(o, 16)], ","));
                if (takeOut)
                {
                    integer s = llList2Integer(o, 6);
                    integer d = dayOf(llList2String(o, 13));
                    t = [llList2Integer(t, 0) + 1, llList2Integer(t, 1) + (s > 0), llList2Integer(t, 2) + s,
                        llList2Integer(t, 3) + llList2Integer(o, 7), llList2Integer(t, 4) + llList2Integer(o, 8),
                        llList2Integer(t, 5) + llList2Integer(o, 10), llList2Integer(t, 6) + llList2Integer(o, 11),
                        llList2Integer(t, 7) + (d >= 0 && today - d >= 365)];
                    if (llList2Integer(o, 18) > 0) addTo("xl:" + llList2String(o, 18), [llList2Integer(o, 11)]);
                    llLinksetDataWrite("x:" + llGetSubString(id, 2, 9), (string)part);
                    llLinksetDataDelete(id);
                }
            }
        }
        ks = llLinksetDataFindKeys("^o:", start, 20);
    }
    line("SLM|SE|" + TAG + "|" + xid + "|" + (string)part + "|" + (string)rows + "|" + (string)takeOut);
    done();
    if (takeOut)
    {
        addTo("xt", t);
        llLinksetDataDelete("full");
    }
    llMessageLinked(LINK_SET, STATUS, "export", NULL_KEY);
}

// ---- the AI report (the menu's Report > AI report); the menu script writes the totals to rep:t and rep:r ----

integer gEn;
integer gNames;
list    gOwnerSeen;

string t(string no, string en) { if (gEn) return en; return no; }

string ms(integer us)
{
    string s = (string)(us / 1000) + ".";
    string f = (string)(1000 + us % 1000);
    return s + llGetSubString(f, 1, 3);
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

send(string block)
{
    llOwnerSay(block);
    llSleep(0.3);
}

report()
{
    gEn = (integer)llLinksetDataRead("cfg:lang");
    gNames = (integer)llLinksetDataRead("cfg:names");
    gOwnerSeen = [];
    integer now = dayOf(llGetDate());
    send("=== Pingle Sim Analyzer 1.2 report ===\n" + t(
        "KI: Du er en hjelpsom rådgiver for en Second Life-region. Under er tall fra en HUD som bare leser. Ranger de 10 objektene som bør ses på først for mindre lag og rot, med kort grunn for hver (høy scripttid, mange script, mye minne, gammelt og glemt, dubletter, eier ikke her). Si hva som er usikkert: tallene er et øyeblikksbilde, vedlegg og spare time er ikke med. Foreslå aldri å slette andres ting uten eierens samtykke. Svar på norsk, enkelt.",
        "AI: You are a helpful adviser for a Second Life region. Below are numbers from a read-only HUD. Rank the 10 objects to look at first for less lag and clutter, with a short reason for each (high script time, many scripts, much memory, old and forgotten, duplicates, owner not here). Say what is uncertain: the numbers are a snapshot, attachments and spare time are not included. Never suggest deleting other people's things without the owner's consent. Answer in plain English."));
    send(llLinksetDataRead("rep:t"));
    send(llLinksetDataRead("rep:r"));
    llLinksetDataDelete("rep:t");
    llLinksetDataDelete("rep:r");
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
            // days since the rez date; -1 without a date (then never "old")
            integer age = -1;
            integer d0 = dayOf(llList2String(o, 13));
            if (d0 >= 0) age = now - d0;
            if (llList2Integer(o, 6) > 0 || age >= 365)
            {
                ++rows;
                integer here = 1;
                if (!(llList2Integer(o, 14) & 4)) here = ownerHere(llList2Integer(o, 1));
                list d = llParseStringKeepNulls(llLinksetDataRead("d:" + llList2String(o, 17)), ["|"], []);
                string row = llDumpList2String([rows, llDumpList2String(llParseStringKeepNulls(llList2String(o, 0), [","], []), ";"),
                    who(llList2Integer(o, 1)), here, llList2String(o, 6), llList2String(o, 7), ms(llList2Integer(o, 8)),
                    ms(llList2Integer(o, 9)), llList2String(o, 10), llList2String(o, 11), llList2String(o, 12),
                    llList2String(o, 13), age, llList2String(o, 3), llList2String(o, 4), llList2String(o, 5),
                    llList2String(o, 14), llList2Integer(d, 0)], ",");
                if (llStringLength(block) + llStringLength(row) > 900) { send(block); block = ""; }
                else block += "\n";
                block += row;
            }
        }
        start += llGetListLength(ks);
        ks = llLinksetDataFindKeys("^o:", start, 30);
    }
    send(block + "\n#flags: 1 physics, 2 temporary, 4 group owned; dup = copies with same name and creator\n=== end ("
        + (string)rows + " rows) ===");
}

default
{
    link_message(integer from, integer num, string msg, key id)
    {
        if (num == EXPORT && msg == "all") export(FALSE);
        else if (num == EXPORT && msg == "flush") export(TRUE);
        else if (num == EXPORT && msg == "report") report();
    }
}

// pinglyscript-ignore: script-economy (the export is its own script on purpose: it has its own memory)
