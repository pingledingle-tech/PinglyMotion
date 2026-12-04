/*
 * PinglyMotion - tests for RLV restrictions that stop the avatar in the Script Lab sandbox (src/scriptlab/rlvgate.*)
 * and for who controls RLV: the owner's worn and rezzed objects (a rezzed one gets a warning), other owners'
 * objects only through the relay the avatar wears. The rules follow Firestorm's RLVa 2.4.2 source (4 Dec 2026).
 *
 * Every test runs real LSL in the sandbox: a worn object sets restrictions with llOwnerSay("@..."), then an input of
 * the avatar (chat, touch, sit, stand, attach, detach) is blocked, changed or let through, and the log says why.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QJsonArray>
#include <QTest>

#include "scriptlab/lsl/control.h"
#include "scriptlab/rlvgate.h"
#include "scriptlab/rlvstate.h"

using namespace lsl;

namespace
{
  const char* const GUEST = "c0ffee00-0000-4000-8000-0000000000aa";

  QJsonObject obj(const QString& name, const QString& source, const QJsonObject& extra = QJsonObject())
  {
    QJsonObject o{{"name", name}, {"source", source}};
    for (auto it = extra.begin(); it != extra.end(); ++it) o[it.key()] = it.value();
    return o;
  }

  QJsonObject runObjects(const QJsonArray& objects, const QJsonArray& inputs, double seconds = 3, const QJsonValue& relay = QJsonValue())
  {
    QJsonObject request{{"command", "lsl_run"}, {"objects", objects}, {"inputs", inputs}, {"seconds", seconds}};
    if (!relay.isUndefined() && !relay.isNull()) request["relay"] = relay;
    return Control::run(request);
  }

  QJsonObject runOne(const QString& source, const QJsonArray& inputs, double seconds = 3)
  {
    return Control::run(QJsonObject{{"command", "lsl_run"}, {"source", source}, {"inputs", inputs}, {"seconds", seconds}});
  }

  QStringList said(const QJsonObject& a)
  {
    QStringList out;
    if (!a["ok"].toBool()) return QStringList{"NOT OK: " + a["error"].toString()};
    for (const QJsonValue& v : a["log"].toArray())
      if (v.toObject()["type"].toString() == "owner_say") out << v.toObject()["text"].toString();
    return out;
  }

  QList<QJsonObject> inputsOf(const QJsonObject& a)
  {
    QList<QJsonObject> out;
    for (const QJsonValue& v : a["log"].toArray())
      if (v.toObject()["type"].toString() == "input") out << v.toObject();
    return out;
  }

  QList<QJsonObject> rlvCommands(const QJsonObject& a)
  {
    QList<QJsonObject> out;
    for (const QJsonValue& v : a["log"].toArray())
      if (v.toObject()["type"].toString() == "rlv_command") out << v.toObject();
    return out;
  }

  // a worn object that sets `restrictions` at start and reports what it hears on channels 0, 5, 6 and 7
  QString listener(const QString& restrictions)
  {
    return QString(R"lsl(
default
{
  state_entry()
  {
    if ("%1" != "") llOwnerSay("%1");
    llListen(0, "", NULL_KEY, "");
    llListen(5, "", NULL_KEY, "");
    llListen(6, "", NULL_KEY, "");
    llListen(7, "", NULL_KEY, "");
  }
  listen(integer c, string n, key id, string m) { llOwnerSay("heard " + (string)c + " " + m); }
  touch_start(integer n) { llOwnerSay("touched"); }
  changed(integer c) { if (c & CHANGED_LINK) llOwnerSay("link changed"); }
  attach(key id) { if (id) llOwnerSay("attached"); else llOwnerSay("detached"); }
}
)lsl").arg(restrictions);
  }

  QJsonObject chat(double at, int channel, const QString& text, const QString& kind = "say")
  {
    QJsonObject c{{"at", at}, {"type", "chat"}, {"channel", channel}, {"text", text}};
    if (kind != "say") c["kind"] = kind;
    return c;
  }
}

class LslRlvGateTest : public QObject
{
  Q_OBJECT

  private slots:
    void sendchatBlocksPublicChatButNotEmotes();
    void sendchatFilterRules();
    void sendchannelExceptNeedsThePlainForm();
    void redirchatSendsChatToAnotherChannel();
    void sendchannelBlocksOtherChannelsWithExceptions();
    void sendchannelSecCountsOnlyItsOwnExceptions();
    void chatVolumeChanges();
    void otherAvatarsAreNeverStopped();
    void touchallAndTouchme();
    void touchfarUsesDistance();
    void touchworldWithException();
    void sitAndUnsit();
    void sittpUsesDistance();
    void detachLockAndRemattach();
    void addattachAndLockedPoint();
    void rezzedObjectOfTheOwnerRestricts();
    void objectOfAnotherOwnerIsIgnored();
    void oneObjectWorldCountsAsWorn();
    void relayRestrictionsBlockToo();
    void touchRulesFromRlva();
    void sitRulesFromRlva();
};

void LslRlvGateTest::sendchatBlocksPublicChatButNotEmotes()
{
  // RLVa sends "..." instead of the chat; a short emote and other channels go through
  const QJsonObject a = runOne(listener("@sendchat=n"), {chat(1, 0, "hello"), chat(2, 0, "/me waves"), chat(2.5, 5, "on five")});
  QCOMPARE(said(a), QStringList({"heard 0 ...", "heard 0 /me waves", "heard 5 on five"}));
  const QList<QJsonObject> in = inputsOf(a);
  QCOMPARE(in.size(), 3);
  QCOMPARE(in[0]["changed"].toString(), QString("Changed by RLV: @sendchat=n (held by c0ffee00-0000-4000-8000-000000000002). The chat was sent as \"...\"."));
  QCOMPARE(in[0]["sent_text"].toString(), QString("..."));
  QVERIFY(!in[1].contains("changed"));
  QVERIFY(!in[2].contains("changed"));
}

void LslRlvGateTest::sendchatFilterRules()
{
  bool changed = false;
  QCOMPARE(RlvGate::sendchatFilter("hello there", false, changed), QString("..."));
  QVERIFY(changed);
  QCOMPARE(RlvGate::sendchatFilter("((brb))", false, changed), QString("((brb))"));
  QVERIFY(!changed);
  QCOMPARE(RlvGate::sendchatFilter("/wave", false, changed), QString("/wave"));
  QCOMPARE(RlvGate::sendchatFilter("/12345678", false, changed), QString("..."));
  // an emote: cut after a dot before character 20, else at 20 characters; never with @emote
  QCOMPARE(RlvGate::sendchatFilter("/me nods. And then says a lot", false, changed), QString("/me nods."));
  QCOMPARE(RlvGate::sendchatFilter("/me smiles at everyone in the room", false, changed), QString("/me smiles at everyo"));
  QCOMPARE(RlvGate::sendchatFilter("/me smiles at everyone in the room", true, changed), QString("/me smiles at everyone in the room"));
  QVERIFY(!changed);
  QCOMPARE(RlvGate::sendchatFilter("/me \u00e6\u00f8\u00e5\u00e6\u00f8\u00e5\u00e6\u00f8\u00e5\u00e6\u00f8\u00e5\u00e6\u00f8\u00e5", false, changed),
           QString("/me \u00e6\u00f8\u00e5\u00e6\u00f8\u00e5\u00e6\u00f8\u00e5\u00e6\u00f8\u00e5\u00e6\u00f8\u00e5").left(20));
  // a sign that could hide speech makes the whole emote "..."
  QCOMPARE(RlvGate::sendchatFilter("/me says \"hi\"", true, changed), QString("..."));
  QCOMPARE(RlvGate::sendchatFilter("/me waves - hi", true, changed), QString("..."));
  QCOMPARE(RlvGate::sendchatFilter("/me (ooc)", true, changed), QString("..."));
}

void LslRlvGateTest::sendchannelExceptNeedsThePlainForm()
{
  // @sendchannel_except:5=n alone blocks nothing; with @sendchannel_except=n channel 5 is blocked and 6 is not
  QJsonObject a = runOne(listener("@sendchannel_except:5=n"), {chat(1, 5, "five")});
  QCOMPARE(said(a), QStringList({"heard 5 five"}));
  a = runOne(listener("@sendchannel_except=n,sendchannel_except:5=n"), {chat(1, 5, "five"), chat(2, 6, "six")});
  QCOMPARE(said(a), QStringList({"heard 6 six"}));
  QVERIFY(inputsOf(a)[0]["blocked"].toString().startsWith("Blocked by RLV: @sendchannel_except:5=n"));
}

void LslRlvGateTest::redirchatSendsChatToAnotherChannel()
{
  const QJsonObject a = runOne(listener("@redirchat:7=add"), {chat(1, 0, "hello"), chat(2, 0, "/me nods")});
  QCOMPARE(said(a), QStringList({"heard 7 hello", "heard 0 /me nods"}));
  const QList<QJsonObject> in = inputsOf(a);
  QCOMPARE(in[0]["sent_on"].toArray(), QJsonArray({7}));
  QVERIFY(in[0]["changed"].toString().startsWith("Changed by RLV: @redirchat:7=n"));

  // an emote goes to the @rediremote channel instead
  const QJsonObject b = runOne(listener("@rediremote:6=add"), {chat(1, 0, "/me nods"), chat(2, 0, "hello")});
  QCOMPARE(said(b), QStringList({"heard 6 /me nods", "heard 0 hello"}));
}

void LslRlvGateTest::sendchannelBlocksOtherChannelsWithExceptions()
{
  const QJsonObject a = runOne(listener("@sendchannel=n,sendchannel:5=n"), {chat(1, 5, "five"), chat(2, 6, "six"), chat(2.5, 0, "zero")});
  QCOMPARE(said(a), QStringList({"heard 5 five", "heard 0 zero"}));
  QCOMPARE(inputsOf(a)[1]["blocked"].toString(),
           QString("Blocked by RLV: @sendchannel=n (held by c0ffee00-0000-4000-8000-000000000002). The chat on channel 6 was not sent."));
}

void LslRlvGateTest::sendchannelSecCountsOnlyItsOwnExceptions()
{
  // the collar holds sendchannel_sec; the cuff's exception for 5 does not count, the collar's own for 6 does
  const QJsonObject a = runObjects({obj("collar", listener("@sendchannel_sec=n,sendchannel:6=n"), {{"attached", 39}}),
                                    obj("cuff", "default { state_entry() { llOwnerSay(\"@sendchannel:5=n\"); } }", {{"attached", 5}})},
                                   {chat(1, 5, "five"), chat(2, 6, "six")});
  QCOMPARE(said(a), QStringList({"attached", "heard 6 six"}));
  QVERIFY(inputsOf(a)[0]["blocked"].toString().startsWith("Blocked by RLV: @sendchannel_sec=n"));
}

void LslRlvGateTest::chatVolumeChanges()
{
  // @chatnormal comes first in RLVa: a shout becomes a whisper too
  const QJsonObject a = runOne(listener("@chatshout=n,chatnormal=n"), {chat(1, 0, "loud", "shout"), chat(2, 0, "normal")});
  const QList<QJsonObject> in = inputsOf(a);
  QCOMPARE(in[0]["sent_as"].toString(), QString("whisper"));
  QCOMPARE(in[0]["changed"].toString(), QString("Changed by RLV: @chatnormal=n (held by c0ffee00-0000-4000-8000-000000000002). The shout became a whisper."));
  QCOMPARE(in[1]["sent_as"].toString(), QString("whisper"));
  QCOMPARE(said(a), QStringList({"heard 0 loud", "heard 0 normal"}));

  // a whisper becomes normal chat: an object 15 m away hears it now
  const QJsonObject b = runObjects({obj("collar", "default { state_entry() { llOwnerSay(\"@chatwhisper=n\"); } }", {{"attached", 39}}),
                                    obj("ear", listener(""), {{"position", QJsonArray{143, 128, 20}}})},
                                   {chat(1, 0, "psst", "whisper")});
  QCOMPARE(said(b), QStringList({"heard 0 psst"}));
  const QJsonObject c = runObjects({obj("collar", "default { state_entry() { } }", {{"attached", 39}}),
                                    obj("ear", listener(""), {{"position", QJsonArray{143, 128, 20}}})},
                                   {chat(1, 0, "psst", "whisper")});
  QCOMPARE(said(c), QStringList());
}

void LslRlvGateTest::otherAvatarsAreNeverStopped()
{
  QJsonObject c = chat(1, 0, "hello");
  c["id"] = GUEST;
  c["name"] = "Guest";
  QJsonObject t{{"at", 2}, {"type", "touch"}, {"id", GUEST}, {"name", "Guest"}};
  const QJsonObject a = runOne(listener("@sendchat=n,touchall=n"), {c, t});
  QCOMPARE(said(a), QStringList({"heard 0 hello", "touched"}));
}

void LslRlvGateTest::touchallAndTouchme()
{
  const QJsonArray touch{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "box"}}};
  QJsonObject a = runObjects({obj("collar", "default { state_entry() { llOwnerSay(\"@touchall=n\"); } }", {{"attached", 39}}),
                              obj("box", listener(""))},
                             touch);
  QCOMPARE(said(a), QStringList());
  QVERIFY(inputsOf(a)[0]["blocked"].toString().startsWith("Blocked by RLV: @touchall=n"));
  // @touchme of the touched object lets it be touched (a worn object, so it may set it)
  a = runObjects({obj("collar", "default { state_entry() { llOwnerSay(\"@touchall=n\"); } }", {{"attached", 39}}),
                  obj("box", listener("@touchme=add"), {{"attached", 5}})},
                 touch);
  QCOMPARE(said(a), QStringList({"attached", "touched"}));
}

void LslRlvGateTest::touchfarUsesDistance()
{
  const QString collar = "default { state_entry() { llOwnerSay(\"@touchfar=n\"); } }";
  QJsonObject a = runObjects({obj("collar", collar, {{"attached", 39}}), obj("box", listener(""), {{"position", QJsonArray{131, 128, 20}}})},
                             {QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "box"}}});
  QCOMPARE(said(a), QStringList());
  QCOMPARE(inputsOf(a)[0]["blocked"].toString(),
           QString("Blocked by RLV: @touchfar=n (held by c0ffee00-0000-4000-8000-000000000002). The object is 3.00 m away; at most 1.50 m is allowed. "
                   "The touch did not happen."));
  a = runObjects({obj("collar", collar, {{"attached", 39}}), obj("box", listener(""), {{"position", QJsonArray{129, 128, 20}}})},
                 {QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "box"}}});
  QCOMPARE(said(a), QStringList({"touched"}));
  // the old name with a distance as option
  a = runObjects({obj("collar", "default { state_entry() { llOwnerSay(\"@fartouch:5=n\"); } }", {{"attached", 39}}),
                  obj("box", listener(""), {{"position", QJsonArray{131, 128, 20}}})},
                 {QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "box"}}});
  QCOMPARE(said(a), QStringList({"touched"}));
}

void LslRlvGateTest::touchworldWithException()
{
  QJsonObject a = runObjects({obj("collar", "default { state_entry() { llOwnerSay(\"@touchworld=n\"); } }", {{"attached", 39}}),
                              obj("box", listener(""), {{"key", "c0ffee00-0000-4000-8000-0000000000b0"}}),
                              obj("door", listener(""), {{"key", "c0ffee00-0000-4000-8000-0000000000b1"}})},
                             {QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "box"}}, QJsonObject{{"at", 2}, {"type", "touch"}, {"object", "collar"}}});
  QCOMPARE(inputsOf(a)[0]["blocked"].toString().left(37), QString("Blocked by RLV: @touchworld=n (held b"));
  QVERIFY(!inputsOf(a)[1].contains("blocked"));   // a worn object is not in the world
  a = runObjects({obj("collar", "default { state_entry() { llOwnerSay(\"@touchworld=n,touchworld:c0ffee00-0000-4000-8000-0000000000b0=n\"); } }", {{"attached", 39}}),
                  obj("box", listener(""), {{"key", "c0ffee00-0000-4000-8000-0000000000b0"}}),
                  obj("door", listener(""), {{"key", "c0ffee00-0000-4000-8000-0000000000b1"}})},
                 {QJsonObject{{"at", 1}, {"type", "touch"}, {"object", "box"}}, QJsonObject{{"at", 2}, {"type", "touch"}, {"object", "door"}}});
  QCOMPARE(said(a), QStringList({"touched"}));
  QVERIFY(inputsOf(a)[1].contains("blocked"));
}

void LslRlvGateTest::sitAndUnsit()
{
  const QString collar = "default { state_entry() { llOwnerSay(\"@sit=n\"); } }";
  QJsonObject a = runObjects({obj("collar", collar, {{"attached", 39}}), obj("chair", listener(""))},
                             {QJsonObject{{"at", 1}, {"type", "sit"}, {"object", "chair"}}});
  QCOMPARE(said(a), QStringList());
  QCOMPARE(inputsOf(a)[0]["blocked"].toString(), QString("Blocked by RLV: @sit=n (held by c0ffee00-0000-4000-8000-000000000002). The avatar did not sit down."));

  a = runObjects({obj("collar", "default { touch_start(integer n) { llOwnerSay(\"@unsit=n\"); } }", {{"attached", 39}}), obj("chair", listener(""))},
                 {QJsonObject{{"at", 1}, {"type", "sit"}, {"object", "chair"}}, QJsonObject{{"at", 1.5}, {"type", "touch"}, {"object", "collar"}},
                  QJsonObject{{"at", 2}, {"type", "stand"}}});
  QCOMPARE(said(a), QStringList({"link changed"}));
  QCOMPARE(inputsOf(a)[2]["blocked"].toString(), QString("Blocked by RLV: @unsit=n (held by c0ffee00-0000-4000-8000-000000000002). The avatar stays seated."));
}

void LslRlvGateTest::sittpUsesDistance()
{
  const QString collar = "default { state_entry() { llOwnerSay(\"@sittp=n\"); } }";
  QJsonObject a = runObjects({obj("collar", collar, {{"attached", 39}}), obj("chair", listener(""), {{"position", QJsonArray{128, 138, 20}}})},
                             {QJsonObject{{"at", 1}, {"type", "sit"}, {"object", "chair"}}});
  QCOMPARE(said(a), QStringList());
  QVERIFY(inputsOf(a)[0]["blocked"].toString().contains("The object is 10.00 m away; it must be nearer than 1.50 m."));
  a = runObjects({obj("collar", collar, {{"attached", 39}}), obj("chair", listener(""), {{"position", QJsonArray{128, 129, 20}}})},
                 {QJsonObject{{"at", 1}, {"type", "sit"}, {"object", "chair"}}});
  QCOMPARE(said(a), QStringList({"link changed"}));
}

void LslRlvGateTest::detachLockAndRemattach()
{
  // the object locks itself
  QJsonObject a = runObjects({obj("collar", listener("@detach=n"), {{"attached", 39}})}, {QJsonObject{{"at", 1}, {"type", "detach"}}});
  QCOMPARE(said(a), QStringList({"attached"}));
  QCOMPARE(inputsOf(a)[0]["blocked"].toString(),
           QString("Blocked by RLV: @detach=n (held by c0ffee00-0000-4000-8000-000000000002). The object is locked and stays on."));
  // another object's lock on the neck point
  a = runObjects({obj("collar", listener(""), {{"attached", 39}}), obj("hud", "default { state_entry() { llOwnerSay(\"@detach:neck=n\"); } }", {{"attached", 35}})},
                 {QJsonObject{{"at", 1}, {"type", "detach"}, {"object", "collar"}}});
  QVERIFY(inputsOf(a)[0]["blocked"].toString().startsWith("Blocked by RLV: @detach:neck=n"));
  // @remattach blocks taking anything off
  a = runObjects({obj("collar", listener(""), {{"attached", 39}}), obj("hud", "default { state_entry() { llOwnerSay(\"@remattach=n\"); } }", {{"attached", 35}})},
                 {QJsonObject{{"at", 1}, {"type", "detach"}, {"object", "collar"}}});
  QVERIFY(inputsOf(a)[0]["blocked"].toString().startsWith("Blocked by RLV: @remattach=n"));
  // without restrictions it comes off
  a = runObjects({obj("collar", listener(""), {{"attached", 39}})}, {QJsonObject{{"at", 1}, {"type", "detach"}}});
  QCOMPARE(said(a), QStringList({"attached", "detached"}));
}

void LslRlvGateTest::addattachAndLockedPoint()
{
  const QJsonArray wear{QJsonObject{{"at", 1}, {"type", "attach"}, {"object", "cuff"}, {"point", 5}}};
  QJsonObject a = runObjects({obj("collar", "default { state_entry() { llOwnerSay(\"@addattach=n\"); } }", {{"attached", 39}}), obj("cuff", listener(""))}, wear);
    QCOMPARE(said(a), QStringList());
  QVERIFY(inputsOf(a)[0]["blocked"].toString().startsWith("Blocked by RLV: @addattach=n"));
  a = runObjects({obj("collar", "default { state_entry() { llOwnerSay(\"@detach:left hand=n\"); } }", {{"attached", 39}}), obj("cuff", listener(""))}, wear);
  QVERIFY(inputsOf(a)[0]["blocked"].toString().startsWith("Blocked by RLV: @detach:left hand=n"));
  a = runObjects({obj("collar", "default { state_entry() { llOwnerSay(\"@addattach:right hand=n\"); } }", {{"attached", 39}}), obj("cuff", listener(""))}, wear);
  QCOMPARE(said(a), QStringList({"attached"}));
}

void LslRlvGateTest::rezzedObjectOfTheOwnerRestricts()
{
  // Firestorm's RLVa takes RLV lines from a rezzed object the avatar owns (the project owner chose to follow it,
  // 4 Dec 2026); the log marks it "worn": false and pinglyscript warns (rlv-rezzed)
  const QString box = R"lsl(
default
{
  state_entry()
  {
    llListen(2222, "", NULL_KEY, "");
    llOwnerSay("@fly=n,versionnum=2222");
  }
  listen(integer c, string n, key id, string m) { llOwnerSay("answer " + m); }
}
)lsl";
  const QJsonObject a = runObjects({obj("collar", "default { state_entry() { llOwnerSay(\"@tplm=n\"); } }", {{"attached", 39}}), obj("box", box)}, QJsonArray());
  const QList<QJsonObject> cmds = rlvCommands(a);
  QCOMPARE(cmds.size(), 2);
  QVERIFY(!cmds[0].contains("worn"));
  QCOMPARE(cmds[1]["worn"].toBool(true), false);
  const QJsonArray results = cmds[1]["results"].toArray();
  QCOMPARE(results.size(), 2);
  QCOMPARE(results[0].toObject()["result"].toString(), Rlv::resultName(Rlv::Result::Success));
  QCOMPARE(said(a).size(), 1);
  QVERIFY(said(a)[0].startsWith("answer "));
  QJsonArray blocked = a["rlv"].toObject()["state"].toObject()["blocked"].toArray();
  QVERIFY(blocked.contains(QJsonValue("tplm")));
  QVERIFY(blocked.contains(QJsonValue("fly")));
  bool warned = false;
  for (const QJsonValue& w : a["warnings"].toArray())
    if (w.toObject()["code"].toString() == "rlv-rezzed" && w.toObject()["message"].toString().contains("needs a relay the avatar wears")) warned = true;
  QVERIFY(warned);
}

void LslRlvGateTest::objectOfAnotherOwnerIsIgnored()
{
  const QJsonObject a = runObjects({obj("mine", "default { state_entry() { } }", {{"attached", 39}}),
                                    obj("theirs", "default { state_entry() { llOwnerSay(\"@fly=n\"); } }",
                                        {{"attached", 39}, {"owner", GUEST}})},
                                   QJsonArray(), 1, QJsonValue());
  QVERIFY2(a["ok"].toBool(), qPrintable(a["error"].toString()));
  const QList<QJsonObject> cmds = rlvCommands(a);
  QCOMPARE(cmds.size(), 1);
  QVERIFY(cmds[0]["error"].toString().startsWith("The object belongs to another avatar"));
  QCOMPARE(a["rlv"].toObject()["state"].toObject()["blocked"].toArray(), QJsonArray());
}

void LslRlvGateTest::oneObjectWorldCountsAsWorn()
{
  const QJsonObject a = runOne("default { state_entry() { llOwnerSay(\"@fly=n\"); } }", QJsonArray(), 1);
  QCOMPARE(a["rlv"].toObject()["state"].toObject()["blocked"].toArray(), QJsonArray({"fly"}));
  QVERIFY(!rlvCommands(a)[0].contains("worn"));
}

void LslRlvGateTest::relayRestrictionsBlockToo()
{
  // a rezzed trap restricts through the built-in relay; the chat is then blocked
  const QString trap = R"lsl(
default
{
  state_entry() { llSay(-1812221819, "trap," + (string)llGetOwner() + ",@sendchat=n"); }
}
)lsl";
  const QJsonObject a = runObjects({obj("collar", listener(""), {{"attached", 39}}), obj("trap", trap)}, {chat(1, 0, "help")}, 2, true);
  QVERIFY(inputsOf(a)[0]["changed"].toString().startsWith("Changed by RLV: @sendchat=n (held by c0ffee00-0000-4000-8000-000000000003)."));
  // without the relay the trap holds nothing (it is rezzed, and llSay to the relay channel reaches no relay)
  const QJsonObject b = runObjects({obj("collar", listener(""), {{"attached", 39}}), obj("trap", trap)}, {chat(1, 0, "help")}, 2);
  QCOMPARE(said(b), QStringList({"attached", "heard 0 help"}));
  // with the relay the chat goes out as "..." (RLVa does not stop it)
  QCOMPARE(said(a), QStringList({"attached", "heard 0 ..."}));
}

void LslRlvGateTest::touchRulesFromRlva()
{
  RlvState rlv;
  RlvGate::TouchTarget far;
  far.key = "box";
  far.distance = 5.0;
  // @touchme passes @touchfar (and every touch block) but not @interact
  rlv.apply("collar", "@touchfar=n");
  QVERIFY(!RlvGate::touch(rlv, far).allowed);
  rlv.apply("box", "@touchme=n");
  QVERIFY(RlvGate::touch(rlv, far).allowed);
  rlv.apply("collar", "@interact=n");
  QVERIFY(RlvGate::touch(rlv, far).reason.startsWith("Blocked by RLV: @interact=n"));
  // @interact leaves the own HUD alone
  RlvGate::TouchTarget hud;
  hud.key = "hud";
  hud.attachPoint = 32;
  hud.wornBySelf = true;
  QVERIFY(RlvGate::touch(rlv, hud).allowed);
  rlv.reset();

  // @touchfar does not reach the avatar's own attachments
  RlvGate::TouchTarget own;
  own.key = "cuff";
  own.attachPoint = 6;
  own.wornBySelf = true;
  own.distance = 3.0;
  rlv.apply("collar", "@touchfar:1=n");
  QVERIFY(RlvGate::touch(rlv, own).allowed);
  // @touchattach blocks own attachments too (its exceptions are a known difference: the table takes no option)
  rlv.apply("collar", "@touchattach=n");
  QVERIFY(RlvGate::touch(rlv, own).reason.startsWith("Blocked by RLV: @touchattach=n"));
  rlv.reset();
  // @touchall never blocks a HUD
  rlv.apply("collar", "@touchall=n");
  QVERIFY(RlvGate::touch(rlv, hud).allowed);
  QVERIFY(!RlvGate::touch(rlv, own).allowed);
}

void LslRlvGateTest::sitRulesFromRlva()
{
  RlvState rlv;
  rlv.apply("collar", "@unsit=n");
  QVERIFY(RlvGate::sit(rlv, 1.0, false).allowed);
  QVERIFY(RlvGate::sit(rlv, 1.0, true).reason.startsWith("Blocked by RLV: @unsit=n"));
  rlv.reset();
  rlv.apply("collar", "@standtp=n");
  QVERIFY(RlvGate::sit(rlv, 1.0, true).reason.startsWith("Blocked by RLV: @standtp=n"));
  rlv.reset();
  rlv.apply("collar", "@fartouch:2=n");
  QVERIFY(RlvGate::sit(rlv, 1.9, false).allowed);
  QVERIFY(RlvGate::sit(rlv, 2.0, false).reason.contains("it must be nearer than 2.00 m"));
  rlv.reset();
  rlv.apply("collar", "@interact=n");
  QVERIFY(RlvGate::sit(rlv, 0.5, false).reason.startsWith("Blocked by RLV: @interact=n"));
}

QTEST_GUILESS_MAIN(LslRlvGateTest)
#include "tst_lslrlvgate.moc"
