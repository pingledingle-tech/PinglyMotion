// Pingle Sim Analyzer 1.2 - scanner (simscan_core.lsl)
// Free to use, copy, change and give away. Credit: Pingle. Licence: see LICENSE.txt.
//
// Reads only. This script never changes, returns or deletes anything in the region.
// It looks at objects with sensors, reads their details with llGetObjectDetails and keeps
// what it learns in the HUD's OWN linkset data. The menu script (simscan_ui.lsl) shows it.
//
// Linkset data used (all inside this HUD):
//   o:<key>   one object: name|owner#|creator#|x|y|z|scripts|running|time_us|peak_us|mem_kb|li|prims|rezdate|flags|first|last|dup|parcel#
//   p:<n>     person key number n (owners and creators), P:<key> -> n, "pn" = how many
//   d:<id>    duplicates: count|name  (same name and same creator)
//   c:<cell>  coverage of an 8 x 8 grid of 32 m squares: state|bands|bands2, state 1 = scanned, 2 = scanned but the
//             scan was full; bands = bit b set when the height 64*b .. 64*b+64 m was inside the sensor (0-2047 m),
//             bands2 the same for 2048-4095 m
//   l:<parcel key> -> parcel number n; L:<n> and "land" are written by simscan_land.lsl
//   x:<8 hex>  an object already exported and taken out of the HUD (simscan_export.lsl), so it is not read again
//   r:<i>     region samples (ring of 24): fps|dilation|avatars|unix ; "ri" = next slot
//   av        avatars now: count|scripts|time_us|max_time_us|max_mem_kb
//   cfg:levels  tour heights, metres; 0 = near the ground (default "0")
//   round, run (1 = scanning), tour, gone, full, status

integer CMD = 7100;        // link message from the menu script
integer STATUS = 7101;     // link message to the menu script
float   TICK = 5.0;        // the timer; every step does a little and waits
integer SCAN_EVERY = 4;    // a sensor round every 4 ticks (20 s) while scanning
integer BATCH = 8;         // objects read per tick
integer SAMPLE_EVERY = 12; // region sample, avatars: every 12 ticks (60 s)
integer LAND_EVERY = 60;   // parcels: every 60 ticks (5 min), done by simscan_land.lsl
integer EXPORT = 7102;     // link message to simscan_export.lsl: "flush" when the HUD's memory is nearly full
integer KEEP_FREE = 6000;  // stop storing objects without scripts below this many free bytes
integer STOP_FREE = 1500;  // stop storing new objects below this

integer gRun;              // scanning on or off
integer gTicks;
integer gRound;
list    gPending;          // keys found by the sensors, not read yet
integer gSensorStep;       // 0 = idle, 1..3 = which sensor of the round runs next
float   gFullFar;          // the nearest edge of a full scan in this round
integer gRoundFull;        // TRUE when a scan of this round found as many as the sensor can give
integer gRecheck;          // where the next re-read of known objects starts

// tour
integer gTour;             // 0 off, 1..gTourLast point number, 999 = going back
integer gTourLast;         // 25 points times the number of heights
list    gLevels;           // the tour's heights
vector  gTourStart;
float   gTourLift;         // metres above the ground at the start, kept on every point
integer gTourWait;
integer gTourSkipped;
vector  gTourTarget;

say(string s) { llOwnerSay(s); }

string gLastStatus;

status()
{
    string s = (string)gRun + "|" + (string)gTour + "|" + (string)gRound
        + "|" + (string)llGetListLength(gPending) + "|" + (string)gTourSkipped + "|" + (string)gTourLast;
    if (s == gLastStatus) return;
    gLastStatus = s;
    llLinksetDataWrite("status", s);
    llMessageLinked(LINK_SET, STATUS, "status", NULL_KEY);
}

