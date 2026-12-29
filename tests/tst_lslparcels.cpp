/*
 * PinglyMotion - tests for the sandbox's region and parcels made more like Second Life (19 Dec 2026)
 *
 * The facts (src/scriptlab/lsl/parcels.h): a sensor scan gives 32 (wiki llSensor, since 19 March 2024); a Full Region
 * holds 20 000 land impact and a "Full Region 30k" 30 000 (Linden Lab, 2016); a parcel holds region capacity x area /
 * 65 536, rounded down, and one owner's parcels in a region share the budget of their summed area (Linden Lab knowledge
 * base, "Managing parcel objects": 512 m2 of a 20 000 region is 156, 2048 m2 is 625); parcels are 4x4 m blocks that
 * need not touch (wiki "Land"); PARCEL_COUNT_TOTAL leaves out temp-on-rez (wiki llGetParcelPrimCount);
 * llGetParcelPrimOwners is sorted by key and empty without rights on the parcel (wiki); OBJECT_SCRIPT_MEMORY is the
 * limit of each Mono script (llSetMemoryLimit, 64 KB by default) and an SLua script's use rounded up to 4 KB (wiki).
 * Every expected number below was worked out by hand from those rules.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QJsonArray>
#include <QTest>

#include "scriptlab/lsl/control.h"

using namespace lsl;

namespace
{
  const char* const OWNER = "a2e76fcd-9360-4f6d-a924-000000000001";
  const char* const GUEST = "11111111-2222-3333-4444-555555555555";
  const char* const SHED = "5bed0000-0000-4000-8000-000000000001";
  const char* const VISITOR = "5bed0000-0000-4000-8000-000000000002";
}

class LslParcelsTest : public QObject
{
  Q_OBJECT

  private slots:
    void fullRegionProducts();
    void agentListScopes();
    void parcelCapacities();
    void parcelCountsAndOwners();
    void parcelDetailsAndOwners();
    void badParcels();
    void scriptMemoryPerScript();
    void scriptMemorySlua();

  private:
    static QJsonObject run(const QJsonObject& extra, double seconds = 3);
    static QStringList said(const QJsonObject& answer);
    static QJsonObject layout(const QString& product = QString());
    static QJsonArray objects(const QString& report);
};

QJsonObject LslParcelsTest::run(const QJsonObject& extra, double seconds)
{
  QJsonObject request{{"command", "lsl_run"}, {"seconds", seconds}};
  for (auto it = extra.begin(); it != extra.end(); ++it) request[it.key()] = it.value();
  return Control::run(request);
}

QStringList LslParcelsTest::said(const QJsonObject& answer)
{
  QStringList out;
  if (!answer["ok"].toBool()) return QStringList{"NOT OK: " + answer["error"].toString()};
  for (const QJsonValue& v : answer["log"].toArray())
    if (v.toObject()["type"].toString() == "owner_say") out << v.toObject()["text"].toString();
  return out;
}

// four parcels: 1 the owner's west half (32768 m2), 2 a guest's shop (16384 m2), 3 the owner's garden in two rectangles
// that do not touch the first (8192 + 4096 = 12288 m2), 4 a guest's kiosk of 512 m2; the rest of the north-east corner
// (64 x 56 m) is on no parcel of the layout
QJsonObject LslParcelsTest::layout(const QString& product)
{
  QJsonObject region{{"parcels", QJsonArray{
      QJsonObject{{"name", "Home"}, {"areas", QJsonArray{QJsonArray{0, 0, 128, 256}}}},
      QJsonObject{{"name", "Shop"}, {"owner", GUEST}, {"areas", QJsonArray{QJsonArray{128, 0, 256, 128}}}},
      QJsonObject{{"name", "Garden"}, {"description", "two pieces"}, {"flags", 0x40},
                  {"areas", QJsonArray{QJsonArray{128, 128, 192, 256}, QJsonArray{192, 128, 256, 192}}}},
      QJsonObject{{"name", "Kiosk"}, {"owner", GUEST}, {"areas", QJsonArray{QJsonArray{192, 192, 256, 200}}}}}}};
  if (!product.isEmpty()) region["product"] = product;
  return region;
}

// the reporting object stands on Home with 3 prims; a guest's shed (5 prims) on Shop, a guest's visitor (2 prims) on
// Home, and the owner's temp-on-rez object (1 prim) on Garden
QJsonArray LslParcelsTest::objects(const QString& report)
{
  const QString idle = "default { state_entry() { } }";
  return QJsonArray{
      QJsonObject{{"name", "home"}, {"prims", 3}, {"position", QJsonArray{64, 64, 20}},
                  {"source", "default { state_entry() { llSetTimerEvent(1.0); } timer() { llSetTimerEvent(0.0); " + report + " } }"}},
      QJsonObject{{"name", "shed"}, {"key", SHED}, {"owner", GUEST}, {"prims", 5}, {"position", QJsonArray{200, 64, 20}}, {"source", idle}},
      QJsonObject{{"name", "visitor"}, {"key", VISITOR}, {"owner", GUEST}, {"prims", 2}, {"position", QJsonArray{32, 32, 20}}, {"source", idle}},
      QJsonObject{{"name", "temp"}, {"position", QJsonArray{140, 140, 20}},
                  {"source", "default { state_entry() { llSetPrimitiveParams([PRIM_TEMP_ON_REZ, TRUE]); } }"}}};
}

void LslParcelsTest::fullRegionProducts()
{
  const QString source = R"lsl(default { state_entry() {
    llOwnerSay(llGetEnv("region_product_name") + ", " + llGetEnv("region_max_prims") + ", "
      + (string)llGetParcelMaxPrims(<10, 10, 0>, FALSE) + ", " + (string)llList2Integer(llGetParcelDetails(<10, 10, 0>, [PARCEL_DETAILS_PRIM_CAPACITY]), 0));
  } })lsl";
  QCOMPARE(said(run(QJsonObject{{"source", source}})), QStringList({"Estate / Full Region, 20000, 20000, 20000"}));
  QCOMPARE(said(run(QJsonObject{{"source", source}, {"region", QJsonObject{{"product", "full30k"}}}})),
           QStringList({"Estate / Full Region 30k, 30000, 30000, 30000"}));
  QCOMPARE(said(run(QJsonObject{{"source", source}, {"region", QJsonObject{{"land", "estate"}, {"product", "full"}}}})),
           QStringList({"Estate / Full Region, 20000, 20000, 20000"}));
  // 29 Dec 2026: mainland, Homestead and Openspace (Linden Lab, 2016; mainland and Openspace also measured by the owner)
  QCOMPARE(said(run(QJsonObject{{"source", source}, {"region", QJsonObject{{"land", "mainland"}}}})),
           QStringList({"Mainland / Full Region, 22500, 22500, 22500"}));
  QCOMPARE(said(run(QJsonObject{{"source", source}, {"region", QJsonObject{{"product", "homestead"}}}})),
           QStringList({"Estate / Homestead, 5000, 5000, 5000"}));
  QCOMPARE(said(run(QJsonObject{{"source", source}, {"region", QJsonObject{{"product", "openspace"}}}})),
           QStringList({"Estate / Openspace, 1000, 1000, 1000"}));
  const QString limit = "default { state_entry() { llOwnerSay(llGetEnv(\"agent_limit\")); } }";
  QCOMPARE(said(run(QJsonObject{{"source", limit}, {"region", QJsonObject{{"product", "openspace"}}}})), QStringList({"12"}));
  QCOMPARE(said(run(QJsonObject{{"source", limit}, {"region", QJsonObject{{"product", "openspace"}, {"agent_limit", 9}}}})), QStringList({"9"}));
}

void LslParcelsTest::agentListScopes()
{
  // 29 Dec 2026: AGENT_LIST_PARCEL is the parcel under the script's object, AGENT_LIST_PARCEL_OWNER every parcel of its owner
  const QString report = "llOwnerSay(\"p\" + (string)llGetListLength(llGetAgentList(AGENT_LIST_PARCEL, [])) + \" o\" "
                         "+ (string)llGetListLength(llGetAgentList(AGENT_LIST_PARCEL_OWNER, [])) + \" r\" "
                         "+ (string)llGetListLength(llGetAgentList(AGENT_LIST_REGION, [])));"
                         "llTeleportAgentHome(\"aaaa0000-0000-4000-8000-000000000003\"); llTeleportAgentHome(\"aaaa0000-0000-4000-8000-000000000001\");";
  const QJsonArray avatars{
      QJsonObject{{"name", "Owner"}, {"key", "a2e76fcd-9360-4f6d-a924-000000000001"}, {"position", QJsonArray{60, 60, 20}}},
      QJsonObject{{"name", "Ann"}, {"key", "aaaa0000-0000-4000-8000-000000000001"}, {"position", QJsonArray{10, 200, 20}}},
      QJsonObject{{"name", "Bea"}, {"key", "aaaa0000-0000-4000-8000-000000000002"}, {"position", QJsonArray{140, 200, 20}}},
      QJsonObject{{"name", "Cid"}, {"key", "aaaa0000-0000-4000-8000-000000000003"}, {"position", QJsonArray{200, 64, 20}}}};
  const QJsonObject a = run(QJsonObject{{"objects", objects(report)}, {"region", layout()}, {"avatars", avatars}});
  QCOMPARE(said(a), QStringList({"p2 o3 r4"}));
  // Cid stands on a guest's shop: only Ann, on the owner's land, is sent home
  QStringList home;
  for (const QJsonValue& v : a["log"].toArray())
    if (v.toObject()["type"].toString() == "recorded_only") home << v.toObject()["args"].toArray()[0].toString();
  QCOMPARE(home, QStringList({"aaaa0000-0000-4000-8000-000000000001"}));
}

void LslParcelsTest::parcelCapacities()
{
  const QString report = R"lsl(string c = ",";
    llOwnerSay(llDumpList2String([llGetParcelMaxPrims(<10, 10, 0>, FALSE), llGetParcelMaxPrims(<10, 10, 0>, TRUE),
      llGetParcelMaxPrims(<200, 10, 0>, FALSE), llGetParcelMaxPrims(<200, 10, 0>, TRUE), llGetParcelMaxPrims(<130, 200, 0>, FALSE),
      llGetParcelMaxPrims(<200, 196, 0>, FALSE), llGetParcelMaxPrims(<200, 230, 0>, FALSE), llGetParcelMaxPrims(<200, 230, 0>, TRUE),
      llGetParcelMaxPrims(<300, 10, 0>, TRUE)], c));)lsl";
  // 32768 m2 of 20000 is 10000; the owner's 32768 + 12288 m2 is 13750; 16384 is 5000; the guest's 16384 + 512 m2 is
  // 5156.25, so 5156; the garden 3750; the kiosk 156.25, so 156; off every parcel and off the region 0
  QCOMPARE(said(run(QJsonObject{{"objects", objects(report)}, {"region", layout()}})),
           QStringList({"10000,13750,5000,5156,3750,156,0,0,0"}));
  // with 30000 the kiosk holds 234.375, so 234, and the guest's two parcels together 16896 m2: 7734.375, so 7734
  QCOMPARE(said(run(QJsonObject{{"objects", objects(report)}, {"region", layout("full30k")}})),
           QStringList({"15000,20625,7500,7734,5625,234,0,0,0"}));
}

void LslParcelsTest::parcelCountsAndOwners()
{
  const QString report = R"lsl(string c = ",";
    vector home = <10, 10, 0>;
    llOwnerSay(llDumpList2String([llGetParcelPrimCount(home, PARCEL_COUNT_TOTAL, FALSE), llGetParcelPrimCount(home, PARCEL_COUNT_OWNER, FALSE),
      llGetParcelPrimCount(home, PARCEL_COUNT_GROUP, FALSE), llGetParcelPrimCount(home, PARCEL_COUNT_OTHER, FALSE),
      llGetParcelPrimCount(home, PARCEL_COUNT_SELECTED, FALSE), llGetParcelPrimCount(home, PARCEL_COUNT_TEMP, FALSE)], c));
    llOwnerSay(llDumpList2String([llGetParcelPrimCount(home, PARCEL_COUNT_TOTAL, TRUE), llGetParcelPrimCount(home, PARCEL_COUNT_TEMP, TRUE),
      llGetParcelPrimCount(<130, 200, 0>, PARCEL_COUNT_TOTAL, FALSE), llGetParcelPrimCount(<130, 200, 0>, PARCEL_COUNT_TEMP, FALSE),
      llGetParcelPrimCount(<200, 10, 0>, PARCEL_COUNT_TOTAL, FALSE), llGetParcelPrimCount(<200, 10, 0>, PARCEL_COUNT_OWNER, TRUE),
      llGetParcelPrimCount(<200, 230, 0>, PARCEL_COUNT_TOTAL, TRUE)], c));)lsl";
  // Home: the reporter (3, the owner's) and the visitor (2, the guest's); the owner's land also holds the temp object (1)
  QCOMPARE(said(run(QJsonObject{{"objects", objects(report)}, {"region", layout()}})),
           QStringList({"5,3,0,2,0,0", "5,1,0,1,5,5,0"}));
}

void LslParcelsTest::parcelDetailsAndOwners()
{
  const QString report = QString(R"lsl(
    llOwnerSay(llDumpList2String(llGetParcelDetails(<130, 200, 0>, [PARCEL_DETAILS_NAME, PARCEL_DETAILS_DESC, PARCEL_DETAILS_OWNER,
      PARCEL_DETAILS_AREA, PARCEL_DETAILS_ID, PARCEL_DETAILS_PRIM_CAPACITY, PARCEL_DETAILS_PRIM_USED, PARCEL_DETAILS_FLAGS]), "|"));
    llOwnerSay(llDumpList2String(llGetParcelDetails(<250, 250, 0>, [PARCEL_DETAILS_NAME]), "|") + "/"
      + llDumpList2String(llGetParcelDetails(<200, 10, 0>, [PARCEL_DETAILS_NAME, PARCEL_DETAILS_OWNER]), "|"));
    llOwnerSay(llDumpList2String(llGetParcelPrimOwners(<10, 10, 0>), ",") + "/" + (string)llGetListLength(llGetParcelPrimOwners(<200, 10, 0>)));
    llOwnerSay((string)llGetLandOwnerAt(<200, 196, 0>) + " " + (string)llGetLandOwnerAt(<250, 250, 0>) + " "
      + (string)llGetParcelFlags(<130, 200, 0>) + " " + (string)llGetParcelFlags(<250, 250, 0>));
    llOwnerSay((string)llOverMyLand("%1") + (string)llOverMyLand("%2") + (string)llOverMyLand(llGetKey()));)lsl").arg(SHED, VISITOR);
  const QStringList expected({
      QString("Garden|two pieces|%1|12288|5a7d0000-0000-4000-8000-000000000003|3750|0|64").arg(OWNER),
      QString("/Shop|%1").arg(GUEST),
      QString("%1,2,%2,3/0").arg(GUEST, OWNER),   // sorted by key; no rights on the guest's shop
      QString("%1 00000000-0000-0000-0000-000000000000 64 0").arg(GUEST),
      "011"});
  QCOMPARE(said(run(QJsonObject{{"objects", objects(report)}, {"region", layout()}})), expected);
}

void LslParcelsTest::badParcels()
{
  const QString source = "default { state_entry() { } }";
  auto parcels = [](const QJsonArray& list) { return QJsonObject{{"region", QJsonObject{{"parcels", list}}}}; };
  const QString areas = "\"areas\" must be a list of 1 to 256 rectangles [x0, y0, x1, y1] in whole metres, multiples of 4 from 0 to 256, "
                        "x0 < x1 and y0 < y1 (land is made of 4 by 4 metre blocks).";
  const QList<QPair<QJsonObject, QString>> cases = {
      {QJsonObject{{"region", QJsonObject{{"product", "huge"}}}},
       "Region: \"product\" must be \"full\" (Estate / Full Region, 20000 land impact), \"full30k\" (30000), \"homestead\" (5000) or \"openspace\" (1000, 12 avatars)."},
      {parcels(QJsonArray()), "Region: \"parcels\" must be a list of 1 to 4096 parcels, each {\"areas\": [[x0, y0, x1, y1], ...], \"name\", \"description\", \"owner\", \"flags\"}."},
      {parcels(QJsonArray{QJsonObject{{"areas", QJsonArray{QJsonArray{0, 0, 130, 256}}}}}), "Region: parcel 1: " + areas},
      {parcels(QJsonArray{QJsonObject{{"areas", QJsonArray{QJsonArray{8, 0, 8, 4}}}}}), "Region: parcel 1: " + areas},
      {parcels(QJsonArray{QJsonObject{{"areas", QJsonArray{QJsonArray{0, 0, 260, 4}}}}}), "Region: parcel 1: " + areas},
      {parcels(QJsonArray{QJsonObject{{"size", 4}}}), "Region: parcel 1: unknown field \"size\". Fields: areas, name, description, owner, flags."},
      {parcels(QJsonArray{QJsonObject{{"areas", QJsonArray{QJsonArray{0, 0, 8, 8}, QJsonArray{4, 4, 12, 12}}}}}),
       "Region: parcel 1: two of its rectangles share the block at <4, 4>."},
      {parcels(QJsonArray{QJsonObject{{"areas", QJsonArray{QJsonArray{0, 0, 64, 64}}}},
                          QJsonObject{{"areas", QJsonArray{QJsonArray{60, 0, 128, 64}}}}}),
       "Region: parcel 2: the block at <60, 0> already belongs to parcel 1."},
      {parcels(QJsonArray{QJsonObject{{"owner", "not a key!"}, {"areas", QJsonArray{QJsonArray{0, 0, 4, 4}}}}}),
       "Region: parcel 1: \"owner\" must be a key of 1 to 36 letters, digits or \"-\"."},
      {parcels(QJsonArray{QJsonObject{{"flags", -1}, {"areas", QJsonArray{QJsonArray{0, 0, 4, 4}}}}}),
       "Region: parcel 1: \"flags\" must be the PARCEL_FLAG_* bits as a whole number, 0 to 2147483647."}};
  for (const auto& c : cases)
  {
    QJsonObject extra = c.first;
    extra["source"] = source;
    const QJsonObject a = run(extra);
    QCOMPARE(a["ok"].toBool(), false);
    QCOMPARE(a["error"].toString(), c.second);
  }
}

void LslParcelsTest::scriptMemoryPerScript()
{
  // three Mono scripts: one lowers its limit to 16 KB, one keeps 64 KB, one is stopped (not counted, as before: whether a
  // stopped script counts in Second Life is not known)
  const QJsonArray objects{QJsonObject{{"name", "box"}, {"scripts", QJsonArray{
      QJsonObject{{"name", "small"}, {"source", "default { state_entry() { llSetMemoryLimit(16384); } }"}},
      QJsonObject{{"name", "stopped"}, {"running", false}, {"source", "default { state_entry() { } }"}},
      QJsonObject{{"name", "report"}, {"source", "default { state_entry() { llSetTimerEvent(1.0); } timer() { llSetTimerEvent(0.0); "
                                                  "llOwnerSay(llList2String(llGetObjectDetails(llGetKey(), [OBJECT_SCRIPT_MEMORY, "
                                                  "OBJECT_RUNNING_SCRIPT_COUNT, OBJECT_TOTAL_SCRIPT_COUNT]), 0) + \" \" + "
                                                  "llList2String(llGetObjectDetails(llGetKey(), [OBJECT_RUNNING_SCRIPT_COUNT]), 0)); } }"}}}}}};
  QCOMPARE(said(run(QJsonObject{{"objects", objects}})), QStringList({"81920 2"}));
}

void LslParcelsTest::scriptMemorySlua()
{
  // an SLua script counts what it uses, rounded up to 4 KB (far less than a Mono script's 64 KB)
  const QJsonArray objects{QJsonObject{{"name", "box"}, {"scripts", QJsonArray{
      QJsonObject{{"name", "lua"}, {"language", "slua"}, {"source", "keep = {}\nfor i = 1, 100 do keep[i] = \"entry number \" .. i end\n"}},
      QJsonObject{{"name", "report"}, {"source", "default { state_entry() { llSetTimerEvent(1.0); } timer() { llSetTimerEvent(0.0); "
                                                  "llOwnerSay(llList2String(llGetObjectDetails(llGetKey(), [OBJECT_SCRIPT_MEMORY]), 0)); } }"}}}}}};
  const QJsonObject a = run(QJsonObject{{"objects", objects}});
  if (!a["ok"].toBool() && a["error"].toString().contains("SLua")) QSKIP("SLua is not in this build (PINGLYMOTION_LUA)");
  const QStringList s = said(a);
  QCOMPARE(s.size(), 1);
  const int lua = s[0].toInt() - 65536;   // the reporter is a Mono script with the default limit
  QVERIFY2(lua > 0 && lua < 65536 && lua % 4096 == 0, qPrintable(s[0]));
}

QTEST_GUILESS_MAIN(LslParcelsTest)
#include "tst_lslparcels.moc"
