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
  QCOMPARE(got, QStringList({"0.000000, <0.25000, 0.25000, 0.25000>", "1", "0.800000, <0.10000, 0.20000, 0.30000>", "1", "2.000000",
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

QTEST_GUILESS_MAIN(LslGapTest)
#include "tst_lslgap.moc"