integer person(key k)
{
    if (k == NULL_KEY) return 0;
    string n = llLinksetDataRead("P:" + (string)k);
    if (n != "") return (integer)n;
    integer c = (integer)llLinksetDataRead("pn") + 1;
    llLinksetDataWrite("pn", (string)c);
    llLinksetDataWrite("p:" + (string)c, (string)k);
    llLinksetDataWrite("P:" + (string)k, (string)c);
    return c;
}

string clean(string s)
{
    s = llDumpList2String(llParseStringKeepNulls(s, ["|"], []), "/");
    return llGetSubString(s, 0, 31);
}

string dupId(string name, integer creator)
{
    return "d:" + llGetSubString(llMD5String(name + "#" + (string)creator, 0), 0, 7);
}

dupAdd(string id, string name, integer step)
{
    list d = llParseStringKeepNulls(llLinksetDataRead(id), ["|"], []);
    integer n = llList2Integer(d, 0) + step;
    if (n <= 0) llLinksetDataDelete(id);
    else llLinksetDataWrite(id, (string)n + "|" + name);
}

// the 64 m height bands that lie wholly between lo and hi, as two bit masks (0-2047 m, 2048-4095 m)
list bands(float lo, float hi)
{
    integer a;
    integer b;
    integer i;
    for (i = 0; i < 64; ++i)
        if (i * 64 >= lo && i * 64 + 64 <= hi)
        {
            if (i < 32) a = a | (1 << i);
            else b = b | (1 << (i - 32));
        }
    return [a, b];
}

// v: how far up and down from the scan's height the sensor surely saw at the square's centre
markCell(vector p, integer full, float z, float v)
{
    if (p.x < 0 || p.y < 0 || p.x >= 256 || p.y >= 256) return;
    string k = "c:" + (string)((integer)(p.x / 32) + 8 * (integer)(p.y / 32));
    list c = llParseStringKeepNulls(llLinksetDataRead(k), ["|"], []);
    integer now = llList2Integer(c, 0);
    if (now == 0 || (now == 2 && !full)) now = 1 + full;
    list b = bands(z - v, z + v);
    llLinksetDataWrite(k, llDumpList2String([now, llList2Integer(c, 1) | llList2Integer(b, 0),
        llList2Integer(c, 2) | llList2Integer(b, 1)], "|"));
}

// marks every 32 m square whose centre is inside the radius the scan surely saw
cover(vector at, float radius, integer full)
{
    integer i;
    for (i = 0; i < 64; ++i)
    {
        vector c = <(i % 8) * 32 + 16, (i / 8) * 32 + 16, at.z>;
        float h = llVecDist(c, at);
        if (h <= radius) markCell(c, full, at.z, llSqrt(radius * radius - h * h));
    }
    if (full) markCell(at, TRUE, at.z, 0.0);
}

// the parcel's number in this HUD (simscan_land.lsl gives the same numbers)
integer parcelOf(vector p)
{
    string id = llList2String(llGetParcelDetails(p, [PARCEL_DETAILS_ID]), 0);
    if (id == "") return 0;
    string n = llLinksetDataRead("l:" + id);
    if (n != "") return (integer)n;
    integer c = (integer)llLinksetDataRead("ln") + 1;
    llLinksetDataWrite("ln", (string)c);
    llLinksetDataWrite("l:" + id, (string)c);
    return c;
}

