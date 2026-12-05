/*
 * PinglyMotion - tests for copying and giving objects in the Script Lab sandbox (WP-09 parts 3 and 4)
 *
 * Part 3: the copy input (shift-drag with copy permission): a new key and handle, the same Linkset Data, and the copy's scripts
 * start again (state_entry, as in Second Life), no on_rez; an object dropped from the owner's inventory into another object
 * keeps its state when that object rezzes it; a copyable object rezzed from an inventory leaves a copy behind; no-copy
 * objects and items are refused or move instead.
 * Part 4: the give input, llGiveInventory of an object to an avatar, the rez input of another avatar, llTransferOwnership
 * (in place, TRANSFER_FLAG_TAKE, TRANSFER_FLAG_COPY), changed(CHANGED_OWNER) and next-owner permissions, and the expectations
 * owner and inventory.
 * The expected values follow the Second Life wiki; where the wiki says nothing the sandbox's documented choice is tested
 * (docs/SCRIPT_LAB.md, "Objects that are copied and given").
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QJsonArray>
#include <QJsonDocument>
#include <QTest>

#include "scriptlab/lsl/control.h"
#include "scriptlab/lsl/expect.h"
#include "scriptlab/lsl/sandbox.h"

using namespace lsl;

static const char* const BUYER = "b0b00000-0000-4000-8000-000000000001";

class LslGiveTest : public QObject
{
  Q_OBJECT

  private slots:
    void copyRestartsScripts();
    void dropFromInventoryKeepsState();
    void copyRefused();
    void rezCopyableLeavesCopy();
    void rezNoCopyMoves();
    void giveFromObjectToAvatar();
    void giveNoTransferAndNoCopy();
    void giveInputBetweenAvatars();
    void giveInputRefused();
    void transferInPlace();
    void transferTakeAndCopy();
    void transferRefusedAndErrors();
    void permMasks();
    void expectations();
    void inputIsChecked();

  private:
    static QJsonObject run(const QJsonArray& objects, const QJsonArray& inputs, double seconds = 6, bool buyer = true,
                           const QJsonObject& buyerExtra = QJsonObject());
    static QJsonObject carrot(const QString& source, const QJsonObject& extra = QJsonObject());
    static QStringList said(const QJsonObject& answer, const QString& object = QString());
    static QList<QJsonObject> entries(const QJsonObject& answer, const QString& type);
    static QJsonObject objectNamed(const QJsonObject& answer, const QString& name);
    static QStringList inventoryOf(const QJsonObject& answer, const QString& avatar);
    static QStringList errors(const QJsonObject& answer);
};

QJsonObject LslGiveTest::run(const QJsonArray& objects, const QJsonArray& inputs, double seconds, bool buyer, const QJsonObject& buyerExtra)
{
  QJsonObject request{{"command", "lsl_run"}, {"objects", objects}, {"inputs", inputs}, {"seconds", seconds}};
  if (buyer)
  {
    QJsonObject b{{"name", "Buyer"}, {"key", BUYER}, {"position", QJsonArray{129, 128, 20}}};
    for (auto it = buyerExtra.begin(); it != buyerExtra.end(); ++it) b[it.key()] = it.value();
    request["avatars"] = QJsonArray{b};
  }
  return Control::run(request);
}

QJsonObject LslGiveTest::carrot(const QString& source, const QJsonObject& extra)
{
  QJsonObject item{{"name", "Carrot"}, {"type", "object"}, {"scripts", QJsonArray{QJsonObject{{"name", "Carrot"}, {"source", source}}}}};
  for (auto it = extra.begin(); it != extra.end(); ++it) item[it.key()] = it.value();
  return item;
}

QStringList LslGiveTest::said(const QJsonObject& answer, const QString& object)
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

QList<QJsonObject> LslGiveTest::entries(const QJsonObject& answer, const QString& type)
{
  QList<QJsonObject> out;
  for (const QJsonValue& v : answer["log"].toArray())
    if (v.toObject()["type"].toString() == type) out << v.toObject();
  return out;
}

QJsonObject LslGiveTest::objectNamed(const QJsonObject& answer, const QString& name)
{
  for (const QJsonValue& v : answer["objects"].toArray())
    if (v.toObject()["name"].toString() == name) return v.toObject();
  return QJsonObject();
}

QStringList LslGiveTest::inventoryOf(const QJsonObject& answer, const QString& avatar)
{
  QStringList out;
  for (const QJsonValue& v : answer["inventories"].toArray())
    if (v.toObject()["name"].toString() == avatar)
      for (const QJsonValue& item : v.toObject()["items"].toArray()) out << item.toObject()["name"].toString();
  return out;
}

QStringList LslGiveTest::errors(const QJsonObject& answer)
{
  QStringList out;
  for (const QJsonObject& e : entries(answer, "input"))
    if (e.contains("error")) out << e["error"].toString();
  return out;
}

// a box given in the request: counts touches in a global and in Linkset Data, counts its starts in Linkset Data and listens
// on channel 5 (the questions of tools/firestorm/lsl_questions_lifecycle.lsl, in short)
static const char* const BOX =
  "integer touches; integer listening; default { state_entry() { integer s = (integer)llLinksetDataRead(\"starts\") + 1;"
  " llLinksetDataWrite(\"starts\", (string)s); llOwnerSay(\"start \" + (string)s + \" \" + (string)touches + \" \" + (string)(listening != 0)"
  " + \" \" + (string)((integer)llLinksetDataRead(\"touches\"))); listening = llListen(5, \"\", NULL_KEY, \"\"); }"
  " touch_start(integer n) { touches++; llLinksetDataWrite(\"touches\", (string)touches); }"
  " on_rez(integer p) { llOwnerSay(\"on_rez\"); }"
  " listen(integer c, string nm, key i, string m) { llOwnerSay(m + \" \" + (string)touches + \" \" + (string)llGetKey() + \" \" + llGetObjectName()); } }";

void LslGiveTest::copyRestartsScripts()
{
  // Second Life (the project owner's run of lsl_questions_lifecycle.lsl in Firestorm, 5 Dec 2026, reference/lsl/
  // firestorm_lifecycle_2026-12-05.lslref): right after a shift-copy the script of the copy (the new key) starts again by
  // itself: state_entry, the global back to 0, no listen, Linkset Data kept, no on_rez. The object dragged on keeps its key
  // and its whole state.
  const QJsonObject answer = run(QJsonArray{QJsonObject{{"name", "Box"}, {"source", BOX}}},
                                 QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Box"}},
                                            QJsonObject{{"at", 1.5}, {"type", "touch"}, {"object", "Box"}},
                                            QJsonObject{{"at", 2}, {"type", "copy"}, {"object", "Box"}},
                                            QJsonObject{{"at", 3}, {"type", "touch"}, {"object", "Box 2"}},
                                            QJsonObject{{"at", 4}, {"type", "chat"}, {"channel", 5}, {"text", "hi"}}},
                                 5, false);
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  const QJsonObject box = objectNamed(answer, "Box"), copy = objectNamed(answer, "Box 2");
  QVERIFY(!copy.isEmpty());
  QVERIFY(copy["key"].toString() != box["key"].toString());
  // the box given in the request starts as rezzed (state_entry, then on_rez) and keeps its two touches and its listen
  QCOMPARE(said(answer, "Box"), (QStringList{"start 1 0 0 0", "on_rez", "hi 2 " + box["key"].toString() + " Box"}));
  // the copy: state_entry again with the global at 0 and no listen, the Linkset Data of the moment (1 start, 2 touches); no on_rez
  QCOMPARE(said(answer, "Box 2"), (QStringList{"start 2 0 0 2", "hi 1 " + copy["key"].toString() + " Box"}));
  const QList<QJsonObject> copied = entries(answer, "copied");
  QCOMPARE(copied.size(), 1);
  QCOMPARE(copied[0]["from"].toString(), QString("Box"));
  QCOMPARE(copied[0]["object"].toString(), QString("Box 2"));
  QCOMPARE(copied[0]["state"].toString(), QString("restarted"));
  QCOMPARE(copy["linkset_data"].toObject()["pairs"].toObject()["starts"].toString(), QString("2"));
  QCOMPARE(box["linkset_data"].toObject()["pairs"].toObject()["starts"].toString(), QString("1"));
}

void LslGiveTest::dropFromInventoryKeepsState()
{
  // Second Life (the same run): an object the owner took (one touch, a listen) and dragged from the inventory into another
  // box's contents, rezzed by that box with llRezObjectWithParams, keeps its script state: on_rez with the start parameter,
  // the global still 1, the listen still there, and the start string
  const QString counter =
    "integer touches; integer listening; default { state_entry() { listening = llListen(5, \"\", NULL_KEY, \"\"); }"
    " touch_start(integer n) { touches++; }"
    " on_rez(integer p) { llOwnerSay(\"rez \" + (string)p + \" \" + (string)touches + \" \" + (string)(listening != 0) + \" [\" + llGetStartString() + \"]\"); } }";
  const QString rezzer =
    "default { listen(integer c, string nm, key i, string m) { llRezObjectWithParams(llGetInventoryName(INVENTORY_OBJECT, 0),"
    " [REZ_POS, <0.0, 0.0, 0.5>, TRUE, FALSE, REZ_PARAM, 7, REZ_PARAM_STRING, \"SN-1\"]); }"
    " state_entry() { llListen(6, \"\", NULL_KEY, \"\"); }"
    " changed(integer c) { if (c & CHANGED_INVENTORY) llOwnerSay(\"inventory \" + (string)llGetInventoryNumber(INVENTORY_OBJECT)); }"
    " object_rez(key k) { llOwnerSay(\"object_rez\"); } }";
  for (const bool copyable : {true, false})
  {
    QJsonObject box{{"name", "Box"}, {"source", counter}, {"position", QJsonArray{128, 128, 20}}};
    if (!copyable) box["copy"] = false;
    const QJsonObject answer = run(QJsonArray{box, QJsonObject{{"name", "Rezzer"}, {"source", rezzer}, {"position", QJsonArray{130, 128, 20}}}},
                                   QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Box"}},
                                              QJsonObject{{"at", 2}, {"type", "take"}, {"object", "Box"}},
                                              QJsonObject{{"at", 3}, {"type", "drop"}, {"object", "Rezzer"}, {"item", "Box"}, {"item_type", "object"}},
                                              QJsonObject{{"at", 4}, {"type", "chat"}, {"channel", 6}, {"text", "rez"}}},
                                   6, false);
    QVERIFY2(errors(answer).isEmpty(), qPrintable(errors(answer).join("; ")));
    // a no-copy item leaves the rezzer when rezzed (CHANGED_INVENTORY); the order of the rezzer's object_rez and the new
    // object's on_rez is not fixed, so the lines are compared sorted
    QStringList lines = said(answer), want{"rez 0 0 1 []", "inventory 1", "object_rez", "rez 7 1 1 [SN-1]"};
    if (!copyable) want << "inventory 0";
    lines.sort();
    want.sort();
    QCOMPARE(lines, want);
    bool fromInventory = false;
    for (const QJsonObject& e : entries(answer, "input"))
      if (e["input"].toString() == "drop" && e["from_inventory"].toBool() && e["stored"].toBool() && e["result"].toString() == "dropped") fromInventory = true;
    QVERIFY(fromInventory);
    const QList<QJsonObject> rezzed = entries(answer, "rezzed");
    QCOMPARE(rezzed.size(), 1);
    QCOMPARE(rezzed[0]["state"].toString(), QString("kept"));
    // a copyable item stays in the owner's inventory too; a no-copy item moved into the box
    QCOMPARE(inventoryOf(answer, "Owner"), copyable ? QStringList{"Box"} : QStringList());
  }
}

void LslGiveTest::copyRefused()
{
  const QJsonObject nocopy{{"name", "Unique"}, {"source", "default { state_entry() { } }"}, {"copy", false}};
  const QJsonObject theirs{{"name", "Theirs"}, {"source", "default { state_entry() { } }"}, {"owner", BUYER}};
  const QJsonObject worn{{"name", "Hud"}, {"source", "default { state_entry() { } }"}, {"attached", 35}};
  const QJsonObject answer = run(QJsonArray{nocopy, theirs, worn},
                                 QJsonArray{QJsonObject{{"at", 1}, {"type", "copy"}, {"object", "Unique"}},
                                            QJsonObject{{"at", 1}, {"type", "copy"}, {"object", "Theirs"}},
                                            QJsonObject{{"at", 1}, {"type", "copy"}, {"object", "Hud"}},
                                            QJsonObject{{"at", 1}, {"type", "copy"}, {"object", "Theirs"}, {"id", BUYER}}},
                                 2);
  QCOMPARE(errors(answer), (QStringList{"The object is no-copy: its owner has no copy permission.",
                                        "Only the object's owner can copy it in the sandbox.",
                                        "The object is worn; Second Life copies only objects in the world."}));
  QCOMPARE(entries(answer, "copied").size(), 1);   // the buyer copies their own object
  QCOMPARE(objectNamed(answer, "Theirs 2")["owner"].toString(), QString(BUYER));
}

void LslGiveTest::rezCopyableLeavesCopy()
{
  // a copyable object taken by the owner can be rezzed again and again: each rez is a new object with the state it had when
  // taken (the global count goes on from there in each), and the item stays in the inventory
  const QString source = "integer n; default { on_rez(integer p) { n++; llOwnerSay((string)n + \" \" + (string)llGetKey()); } }";
  const QJsonObject station{{"name", "Station"},
                            {"source", "default { touch_start(integer n) { llRezObject(\"Carrot\", llGetPos(), ZERO_VECTOR, ZERO_ROTATION, 0); } }"},
                            {"inventory", QJsonArray{carrot(source)}}};
  const QJsonObject answer = run(QJsonArray{station},
                                 QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Station"}},
                                            QJsonObject{{"at", 2}, {"type", "take"}, {"object", "Carrot"}},
                                            QJsonObject{{"at", 3}, {"type", "rez"}, {"item", "Carrot"}},
                                            QJsonObject{{"at", 4}, {"type", "rez"}, {"item", "Carrot"}}},
                                 5, false);
  const QStringList lines = said(answer);
  QCOMPARE(lines.size(), 3);
  QVERIFY(lines[0].startsWith("1 "));
  QVERIFY(lines[1].startsWith("2 "));
  QVERIFY(lines[2].startsWith("2 "));   // the copy left behind had the state of the take (n = 1)
  QVERIFY(lines[1].mid(2) != lines[2].mid(2));   // two objects, two keys
  QCOMPARE(inventoryOf(answer, "Owner"), QStringList{"Carrot"});
  QCOMPARE(entries(answer, "rezzed").size(), 3);
}

void LslGiveTest::rezNoCopyMoves()
{
  // a no-copy object leaves the inventory when rezzed: the second rez is refused
  const QJsonObject station{{"name", "Station"},
                            {"source", "default { touch_start(integer n) { llRezObject(\"Carrot\", llGetPos(), ZERO_VECTOR, ZERO_ROTATION, 0); } }"},
                            {"inventory", QJsonArray{carrot("default { on_rez(integer p) { llOwnerSay(\"up\"); } }", QJsonObject{{"copy", false}})}}};
  const QJsonObject answer = run(QJsonArray{station},
                                 QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Station"}},
                                            QJsonObject{{"at", 2}, {"type", "take"}, {"object", "Carrot"}},
                                            QJsonObject{{"at", 3}, {"type", "rez"}, {"item", "Carrot"}},
                                            QJsonObject{{"at", 4}, {"type", "rez"}, {"item", "Carrot"}}},
                                 5, false);
  QCOMPARE(said(answer), (QStringList{"up", "up"}));
  QCOMPARE(errors(answer), QStringList{"The inventory of Owner has no item named \"Carrot\" (only objects taken or given there are in it)."});
  QVERIFY(!answer.contains("inventories"));   // nothing left in any inventory
}

static const char* const VENDOR =
  "default { touch_start(integer n) { llGiveInventory(llDetectedKey(0), \"Carrot\"); }"
  " changed(integer c) { if (c & CHANGED_INVENTORY) llOwnerSay(\"items \" + (string)llGetInventoryNumber(INVENTORY_OBJECT)); } }";

static const char* const GIFT =
  "integer n; default { on_rez(integer p) { n++; llOwnerSay(\"on_rez \" + (string)n + \" \" + llKey2Name(llGetOwner())); }"
  " changed(integer c) { if (c & CHANGED_OWNER) llOwnerSay(\"owner \" + llKey2Name(llGetOwner()) + \" \" + (string)(llGetObjectPermMask(MASK_OWNER) & PERM_COPY)"
  " + \" \" + (string)(llGetObjectPermMask(MASK_OWNER) & PERM_MODIFY) + \" \" + (string)(llGetObjectPermMask(MASK_OWNER) & PERM_TRANSFER)); } }";

void LslGiveTest::giveFromObjectToAvatar()
{
  // a vendor gives a copy of its carrot to the buyer who touches it; the buyer rezzes it: the buyer owns it, its script gets
  // on_rez, then changed(CHANGED_OWNER), and the buyer has the next owner's permissions (default: transfer only)
  const QJsonObject vendor{{"name", "Vendor"}, {"source", VENDOR}, {"inventory", QJsonArray{carrot(GIFT, QJsonObject{{"state_entry", true}})}}};
  const QJsonObject answer = run(QJsonArray{vendor},
                                 QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Vendor"}, {"id", BUYER}},
                                            QJsonObject{{"at", 2}, {"type", "rez"}, {"item", "Carrot"}, {"id", BUYER}}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(entries(answer, "give_inventory").value(0)["result"].toString(), QString("given"));
  QCOMPARE(said(answer, "Carrot"), (QStringList{"on_rez 1 Buyer", "owner Buyer 0 0 8192"}));
  QCOMPARE(said(answer, "Vendor"), QStringList());   // a copyable item stays: no CHANGED_INVENTORY
  QCOMPARE(objectNamed(answer, "Carrot")["owner"].toString(), QString(BUYER));
  QCOMPARE(objectNamed(answer, "Carrot")["owner_name"].toString(), QString("Buyer"));
  QCOMPARE(inventoryOf(answer, "Buyer"), QStringList());   // next owner has no copy: the item went out when rezzed
  // the owner can give to their own inventory: no owner change, no CHANGED_OWNER
  const QJsonObject own = run(QJsonArray{vendor},
                              QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Vendor"}},
                                         QJsonObject{{"at", 2}, {"type", "rez"}, {"item", "Carrot"}}});
  QCOMPARE(said(own, "Carrot"), QStringList{"on_rez 1 Owner"});
  QCOMPARE(inventoryOf(own, "Owner"), QStringList{"Carrot"});
}

void LslGiveTest::giveNoTransferAndNoCopy()
{
  // no-transfer: llGiveInventory to another avatar does nothing (result no_transfer); to the owner it works.
  // no-copy: the item leaves the vendor (changed with CHANGED_INVENTORY), and a second touch finds nothing.
  const QJsonObject vendor{{"name", "Vendor"}, {"source", VENDOR},
                           {"inventory", QJsonArray{carrot(GIFT, QJsonObject{{"transfer", false}})}}};
  const QJsonObject answer = run(QJsonArray{vendor},
                                 QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Vendor"}, {"id", BUYER}},
                                            QJsonObject{{"at", 2}, {"type", "touch"}, {"object", "Vendor"}}});
  const QList<QJsonObject> gives = entries(answer, "give_inventory");
  QCOMPARE(gives.size(), 2);
  QCOMPARE(gives[0]["result"].toString(), QString("no_transfer"));
  QCOMPARE(gives[1]["result"].toString(), QString("given"));
  QCOMPARE(inventoryOf(answer, "Buyer"), QStringList());
  QCOMPARE(inventoryOf(answer, "Owner"), QStringList{"Carrot"});

  const QJsonObject boxVendor{{"name", "Vendor"}, {"source", QString(VENDOR).replace("\"Carrot\"", "\"Box\"")},
                              {"inventory", QJsonArray{QJsonObject{{"name", "Box"}, {"type", "object"}, {"copy", false}}}}};
  const QJsonObject moved = run(QJsonArray{boxVendor},
                                QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Vendor"}, {"id", BUYER}},
                                           QJsonObject{{"at", 2}, {"type", "touch"}, {"object", "Vendor"}, {"id", BUYER}}});
  const QList<QJsonObject> boxGives = entries(moved, "give_inventory");
  QCOMPARE(boxGives.size(), 2);
  QCOMPARE(boxGives[0]["result"].toString(), QString("given"));
  QCOMPARE(boxGives[1]["result"].toString(), QString("not_found"));
  QCOMPARE(said(moved, "Vendor"), QStringList{"items 0"});
  QCOMPARE(inventoryOf(moved, "Buyer"), QStringList{"Box"});
}

void LslGiveTest::giveInputBetweenAvatars()
{
  // the owner takes a rezzed carrot and gives it to the buyer: the owner keeps it (copy), the buyer's copy has the same state
  // and Linkset Data; rezzed by the buyer it gets on_rez and changed(CHANGED_OWNER)
  const QString source =
    "integer n; default { on_rez(integer p) { n++; if (llGetStartString() != \"\") llLinksetDataWrite(\"sn\", llGetStartString());"
    " llOwnerSay((string)n + \" \" + llLinksetDataRead(\"sn\") + \" \" + llKey2Name(llGetOwner())); }"
    " changed(integer c) { if (c & CHANGED_OWNER) llOwnerSay(\"new owner \" + llKey2Name(llGetOwner())); } }";
  const QJsonObject station{{"name", "Station"},
                            {"source", "default { touch_start(integer n) { llRezObjectWithParams(\"Carrot\", [REZ_PARAM_STRING, \"SN-5\"]); } }"},
                            {"inventory", QJsonArray{carrot(source)}}};
  const QJsonObject answer = run(QJsonArray{station},
                                 QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Station"}},
                                            QJsonObject{{"at", 2}, {"type", "take"}, {"object", "Carrot"}},
                                            QJsonObject{{"at", 3}, {"type", "give"}, {"item", "Carrot"}, {"to", "Buyer"}},
                                            QJsonObject{{"at", 4}, {"type", "rez"}, {"item", "Carrot"}, {"id", BUYER}}});
  QVERIFY2(errors(answer).isEmpty(), qPrintable(errors(answer).join("; ")));
  QCOMPARE(said(answer), (QStringList{"1 SN-5 Owner", "2 SN-5 Buyer", "new owner Buyer"}));
  QCOMPARE(inventoryOf(answer, "Owner"), QStringList{"Carrot"});
  QCOMPARE(inventoryOf(answer, "Buyer"), QStringList());   // next owner no copy: rezzing took it out
  bool given = false;
  for (const QJsonObject& e : entries(answer, "input"))
    if (e["input"].toString() == "give" && e["to"].toString() == "Buyer") given = true;
  QVERIFY(given);
}

void LslGiveTest::giveInputRefused()
{
  const QJsonObject station{{"name", "Station"},
                            {"source", "default { touch_start(integer n) { llRezObject(\"Carrot\", llGetPos(), ZERO_VECTOR, ZERO_ROTATION, 0); } }"},
                            {"inventory", QJsonArray{carrot("default { on_rez(integer p) { } }", QJsonObject{{"transfer", false}})}}};
  const QJsonObject answer = run(QJsonArray{station},
                                 QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Station"}},
                                            QJsonObject{{"at", 2}, {"type", "take"}, {"object", "Carrot"}},
                                            QJsonObject{{"at", 3}, {"type", "give"}, {"item", "Carrot"}, {"to", "Buyer"}},
                                            QJsonObject{{"at", 3}, {"type", "give"}, {"item", "Carrot"}, {"to", "Nobody"}},
                                            QJsonObject{{"at", 3}, {"type", "give"}, {"item", "Nothing"}, {"to", "Buyer"}},
                                            QJsonObject{{"at", 3}, {"type", "give"}, {"item", "Carrot"}, {"to", "Owner"}},
                                            QJsonObject{{"at", 3}, {"type", "give"}, {"item", "Carrot"}, {"to", "Owner"}, {"id", BUYER}}});
  QCOMPARE(errors(answer), (QStringList{"The item is no-transfer: it cannot be given to another avatar.",
                                        "There is no avatar \"Nobody\" to give to (the owner, or an avatar of the avatars list).",
                                        "The inventory of Owner has no item named \"Nothing\".",
                                        "An avatar cannot give an item to themselves.",
                                        "The inventory of Buyer has no item named \"Carrot\"."}));
}

void LslGiveTest::transferInPlace()
{
  // llTransferOwnership(agent, 0, []): the object stays where it is, the owner changes after the event, and the scripts get
  // changed(CHANGED_OWNER); the new owner has the next owner's permissions
  const QString source =
    "default { touch_start(integer n) { llOwnerSay(\"result \" + (string)llTransferOwnership(\"" + QString(BUYER) + "\", 0, []) + \" \" + llKey2Name(llGetOwner())); }"
    " changed(integer c) { if (c & CHANGED_OWNER) llOwnerSay(\"owner \" + llKey2Name(llGetOwner()) + \" \" + (string)(llGetObjectPermMask(MASK_OWNER) & PERM_MODIFY)); } }";
  const QJsonObject answer = run(QJsonArray{QJsonObject{{"name", "Box"}, {"source", source}}},
                                 QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Box"}}}, 2);
  QCOMPARE(said(answer), (QStringList{"result 0 Owner", "owner Buyer 0"}));
  QCOMPARE(objectNamed(answer, "Box")["owner"].toString(), QString(BUYER));
  const QList<QJsonObject> changes = entries(answer, "owner_changed");
  QCOMPARE(changes.size(), 1);
  QCOMPARE(changes[0]["how"].toString(), QString("transfer"));
  QCOMPARE(changes[0]["owner_name"].toString(), QString("Buyer"));
}

void LslGiveTest::transferTakeAndCopy()
{
  const QString take =
    "integer n; default { touch_start(integer t) { n = 41; llTransferOwnership(\"" + QString(BUYER) + "\", TRANSFER_FLAG_TAKE, []); }"
    " on_rez(integer p) { llOwnerSay(\"on_rez \" + (string)n); }"
    " changed(integer c) { if (c & CHANGED_OWNER) llOwnerSay(\"owner \" + llKey2Name(llGetOwner())); } }";
  const QJsonObject taken = run(QJsonArray{QJsonObject{{"name", "Box"}, {"source", take}}},
                                QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Box"}},
                                           QJsonObject{{"at", 2}, {"type", "rez"}, {"item", "Box"}, {"id", BUYER}}}, 3);
  // TRANSFER_FLAG_TAKE: into the buyer's inventory (no event while there); rezzed by the buyer: on_rez, then CHANGED_OWNER
  QCOMPARE(said(taken), (QStringList{"on_rez 0", "on_rez 41", "owner Buyer"}));   // the first on_rez is the start of the run
  QCOMPARE(objectNamed(taken, "Box")["owner"].toString(), QString(BUYER));

  const QString copy =
    "default { touch_start(integer t) { llOwnerSay((string)llTransferOwnership(\"" + QString(BUYER) + "\", TRANSFER_FLAG_COPY, [])); }"
    " changed(integer c) { if (c & CHANGED_OWNER) llOwnerSay(\"owner \" + llKey2Name(llGetOwner())); } }";
  const QJsonObject copied = run(QJsonArray{QJsonObject{{"name", "Box"}, {"source", copy}}},
                                 QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Box"}},
                                            QJsonObject{{"at", 2}, {"type", "rez"}, {"item", "Box"}, {"id", BUYER}}}, 3);
  // TRANSFER_FLAG_COPY: the box stays the owner's; the buyer rezzes the copy, which gets CHANGED_OWNER
  QCOMPARE(said(copied, "Box"), QStringList{"0"});
  QCOMPARE(objectNamed(copied, "Box")["owner"].toString(), QString(Sandbox::OWNER_KEY));
  QCOMPARE(said(copied, "Box 2"), QStringList{"owner Buyer"});
  QCOMPARE(objectNamed(copied, "Box 2")["owner"].toString(), QString(BUYER));
}

void LslGiveTest::transferRefusedAndErrors()
{
  // an avatar who refuses: TRANSFER_OK is answered, but nothing changes and no changed event comes (the wiki's only sign)
  const QString source =
    "default { touch_start(integer t) { llOwnerSay((string)llTransferOwnership(\"" + QString(BUYER) + "\", 0, [])); }"
    " changed(integer c) { llOwnerSay(\"changed\"); } }";
  const QJsonObject refused = run(QJsonArray{QJsonObject{{"name", "Box"}, {"source", source}}},
                                  QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Box"}}}, 2, true,
                                  QJsonObject{{"accepts_objects", false}});
  QCOMPARE(said(refused), QStringList{"0"});
  QCOMPARE(objectNamed(refused, "Box")["owner"].toString(), QString(Sandbox::OWNER_KEY));
  QCOMPARE(entries(refused, "ownership").last()["op"].toString(), QString("refused"));

  // TRANSFER_NO_PERMS -6: no-transfer, or no-copy with TRANSFER_FLAG_COPY; TRANSFER_NO_TARGET -2; TRANSFER_BAD_OPTS -1
  const QString all =
    "default { touch_start(integer t) { llOwnerSay((string)llTransferOwnership(\"" + QString(BUYER) + "\", TRANSFER_FLAG_COPY, []) + \" \""
    " + (string)llTransferOwnership(\"00000000-0000-4000-8000-00000000abcd\", 0, []) + \" \" + (string)llTransferOwnership(\"" + QString(BUYER) + "\", 1, [])); } }";
  const QJsonObject nocopy = run(QJsonArray{QJsonObject{{"name", "Box"}, {"source", all}, {"copy", false}}},
                                 QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Box"}}}, 2);
  QCOMPARE(said(nocopy), QStringList{"-6 -2 -1"});
  const QJsonObject notransfer = run(QJsonArray{QJsonObject{{"name", "Box"}, {"source", source}, {"transfer", false}}},
                                     QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Box"}}}, 2);
  QCOMPARE(said(notransfer), QStringList{"-6"});
  // an attachment: TRANSFER_NO_ATTACHMENT -7
  const QJsonObject worn = run(QJsonArray{QJsonObject{{"name", "Box"}, {"source", source}, {"attached", 35}}},
                               QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Box"}}}, 2);
  QCOMPARE(said(worn), QStringList{"-7"});
}

void LslGiveTest::permMasks()
{
  // llGetObjectPermMask and llGetInventoryPermMask read the permissions given in the request
  const QString source =
    "default { state_entry() { llOwnerSay((string)llGetObjectPermMask(MASK_OWNER) + \" \" + (string)llGetObjectPermMask(MASK_NEXT) + \" \""
    " + (string)llGetInventoryPermMask(\"Card\", MASK_OWNER) + \" \" + (string)llGetInventoryPermMask(\"Card\", MASK_NEXT)); } }";
  const QJsonObject answer = run(QJsonArray{QJsonObject{{"name", "Box"}, {"source", source}, {"modify", false},
                                                        {"next_owner", QJsonObject{{"copy", true}, {"transfer", false}}},
                                                        {"inventory", QJsonArray{QJsonObject{{"name", "Card"}, {"type", "notecard"}, {"copy", false}, {"transfer", false}}}}}},
                                 QJsonArray(), 1, false);
  // PERM_ALL without PERM_MODIFY; next owner PERM_MOVE | PERM_COPY; the card PERM_ALL without copy and transfer; next default
  const int all = 0x7FFFFFFF;
  QCOMPARE(said(answer), QStringList{QString("%1 %2 %3 %4").arg(all & ~0x4000).arg(0x80000 | 0x8000).arg(all & ~0x8000 & ~0x2000).arg(0x80000 | 0x2000)});
}

void LslGiveTest::expectations()
{
  QJsonObject answer = run(QJsonArray{QJsonObject{{"name", "Vendor"}, {"source", VENDOR}, {"inventory", QJsonArray{carrot(GIFT)}}}},
                           QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "Vendor"}, {"id", BUYER}}}, 2);
  QString problem;
  QCOMPARE(Expect::check(QJsonObject{{"inventory", "Carrot"}, {"avatar", "Buyer"}}, answer, problem), QString());
  QCOMPARE(problem, QString());
  QCOMPARE(Expect::check(QJsonObject{{"inventory", "Carrot"}, {"avatar", BUYER}}, answer, problem), QString());
  QCOMPARE(Expect::check(QJsonObject{{"inventory", "Carrot"}}, answer, problem), QString("the inventory of the owner has no item \"Carrot\""));
  QCOMPARE(Expect::check(QJsonObject{{"inventory", "Carrot"}, {"object", "Vendor"}}, answer, problem), QString());
  QCOMPARE(Expect::check(QJsonObject{{"owner", "Owner"}, {"object", "Vendor"}}, answer, problem), QString());
  QCOMPARE(Expect::check(QJsonObject{{"owner", Sandbox::OWNER_KEY}}, answer, problem), QString());
  QCOMPARE(Expect::check(QJsonObject{{"owner", "Buyer"}, {"object", "Vendor"}}, answer, problem), QString("Vendor is owned by Owner"));
  problem.clear();
  Expect::check(QJsonObject{{"owner", "Buyer"}, {"object", "Nope"}}, answer, problem);
  QCOMPARE(problem, QString("there is no object \"Nope\" in this run."));
  problem.clear();
  Expect::check(QJsonObject{{"inventory", "Carrot"}, {"object", "Vendor"}, {"avatar", "Buyer"}}, answer, problem);
  QCOMPARE(problem, QString("\"inventory\" looks in an avatar's inventory (\"avatar\") or an object's (\"object\"), not both."));
}

void LslGiveTest::inputIsChecked()
{
  auto runInput = [](const QJsonObject& input) {
    return Control::run(QJsonObject{{"command", "lsl_run"}, {"source", "default { state_entry() { } }"}, {"inputs", QJsonArray{input}}});
  };
  auto error = [](const QJsonObject& answer) { return answer["ok"].toBool() ? QString("ok") : answer["error"].toString(); };
  QCOMPARE(error(runInput(QJsonObject{{"type", "give"}, {"to", "Buyer"}})),
           QString("Input 1: a give input needs \"item\": the name of an item in the giver's inventory, text of 1 to 63 characters."));
  QCOMPARE(error(runInput(QJsonObject{{"type", "give"}, {"item", "A"}})),
           QString("Input 1: a give input needs \"to\": the name or key of the avatar who gets it (the owner, or an avatar of the avatars list)."));
  QCOMPARE(error(runInput(QJsonObject{{"type", "touch"}, {"to", "Buyer"}})), QString("Input 1: \"to\" is only for give."));
  QCOMPARE(error(runInput(QJsonObject{{"type", "copy"}})), QString("ok"));
  auto runObject = [](const QJsonObject& extra) {
    QJsonObject o{{"name", "Box"}, {"source", "default { state_entry() { } }"}};
    for (auto it = extra.begin(); it != extra.end(); ++it) o[it.key()] = it.value();
    return Control::run(QJsonObject{{"command", "lsl_run"}, {"objects", QJsonArray{o}}});
  };
  QCOMPARE(error(runObject(QJsonObject{{"copy", "no"}})), QString("Object 1: \"copy\" must be true or false."));
  QCOMPARE(error(runObject(QJsonObject{{"next_owner", QJsonObject{{"sell", true}}}})),
           QString("Object 1: \"next_owner\" must be {\"copy\", \"modify\", \"transfer\"}, each true or false (what the next owner may do)."));
  QCOMPARE(error(Control::run(QJsonObject{{"command", "lsl_run"}, {"source", "default { state_entry() { } }"},
                                          {"avatars", QJsonArray{QJsonObject{{"name", "B"}, {"key", BUYER}, {"accepts_objects", 1}}}}})),
           QString("Avatar 1: \"accepts_objects\" must be true or false."));
}

QTEST_GUILESS_MAIN(LslGiveTest)
#include "tst_lslgive.moc"
