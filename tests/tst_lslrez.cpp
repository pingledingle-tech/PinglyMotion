/*
 * PinglyMotion - tests for objects that live on in the Script Lab sandbox (WP-09 parts 1 and 2)
 *
 * Part 1: llRezObject, llRezAtRoot and llRezObjectWithParams of an object item with scripts make a live object (a new
 * key, the rezzer's owner, the item's Linkset Data, on_rez without state_entry, llGetStartParameter, llGetStartString,
 * OBJECT_REZZER_KEY, llDetectedRezzer), which can llDie or be deleted with llDerezObject(DEREZ_DIE).
 * Part 2: the take and rez inputs, and llDerezObject(DEREZ_TO_INVENTORY): the object keeps its Linkset Data and the
 * state of its scripts (globals, listens, timer) and gets a new key every time it is rezzed.
 * The expected values follow the Second Life wiki; where the wiki says nothing the sandbox's documented choice is tested
 * (docs/SCRIPT_LAB.md, "Objects that are rezzed, taken and rezzed again").
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QJsonArray>
#include <QJsonDocument>
#include <QTest>

#include "scriptlab/lsl/control.h"
#include "scriptlab/lsl/sandbox.h"

using namespace lsl;

class LslRezTest : public QObject
{
  Q_OBJECT

  private slots:
    void rezzedObjectRuns();
    void startStringAndRezzer();
    void freshItemWithStateEntry();
    void copyAndNoCopyItems();
    void rezzedObjectDies();
    void derezDie();
    void takeAndRezKeepState();
    void takenObjectIsGone();
    void timerWhileTaken();
    void derezToInventoryAndBack();
    void detectedRezzer();
    void singleScriptRun();
    void refusedInputs();
    void inputIsChecked();
    void worldLimit();

  private:
    static QJsonObject station(const QString& source, const QJsonObject& item, const QJsonArray& inputs, double seconds = 5,
                               const QJsonArray& more = QJsonArray());
    static QJsonObject carrot(const QString& source, const QJsonObject& extra = QJsonObject());
    static QStringList said(const QJsonObject& answer, const QString& object = QString());
    static QList<QJsonObject> entries(const QJsonObject& answer, const QString& type);
    static QJsonObject objectNamed(const QJsonObject& answer, const QString& name);
};

// one object "Station" (owner's) with the item in its inventory
QJsonObject LslRezTest::station(const QString& source, const QJsonObject& item, const QJsonArray& inputs, double seconds, const QJsonArray& more)
{
  QJsonArray objects{QJsonObject{{"name", "Station"}, {"source", source}, {"inventory", QJsonArray{item}}}};
  for (const QJsonValue& v : more) objects.append(v);
  return Control::run(QJsonObject{{"command", "lsl_run"}, {"objects", objects}, {"inputs", inputs}, {"seconds", seconds}});
}

// an object item "Carrot" with one script
QJsonObject LslRezTest::carrot(const QString& source, const QJsonObject& extra)
{
  QJsonObject item{{"name", "Carrot"}, {"type", "object"}, {"scripts", QJsonArray{QJsonObject{{"name", "Carrot"}, {"source", source}}}}};
  for (auto it = extra.begin(); it != extra.end(); ++it) item[it.key()] = it.value();
  return item;
}

QStringList LslRezTest::said(const QJsonObject& answer, const QString& object)
{
  QStringList out;
  if (!answer["ok"].toBool()) return QStringList{"NOT OK: " + answer["error"].toString()};
  for (const QJsonValue& v : answer["log"].toArray())
  {
    const QJsonObject e = v.toObject();
    if (e["type"].toString() == "owner_say" && (object.isEmpty() || e["object"].toString() == object)) out << e["text"].toString();
  }
  return out;
}

QList<QJsonObject> LslRezTest::entries(const QJsonObject& answer, const QString& type)
{
  QList<QJsonObject> out;
  for (const QJsonValue& v : answer["log"].toArray())
    if (v.toObject()["type"].toString() == type) out << v.toObject();
  return out;
}

QJsonObject LslRezTest::objectNamed(const QJsonObject& answer, const QString& name)
{
  for (const QJsonValue& v : answer["objects"].toArray())
    if (v.toObject()["name"].toString() == name) return v.toObject();
  return QJsonObject();
}

static const char* const REZ_ON_TOUCH =
  "default { touch_start(integer n) { llRezObject(\"Carrot\", llGetPos() + <1,0,0>, ZERO_VECTOR, ZERO_ROTATION, 42); }"
  " object_rez(key id) { llOwnerSay(\"rezzed \" + (string)id); } }";

void LslRezTest::rezzedObjectRuns()
{
  // Second Life: the rezzed object has a new key, belongs to the rezzer's owner, has the item's name, and its scripts
  // (which ran before the item was taken) get on_rez(start_param) and not state_entry
  const QString carrotSource =
    "integer g = 7;"
    "default { state_entry() { llOwnerSay(\"state_entry\"); }"
    " on_rez(integer p) { llOwnerSay(llGetObjectName() + \" \" + (string)p + \" \" + (string)llGetStartParameter() + \" \" + (string)g"
    " + \" \" + llLinksetDataRead(\"kind\") + \" \" + (string)llGetKey() + \" \" + (string)llGetOwner() + \" \" + llGetObjectDesc()"
    " + \" \" + (string)llGetPos()); } }";
  const QJsonObject answer = station(REZ_ON_TOUCH, carrot(carrotSource, QJsonObject{{"linkset_data", QJsonObject{{"kind", "orange"}}},
                                                                                  {"description", "crunchy"}}),
                                     QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Station"}}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(said(answer, "Carrot"), QStringList{"Carrot 42 42 7 orange c0ffee00-0000-4000-9000-000000000001 "
                                               "a2e76fcd-9360-4f6d-a924-000000000001 crunchy <129.00000, 128.00000, 20.00000>"});
  QCOMPARE(said(answer, "Station"), QStringList{"rezzed c0ffee00-0000-4000-9000-000000000001"});
  const QList<QJsonObject> rezzed = entries(answer, "rezzed");
  QCOMPARE(rezzed.size(), 1);
  QCOMPARE(rezzed[0]["object"].toString(), QString("Carrot"));
  QCOMPARE(rezzed[0]["by"].toString(), QString("Station"));
  QCOMPARE(rezzed[0]["state"].toString(), QString("ran_before"));
  QCOMPARE(rezzed[0]["t"].toDouble(), 1.0);
  const QJsonObject o = objectNamed(answer, "Carrot");
  QCOMPARE(o["key"].toString(), QString("c0ffee00-0000-4000-9000-000000000001"));
  QCOMPARE(o["linkset_data"].toObject()["pairs"].toObject()["kind"].toString(), QString("orange"));
  QVERIFY(!o.contains("taken"));
  // the item stays in the station (copy is the default)
  QCOMPARE(objectNamed(answer, "Station")["inventory"].toArray().size(), 2);   // the item and the script
}

void LslRezTest::startStringAndRezzer()
{
  const QString stationSource =
    "default { touch_start(integer n) { key k = llRezObjectWithParams(\"Carrot\", [REZ_PARAM, 3, REZ_PARAM_STRING, \"SN-9\"]);"
    " llOwnerSay(\"got \" + (string)k); } }";
  const QString carrotSource =
    "default { on_rez(integer p) { llOwnerSay(llGetStartString() + \" \" + (string)p + \" \""
    " + llList2String(llGetObjectDetails(llGetKey(), [OBJECT_REZZER_KEY]), 0)); } }";
  const QJsonObject answer = station(stationSource, carrot(carrotSource), QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Station"}}});
  QCOMPARE(said(answer, "Station"), QStringList{"got c0ffee00-0000-4000-9000-000000000001"});
  QCOMPARE(said(answer, "Carrot"), QStringList{"SN-9 3 c0ffee00-0000-4000-8000-000000000002"});   // the station's key
}

void LslRezTest::freshItemWithStateEntry()
{
  // "state_entry": true: the scripts start as if made at the moment of the rez: state_entry, then on_rez
  const QString carrotSource = "default { state_entry() { llOwnerSay(\"entry\"); } on_rez(integer p) { llOwnerSay(\"rez \" + (string)p); } }";
  const QJsonObject answer = station(REZ_ON_TOUCH, carrot(carrotSource, QJsonObject{{"state_entry", true}}),
                                     QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Station"}}});
  QCOMPARE(said(answer, "Carrot"), (QStringList{"entry", "rez 42"}));
  QCOMPARE(entries(answer, "rezzed").value(0)["state"].toString(), QString("new"));
}

void LslRezTest::copyAndNoCopyItems()
{
  const QString carrotSource = "default { on_rez(integer p) { llOwnerSay(llGetObjectName()); } }";
  const QString stationSource =
    "default { touch_start(integer n) { llRezObject(\"Carrot\", llGetPos(), ZERO_VECTOR, ZERO_ROTATION, 0);"
    " llOwnerSay((string)llGetInventoryNumber(INVENTORY_OBJECT)); }"
    " changed(integer c) { if (c & CHANGED_INVENTORY) llOwnerSay(\"changed\"); } }";
  const QJsonArray touches{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Station"}}, QJsonObject{{"at", 2}, {"type", "touch"}, {"object", "Station"}}};
  // copy: the item stays; the second carrot gets the handle "Carrot 2" but the name "Carrot"
  QJsonObject answer = station(stationSource, carrot(carrotSource), touches);
  QCOMPARE(said(answer, "Station"), (QStringList{"1", "1"}));
  QCOMPARE(said(answer, "Carrot"), QStringList{"Carrot"});
  QCOMPARE(said(answer, "Carrot 2"), QStringList{"Carrot"});
  // no-copy: the item leaves the inventory (changed with CHANGED_INVENTORY); the second rez finds nothing
  answer = station(stationSource, carrot(carrotSource, QJsonObject{{"copy", false}}), touches);
  QCOMPARE(said(answer, "Station"), (QStringList{"0", "changed", "0"}));
  QCOMPARE(said(answer, "Carrot"), QStringList{"Carrot"});
  QVERIFY(objectNamed(answer, "Carrot 2").isEmpty());
  bool notFound = false;
  for (const QJsonValue& v : answer["log"].toArray())
    if (v.toObject()["text"].toString() == "Couldn't find object 'Carrot'") notFound = true;
  QVERIFY(notFound);
}

void LslRezTest::rezzedObjectDies()
{
  const QString carrotSource = "default { on_rez(integer p) { llListen(5, \"\", NULL_KEY, \"\"); } listen(integer c, string n, key i, string m) { llDie(); } }";
  const QString stationSource =
    "default { state_entry() { llSetTimerEvent(3); } touch_start(integer n) { llRezObject(\"Carrot\", llGetPos(), ZERO_VECTOR, ZERO_ROTATION, 0); }"
    " object_rez(key id) { llSetObjectDesc(id); }"
    " timer() { llSetTimerEvent(0); llOwnerSay((string)llGetListLength(llGetObjectDetails((key)llGetObjectDesc(), [OBJECT_NAME]))); } }";
  const QJsonObject answer = station(stationSource, carrot(carrotSource),
                                     QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Station"}},
                                                QJsonObject{{"at", 2}, {"type", "chat"}, {"channel", 5}, {"text", "bye"}}});
  QCOMPARE(said(answer, "Station"), QStringList{"0"});   // nothing finds a deleted object
  QCOMPARE(objectNamed(answer, "Carrot")["deleted"].toBool(), true);
}

void LslRezTest::derezDie()
{
  const QString stationSource =
    "key k; default { touch_start(integer n) { if (k) llOwnerSay((string)llDerezObject(k, DEREZ_DIE));"
    " else k = llRezObjectWithParams(\"Carrot\", []); } }";
  const QString carrotSource = "default { on_rez(integer p) { llSetTimerEvent(1); } timer() { llOwnerSay(\"tick\"); } }";
  const QJsonObject answer = station(stationSource, carrot(carrotSource),
                                     QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Station"}},
                                                QJsonObject{{"at", 2.5}, {"type", "touch"}, {"object", "Station"}}});
  QCOMPARE(said(answer, "Station"), QStringList{"1"});
  QCOMPARE(said(answer, "Carrot"), (QStringList{"tick"}));   // at 2; deleted at 2.5
  QCOMPARE(objectNamed(answer, "Carrot")["deleted"].toBool(), true);
}

void LslRezTest::takeAndRezKeepState()
{
  // the global, the listen and the Linkset Data survive the take; the key is new and on_rez gets 0 (rezzed by a person)
  const QString carrotSource =
    "integer n; default { on_rez(integer p) { n++; if (n == 1) llListen(5, \"\", NULL_KEY, \"\"); llLinksetDataWrite(\"seen\", (string)n);"
    " llOwnerSay((string)n + \" \" + (string)p + \" \" + (string)llGetKey()); }"
    " listen(integer c, string nm, key i, string m) { llOwnerSay(\"heard \" + m + \" \" + llLinksetDataRead(\"seen\")); } }";
  const QJsonObject answer = station(REZ_ON_TOUCH, carrot(carrotSource),
                                     QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Station"}},
                                                QJsonObject{{"at", 2}, {"type", "take"}, {"object", "Carrot"}},
                                                QJsonObject{{"at", 3}, {"type", "rez"}, {"item", "Carrot"}, {"position", QJsonArray{140, 128, 21}}},
                                                QJsonObject{{"at", 4}, {"type", "chat"}, {"channel", 5}, {"text", "hi"}}});
  QCOMPARE(said(answer, "Carrot"), (QStringList{"1 42 c0ffee00-0000-4000-9000-000000000001", "2 0 c0ffee00-0000-4000-9000-000000000002", "heard hi 2"}));
  const QList<QJsonObject> takes = entries(answer, "take");
  QCOMPARE(takes.size(), 1);
  QCOMPARE(takes[0]["to"].toString(), QString("owner"));
  QCOMPARE(takes[0]["item"].toString(), QString("Carrot"));
  const QList<QJsonObject> rezzed = entries(answer, "rezzed");
  QCOMPARE(rezzed.size(), 2);
  QCOMPARE(rezzed[1]["by"].toString(), QString("owner"));
  QCOMPARE(rezzed[1]["state"].toString(), QString("kept"));
  const QJsonObject o = objectNamed(answer, "Carrot");
  QCOMPARE(o["key"].toString(), QString("c0ffee00-0000-4000-9000-000000000002"));
  QCOMPARE(o["position"].toArray(), (QJsonArray{140, 128, 21}));
}

void LslRezTest::takenObjectIsGone()
{
  // while taken: its scripts hear nothing, sensors and llGetObjectDetails do not find it, and inputs to it are refused
  const QString carrotSource = "default { on_rez(integer p) { llListen(5, \"\", NULL_KEY, \"\"); } listen(integer c, string n, key i, string m) { llOwnerSay(m); } }";
  const QString stationSource =
    "default { touch_start(integer n) { if (llDetectedTouchFace(0) >= 0) {} llRezObject(\"Carrot\", llGetPos(), ZERO_VECTOR, ZERO_ROTATION, 0); }"
    " object_rez(key id) { llSetObjectDesc(id); llSetTimerEvent(2.5); }"
    " timer() { llSetTimerEvent(0); llOwnerSay((string)llGetListLength(llGetObjectDetails((key)llGetObjectDesc(), [OBJECT_NAME]))); llSensor(\"Carrot\", NULL_KEY, SCRIPTED, 20, PI); }"
    " sensor(integer n) { llOwnerSay(\"found\"); } no_sensor() { llOwnerSay(\"none\"); } }";
  const QJsonObject answer = station(stationSource, carrot(carrotSource),
                                     QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Station"}},
                                                QJsonObject{{"at", 2}, {"type", "take"}, {"object", "Carrot"}},
                                                QJsonObject{{"at", 3}, {"type", "chat"}, {"channel", 5}, {"text", "lost"}},
                                                QJsonObject{{"at", 3}, {"type", "touch"}, {"object", "Carrot"}}});
  QCOMPARE(said(answer, "Station"), (QStringList{"0", "none"}));
  QCOMPARE(said(answer, "Carrot"), QStringList());
  bool refused = false;
  for (const QJsonObject& e : entries(answer, "input"))
    if (e["input"].toString() == "touch" && e["error"].toString().contains("taken")) refused = true;
  QVERIFY(refused);
  QCOMPARE(objectNamed(answer, "Carrot")["taken"].toBool(), true);
}

void LslRezTest::timerWhileTaken()
{
  // a timer that fell due while the object was in the inventory fires once after the rez, then keeps its interval
  const QString carrotSource =
    "default { on_rez(integer p) { if (p) llSetTimerEvent(1); } timer() { llOwnerSay(\"tick\"); } }";
  const QJsonObject answer = station(REZ_ON_TOUCH, carrot(carrotSource),
                                     QJsonArray{QJsonObject{{"at", 0.5}, {"type", "touch"}, {"object", "Station"}},
                                                QJsonObject{{"at", 1.7}, {"type", "take"}, {"object", "Carrot"}},
                                                QJsonObject{{"at", 5}, {"type", "rez"}, {"item", "Carrot"}}},
                                     6.6);
  QStringList ticks;
  for (const QJsonValue& v : answer["log"].toArray())
    if (v.toObject()["type"].toString() == "owner_say" && v.toObject()["object"].toString() == "Carrot")
      ticks << QString::number(v.toObject()["t"].toDouble());
  QCOMPARE(ticks, (QStringList{"1.5", "5", "6"}));
}

void LslRezTest::derezToInventoryAndBack()
{
  const QString stationSource =
    "key k; integer step; default { touch_start(integer n) { step++;"
    " if (step == 1) k = llRezObjectWithParams(\"Carrot\", [REZ_PARAM, 1]);"
    " else if (step == 2) llOwnerSay(\"derez \" + (string)llDerezObject(k, DEREZ_TO_INVENTORY));"
    " else k = llRezObjectWithParams(\"Carrot 1\", [REZ_PARAM, 2]); }"
    " changed(integer c) { llOwnerSay(\"items \" + (string)llGetInventoryNumber(INVENTORY_OBJECT) + \" \" + llGetInventoryName(INVENTORY_OBJECT, 1)); } }";
  const QString carrotSource = "integer n; default { on_rez(integer p) { n++; llOwnerSay(llGetObjectName() + \" \" + (string)n + \" \" + (string)p); } }";
  const QJsonObject answer = station(stationSource, carrot(carrotSource),
                                     QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Station"}},
                                                QJsonObject{{"at", 2}, {"type", "touch"}, {"object", "Station"}},
                                                QJsonObject{{"at", 3}, {"type", "touch"}, {"object", "Station"}}});
  // derez: the carrot goes into the station as "Carrot 1" (the name is taken), the station gets changed; rezzing "Carrot 1"
  // brings the same carrot back (its count goes on). The item is copyable, so it stays in the station with a copy of the carrot
  // (WP-09 part 3) and the station's inventory does not change
  QCOMPARE(said(answer, "Station"), (QStringList{"derez 1", "items 2 Carrot 1"}));
  QCOMPARE(said(answer, "Carrot"), (QStringList{"Carrot 1 1", "Carrot 1 2 2"}));
  const QList<QJsonObject> takes = entries(answer, "take");
  QCOMPARE(takes.size(), 1);
  QCOMPARE(takes[0]["to"].toString(), QString("Station"));
  QCOMPARE(takes[0]["item"].toString(), QString("Carrot 1"));
}

void LslRezTest::detectedRezzer()
{
  const QString stationSource =
    "default { touch_start(integer n) { llRezObject(\"Carrot\", llGetPos(), ZERO_VECTOR, ZERO_ROTATION, 0); }"
    " object_rez(key id) { llSensor(\"Carrot\", NULL_KEY, SCRIPTED, 20, PI); }"
    " sensor(integer n) { llOwnerSay((string)(llDetectedRezzer(0) == llGetKey())); } }";
  const QJsonObject answer = station(stationSource, carrot("default { on_rez(integer p) { } }"),
                                     QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Station"}}});
  QCOMPARE(said(answer, "Station"), QStringList{"1"});
}

void LslRezTest::singleScriptRun()
{
  // a run with one "source" and a top-level inventory: the rezzed object names itself in the log
  const QJsonObject answer = Control::run(QJsonObject{
    {"command", "lsl_run"}, {"source", REZ_ON_TOUCH},
    {"inventory", QJsonArray{carrot("default { on_rez(integer p) { llOwnerSay(\"up\"); } }")}},
    {"inputs", QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}}}}, {"seconds", 2}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(said(answer, "Carrot"), QStringList{"up"});
}

void LslRezTest::refusedInputs()
{
  const QJsonObject worn{{"name", "Hud"}, {"source", "default { state_entry() { } }"}, {"attached", 35}};
  const QJsonObject other{{"name", "Theirs"}, {"source", "default { state_entry() { } }"}, {"owner", "b0b00000-0000-4000-8000-000000000001"}};
  const QJsonObject answer = station(REZ_ON_TOUCH, carrot("default { on_rez(integer p) { } }"),
                                     QJsonArray{QJsonObject{{"at", 1}, {"type", "take"}, {"object", "Hud"}},
                                                QJsonObject{{"at", 1}, {"type", "take"}, {"object", "Theirs"}},
                                                QJsonObject{{"at", 1}, {"type", "rez"}, {"item", "Nothing"}},
                                                QJsonObject{{"at", 1}, {"type", "take"}, {"object", "Carrot"}},
                                                QJsonObject{{"at", 2}, {"type", "take"}, {"object", "Station"}},
                                                QJsonObject{{"at", 3}, {"type", "take"}, {"object", "Station"}}},
                                     4, QJsonArray{worn, other});
  QStringList errors;
  for (const QJsonObject& e : entries(answer, "input")) errors << e["error"].toString();
  QCOMPARE(errors, (QStringList{
    "The object is worn; a detach input takes a worn object off.",
    "Only the object's owner can take it in the sandbox.",
    "The inventory of Owner has no item named \"Nothing\" (only objects taken or given there are in it).",
    "There is no object named \"Carrot\".",   // not rezzed yet
    "",
    "The object is in an inventory already."}));
}

void LslRezTest::inputIsChecked()
{
  auto runItem = [](const QJsonObject& item) {
    return Control::run(QJsonObject{{"command", "lsl_run"}, {"source", "default { state_entry() { } }"}, {"inventory", QJsonArray{item}}});
  };
  auto error = [](const QJsonObject& answer) { return answer["ok"].toBool() ? QString("ok") : answer["error"].toString(); };
  QCOMPARE(error(runItem(QJsonObject{{"name", "N"}, {"type", "notecard"}, {"scripts", QJsonArray{}}})),
           QString("inventory item 1: \"scripts\" is only for an object item with \"scripts\" (type object)."));
  QCOMPARE(error(runItem(QJsonObject{{"name", "C"}, {"type", "object"}, {"state_entry", false}})),
           QString("inventory item 1: \"state_entry\" is only for an object item with \"scripts\" (type object)."));
  QCOMPARE(error(runItem(QJsonObject{{"name", "C"}, {"type", "object"}, {"copy", false}})), QString("ok"));   // every item has permissions
  QCOMPARE(error(runItem(carrot("default { state_entry() { x = 1; } }"))),
           QString("inventory item 1: script 1: the script does not compile (line 1, column 27: The variable x is not declared.), so nothing was run."));
  QCOMPARE(error(runItem(carrot("default { on_rez(integer p) { } }", QJsonObject{{"linkset_data", QJsonObject{{"a", 1}}}}))),
           QString("inventory item 1: \"linkset_data\": the value of \"a\" must be text."));
  QCOMPARE(error(runItem(carrot("default { on_rez(integer p) { } }", QJsonObject{{"state_entry", "yes"}}))),
           QString("inventory item 1: \"state_entry\" must be true or false."));
  QCOMPARE(error(runItem(carrot("default { on_rez(integer p) { } }"))), QString("ok"));
  auto runInput = [](const QJsonObject& input) {
    return Control::run(QJsonObject{{"command", "lsl_run"}, {"source", "default { state_entry() { } }"}, {"inputs", QJsonArray{input}}});
  };
  QCOMPARE(error(runInput(QJsonObject{{"type", "rez"}})),
           QString("Input 1: a rez input needs \"item\": the name of an object in the inventory of the avatar who rezzes it (the owner unless \"name\"/\"id\" say), text of 1 to 63 characters."));
  QCOMPARE(error(runInput(QJsonObject{{"type", "touch"}, {"position", QJsonArray{1, 2, 3}}})), QString("Input 1: \"position\" is only for rez."));
  QCOMPARE(error(runInput(QJsonObject{{"type", "rez"}, {"item", "A"}, {"position", QJsonArray{300, 2, 3}}})),
           QString("Input 1: \"position\" must be [x, y, z] in region metres (x and y 0 to 256, z 0 to 4096)."));
  QCOMPARE(error(runInput(QJsonObject{{"type", "take"}, {"item", "A"}})), QString("Input 1: \"item\" is only for drop, rez and give."));
}

void LslRezTest::worldLimit()
{
  // a sandbox limit, not Second Life's: at most MAX_WORLD_OBJECTS objects in all
  const QString stationSource =
    "default { touch_start(integer n) { integer i; for (i = 0; i < 520; i++) llRezObject(\"Carrot\", llGetPos(), ZERO_VECTOR, ZERO_ROTATION, i); } }";
  const QJsonObject answer = station(stationSource, carrot("default { on_rez(integer p) { } }"), QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Station"}}}, 2);
  int ok = 0, limited = 0;
  for (const QJsonObject& e : entries(answer, "rez"))
  {
    if (e["result"].toString() == "ok") ++ok;
    if (e["result"].toString() == "sandbox_limit") ++limited;
  }
  QCOMPARE(ok, Sandbox::MAX_WORLD_OBJECTS - 1);
  QCOMPARE(limited, 520 - (Sandbox::MAX_WORLD_OBJECTS - 1));
  QCOMPARE(answer["objects"].toArray().size(), Sandbox::MAX_WORLD_OBJECTS);
}

QTEST_GUILESS_MAIN(LslRezTest)
#include "tst_lslrez.moc"