// reads one object and stores it; FALSE when it is no longer in the region
integer readObject(key k)
{
    list d = llGetObjectDetails(k, [OBJECT_NAME, OBJECT_OWNER, OBJECT_CREATOR, OBJECT_POS,
        OBJECT_TOTAL_SCRIPT_COUNT, OBJECT_RUNNING_SCRIPT_COUNT, OBJECT_SCRIPT_TIME,
        OBJECT_SCRIPT_MEMORY, OBJECT_PRIM_EQUIVALENCE, OBJECT_PRIM_COUNT, OBJECT_REZ_TIME,
        OBJECT_PHYSICS, OBJECT_TEMP_ON_REZ, OBJECT_GROUP, OBJECT_ATTACHED_POINT]);
    if (llGetListLength(d) < 15) return FALSE;
    if (llList2Integer(d, 14) != 0) return TRUE;           // worn by someone: not a region object
    string id = "o:" + (string)k;
    string old = llLinksetDataRead(id);
    integer scripts = llList2Integer(d, 4);
    if (old == "")
    {
        integer free = llLinksetDataAvailable();
        if (free < STOP_FREE || (scripts == 0 && free < KEEP_FREE))
        {
            // nearly full: the export script writes the stored objects to chat and takes them out
            // (only when there is something to take out: the marks of exported objects use room too)
            if (llLinksetDataRead("full") != "1" && llLinksetDataCountFound("^o:") >= 20)
                llMessageLinked(LINK_SET, EXPORT, "flush", NULL_KEY);
            llLinksetDataWrite("full", "1");
            return TRUE;
        }
    }
    list o = llParseStringKeepNulls(old, ["|"], []);
    string name = clean(llList2String(d, 0));
    key owner = llList2Key(d, 1);
    integer creator = person(llList2Key(d, 2));
    vector p = llList2Vector(d, 3);
    integer us = (integer)(llList2Float(d, 6) * 1000000.0);
    integer peak = llList2Integer(o, 9);
    if (us > peak) peak = us;
    integer flags = llList2Integer(d, 11) | (llList2Integer(d, 12) << 1);
    if (owner == llList2Key(d, 13)) flags = flags | 4;     // deeded to a group
    integer first = gRound;
    string dup = dupId(name, creator);
    if (old != "") first = llList2Integer(o, 15);
    else dupAdd(dup, name, 1);
    llLinksetDataWrite(id, llDumpList2String([name, person(owner), creator,
        (integer)p.x, (integer)p.y, (integer)p.z, scripts, llList2Integer(d, 5), us, peak,
        llList2Integer(d, 7) / 1024, llList2Integer(d, 8), llList2Integer(d, 9),
        llGetSubString(llList2String(d, 10), 0, 9), flags, first, gRound,
        llGetSubString(dup, 2, -1), parcelOf(p)], "|"));
    return TRUE;
}

forget(key k)
{
    string id = "o:" + (string)k;
    list o = llParseStringKeepNulls(llLinksetDataRead(id), ["|"], []);
    if (llGetListLength(o) > 17) dupAdd("d:" + llList2String(o, 17), llList2String(o, 0), -1);
    llLinksetDataDelete(id);
    llLinksetDataWrite("gone", (string)((integer)llLinksetDataRead("gone") + 1));
}

sensorRound()
{
    gSensorStep = 1;
    gFullFar = 96.0;
    gRoundFull = FALSE;
    ++gRound;
    llLinksetDataWrite("round", (string)gRound);
    nextSensor();
}

nextSensor()
{
    // scripted objects first, so the 32 places of a scan go to what can cause lag
    if (gSensorStep == 1) llSensor("", NULL_KEY, SCRIPTED | ACTIVE, 96.0, PI);
    else if (gSensorStep == 2) llSensor("", NULL_KEY, SCRIPTED | PASSIVE, 96.0, PI);
    else if (gSensorStep == 3) llSensor("", NULL_KEY, ACTIVE | PASSIVE, 96.0, PI);
    else
    {
        // the round is done: a full scan in any of its three sensors limits what was surely seen
        gSensorStep = 0;
        cover(llGetPos(), gFullFar, gRoundFull);
    }
}

