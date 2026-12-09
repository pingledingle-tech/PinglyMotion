/*
 * PinglyMotion - tests for the LSL functions of the WP-08 gap job (builtins_gap.cpp), group by group.
 *
 * Group 1: llLinear2sRGB, llsRGB2Linear, the notecard reads from the cache (llGetNotecardLineSync, llFindNotecardTextSync,
 * llFindNotecardTextCount), protected Linkset Data, the link sound functions and the render materials.
 *
 * Every expected value is exact. The numbers of the colour curve were computed outside the program with Python; the
 * match positions of llFindNotecardTextSync follow what the rezless project measured in Second Life (MIT, see
 * CREDITS.md): line and column count from 1. What the sandbox only simulates is named so in reference/lsl/known.txt.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QJsonArray>
#include <QJsonDocument>
#include <QTest>

#include "scriptlab/lsl/builtins.h"
#include "lslgap_rsa_testdata.h"
#include "scriptlab/lsl/control.h"

using namespace lsl;

class LslGapTest : public QObject
{
  Q_OBJECT

  private slots:
    void group1FunctionsRun();
    void colourConversion();
    void notecardSyncNeedsTheCache();
    void notecardSyncReads();
    void notecardTextSearch();
    void notecardTextCount();
    void protectedLinksetData();
    void protectedDataAndEvents();
    void deleteFoundSkipsProtected();
    void countFound();
    void linkSoundIsRecorded();
    void renderMaterials();
    void group2FunctionsRun();
    void sunAndMoonFollowTheClock();
    void sunMatchesTheOlderFunction();
    void dayCycleReads();
    void environmentReadsAndSets();
    void environmentRuleErrors();
    void environmentLevels();
    void environmentReplace();
    void agentEnvironment();
    void groundTexture();
    void group3FunctionsRun();
    void sitFlags();
    void sitOnLink();
    void viewerAndWorld();
    void worldPosToHud();
    void parcelForSale();
    void experienceFunctions();
    void inventoryFunctions();
    void rezWithParams();
    void objectLinkKey();
    void rsaSigns();
    void rsaRefuses();
    void rsaVerifies();
    void damageInput();
    void damageSelf();
    void damageNoHandler();
    void healthOfOthers();
    void damageBetweenObjects();
    void giveAgentInventoryRules();
    void attachedListFiltered();
    void gameControl();
    void newInputsRefuse();

  private:
    static QJsonObject run(const QString& body, const QJsonObject& extra = QJsonObject(), const QString& events = QString());
    static QStringList lines(const QString& body, const QJsonObject& extra = QJsonObject(), const QString& events = QString());
    static QStringList entries(const QJsonObject& answer, const QString& type);
};

QJsonObject LslGapTest::run(const QString& body, const QJsonObject& extra, const QString& events)
{
  const QString source = "say(string s) { llOwnerSay(s); }\ndefault { state_entry() {\n" + body + "\n}\n" + events + "\n}";
  QJsonObject request{{"command", "lsl_run"}, {"source", source}, {"seconds", 1}};
  for (auto it = extra.begin(); it != extra.end(); ++it) request[it.key()] = it.value();
  return Control::run(request);
}

QStringList LslGapTest::lines(const QString& body, const QJsonObject& extra, const QString& events)
{
  const QJsonObject a = run(body, extra, events);
  if (!a["ok"].toBool())
  {
    QString why = a["error"].toString();
    for (const QJsonValue& e : a["errors"].toArray()) why += " | " + e.toObject()["message"].toString();
    return QStringList{"NOT OK: " + why};
  }
  QStringList out;
  for (const QJsonValue& v : a["log"].toArray())
  {
    const QJsonObject e = v.toObject();
    const QString type = e["type"].toString();
    if (type == "owner_say") out << e["text"].toString();
    else if (type == "unsupported" || type == "error" || type == "limit") out << "STOPPED: " + e["message"].toString();
  }
  return out;
}

QStringList LslGapTest::entries(const QJsonObject& answer, const QString& type)
{
  QStringList out;
  for (const QJsonValue& v : answer["log"].toArray())
  {
    QJsonObject e = v.toObject();
    if (e["type"].toString() != type) continue;
    e.remove("t");
    // the line of the call (job 1 of the 6 Dec script checker list) is tested in tst_lslworld
    if (e.value("type").toString() == QLatin1String("debug")) { e.remove("line"); e.remove("column"); }
    out << QString::fromUtf8(QJsonDocument(e).toJson(QJsonDocument::Compact));
  }
  return out;
}

void LslGapTest::group1FunctionsRun()
{
  for (const char* name : {"llLinear2sRGB", "llsRGB2Linear", "llGetNotecardLineSync", "llFindNotecardTextSync", "llFindNotecardTextCount",
                           "llLinksetDataWriteProtected", "llLinksetDataReadProtected", "llLinksetDataDeleteProtected",
                           "llLinksetDataCountFound", "llLinkPlaySound", "llLinkStopSound", "llLinkAdjustSoundVolume",
                           "llLinkSetSoundQueueing", "llLinkSetSoundRadius", "llSetRenderMaterial", "llSetLinkRenderMaterial",
                           "llGetRenderMaterial", "llIsLinkGLTFMaterial"})
  {
    const BuiltinFunction* f = Builtins::function(name);
    QVERIFY2(f != nullptr, name);
    QVERIFY2(f->supported, name);
  }
}

void LslGapTest::colourConversion()
{
  QCOMPARE(lines(R"lsl(
    say((string)llLinear2sRGB(<0.5, 0.002, -0.1>));
    say((string)llsRGB2Linear(<0.5, 0.02, -0.1>));
    say((string)llLinear2sRGB(ZERO_VECTOR) + " " + (string)llsRGB2Linear(<1, 1, 1>));
  )lsl"), QStringList({"<0.73536, 0.02584, -1.29200>", "<0.21404, 0.00155, -0.00774>", "<0.00000, 0.00000, 0.00000> <1.00000, 1.00000, 1.00000>"}));
}

static QJsonObject plainCard()
{
  // the text rezless used: the matches of "o" are on lines 2 and 3 (counted from 1)
  return QJsonObject{{"inventory", QJsonArray{QJsonObject{{"name", "plain"}, {"type", "notecard"},
                                                         {"lines", QJsonArray{"first line", "second X here", "third foo", "", "last"}}}}}};
}

void LslGapTest::notecardSyncNeedsTheCache()
{
  // nothing has read the card yet: NAK (a newline, code 21, a newline); a card that does not exist says so and gives NAK too
  const QStringList got = lines(R"lsl(
    string nak = "\n" + llChar(21) + "\n";
    say((string)(llGetNotecardLineSync("plain", 0) == nak));
    say((string)(llList2String(llFindNotecardTextSync("plain", "o", 0, 0, []), 0) == nak));
    say((string)(llGetNotecardLineSync("nope", 0) == nak));
    llGetNumberOfNotecardLines("plain");
    say(llGetNotecardLineSync("plain", 1));
  )lsl", plainCard());
  QCOMPARE(got, QStringList({"1", "1", "1", "second X here"}));
  const QJsonObject a = run(R"lsl(llGetNotecardLineSync("nope", 0);)lsl", plainCard());
  QCOMPARE(entries(a, "debug"), QStringList({R"({"channel":2147483647,"text":"Could not find notecard 'nope'.","type":"debug"})"}));
}

void LslGapTest::notecardSyncReads()
{
  const QStringList got = lines(R"lsl(
    llGetNotecardLine("plain", 0);
    say("[" + llGetNotecardLineSync("plain", 0) + "]");
    say("[" + llGetNotecardLineSync("plain", 3) + "]");
    say((string)(llGetNotecardLineSync("plain", 5) == EOF) + (string)(llGetNotecardLineSync("plain", -1) == EOF));
    say("[" + llGetNotecardLineSync("plain", 4) + "]");
  )lsl", plainCard());
  QCOMPARE(got, QStringList({"[first line]", "[]", "11", "[last]"}));
  // a card named by its key is found too
  const QJsonObject extra{{"inventory", QJsonArray{QJsonObject{{"name", "keyed"}, {"type", "notecard"}, {"key", "11111111-2222-4333-8444-555555555555"},
                                                    {"lines", QJsonArray{"x"}}}}}};
  QCOMPARE(lines(R"lsl(llGetNumberOfNotecardLines("keyed"); say(llGetNotecardLineSync("11111111-2222-4333-8444-555555555555", 0));)lsl", extra),
           QStringList({"x"}));
}

void LslGapTest::notecardTextSearch()
{
  // rezless measured {2,4,1, 3,8,1, 3,9,1} for "o" in this text: line and column count from 1; start skips matches
  const QStringList got = lines(R"lsl(
    llGetNumberOfNotecardLines("plain");
    say(llList2CSV(llFindNotecardTextSync("plain", "o", 0, 0, [])));
    say(llList2CSV(llFindNotecardTextSync("plain", "o", 1, 0, [])));
    say(llList2CSV(llFindNotecardTextSync("plain", "o", 1, 1, [])));
    say(llList2CSV(llFindNotecardTextSync("plain", "oo|ir", 0, 0, [])));
    say((string)llGetListLength(llFindNotecardTextSync("plain", "(", 0, 0, [])));
    say((string)llGetListLength(llFindNotecardTextSync("plain", "zzz", 0, 0, [])));
  )lsl", plainCard());
  QCOMPARE(got, QStringList({"2, 4, 1, 3, 8, 1, 3, 9, 1", "3, 8, 1, 3, 9, 1", "3, 8, 1", "1, 2, 2, 3, 3, 2, 3, 8, 2", "0", "0"}));
}

void LslGapTest::notecardTextCount()
{
  const QStringList got = lines(R"lsl(
    key q = llFindNotecardTextCount("plain", "o", []);
    say((string)(q != NULL_KEY));
    say("[" + llGetNotecardLineSync("plain", 4) + "]");
    llFindNotecardTextCount("nope", "o", []);
    say((string)(llFindNotecardTextCount("nope", "o", []) == NULL_KEY));
  )lsl", plainCard(), R"lsl(dataserver(key id, string data) { say("count " + data); })lsl");
  QCOMPARE(got, QStringList({"1", "[last]", "1", "count 3"}));
}

void LslGapTest::protectedLinksetData()
{
  const QStringList got = lines(R"lsl(
    say((string)llLinksetDataWriteProtected("k", "secret", "pw"));      // 0 LINKSETDATA_OK
    say("[" + llLinksetDataRead("k") + "]");                            // a plain read gives nothing
    say("[" + llLinksetDataReadProtected("k", "pw") + "]");
    say("[" + llLinksetDataReadProtected("k", "bad") + "]");
    say((string)llLinksetDataWrite("k", "x"));                          // 3 LINKSETDATA_EPROTECTED
    say((string)llLinksetDataDelete("k"));                              // 3
    say((string)llLinksetDataWriteProtected("k", "other", "bad"));      // 3
    say((string)llLinksetDataWriteProtected("k", "secret", "pw"));      // 5 LINKSETDATA_NOUPDATE
    say((string)llLinksetDataWriteProtected("k", "new", "pw"));         // 0
    say("[" + llLinksetDataReadProtected("k", "pw") + "]");
    say(llDumpList2String(llLinksetDataListKeys(0, 0), ","));           // the name of a protected pair is listed
    say((string)llLinksetDataDeleteProtected("k", "bad"));              // 3
    say((string)llLinksetDataDeleteProtected("k", "pw"));               // 0
    say((string)llLinksetDataDeleteProtected("k", "pw"));               // 4 LINKSETDATA_NOTFOUND
    say((string)llLinksetDataWriteProtected("", "v", "pw"));            // 2 LINKSETDATA_ENOKEY
    llLinksetDataWrite("plain", "v");
    say((string)llLinksetDataWriteProtected("plain", "v", "pw"));       // 3: the pair exists unprotected
    llLinksetDataWriteProtected("p", "v", "pw");
    say((string)llLinksetDataWriteProtected("p", "", "bad"));           // 3
    say((string)llLinksetDataWriteProtected("p", "", "pw"));            // 0: an empty value deletes it
    say((string)llLinksetDataWriteProtected("p", "", "pw"));            // 4
    llLinksetDataWriteProtected("q", "v", "pw");
    llLinksetDataReset();
    say((string)llLinksetDataCountKeys() + " [" + llLinksetDataReadProtected("q", "pw") + "]");
  )lsl");
  QCOMPARE(got, QStringList({"0", "[]", "[secret]", "[]", "3", "3", "3", "5", "0", "[new]", "k", "3", "0", "4", "2", "3", "3", "0", "4", "0 []"}));
}

void LslGapTest::protectedDataAndEvents()
{
  // the value of a protected pair never goes into linkset_data
  const QStringList got = lines(R"lsl(
    llLinksetDataWriteProtected("k", "secret", "pw");
    llLinksetDataDeleteProtected("k", "pw");
  )lsl", QJsonObject(), R"lsl(linkset_data(integer action, string name, string value) { say((string)action + " " + name + " [" + value + "]"); })lsl");
  QCOMPARE(got, QStringList({"1 k []", "2 k []"}));
}

void LslGapTest::deleteFoundSkipsProtected()
{
  const QStringList got = lines(R"lsl(
    llLinksetDataWrite("a1", "x"); llLinksetDataWrite("a2", "x");
    llLinksetDataWriteProtected("a3", "x", "pw");
    say(llList2CSV(llLinksetDataDeleteFound("^a", "")));                  // 2 deleted, 1 protected left
    say(llDumpList2String(llLinksetDataListKeys(0, 0), ","));
  )lsl");
  QCOMPARE(got, QStringList({"2, 1", "a3"}));
}

void LslGapTest::countFound()
{
  const QStringList got = lines(R"lsl(
    llLinksetDataWrite("apple", "x"); llLinksetDataWrite("apricot", "x"); llLinksetDataWriteProtected("avocado", "x", "pw");
    llLinksetDataWrite("pear", "x");
    say((string)llLinksetDataCountFound("^a") + " " + (string)llLinksetDataCountFound("p") + " " + (string)llLinksetDataCountFound("zzz")
        + " " + (string)llLinksetDataCountFound("("));
  )lsl");
  QCOMPARE(got, QStringList({"3 3 0 0"}));
}

void LslGapTest::linkSoundIsRecorded()
{
  const QJsonObject a = run(R"lsl(
    llLinkPlaySound(LINK_THIS, "boom", 1.5, SOUND_LOOP);
    llLinkAdjustSoundVolume(1, 0.25);
    llLinkSetSoundQueueing(LINK_SET, TRUE);
    llLinkSetSoundRadius(LINK_THIS, 12.5);
    llLinkStopSound(LINK_THIS);
    llLinkStopSound(7);
  )lsl");
  QVERIFY(a["ok"].toBool());
  QCOMPARE(entries(a, "recorded_only"), QStringList({
    R"({"args":[0,"boom",1,1],"function":"llLinkPlaySound","note":"Recorded only: the sandbox plays and shows nothing for this.","type":"recorded_only"})",
    R"({"args":[0,0.25],"function":"llLinkAdjustSoundVolume","note":"Recorded only: the sandbox plays and shows nothing for this.","type":"recorded_only"})",
    R"({"args":[0,true],"function":"llLinkSetSoundQueueing","note":"Recorded only: the sandbox plays and shows nothing for this.","type":"recorded_only"})",
    R"({"args":[0,12.5],"function":"llLinkSetSoundRadius","note":"Recorded only: the sandbox plays and shows nothing for this.","type":"recorded_only"})",
    R"({"args":[0],"function":"llLinkStopSound","note":"Recorded only: the sandbox plays and shows nothing for this.","type":"recorded_only"})"}));
}

void LslGapTest::renderMaterials()
{
  const QJsonObject extra{{"inventory", QJsonArray{QJsonObject{{"name", "Brick"}, {"type", "material"}, {"key", "aaaaaaaa-0000-4000-8000-000000000001"}}}}};
  const QStringList got = lines(R"lsl(
    say(llGetRenderMaterial(0) + " " + (string)llIsLinkGLTFMaterial(LINK_THIS, 0));
    llSetRenderMaterial("Brick", 0);
    say(llGetRenderMaterial(0) + " " + (string)llIsLinkGLTFMaterial(LINK_THIS, 0) + " " + (string)llIsLinkGLTFMaterial(LINK_THIS, 1));
    say((string)llIsLinkGLTFMaterial(LINK_THIS, ALL_SIDES) + " " + llGetRenderMaterial(1));
    llSetLinkRenderMaterial(LINK_THIS, "BBBBBBBB-0000-4000-8000-000000000002", 1);
    say(llGetRenderMaterial(1));
    say(llGetRenderMaterial(6) + " " + (string)llIsLinkGLTFMaterial(LINK_THIS, 6));
    llSetRenderMaterial(NULL_KEY, ALL_SIDES);
    say(llGetRenderMaterial(0) + " " + (string)llIsLinkGLTFMaterial(LINK_SET, ALL_SIDES));
    llSetRenderMaterial("no such thing", 0);
    say(llGetRenderMaterial(0));
  )lsl", extra);
  const QString none = "00000000-0000-0000-0000-000000000000";
  QCOMPARE(got, QStringList({none + " 0", "Brick 1 0", "1 " + none, "bbbbbbbb-0000-4000-8000-000000000002", none + " 0", none + " 0", none}));
  const QJsonObject a = run(R"lsl(llSetRenderMaterial("no such thing", 0);)lsl", extra);
  QCOMPARE(entries(a, "debug"), QStringList({R"({"channel":2147483647,"text":"llSetRenderMaterial: the material 'no such thing' is not in the inventory and not a key.","type":"debug"})"}));
}

void LslGapTest::group2FunctionsRun()
{
  for (const char* name : {"llGetEnvironment", "llSetEnvironment", "llReplaceEnvironment", "llSetAgentEnvironment",
                           "llReplaceAgentEnvironment", "llGetDayLength", "llGetDayOffset", "llGetRegionDayLength",
                           "llGetRegionDayOffset", "llGetSunRotation", "llGetMoonRotation", "llGetMoonDirection",
                           "llGetRegionSunRotation", "llGetRegionMoonRotation", "llGetRegionSunDirection",
                           "llGetRegionMoonDirection", "llGetRegionTimeOfDay", "llSetGroundTexture"})
  {
    const BuiltinFunction* f = Builtins::function(name);
    QVERIFY2(f != nullptr, name);
    QVERIFY2(f->supported, name);
  }
}

void LslGapTest::sunAndMoonFollowTheClock()
{
  // the sandbox's day starts at noon: the sun straight up, the moon straight down. Second Life's sun direction is the sun
  // rotation applied to <-1, 0, 0> (rezless measured <0, 0.31095, 0, 0.95043> -> <-0.80662, 0, 0.59108>)
  const QStringList got = lines(R"lsl(
    say((string)llGetRegionTimeOfDay());
    say((string)llGetSunRotation() + " " + (string)llGetRegionSunRotation());
    say((string)llGetRegionSunDirection() + " " + (string)llGetRegionMoonDirection() + " " + (string)llGetMoonDirection());
    say((string)llGetMoonRotation() + " " + (string)llGetRegionMoonRotation());
    llSleep(3.0);
    say((string)llGetRegionTimeOfDay() + " " + (string)llGetTimeOfDay());
  )lsl");
  QCOMPARE(got, QStringList({"7200.000000",
    "<0.00000, 0.70711, 0.00000, 0.70711> <0.00000, 0.70711, 0.00000, 0.70711>",
    "<0.00000, 0.00000, 1.00000> <0.00000, 0.00000, -1.00000> <0.00000, 0.00000, -1.00000>",
    "<0.00000, -0.70711, 0.00000, 0.70711> <0.00000, -0.70711, 0.00000, 0.70711>",
    "7203.000000 7203.000000"}));
}

void LslGapTest::sunMatchesTheOlderFunction()
{
  // at dawn, noon-plus-a-bit and dusk the new sun direction is the one llGetSunDirection gives
  const QStringList got = lines(R"lsl(
    integer i;
    for (i = 0; i < 6; ++i) {
      vector a = llGetSunDirection(); vector b = llGetRegionSunDirection();
      say((string)(llVecDist(a, b) < 0.0001) + " " + (string)b);
      llSleep(2400.0);
    }
  )lsl");
  QCOMPARE(got.size(), 6);
  for (const QString& g : got) QVERIFY2(g.startsWith("1 "), qPrintable(g));
  // after 3600 seconds the sun has set to the east side of its path: <1, 0, 0> at a quarter of the day (14400 / 4 = 3600 -> time 7200 + 10800)
  const QStringList dawn = lines(R"lsl(llSleep(10800.0); say((string)llGetRegionSunDirection() + " " + (string)llGetRegionMoonDirection());)lsl");
  QCOMPARE(dawn, QStringList({"<1.00000, 0.00000, 0.00000> <-1.00000, 0.00000, 0.00000>"}));
}

void LslGapTest::dayCycleReads()
{
  const QStringList got = lines(R"lsl(
    say((string)llGetDayLength() + " " + (string)llGetRegionDayLength() + " " + (string)llGetDayOffset() + " " + (string)llGetRegionDayOffset());
    say(llList2CSV(llGetEnvironment(<-1, -1, 0>, [ENVIRONMENT_DAYINFO])));
  )lsl");
  QCOMPARE(got, QStringList({"14400 14400 57600 57600", "14400, 57600, 7200"}));
}

void LslGapTest::environmentReadsAndSets()
{
  const QStringList got = lines(R"lsl(
    say(llList2CSV(llGetEnvironment(<-1, -1, 0>, [SKY_STAR_BRIGHTNESS, SKY_AMBIENT])));
    say((string)llSetEnvironment(<-1, -1, -1>, [SKY_STAR_BRIGHTNESS, 0.8, SKY_AMBIENT, <0.1, 0.2, 0.3>]));
    say(llList2CSV(llGetEnvironment(<-1, -1, 0>, [SKY_STAR_BRIGHTNESS, SKY_AMBIENT])));
    say((string)llSetEnvironment(<-1, -1, -1>, [SKY_STAR_BRIGHTNESS, 2]));                     // an integer stands for a float
    say(llList2CSV(llGetEnvironment(<-1, -1, 0>, [SKY_STAR_BRIGHTNESS])));
    say((string)llGetListLength(llGetEnvironment(<-1, -1, 0>, [SKY_BLUE, WATER_FOG, SKY_SUN, SKY_MOON, SKY_LIGHT])));
    say((string)llSetEnvironment(<-1, -1, -1>, []));                                           // clears every override
    say(llList2CSV(llGetEnvironment(<-1, -1, 0>, [SKY_STAR_BRIGHTNESS])));
  )lsl");
  QCOMPARE(got, QStringList({"0.000000, <0.250000, 0.250000, 0.250000>", "1", "0.800000, <0.100000, 0.200000, 0.300000>", "1", "2.000000",
                             QString::number(2 + 3 + 7 + 7 + 3), "1", "0.000000"}));
}

void LslGapTest::environmentRuleErrors()
{
  // ENV_INVALID_RULE -5, ENV_VALIDATION_FAIL -6, ENV_NO_ENVIRONMENT -3 (a position outside the region)
  const QStringList got = lines(R"lsl(
    say((string)llSetEnvironment(<-1, -1, -1>, [12345, 1.0]));
    say((string)llSetEnvironment(<-1, -1, -1>, [SKY_TEXTURE_DEFAULTS, 0]));
    say((string)llSetEnvironment(<-1, -1, -1>, [SKY_AMBIENT, "red"]));
    say((string)llSetEnvironment(<-1, -1, -1>, [SKY_BLUE, <1, 1, 1>]));
    say((string)llSetEnvironment(<-1, -1, -1>, [SKY_STAR_BRIGHTNESS, 0.5, SKY_AMBIENT, 7]));   // nothing is applied when one rule is wrong
    say(llList2CSV(llGetEnvironment(<-1, -1, 0>, [SKY_STAR_BRIGHTNESS])));
    say(llList2CSV(llGetEnvironment(<-1, -1, 0>, [12345])));
    say(llList2CSV(llGetEnvironment(<-1, -1, 0>, ["x"])));
    say(llList2CSV(llGetEnvironment(<300, 10, 0>, [SKY_AMBIENT])));
    say((string)llSetEnvironment(<300, 10, 0>, [SKY_AMBIENT, <1, 1, 1>]));
  )lsl");
  QCOMPARE(got, QStringList({"-5", "-5", "-6", "-6", "-6", "0.000000", "-5", "-5", "-3", "-3"}));
}

void LslGapTest::environmentLevels()
{
  const QStringList got = lines(R"lsl(
    llSetEnvironment(<10, 10, 0>, [SKY_STAR_BRIGHTNESS, 0.7]);                                 // one parcel
    say(llList2CSV(llGetEnvironment(<10, 10, 0>, [SKY_STAR_BRIGHTNESS])));
    say(llList2CSV(llGetEnvironment(<-1, -1, 0>, [SKY_STAR_BRIGHTNESS])));
    llSetEnvironment(<-1, -1, -1>, [SKY_STAR_BRIGHTNESS, 0.3, SKY_GAMMA, 2.0]);                // the region
    say(llList2CSV(llGetEnvironment(<10, 10, 0>, [SKY_STAR_BRIGHTNESS, SKY_GAMMA])));         // the parcel's own value first
    say(llList2CSV(llGetEnvironment(<-1, -1, 0>, [SKY_STAR_BRIGHTNESS, SKY_GAMMA])));
  )lsl");
  QCOMPARE(got, QStringList({"0.700000", "0.000000", "0.700000, 2.000000", "0.300000, 2.000000"}));
}

void LslGapTest::environmentReplace()
{
  const QJsonObject extra{{"inventory", QJsonArray{QJsonObject{{"name", "Dusk"}, {"type", "setting"}, {"key", "dddddddd-0000-4000-8000-000000000001"}}}}};
  const QStringList got = lines(R"lsl(
    say((string)llReplaceEnvironment(<-1, -1, 0>, "Dusk", -1, 7200, 3600));                    // 1 ENV_OK
    say((string)llGetRegionDayLength() + " " + (string)llGetRegionDayOffset() + " " + (string)llGetDayLength());
    say((string)llReplaceEnvironment(<-1, -1, 0>, "nothing", -1, -1, -1));                     // -3 ENV_NO_ENVIRONMENT
    say((string)llReplaceEnvironment(<-1, -1, 0>, "dddddddd-0000-4000-8000-000000000009", -1, -1, -1));
    say((string)llReplaceEnvironment(<-1, -1, 0>, "", 9, -1, -1));                             // -5: no such track
    say((string)llReplaceEnvironment(<10, 10, 0>, NULL_KEY, 1, 3600, -1));
    say((string)llGetDayLength() + " " + (string)llGetRegionDayLength());
    say((string)llGetRegionTimeOfDay());
  )lsl", extra);
  QCOMPARE(got, QStringList({"1", "7200 3600 7200", "-3", "1", "-5", "1", "3600 7200", "0.000000"}));
}

void LslGapTest::agentEnvironment()
{
  const QString ann = "aaaaaaaa-0000-4000-8000-000000000001", bob = "bbbbbbbb-0000-4000-8000-000000000002";
  const QString body = QString(R"lsl(
    say((string)llSetAgentEnvironment("%1", 2.0, [SKY_STAR_BRIGHTNESS, 1.0]));
    say((string)llSetAgentEnvironment("%2", 2.0, [SKY_STAR_BRIGHTNESS, 1.0]));
    say((string)llSetAgentEnvironment("cccccccc-0000-4000-8000-000000000003", 2.0, []));
    say((string)llSetAgentEnvironment("%1", 2.0, [99999, 1.0]));
    say((string)llSetAgentEnvironment("%1", 2.0, []));
    say((string)llReplaceAgentEnvironment("%1", 2.0, ""));
    say((string)llReplaceAgentEnvironment("%1", 2.0, "nothing"));
  )lsl").arg(ann, bob);
  const QJsonArray avatars{QJsonObject{{"name", "Ann"}, {"key", ann}}, QJsonObject{{"name", "Bob"}, {"key", bob}}};
  // not in an experience: ENV_NOT_EXPERIENCE (-1)
  QCOMPARE(lines(body, QJsonObject{{"avatars", avatars}}), QStringList({"-1", "-1", "-1", "-1", "-1", "-1", "-1"}));
  // in an experience that Ann allowed: ok for Ann, -2 for Bob (no permission), -4 for an avatar that is not here
  const QJsonObject withExperience{{"avatars", avatars}, {"experience", QJsonObject{{"members", QJsonArray{ann}}}}};
  QCOMPARE(lines(body, withExperience), QStringList({"1", "-2", "-4", "-5", "1", "1", "-3"}));
  // a disabled experience: ENV_NO_EXPERIENCE_LAND (-7)
  QCOMPARE(lines(body, QJsonObject{{"avatars", avatars}, {"experience", QJsonObject{{"members", QJsonArray{ann}}, {"state", "disabled"}}}}).first(), QString("-7"));
}

void LslGapTest::groundTexture()
{
  const QString body = R"lsl(
    say((string)llSetGroundTexture([TERRAIN_DETAIL_1, "89556747-24cb-43ed-920b-47caed15465f", TERRAIN_HEIGHT_RANGE_NE, 5.0, 40.0,
                                    TERRAIN_PBR_SCALE_2, <2, 2, 0>, TERRAIN_PBR_ROTATION_3, 0.5]));
    say((string)llSetGroundTexture([TERRAIN_DETAIL_1, 7]));                   // -6 ENV_VALIDATION_FAIL
    say((string)llSetGroundTexture([42, 1.0]));                               // -5 ENV_INVALID_RULE
    say((string)llSetGroundTexture([]));
  )lsl";
  QCOMPARE(lines(body), QStringList({"1", "-6", "-5", "1"}));
  // the owner must manage the estate: not on mainland, not when another avatar owns the estate
  QCOMPARE(lines(body, QJsonObject{{"estate", QJsonObject{{"mainland", true}}}}).first(), QString("-9"));
  QCOMPARE(lines(body, QJsonObject{{"estate", QJsonObject{{"owner", "aaaaaaaa-0000-4000-8000-000000000001"}}}}).first(), QString("-9"));
  QCOMPARE(lines(body, QJsonObject{{"estate", QJsonObject{{"owner", "aaaaaaaa-0000-4000-8000-000000000001"},
                                                          {"managers", QJsonArray{"a2e76fcd-9360-4f6d-a924-000000000001"}}}}}).first(), QString("1"));
}

void LslGapTest::group3FunctionsRun()
{
  for (const char* name : {"llGetLinkSitFlags", "llSetLinkSitFlags", "llSitOnLink", "llMapBeacon", "llOpenFloater", "llWorldPosToHUD",
                           "llGetVisualParams", "llTargetedEmail", "llSetParcelForSale", "llGetAttachedListFiltered", "llClearExperience",
                           "llClearExperiencePermissions", "llGetExperienceList", "llSetExperienceKey", "llGetInventoryAcquireTime",
                           "llGiveAgentInventory", "llTransferOwnership", "llGetObjectLinkKey", "llRezObjectWithParams", "llDerezObject",
                           "llDetectedRezzer", "llSignRSA", "llVerifyRSA", "llRemoteLoadScript"})
  {
    const BuiltinFunction* f = Builtins::function(name);
    QVERIFY2(f != nullptr, name);
    QVERIFY2(f->supported, name);
  }
}

void LslGapTest::sitFlags()
{
  // rezless measured on a lone box: 2 when new, 18 as set, 19 after llSitTarget, 18 after it is cleared, and -1 reads 54 (the four flags a script can set)
  const QStringList got = lines(R"lsl(
    say((string)llGetLinkSitFlags(LINK_THIS));
    llSetLinkSitFlags(LINK_THIS, 18);
    say((string)llGetLinkSitFlags(LINK_THIS));
    llSitTarget(<0, 0, 0.4>, ZERO_ROTATION);
    say((string)llGetLinkSitFlags(LINK_THIS));
    llSitTarget(ZERO_VECTOR, ZERO_ROTATION);
    say((string)llGetLinkSitFlags(LINK_THIS));
    llSetLinkSitFlags(LINK_THIS, -1);
    say((string)llGetLinkSitFlags(1));
    say((string)llGetLinkSitFlags(7) + " " + (string)llGetLinkSitFlags(LINK_SET));
  )lsl");
  QCOMPARE(got, QStringList({"2", "18", "19", "18", "54", "0 54"}));
}

void LslGapTest::sitOnLink()
{
  const QString ann = "aaaaaaaa-0000-4000-8000-000000000001", bob = "bbbbbbbb-0000-4000-8000-000000000002";
  const QString body = QString(R"lsl(
    say((string)llSitOnLink("%1", 1));
    llSitTarget(<0, 0, 0.4>, ZERO_ROTATION);
    say((string)llSitOnLink("%1", 1));
    say((string)llSitOnLink("%2", 1));
    say((string)llSitOnLink("cccccccc-0000-4000-8000-000000000003", 1));
    say((string)llSitOnLink("%1", 5));
  )lsl").arg(ann, bob);
  const QJsonArray avatars{QJsonObject{{"name", "Ann"}, {"key", ann}}, QJsonObject{{"name", "Bob"}, {"key", bob}}};
  // SIT_NOT_EXPERIENCE -1 without an experience
  QCOMPARE(lines(body, QJsonObject{{"avatars", avatars}}), QStringList({"-1", "-1", "-1", "-1", "-1"}));
  // in an experience Ann allowed: SIT_NO_SIT_TARGET -3 before the target exists, SIT_OK 1, SIT_NO_EXPERIENCE_PERMISSION -2 for Bob,
  // SIT_INVALID_AGENT -4 for an avatar not here, SIT_INVALID_LINK -5 for a link that is not there
  QCOMPARE(lines(body, QJsonObject{{"avatars", avatars}, {"experience", QJsonObject{{"members", QJsonArray{ann}}}}}),
           QStringList({"-3", "1", "-2", "-4", "-5"}));
}

void LslGapTest::viewerAndWorld()
{
  const QJsonObject a = run(R"lsl(
    llMapBeacon("Sandbox", <1, 2, 3>, [BEACON_MAP, TRUE]);
    say((string)llOpenFloater("profile", "https://example.com", []));
    say(llList2CSV(llGetVisualParams(llGetOwner(), [1, 2, "x"])) + " " + llList2CSV(llGetVisualParams("cccccccc-0000-4000-8000-000000000003", [1])));
    llRemoteLoadScript(llGetKey(), "x", TRUE, 0);
    llTargetedEmail(TARGETED_EMAIL_OBJECT_OWNER, "hello", "body");
    say((string)llGetTime());
    llTargetedEmail(7, "bad", "bad");
    llGetAttachedListFiltered(llGetOwner(), [FILTER_FLAGS, 1]);
    say(llList2CSV(llGetAttachedListFiltered("cccccccc-0000-4000-8000-000000000003", [])));
  )lsl");
  QVERIFY(a["ok"].toBool());
  QStringList said;
  for (const QJsonValue& v : a["log"].toArray())
    if (v.toObject()["type"].toString() == "owner_say") said << v.toObject()["text"].toString();
  QCOMPARE(said, QStringList({"0", "0.000000, 0.000000, 0.000000 NOT FOUND", "21.200000", "NOT FOUND"}));   // forced delays: llMapBeacon 1 s, llOpenFloater 0.2 s, llTargetedEmail 20 s
  const QStringList recorded = entries(a, "recorded_only");
  QCOMPARE(recorded.size(), 3);
  QVERIFY(recorded[0].contains("llMapBeacon"));
  QVERIFY(recorded[1].contains("llOpenFloater"));
  QVERIFY(recorded[2].contains("llRemoteLoadScript"));
  QCOMPARE(entries(a, "email_sent").size(), 1);
  QVERIFY(entries(a, "email_sent")[0].contains(R"("address":"object owner")"));
  QVERIFY(entries(a, "debug")[0].contains("llTargetedEmail: the target must be"));
}

void LslGapTest::worldPosToHud()
{
  // the sandbox's camera is at <128, 128, 20> looking along +x with a 60 degree field of view on a 16:9 screen
  const QString ev = R"lsl(run_time_permissions(integer p) {
    say((string)llWorldPosToHUD(<138, 128, 20>));
    say((string)llWorldPosToHUD(<138, 133, 25>));
    say((string)llWorldPosToHUD(<118, 128, 20>));
  })lsl";
  QCOMPARE(lines("llRequestPermissions(llGetOwner(), PERMISSION_TRACK_CAMERA);", QJsonObject(), ev),
           QStringList({"<0.00000, 0.00000, 0.00000>", "<0.00000, -0.24357, 0.43301>", "<0.00000, 0.00000, 0.00000>"}));
  const QJsonObject a = run(R"lsl(say((string)llWorldPosToHUD(<138, 128, 20>));)lsl");
  QCOMPARE(entries(a, "debug"), QStringList({R"({"channel":2147483647,"text":"Script trying to track camera but PERMISSION_TRACK_CAMERA permission not set","type":"debug"})"}));
}

void LslGapTest::parcelForSale()
{
  // PARCEL_SALE_OK 0, _NO_PERMISSIONS 2, _INVALID_PRICE 4, _BAD_PARAMS 5
  const QString ev = R"lsl(run_time_permissions(integer p) {
    say((string)llSetParcelForSale(TRUE, [PARCEL_SALE_PRICE, 500]));
    say((string)llSetParcelForSale(TRUE, []));
    say((string)llSetParcelForSale(TRUE, [PARCEL_SALE_AGENT, "aaaaaaaa-0000-4000-8000-000000000001"]));
    say((string)llSetParcelForSale(TRUE, [PARCEL_SALE_PRICE, "x"]));
    say((string)llSetParcelForSale(TRUE, [99, 1]));
    say((string)llSetParcelForSale(FALSE, []));
  })lsl";
  QCOMPARE(lines("say((string)llSetParcelForSale(TRUE, [PARCEL_SALE_PRICE, 500])); llRequestPermissions(llGetOwner(), PERMISSION_PRIVILEGED_LAND_ACCESS);",
                 QJsonObject(), ev),
           QStringList({"2", "0", "4", "0", "5", "5", "0"}));
}

void LslGapTest::experienceFunctions()
{
  const QString ann = "aaaaaaaa-0000-4000-8000-000000000001";
  const QString xp = "e0000000-0000-4000-8000-0000000000e1";
  const QJsonObject world{{"avatars", QJsonArray{QJsonObject{{"name", "Ann"}, {"key", ann}}}},
                          {"experience", QJsonObject{{"members", QJsonArray{ann}}}}};
  const QString body = QString(R"lsl(
    say(llList2CSV(llGetExperienceList("%1")) + " " + (string)llGetListLength(llGetExperienceList(llGetOwner())));
    say((string)llSetExperienceKey("%2") + " " + (string)llSetExperienceKey("aaaaaaaa-0000-4000-8000-0000000000ff"));
    llClearExperience("%1", "aaaaaaaa-0000-4000-8000-0000000000ff");
    say((string)llGetListLength(llGetExperienceList("%1")));
    llClearExperience("%1", "%2");
    say((string)llGetListLength(llGetExperienceList("%1")));
  )lsl").arg(ann, xp);
  QCOMPARE(lines(body, world), QStringList({xp + " 0", "0 4", "1", "0"}));
  QCOMPARE(lines(R"lsl(say((string)llSetExperienceKey("%1")); llClearExperiencePermissions(llGetOwner());)lsl"), QStringList({"5"}));
  QCOMPARE(lines(QString(R"lsl(llClearExperiencePermissions("%1"); say((string)llGetListLength(llGetExperienceList("%1")));)lsl").arg(ann), world), QStringList({"0"}));
}

void LslGapTest::inventoryFunctions()
{
  const QString ann = "aaaaaaaa-0000-4000-8000-000000000001";
  const QJsonObject extra{{"avatars", QJsonArray{QJsonObject{{"name", "Ann"}, {"key", ann}}}},
                          {"inventory", QJsonArray{QJsonObject{{"name", "Card"}, {"type", "notecard"}, {"lines", QJsonArray{"x"}}}}}};
  const QString body = QString(R"lsl(
    say(llGetInventoryAcquireTime("Card") + " [" + llGetInventoryAcquireTime("Nope") + "]");
    say((string)llGiveAgentInventory("%1", "Folder", ["Card"], []));
    say((string)llGiveAgentInventory("%1", "Folder", ["Card", "Nope"], [TRANSFER_DEST, "Gifts", TRANSFER_FLAGS, 4]));
    say((string)llGiveAgentInventory("%1", "Folder", ["Nope"], []));
    say((string)llGiveAgentInventory("%1", "Folder", ["Card"], [TRANSFER_DEST, 5]));
    say((string)llGiveAgentInventory("cccccccc-0000-4000-8000-000000000003", "Folder", ["Card"], []));
    say((string)llTransferOwnership("%1", TRANSFER_FLAG_COPY, []) + " " + (string)llTransferOwnership("%1", 1, []) + " "
        + (string)llTransferOwnership("cccccccc-0000-4000-8000-000000000003", 2, []));
  )lsl").arg(ann);
  const QJsonObject a = run(body, extra);
  QStringList said;
  for (const QJsonValue& v : a["log"].toArray())
    if (v.toObject()["type"].toString() == "owner_say") said << v.toObject()["text"].toString();
  // the last say evaluates its arguments from the right: -2 -1 0 printed in call order
  QCOMPARE(said, QStringList({"2026-01-01T00:00:00Z []", "0", "0", "-4", "-1", "-2", "0 -1 -2"}));
  QCOMPARE(entries(a, "debug").size(), 1);
}

void LslGapTest::rezWithParams()
{
  const QJsonObject extra{{"inventory", QJsonArray{QJsonObject{{"name", "Box"}, {"type", "object"}}}}};
  const QJsonObject a = run(R"lsl(
    key k = llRezObjectWithParams("Box", [REZ_PARAM, 7, REZ_POS, <1, 0, 0>, TRUE, FALSE, REZ_FLAGS, REZ_FLAG_PHYSICAL, REZ_VEL, <0, 0, 1>, FALSE, FALSE]);
    say((string)(k != NULL_KEY));
    say((string)llDerezObject(k, DEREZ_DIE) + " " + (string)llDerezObject(k, DEREZ_DIE) + " " + (string)llDerezObject(NULL_KEY, 0));
    say((string)(llRezObjectWithParams("Nope", []) == NULL_KEY));
    say((string)(llRezObjectWithParams("Box", [REZ_POS, <50, 0, 0>, FALSE, FALSE]) == NULL_KEY));
    say((string)(llRezObjectWithParams("Box", [99, 1]) == NULL_KEY));
    say((string)(llRezObjectWithParams("Box", [REZ_PARAM, "x"]) == NULL_KEY));
    key temp = llRezObjectWithParams("Box", []);
    say((string)llDetectedRezzer(0) + " " + (string)llDerezObject(temp, 9) + " " + (string)llDerezObject(temp, DEREZ_MAKE_TEMP) + " " + (string)llDerezObject(temp, DEREZ_TO_INVENTORY));
  )lsl", extra);
  QVERIFY2(a["ok"].toBool(), qPrintable(QJsonDocument(a).toJson()));
  QStringList said;
  for (const QJsonValue& v : a["log"].toArray())
    if (v.toObject()["type"].toString() == "owner_say") said << v.toObject()["text"].toString();
  QCOMPARE(said, QStringList({"1", "0 1 0", "1", "1", "1", "1", "00000000-0000-0000-0000-000000000000 0 0 1"}));
}

void LslGapTest::objectLinkKey()
{
  const QStringList got = lines(R"lsl(
    say((string)(llGetObjectLinkKey(llGetKey(), 1) == llGetKey()));
    say((string)llGetObjectLinkKey(llGetKey(), 2));
    say((string)llGetObjectLinkKey(NULL_KEY, 1));
    say((string)llGetObjectLinkKey(llGetOwner(), 1));
  )lsl");
  const QString none = "00000000-0000-0000-0000-000000000000";
  QCOMPARE(got, QStringList({"1", none, none, none}));
}

static QString pemText(const char* label, const char* body, bool newlines = true)
{
  const QString b = QString::fromLatin1(body);
  QString out = QString("-----BEGIN %1-----").arg(label);
  out += newlines ? "\n" : "";
  for (int i = 0; i < b.size(); i += 64) out += b.mid(i, 64) + (newlines ? "\n" : "");
  out += QString("-----END %1-----").arg(label);
  out += newlines ? "\n" : "";
  return out;
}

void LslGapTest::rsaSigns()
{
  using namespace rsadata;
  // OpenSSL's signatures of "Hello, Avatar!" (PKCS #1 v1.5 has no randomness, so the answers are exactly equal)
  const QString p8 = pemText("PRIVATE KEY", k1024Pkcs8), p1 = pemText("RSA PRIVATE KEY", k1024Pkcs1), p1flat = pemText("RSA PRIVATE KEY", k1024Pkcs1, false);
  const QString body = QString(R"lsl(
    say(string s) { llOwnerSay(s); }
    check(string pem, string algorithm, string want) { string got = llSignRSA(pem, "Hello, Avatar!", algorithm); say((string)(got == want)); }
    default { state_entry() {
    check("%1", "sha256", "%4");
    check("%2", "sha1", "%5");
    check("%2", "sha384", "%6");
    check("%2", "sha512", "%7");
    check("%3", "sha256", "%4");
    check("%2", "SHA1", "%5");
    say((string)llStringLength(llSignRSA("%2", "Hello, Avatar!", "sha224")));
  }}
  )lsl").arg(p8, p1, p1flat, QString::fromLatin1(sig1024_sha256), QString::fromLatin1(sig1024_sha1),
             QString::fromLatin1(sig1024_sha384), QString::fromLatin1(sig1024_sha512));
  const QJsonObject a = Control::run(QJsonObject{{"command", "lsl_run"}, {"source", body}, {"seconds", 1}});
  QStringList got;
  for (const QJsonValue& v : a["log"].toArray())
    if (v.toObject()["type"].toString() == "owner_say") got << v.toObject()["text"].toString();
  QVERIFY2(a["ok"].toBool(), qPrintable(QJsonDocument(a).toJson()));
  QCOMPARE(got, QStringList({"1", "1", "1", "1", "1", "1", "172"}));
  // a 512 bit key (64 bytes): 88 characters with sha1 and sha256, nothing for the longer digests (measured by rezless: 88 and "")
  const QString k512 = pemText("RSA PRIVATE KEY", k512Pkcs1);
  QCOMPARE(lines(QString(R"lsl(
    say((string)(llSignRSA("%1", "Hello, Avatar!", "sha1") == "%2") + " " + (string)(llSignRSA("%1", "Hello, Avatar!", "sha256") == "%3"));
    say("[" + llSignRSA("%1", "Hello, Avatar!", "sha384") + "][" + llSignRSA("%1", "Hello, Avatar!", "sha512") + "]");
  )lsl").arg(k512, QString::fromLatin1(sig512_sha1), QString::fromLatin1(sig512_sha256))), QStringList({"1 1", "[][]"}));
}

void LslGapTest::rsaRefuses()
{
  using namespace rsadata;
  const QString key = pemText("RSA PRIVATE KEY", k1024Pkcs1);
  // not a key, a body without its header, a public key, an EC key, and digests Second Life does not know (rezless measured these as failures)
  const QStringList got = lines(QString(R"lsl(
    list bad = ["x", "", "%2", "%3", "%4"];
    integer i;
    for (i = 0; i < 5; ++i) say("[" + llSignRSA(llList2String(bad, i), "m", "sha256") + "]");
    for (i = 0; i < 6; ++i) say("[" + llSignRSA("%1", "m", llList2String(["md5", "", "md5_sha1", "sha3-256", "SHA-256", " sha256"], i)) + "]");
    say("[" + llSignRSA("%1", "m", "sha512-256") + "][" + llSignRSA("%1", "m", "ripemd160") + "]");
  )lsl").arg(key, QString::fromLatin1(k1024Pkcs1), pemText("PUBLIC KEY", k1024PubSpki), pemText("PRIVATE KEY", ecPrivate)));
  QCOMPARE(got, QStringList(11, "[]") + QStringList({"[][]"}));
}

void LslGapTest::rsaVerifies()
{
  using namespace rsadata;
  const QString spki = pemText("PUBLIC KEY", k1024PubSpki), pkcs1 = pemText("RSA PUBLIC KEY", k1024PubPkcs1), flat = pemText("PUBLIC KEY", k1024PubSpki, false);
  QString noPad = QString::fromLatin1(sig1024_sha256);
  noPad.remove('=');
  const QString body = QString(R"lsl(
    string s = "%4";
    say((string)llVerifyRSA("%1", "Hello, Avatar!", s, "sha256") + (string)llVerifyRSA("%2", "Hello, Avatar!", s, "sha256")
        + (string)llVerifyRSA("%3", "Hello, Avatar!", s, "sha256") + (string)llVerifyRSA("%1", "Hello, Avatar!", s, "SHA256"));
    say((string)llVerifyRSA("%1", "Hello, Avatar?", s, "sha256") + (string)llVerifyRSA("%1", "Hello, Avatar!", s, "sha1")
        + (string)llVerifyRSA("%1", "Hello, Avatar!", s, "md5") + (string)llVerifyRSA("%1", "Hello, Avatar!", s, ""));
    say((string)llVerifyRSA("%1", "Hello, Avatar!", "%5", "sha256") + (string)llVerifyRSA("%1", "Hello, Avatar!", "!" + s, "sha256")
        + (string)llVerifyRSA("%1", "Hello, Avatar!", llGetSubString(s, 0, 100), "sha256") + (string)llVerifyRSA("%1", "Hello, Avatar!", "", "sha256"));
    say((string)llVerifyRSA("x", "Hello, Avatar!", s, "sha256") + (string)llVerifyRSA("%6", "Hello, Avatar!", s, "sha256"));
    say((string)llVerifyRSA("%1", "Hello, Avatar!", "%7", "sha1"));
  )lsl").arg(spki, pkcs1, flat, QString::fromLatin1(sig1024_sha256), noPad, pemText("PUBLIC KEY", k512PubSpki), QString::fromLatin1(sig1024_sha1));
  QCOMPARE(lines(body), QStringList({"1111", "0000", "1000", "00", "1"}));
}

// ---------------------------------------------------------------- group 4: damage, health, game controller (simulated)

static QStringList sayOf(const QJsonObject& a)
{
  if (!a["ok"].toBool())
  {
    QString why = a["error"].toString();
    for (const QJsonValue& e : a["errors"].toArray()) why += " | " + e.toObject()["message"].toString();
    return QStringList{"NOT OK: " + why};
  }
  QStringList out;
  for (const QJsonValue& v : a["log"].toArray())
    if (v.toObject()["type"].toString() == "owner_say") out << v.toObject()["text"].toString();
    else if (v.toObject()["type"].toString() == "error") out << "ERR " + v.toObject()["message"].toString();
  return out;
}

static QJsonObject damageIn(double at, double amount, int type = -999)
{
  QJsonObject o{{"at", at}, {"type", "damage"}, {"damage", amount}};
  if (type != -999) o["damage_type"] = type;
  return o;
}

void LslGapTest::damageInput()
{
  const QString ev = R"lsl(on_damage(integer n) {
    say("on " + (string)n + " " + llList2CSV(llDetectedDamage(0)));
    llAdjustDamage(0, 10.0);
    say("adjusted " + llList2CSV(llDetectedDamage(0)));
  }
  final_damage(integer n) {
    say("final " + (string)n + " " + llList2CSV(llDetectedDamage(0)) + " health " + (string)llGetHealth(llGetKey()));
  })lsl";
  const QStringList got = lines("say((string)llGetHealth(llGetKey())); say(\"none \" + llList2CSV(llDetectedDamage(0)));",
                                QJsonObject{{"inputs", QJsonArray{damageIn(0.1, 30, 5)}}}, ev);
  // an object's health is its PRIM_HEALTH, 0 unless set, and damage does not change it (WP-08 task 29; the wiki, PRIM_HEALTH)
  QCOMPARE(got, QStringList({"0.000000", "none ",
                             "on 1 30.000000, 5, 30.000000",
                             "adjusted 10.000000, 5, 30.000000",
                             "final 1 10.000000, 5, 30.000000 health 0.000000"}));
}

void LslGapTest::damageSelf()
{
  // llDamage on the object itself comes back as on_damage (the second one comes from outside later); the object's health is
  // its PRIM_HEALTH, which damage does not change (WP-08 task 29; the wiki, PRIM_HEALTH)
  const QString ev = R"lsl(on_damage(integer n) { say("hit " + llList2CSV(llDetectedDamage(0)) + " by " + (string)llDetectedKey(0)); }
  final_damage(integer n) { say("health " + (string)llGetHealth(llGetKey())); })lsl";
  const QStringList got = lines("llSetPrimitiveParams([PRIM_HEALTH, 80.0]); llDamage(llGetKey(), 25.0, DAMAGE_TYPE_FIRE); llDamage(llGetKey(), 0.0, 0);",
                                QJsonObject{{"inputs", QJsonArray{damageIn(0.5, 500)}}}, ev);
  QCOMPARE(got.size(), 4);
  QVERIFY(got[0].startsWith("hit 25.000000, 5, 25.000000 by c0ffee"));
  QCOMPARE(got[1], QString("health 80.000000"));
  QVERIFY(got[2].startsWith("hit 500.000000, 0, 500.000000"));
  QCOMPARE(got[3], QString("health 80.000000"));
}

void LslGapTest::damageNoHandler()
{
  // a script without on_damage still gets final_damage (an object's health stays its PRIM_HEALTH, 0 here)
  const QString ev = R"lsl(final_damage(integer n) { say("final " + (string)n + " " + (string)llGetHealth(llGetKey())); })lsl";
  QCOMPARE(lines("llDamage(llGetKey(), 40.0, DAMAGE_TYPE_ACID);", QJsonObject(), ev), QStringList({"final 1 0.000000"}));
}

void LslGapTest::healthOfOthers()
{
  QCOMPARE(lines(R"lsl(say((string)llGetHealth(llGetOwner()));
    say((string)llGetHealth("aaaaaaaa-0000-4000-8000-0000000000ff"));
    llDamage(llGetOwner(), 20.0, 0);
    say((string)llGetHealth(llGetOwner()));)lsl"),
           QStringList({"100.000000", "0.000000", "80.000000"}));
  const QJsonObject a = run(R"lsl(llDamage("aaaaaaaa-0000-4000-8000-0000000000ff", 5.0, 0);)lsl");
  QCOMPARE(entries(a, "damage").size(), 1);
  // an attachment's wearer takes the damage, and on_death comes when the health reaches 0
  const QString src = R"lsl(default { state_entry() { llOwnerSay((string)llGetHealth(llGetOwner())); llDamage(llGetOwner(), 60.0, 0); }
    on_damage(integer n) { llOwnerSay("hit"); }
    final_damage(integer n) { llOwnerSay("health " + (string)llGetHealth(llGetOwner())); }
    on_death() { llOwnerSay("dead"); } })lsl";
  const QJsonObject hud = Control::run(QJsonObject{{"command", "lsl_run"}, {"seconds", 1}, {"inputs", QJsonArray{damageIn(0.5, 60)}},
      {"objects", QJsonArray{QJsonObject{{"name", "worn"}, {"attached", 2}, {"source", src}}}}});
  // the wiki: on_damage does not fire when the source is worn by the avatar it hits (final_damage does); the input from
  // outside fires it
  QCOMPARE(sayOf(hud), QStringList({"100.000000", "health 40.000000", "hit", "health 0.000000", "dead"}));
}

// one round of llDamage from a free object: on another object, on the owner (what it wears gets the events) and on a seated
// avatar (the seat gets them); a worn object hurting its own wearer gets final_damage only
void LslGapTest::damageBetweenObjects()
{
  const QString target = "aaaaaaaa-0000-4000-8000-0000000000a2";
  const QString guest = "11111111-2222-3333-4444-555555555555";
  const QString gun = QString(R"lsl(integer n;
    default { state_entry() { llSetTimerEvent(0.5); }
      timer() { if (++n == 1) { llDamage("%1", 30.0, DAMAGE_TYPE_FIRE); llDamage(llGetOwner(), 10.0, 0); llDamage("%2", 5.0, 0); }
                else { llOwnerSay("health " + (string)llGetHealth("%1") + " " + (string)llGetHealth(llGetOwner())); llSetTimerEvent(0.0); } } })lsl").arg(target, guest);
  const QString hit = R"lsl(default { state_entry() { %1 }
      on_damage(integer n) { llOwnerSay("on " + llList2CSV(llDetectedDamage(0)) + " by " + llDetectedName(0) + " " + (string)(llDetectedOwner(0) == llGetOwner())); }
      final_damage(integer n) { llOwnerSay("final " + (string)llGetHealth(%2)); }
      timer() { llSetTimerEvent(0.0); llDamage(llGetOwner(), 1.0, 0); } })lsl";
  const QJsonObject a = Control::run(QJsonObject{{"command", "lsl_run"}, {"seconds", 2},
      {"inputs", QJsonArray{QJsonObject{{"at", 0.2}, {"type", "sit"}, {"object", "Seat"}, {"id", guest}, {"name", "Guest"}}}},
      {"objects", QJsonArray{
        QJsonObject{{"name", "Gun"}, {"source", gun}},
        QJsonObject{{"name", "Target"}, {"key", target}, {"source", QString(hit).arg("", "llGetKey()")}},
        QJsonObject{{"name", "Worn"}, {"attached", 2}, {"source", QString(hit).arg("llSetTimerEvent(1.5);", "llGetOwner()")}},
        QJsonObject{{"name", "Seat"}, {"source", QString(hit).arg("llSitTarget(<0, 0, 1>, ZERO_ROTATION);", "llGetKey()")}}}}});
  QVERIFY2(a["ok"].toBool(), qPrintable(a["error"].toString()));
  QMap<QString, QStringList> said;
  for (const QJsonValue& v : a["log"].toArray())
    if (v.toObject()["type"].toString() == "owner_say") said[v.toObject()["object"].toString()] << v.toObject()["text"].toString();
  // objects keep their PRIM_HEALTH (0 here): damage changes only an avatar's health (WP-08 task 29; the wiki, PRIM_HEALTH)
  QCOMPARE(said["Target"], QStringList({"on 30.000000, 5, 30.000000 by Gun 1", "final 0.000000"}));
  QCOMPARE(said["Worn"], QStringList({"on 10.000000, 0, 10.000000 by Gun 1", "final 90.000000", "final 89.166660"}));   // one second of health_regen_rate between the hits (WP-08 task 30)
  QCOMPARE(said["Seat"], QStringList({"on 5.000000, 0, 5.000000 by Gun 1", "final 0.000000"}));
  QCOMPARE(said["Gun"], QStringList({"health 0.000000 90.083340"}));   // half a second of health_regen_rate (WP-08 task 30)
}

void LslGapTest::giveAgentInventoryRules()
{
  const QString ann = "aaaaaaaa-0000-4000-8000-000000000001";
  const QJsonObject extra{{"seconds", 40}, {"avatars", QJsonArray{QJsonObject{{"name", "Ann"}, {"key", ann}}}},
                          {"inventory", QJsonArray{QJsonObject{{"name", "Card"}, {"type", "notecard"}, {"lines", QJsonArray{"x"}}},
                                                   QJsonObject{{"name", "NoCopy"}, {"type", "notecard"}, {"copy", false}},
                                                   QJsonObject{{"name", "NoTrans"}, {"type", "notecard"}, {"transfer", false}},
                                                   QJsonObject{{"name", "Box"}, {"type", "object"}}}}};
  const QJsonObject a = run(QString(R"lsl(
    say((string)llGiveAgentInventory("%1", "F", ["NoCopy"], []));
    say((string)llGiveAgentInventory("%1", "F", ["NoTrans"], []));
    say((string)llGiveAgentInventory(llGetOwner(), "F", ["NoTrans"], []));
    say((string)llGiveAgentInventory("%1", "F", ["Card"], [TRANSFER_DEST, "Trash"]));
    say((string)llGiveAgentInventory("%1", "F", ["Card"], [TRANSFER_DEST, "a|b|c|d|e"]));
    say((string)llGiveAgentInventory("%1", "F", ["Card"], [TRANSFER_DEST, " | "]));
    say((string)llGiveAgentInventory("%1", "F", ["Card"], [TRANSFER_DEST, "Gifts|Shop"]));
    say((string)llGiveAgentInventory("%1", "F", ["Box", "NoCopy", "Box", "Nope"], []));
    say((string)llGetInventoryNumber(INVENTORY_ALL));
  )lsl").arg(ann), extra);
  QCOMPARE(sayOf(a), QStringList({"-4", "-4", "0", "-5", "-5", "-5", "0", "0", "5"}));   // 5: the script is an item too
  // Ann keeps the object (once); the no-copy card is named as left out
  QStringList annHas;
  for (const QJsonValue& v : a["inventories"].toArray())
    if (v.toObject()["name"].toString() == "Ann")
      for (const QJsonValue& item : v.toObject()["items"].toArray()) annHas << item.toObject()["name"].toString();
  QCOMPARE(annHas, QStringList({"Box"}));
  const QStringList folders = entries(a, "inventory");
  QCOMPARE(folders.size(), 3);
  QVERIFY(folders[1].contains(R"("destination":"Gifts|Shop")"));
  QVERIFY(folders[2].contains(R"("left_out":["NoCopy"])"));
}

void LslGapTest::attachedListFiltered()
{
  const QString asker = R"lsl(default { state_entry() { llSetTimerEvent(0.5); }
    timer() { llSetTimerEvent(0.0);
      llOwnerSay(llList2CSV(llGetAttachedListFiltered(llGetOwner(), [])));
      llOwnerSay(llList2CSV(llGetAttachedListFiltered(llGetOwner(), [FILTER_INCLUDE, ATTACH_HEAD])));
      llOwnerSay(llList2CSV(llGetAttachedListFiltered(llGetOwner(), [FILTER_INCLUDE, ATTACH_HEAD, FILTER_INCLUDE, 45])));
      llOwnerSay("[" + llList2CSV(llGetAttachedListFiltered(llGetOwner(), [FILTER_INCLUDE, ATTACH_ANY_HUD])) + "]");
      llOwnerSay(llList2CSV(llGetAttachedListFiltered(llGetOwner(), [FILTER_FLAGS, FILTER_FLAG_HUDS])));
      llOwnerSay(llList2CSV(llGetAttachedListFiltered(llGetOwner(), [FILTER_FLAGS, FILTER_FLAG_HUDS, FILTER_INCLUDE, ATTACH_ANY_HUD]))); } })lsl";
  const QString idle = "default { state_entry() { } }";
  QJsonObject request{{"command", "lsl_run"}, {"seconds", 1}, {"objects", QJsonArray{
    QJsonObject{{"name", "Asker"}, {"source", asker}},
    QJsonObject{{"name", "Hat"}, {"key", "aaaaaaaa-0000-4000-8000-000000000002"}, {"attached", 2}, {"source", idle}},
    QJsonObject{{"name", "Hud"}, {"key", "aaaaaaaa-0000-4000-8000-000000000003"}, {"attached", 35}, {"source", idle}},
    QJsonObject{{"name", "Wing"}, {"key", "aaaaaaaa-0000-4000-8000-000000000004"}, {"attached", 45}, {"source", idle}},
    QJsonObject{{"name", "Theirs"}, {"key", "aaaaaaaa-0000-4000-8000-000000000005"}, {"attached", 2}, {"owner", "11111111-2222-3333-4444-555555555555"}, {"source", idle}}}}};
  const QString hat = "aaaaaaaa-0000-4000-8000-000000000002", hud = "aaaaaaaa-0000-4000-8000-000000000003", wing = "aaaaaaaa-0000-4000-8000-000000000004";
  // without an experience HUDs never come back
  QCOMPARE(sayOf(Control::run(request)), QStringList({hat + ", " + wing, hat, hat + ", " + wing, "[]", hat + ", " + wing, ""}));
  // in an experience the owner accepted, FILTER_FLAG_HUDS adds them
  request["experience"] = QJsonObject{{"members", QJsonArray{"a2e76fcd-9360-4f6d-a924-000000000001"}}};
  QCOMPARE(sayOf(Control::run(request)), QStringList({hat + ", " + wing, hat, hat + ", " + wing, "[]", hat + ", " + hud + ", " + wing, hud}));
}

void LslGapTest::gameControl()
{
  const QString ev = R"lsl(game_control(key id, integer buttons, list axes) {
    say("event " + (string)buttons + " " + llList2CSV(axes));
    say("mode " + (string)llGetGameControlMode(id) + " buttons " + (string)llGetGameControlModeButtons(id) + " axes " + llList2CSV(llGetGameControlModeAxes(id)));
  })lsl";
  const QString src = "say(string s) { llOwnerSay(s); }\ndefault { state_entry() { llOwnerSay((string)llGetGameControlMode(llGetOwner())); llOwnerSay(llList2CSV(llGetGameControlModeAxes(llGetOwner()))); }\n" + ev + "}";
  QJsonObject input{{"at", 0.2}, {"type", "game_control"}, {"mode", 1}, {"buttons", 3}, {"axes", QJsonArray{0.5, -0.5, 0, 0, 1, 0}}};
  const QJsonObject worn = Control::run(QJsonObject{{"command", "lsl_run"}, {"seconds", 1}, {"inputs", QJsonArray{input}},
      {"objects", QJsonArray{QJsonObject{{"name", "hud"}, {"attached", 35}, {"source", src}}}}});
  QCOMPARE(sayOf(worn), QStringList({"0", "0.000000, 0.000000, 0.000000, 0.000000, 0.000000, 0.000000", "event 3 0.500000, -0.500000, 0.000000, 0.000000, 1.000000, 0.000000",
                              "mode 1 buttons 3 axes 0.500000, -0.500000, 0.000000, 0.000000, 1.000000, 0.000000"}));
  // not worn and nobody sits on it: no event
  const QJsonObject loose = Control::run(QJsonObject{{"command", "lsl_run"}, {"seconds", 1}, {"inputs", QJsonArray{input}}, {"source", src}});
  QCOMPARE(sayOf(loose).size(), 2);
}

void LslGapTest::newInputsRefuse()
{
  auto refused = [](const QJsonObject& in) {
    const QJsonObject a = Control::run(QJsonObject{{"command", "lsl_run"}, {"source", "default { state_entry() { } }"}, {"seconds", 1}, {"inputs", QJsonArray{in}}});
    return a["ok"].toBool() ? QString() : a["error"].toString() + a["errors"].toArray().first().toObject()["message"].toString();
  };
  QVERIFY(refused(QJsonObject{{"type", "damage"}}).contains("damage"));
  QVERIFY(refused(QJsonObject{{"type", "damage"}, {"damage", -3}}).contains("above 0"));
  QVERIFY(refused(QJsonObject{{"type", "chat"}, {"damage", 3}}).contains("only for damage"));
  QVERIFY(refused(QJsonObject{{"type", "game_control"}}).contains("needs"));
  QVERIFY(refused(QJsonObject{{"type", "game_control"}, {"axes", QJsonArray{1, 2}}}).contains("six numbers"));
  QVERIFY(refused(QJsonObject{{"type", "game_control"}, {"buttons", 1}, {"mode", 9}}).contains("mode"));
  QVERIFY(refused(QJsonObject{{"type", "chat"}, {"axes", QJsonArray{}}}).contains("only for game_control"));
}

QTEST_GUILESS_MAIN(LslGapTest)
#include "tst_lslgap.moc"
