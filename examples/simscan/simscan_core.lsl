// Pingle Sim Analyzer 1.0 - scanner (simscan_core.lsl)
// Free to use, copy, change and give away. Credit: Pingle. Licence: see LICENSE.txt.
//
// Reads only. This script never changes, returns or deletes anything in the region.
// It looks at objects with sensors, reads their details with llGetObjectDetails and keeps
// what it learns in the HUD's OWN linkset data. The menu script (simscan_ui.lsl) shows it.
//
// Linkset data used (all inside this HUD):
//   o:<key>   one object: name|owner#|creator#|x|y|z|scripts|running|time_us|peak_us|mem_kb|li|prims|rezdate|flags|first|last|dup
//   p:<n>     person key number n (owners and creators), P:<key> -> n, "pn" = how many
//   d:<id>    duplicates: count|name  (same name and same creator)
//   c:<cell>  coverage of an 8 x 8 grid of 32 m squares: 1 = scanned, 2 = scanned but the scan was full
//   r:<i>     region samples (ring of 24): fps|dilation|avatars|unix ; "ri" = next slot
//   av        avatars now: count|scripts|time_us|max_time_us|max_mem_kb
//   land      parcels|li_used|li_max
//   round, run (1 = scanning), tour, gone, full, status

integer CMD = 7100;        // link message from the menu script
integer STATUS = 7101;     // link message to the menu script
float   TICK = 5.0;        // the timer; every step does a little and waits
integer SCAN_EVERY = 4;    // a sensor round every 4 ticks (20 s) while scanning
integer BATCH = 8;         // objects read per tick
integer SAMPLE_EVERY = 12; // region sample, avatars: every 12 ticks (60 s)
integer LAND_EVERY = 60;   // parcels: every 60 ticks (5 min)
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
integer gLandStep = -1;    // -1 idle, 0..63 parcel grid point
list    gParcelIds;
integer gLandLi;
integer gLandMax;

// tour
integer gTour;             // 0 off, 1..25 point number, 99 = going back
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
        + "|" + (string)llGetListLength(gPending) + "|" + (string)gTourSkipped;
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

markCell(vector p, integer full)
{
    if (p.x < 0 || p.y < 0 || p.x >= 256 || p.y >= 256) return;
    string k = "c:" + (string)((integer)(p.x / 32) + 8 * (integer)(p.y / 32));
    integer now = (integer)llLinksetDataRead(k);
    if (now == 0 || (now == 2 && !full)) llLinksetDataWrite(k, (string)(1 + full));
}

// marks every 32 m square whose centre is inside the radius the scan surely saw
cover(vector at, float radius, integer full)
{
    integer i;
    for (i = 0; i < 64; ++i)
    {
        vector c = <(i % 8) * 32 + 16, (i / 8) * 32 + 16, at.z>;
        if (llVecDist(c, at) <= radius) markCell(c, full);
    }
    if (full) markCell(at, TRUE);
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
        llGetSubString(dup, 2, -1)], "|"));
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

landStep()
{
    // 64 points, 8 per tick: find each parcel once and ask how much it holds
    integer end = gLandStep + 8;
    for (; gLandStep < end && gLandStep < 64; ++gLandStep)
    {
        vector p = <(gLandStep % 8) * 32 + 16, (gLandStep / 8) * 32 + 16, 0>;
        string id = llList2String(llGetParcelDetails(p, [PARCEL_DETAILS_ID]), 0);
        if (id != "" && llListFindList(gParcelIds, [id]) == -1)
        {
            gParcelIds += [id];
            gLandLi += llGetParcelPrimCount(p, PARCEL_COUNT_TOTAL, FALSE);
            gLandMax += llGetParcelMaxPrims(p, FALSE);
        }
    }
    if (gLandStep >= 64)
    {
        llLinksetDataWrite("land", llDumpList2String([llGetListLength(gParcelIds), gLandLi, gLandMax], "|"));
        gLandStep = -1;
        gParcelIds = [];
    }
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
    if (gTour > 25)
    {
        gTour = 99;
        gTourTarget = gTourStart;
    }
    else
    {
        integer i = gTour - 1;
        vector p = <(i % 5) * 51.2 + 25.6, (i / 5) * 51.2 + 25.6, 0>;
        vector here = llGetPos();
        float ground = llGround(p - here);
        float water = llWater(p - here);
        if (water > ground) ground = water;
        p.z = ground + gTourLift;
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
    gTourStart = llGetPos();
    float ground = llGround(ZERO_VECTOR);
    gTourLift = gTourStart.z - ground;
    if (gTourLift < 2.0) gTourLift = 2.0;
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
    if (gTour == 99)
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
    if (gTour != 0 && gTour != 99)
    {
        gTour = 99;
        gTourTarget = gTourStart;
        llTeleportAgent(llGetOwner(), "", gTourStart, gTourStart + <1, 0, 0>);
    }
    status();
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
        if (msg == "on") { gRun = TRUE; llLinksetDataWrite("run", "1"); gTicks = 0; sensorRound(); }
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
        else if (msg == "land") { gLandStep = 0; gLandLi = 0; gLandMax = 0; gParcelIds = []; }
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
            if (llListFindList(gPending, [k]) == -1 && llLinksetDataRead("o:" + (string)k) == "")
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
        if (gLandStep >= 0) landStep();
        if (!gRun) { if (n) status(); return; }
        if (gTicks % SCAN_EVERY == 0 && gSensorStep == 0) sensorRound();
        else if (n == 0) recheck();
        if (gTicks % SAMPLE_EVERY == 1) sample();
        if (gTicks % LAND_EVERY == 2) { gLandStep = 0; gLandLi = 0; gLandMax = 0; gParcelIds = []; }
        status();
    }
}