sample()
{
    integer i = (integer)llLinksetDataRead("ri");
    list a = llGetAgentList(AGENT_LIST_REGION, []);
    integer n = llGetListLength(a);
    llLinksetDataWrite("r:" + (string)i, llDumpList2String([llRound(llGetRegionFPS() * 10) / 10.0,
        llRound(llGetRegionTimeDilation() * 1000) / 1000.0, n, llGetUnixTime()], "|"));
    llLinksetDataWrite("ri", (string)((i + 1) % 24));
    // what avatars wear, added up; no names or keys are kept
    integer scripts;
    integer us;
    integer top;
    integer mem;
    for (i = 0; i < n; ++i)
    {
        list d = llGetObjectDetails(llList2Key(a, i), [OBJECT_RUNNING_SCRIPT_COUNT,
            OBJECT_SCRIPT_TIME, OBJECT_SCRIPT_MEMORY]);
        integer t = (integer)(llList2Float(d, 1) * 1000000.0);
        scripts += llList2Integer(d, 0);
        us += t;
        if (t > top) top = t;
        if (llList2Integer(d, 2) / 1024 > mem) mem = llList2Integer(d, 2) / 1024;
    }
    llLinksetDataWrite("av", llDumpList2String([n, scripts, us, top, mem], "|"));
}

recheck()
{
    // read known objects again, a few per tick, so the numbers stay fresh
    list ks = llLinksetDataFindKeys("^o:", gRecheck, BATCH);
    integer n = llGetListLength(ks);
    if (n == 0) { gRecheck = 0; return; }
    integer i;
    integer goneHere;
    for (i = 0; i < n; ++i)
    {
        key k = (key)llGetSubString(llList2String(ks, i), 2, -1);
        if (!readObject(k)) { forget(k); ++goneHere; }
    }
    gRecheck += n - goneHere;
}

tourGo()
{
    ++gTour;
    if (gTour > gTourLast)
    {
        gTour = 999;
        gTourTarget = gTourStart;
    }
    else
    {
        integer i = (gTour - 1) % 25;
        vector p = <(i % 5) * 51.2 + 25.6, (i / 5) * 51.2 + 25.6, 0>;
        vector here = llGetPos();
        float ground = llGround(p - here);
        float water = llWater(p - here);
        if (water > ground) ground = water;
        float z = llList2Float(gLevels, (gTour - 1) / 25);
        if (z < ground + gTourLift) z = ground + gTourLift;   // 0 and heights under the ground: near the ground
        if (z > 4000.0) z = 4000.0;
        p.z = z;
        gTourTarget = p;
    }
    gTourWait = 0;
    llTeleportAgent(llGetOwner(), "", gTourTarget, gTourTarget + <1, 0, 0>);
    status();
}

tourBegin()
{
    if (llGetAgentInfo(llGetOwner()) & AGENT_SITTING)
    {
        say("Stand up first: a sitting avatar cannot be moved. / Reis deg opp først.");
        return;
    }
    // the heights to visit (cfg:levels, metres, separated by spaces or commas; at most 8)
    list words = llParseString2List(llLinksetDataRead("cfg:levels"), [" ", ","], []);
    integer i;
    gLevels = [];
    for (i = 0; i < llGetListLength(words) && i < 8; ++i) gLevels += [(float)llList2String(words, i)];
    if (gLevels == []) gLevels = [0.0];
    // heights in the air need a flying avatar, else it falls between the points
    if (llListStatistics(LIST_STAT_MAX, gLevels) > 0 && !(llGetAgentInfo(llGetOwner()) & AGENT_FLYING))
    {
        say("Fly first (heights in the air). / Fly først (høyder i lufta).");
        return;
    }
    gTourStart = llGetPos();
    float ground = llGround(ZERO_VECTOR);
    gTourLift = gTourStart.z - ground;
    if (gTourLift < 2.0) gTourLift = 2.0;
    gTourLast = 25 * llGetListLength(gLevels);
    gTour = 0;
    gTourSkipped = 0;
    gRun = TRUE;
    llLinksetDataWrite("run", "1");
    tourGo();
}

tourTick()
{
    ++gTourWait;
    if (gTourWait == 1) return;                 // let the teleport land
    if (gTour == 999)
    {
        gTour = 0;
        llLinksetDataWrite("tour", "done|" + (string)gTourSkipped);
        say("Tour done. / Turen er ferdig.");
        status();
        return;
    }
    if (gTourWait == 2)
    {
        if (llVecDist(llGetPos(), gTourTarget) > 30.0)
        {
            ++gTourSkipped;                    // landing point, ban line or no access: skip it
            tourGo();
            return;
        }
        sensorRound();
        return;
    }
    if (gSensorStep == 0 && llGetListLength(gPending) == 0) tourGo();
}

stopAll()
{
    gRun = FALSE;
    llLinksetDataWrite("run", "0");
    if (gTour != 0 && gTour != 999)
    {
        gTour = 999;
        gTourTarget = gTourStart;
        llTeleportAgent(llGetOwner(), "", gTourStart, gTourStart + <1, 0, 0>);
    }
}

default
{
    state_entry()
    {
        gRound = (integer)llLinksetDataRead("round");
        gRun = (integer)llLinksetDataRead("run");
        llSetTimerEvent(TICK);
        status();
    }

    on_rez(integer p)
    {
        gTour = 0;
        gPending = [];
        gSensorStep = 0;
        status();
    }

    changed(integer c)
    {
        if (c & CHANGED_OWNER) llResetScript();
        if (c & CHANGED_REGION)
        {
            // a new region: the old numbers belong to the old one, so stop and say so
            gRun = FALSE;
            gTour = 0;
            llLinksetDataWrite("run", "0");
            llMessageLinked(LINK_SET, STATUS, "region", NULL_KEY);
            status();
        }
    }

    link_message(integer from, integer num, string msg, key id)
    {
        if (num != CMD) return;
        if (msg == "on")
        {
            gRun = TRUE;
            llLinksetDataWrite("run", "1");
            gTicks = 0;
            sensorRound();
            llMessageLinked(LINK_SET, CMD, "land", NULL_KEY);   // simscan_land.lsl reads the parcels
        }
        else if (msg == "off") stopAll();
        else if (msg == "scan") sensorRound();
        else if (msg == "tour") llRequestPermissions(llGetOwner(), PERMISSION_TELEPORT);
        else if (msg == "reset")
        {
            gRun = FALSE;
            gTour = 0;
            gPending = [];
            gRound = 0;
            gRecheck = 0;
            status();
        }
        status();
    }

    run_time_permissions(integer p)
    {
        if (p & PERMISSION_TELEPORT) tourBegin();
        else say("No permission to move you, so no tour. / Ingen tillatelse, ingen tur.");
    }

    sensor(integer n)
    {
        integer i;
        float far;
        vector me = llGetPos();
        for (i = 0; i < n; ++i)
        {
            key k = llDetectedKey(i);
            float dist = llVecDist(me, llDetectedPos(i));
            if (dist > far) far = dist;
            if (llListFindList(gPending, [k]) == -1 && llLinksetDataRead("o:" + (string)k) == ""
                && llLinksetDataRead("x:" + llGetSubString((string)k, 0, 7)) == "")
                gPending += [k];
        }
        // a full scan may hide more: only the area up to the farthest object found is surely seen
        integer most = (integer)llLinksetDataRead("cfg:max");    // the sensor's limit, 32 since 2024
        if (most <= 0) most = 32;
        if (n >= most)
        {
            gRoundFull = TRUE;
            if (far < gFullFar) gFullFar = far;
        }
        ++gSensorStep;
        nextSensor();
    }

    no_sensor()
    {
        ++gSensorStep;
        nextSensor();
    }

    timer()
    {
        ++gTicks;
        integer i;
        integer n = llGetListLength(gPending);
        if (n > BATCH) n = BATCH;
        for (i = 0; i < n; ++i) readObject(llList2Key(gPending, i));
        if (n) gPending = llDeleteSubList(gPending, 0, n - 1);
        if (gTour) { tourTick(); status(); return; }
        if (!gRun) { if (n) status(); return; }
        if (gTicks % SCAN_EVERY == 0 && gSensorStep == 0) sensorRound();
        else if (n == 0) recheck();
        if (gTicks % SAMPLE_EVERY == 1) sample();
        if (gTicks % LAND_EVERY == 2) llMessageLinked(LINK_SET, CMD, "land", NULL_KEY);
        status();
    }
}
