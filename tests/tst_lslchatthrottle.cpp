/*
 * PinglyMotion - tests for Second Life's chat throttles in the Script Lab sandbox (item 5 of the sandbox gap list,
 * 8 Dec 2026). The numbers are the Second Life wiki's (llSay, llRegionSayTo, llInstantMessage), worked out by hand;
 * src/scriptlab/lsl/chatthrottle.h says which parts are not sure.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QJsonArray>
#include <QJsonObject>
#include <QTest>

#include "scriptlab/lsl/chatthrottle.h"
#include "scriptlab/lsl/control.h"

using namespace lsl;

class LslChatThrottleTest : public QObject
{
  Q_OBJECT

  private slots:
    void chatLetsTwoHundredThrough();
    void steadySpamStaysBlocked();
    void sayToBlocksEveryChannel();
    void sayToOtherChannelsNeverBlock();
    void imRollingWindow();
    void runDropsChatWithWarning();
    void otherChannelsAndOwnerSayAreFree();
    void debugChannelCounts();
    void sameOwnerSharesTheLimit();
    void otherOwnersHaveTheirOwn();
    void regionSayToBlockInRun();
    void longChatIsCutAt1024Bytes();

  private:
    static QJsonObject run(const QString& body, double seconds = 3);
    static QJsonObject runObjects(const QJsonArray& objects, double seconds = 3);
    static int count(const QJsonObject& answer, const QString& type);
    static QStringList warningCodes(const QJsonObject& answer);
    static QJsonObject object(const QString& name, const QString& owner, const QString& body);
};

namespace
{
  const char* const AVATAR = "b0000000-0000-4000-8000-000000000001";
  const char* const OTHER_OWNER = "c0000000-0000-4000-8000-000000000002";
}

QJsonObject LslChatThrottleTest::run(const QString& body, double seconds)
{
  return Control::run(QJsonObject{{"command", "lsl_run"}, {"source", "default { state_entry() {\n" + body + "\n} }"}, {"seconds", seconds}});
}

QJsonObject LslChatThrottleTest::runObjects(const QJsonArray& objects, double seconds)
{
  return Control::run(QJsonObject{{"command", "lsl_run"}, {"objects", objects}, {"seconds", seconds}});
}

QJsonObject LslChatThrottleTest::object(const QString& name, const QString& owner, const QString& body)
{
  QJsonObject o{{"name", name}, {"source", "default { state_entry() {\n" + body + "\n} }"}};
  if (!owner.isEmpty()) o["owner"] = owner;
  return o;
}

int LslChatThrottleTest::count(const QJsonObject& answer, const QString& type)
{
  int n = 0;
  for (const QJsonValue& v : answer["log"].toArray())
    if (v.toObject()["type"].toString() == type) ++n;
  return n;
}

QStringList LslChatThrottleTest::warningCodes(const QJsonObject& answer)
{
  QStringList out;
  for (const QJsonValue& v : answer["warnings"].toArray()) out << v.toObject()["code"].toString();
  return out;
}

void LslChatThrottleTest::chatLetsTwoHundredThrough()
{
  ChatThrottle t;
  for (int i = 0; i < 200; ++i) QVERIFY(t.allowChat(0.0));
  QVERIFY(!t.allowChat(0.0));
  QVERIFY(!t.allowChat(9.9));        // still 200 tries in the 10 seconds before
  QCOMPARE(t.droppedCount(ChatThrottle::Kind::Chat), 2);
  QCOMPARE(t.firstDrop(ChatThrottle::Kind::Chat), 0.0);
  // at t=10 the oldest of the newest 200 tries is 10 seconds old, so one passes (steadySpamStaysBlocked shows the drops count)
  QVERIFY(t.allowChat(10.0));
  ChatThrottle quiet;
  for (int i = 0; i < 200; ++i) QVERIFY(quiet.allowChat(0.0));
  QVERIFY(quiet.allowChat(10.0));
}

void LslChatThrottleTest::steadySpamStaysBlocked()
{
  // 25 lines a second is 250 in 10 seconds: after the first 200 nothing gets through, because the drops count too
  ChatThrottle t;
  int passed = 0;
  for (int i = 0; i < 1500; ++i) passed += t.allowChat(i * 0.04) ? 1 : 0;
  QCOMPARE(passed, 200);
  // 15 lines a second (150 in 10 s) is under the limit: everything passes
  ChatThrottle slow;
  passed = 0;
  for (int i = 0; i < 900; ++i) passed += slow.allowChat(i / 15.0) ? 1 : 0;
  QCOMPARE(passed, 900);
}

void LslChatThrottleTest::sayToBlocksEveryChannel()
{
  ChatThrottle t;
  for (int i = 0; i < 200; ++i) QVERIFY(t.allowSayTo(1.0, AVATAR, 0));
  QVERIFY(!t.sayToBlocked());
  QVERIFY(!t.allowSayTo(2.0, AVATAR, 0));
  QVERIFY(t.sayToBlocked());
  QCOMPARE(t.blockedBy(), QString(AVATAR));
  // the block holds for every destination and channel, also long after
  QVERIFY(!t.allowSayTo(3.0, OTHER_OWNER, -5));
  QVERIFY(!t.allowSayTo(5000.0, AVATAR, 7));
  QCOMPARE(t.droppedCount(ChatThrottle::Kind::SayTo), 3);
  // plain chat is another throttle
  QVERIFY(t.allowChat(5000.0));
}

void LslChatThrottleTest::sayToOtherChannelsNeverBlock()
{
  ChatThrottle t;
  for (int i = 0; i < 500; ++i) QVERIFY(t.allowSayTo(0.0, AVATAR, -42));
  // 200 to each of two destinations is fine: the count is per destination
  for (int i = 0; i < 200; ++i) QVERIFY(t.allowSayTo(0.0, AVATAR, 0));
  for (int i = 0; i < 200; ++i) QVERIFY(t.allowSayTo(0.0, OTHER_OWNER, 0));
  QVERIFY(!t.sayToBlocked());
  // spread over more than 10 seconds: no block either
  ChatThrottle spread;
  for (int i = 0; i < 400; ++i) QVERIFY(spread.allowSayTo(i * 0.06, AVATAR, 0));
  QVERIFY(!spread.sayToBlocked());
}

void LslChatThrottleTest::imRollingWindow()
{
  ChatThrottle t;
  for (int i = 0; i < 2500; ++i) QVERIFY(t.allowIm(1.0));
  QVERIFY(!t.allowIm(1.0));
  QVERIFY(!t.allowIm(1799.0));
  // the next half hour starts with all 2502 of the last one still counted ...
  QVERIFY(!t.allowIm(1800.0));
  // ... and half way through, half of them: 1251 + 1 is under 2500
  QVERIFY(t.allowIm(2700.0));
  QCOMPARE(t.droppedCount(ChatThrottle::Kind::Im), 3);
  QCOMPARE(t.firstDrop(ChatThrottle::Kind::Im), 1.0);
  // a whole empty half hour later nothing is left
  ChatThrottle later;
  for (int i = 0; i < 2600; ++i) later.allowIm(10.0);
  QVERIFY(later.allowIm(3600.0 + 1.0));
}

void LslChatThrottleTest::runDropsChatWithWarning()
{
  const QJsonObject r = run("integer i; for (i = 0; i < 230; ++i) llSay(0, \"x\" + (string)i);");
  QVERIFY2(r["ok"].toBool(), qPrintable(r["error"].toString()));
  QCOMPARE(count(r, "say"), 200);
  QCOMPARE(count(r, "chat_throttled"), 30);
  QVERIFY(warningCodes(r).contains("chat-throttled"));
  QVERIFY(r["warnings"].toArray()[warningCodes(r).indexOf("chat-throttled")].toObject()["message"].toString().startsWith("30 messages were dropped"));
  // the first drop says why
  for (const QJsonValue& v : r["log"].toArray())
    if (v.toObject()["type"].toString() == "chat_throttled")
    {
      QVERIFY(v.toObject()["note"].toString().contains("200 messages"));
      QCOMPARE(v.toObject()["text"].toString(), QString("x200"));
      break;
    }
}

void LslChatThrottleTest::otherChannelsAndOwnerSayAreFree()
{
  const QJsonObject r = run("integer i; for (i = 0; i < 300; ++i) { llSay(5, \"a\"); llOwnerSay(\"b\"); }");
  QVERIFY2(r["ok"].toBool(), qPrintable(r["error"].toString()));
  QCOMPARE(count(r, "say"), 300);
  QCOMPARE(count(r, "owner_say"), 300);
  QCOMPARE(count(r, "chat_throttled"), 0);
  QVERIFY(!warningCodes(r).contains("chat-throttled"));
}

void LslChatThrottleTest::debugChannelCounts()
{
  // DEBUG_CHANNEL and channel 0 share one count: 150 + 100 is 50 too many
  const QJsonObject r = run("integer i; for (i = 0; i < 150; ++i) llShout(DEBUG_CHANNEL, \"d\"); for (i = 0; i < 100; ++i) llWhisper(0, \"w\");");
  QVERIFY2(r["ok"].toBool(), qPrintable(r["error"].toString()));
  QCOMPARE(count(r, "shout"), 150);
  QCOMPARE(count(r, "whisper"), 50);
  QCOMPARE(count(r, "chat_throttled"), 50);
}

void LslChatThrottleTest::sameOwnerSharesTheLimit()
{
  const QString body = "integer i; for (i = 0; i < 150; ++i) llSay(0, \"x\");";
  const QJsonObject r = runObjects(QJsonArray{object("One", QString(), body), object("Two", QString(), body)});
  QVERIFY2(r["ok"].toBool(), qPrintable(r["error"].toString()));
  QCOMPARE(count(r, "say"), 200);
  QCOMPARE(count(r, "chat_throttled"), 100);
  QCOMPARE(warningCodes(r).count("chat-throttled"), 1);
}

void LslChatThrottleTest::otherOwnersHaveTheirOwn()
{
  const QString body = "integer i; for (i = 0; i < 150; ++i) llSay(0, \"x\");";
  const QJsonObject r = runObjects(QJsonArray{object("One", QString(), body), object("Two", OTHER_OWNER, body)});
  QVERIFY2(r["ok"].toBool(), qPrintable(r["error"].toString()));
  QCOMPARE(count(r, "say"), 300);
  QCOMPARE(count(r, "chat_throttled"), 0);
}

void LslChatThrottleTest::regionSayToBlockInRun()
{
  const QJsonObject r = run(QString("integer i; for (i = 0; i < 201; ++i) llRegionSayTo(\"%1\", 0, \"hi\");\n"
                                    "llRegionSayTo(\"%1\", 7, \"after\"); llSay(0, \"still free\");").arg(AVATAR));
  QVERIFY2(r["ok"].toBool(), qPrintable(r["error"].toString()));
  QCOMPARE(count(r, "region_say_to"), 200);
  QCOMPARE(count(r, "chat_throttled"), 2);
  QCOMPARE(count(r, "say"), 1);
  QVERIFY(warningCodes(r).contains("chat-throttled"));
}

// the owner's Second Life chat log of 16 Dec 2026: a longer llOwnerSay arrived with exactly its first 1024 bytes
void LslChatThrottleTest::longChatIsCutAt1024Bytes()
{
  const QJsonObject a = run("llOwnerSay(llGetSubString(\"" + QString(1100, 'x') + "\", 0, -1)); llOwnerSay(\"" + QString(1024, 'y') +
                            "\"); llSay(5, \"" + QString(600, QChar(0xE9)) + "\");");
  QJsonArray said;
  for (const QJsonValue& v : a["log"].toArray())
    if (v.toObject()["type"] == "owner_say" || v.toObject()["type"] == "say") said.append(v);
  QCOMPARE(said.size(), 3);
  const QJsonObject cut = said[0].toObject();
  QCOMPARE(cut["text"].toString(), QString(1024, 'x'));
  QCOMPARE(cut["truncated_at"].toInt(), 1024);
  QCOMPARE(cut["note"].toString(), QString("Second Life cuts a script's chat message after 1024 bytes: this one had 1100 bytes, so the last 76 never "
                                           "arrived. Send a long text in parts of at most 1024 bytes (count bytes, not characters)."));
  // exactly 1024 bytes arrive whole, with no note
  QCOMPARE(said[1].toObject()["text"].toString(), QString(1024, 'y'));
  QVERIFY(!said[1].toObject().contains("truncated_at"));
  QVERIFY(!said[1].toObject().contains("note"));
  // bytes, not characters, and never half a character: 512 two-byte letters
  QCOMPARE(said[2].toObject()["text"].toString(), QString(512, QChar(0xE9)));
  QVERIFY(said[2].toObject()["note"].toString().contains("1200 bytes, so the last 176"));

  // a listener hears the cut text too
  const QJsonObject heard = runObjects(QJsonArray{
    QJsonObject{{"name", "speaker"}, {"source", "default { state_entry() { llSetTimerEvent(1.0); } timer() { llSetTimerEvent(0.0); "
                                                  "llSay(7, \"" + QString(1500, 'z') + "\"); } }"}},
    QJsonObject{{"name", "ear"}, {"source", "default { state_entry() { llListen(7, \"\", NULL_KEY, \"\"); } "
                                              "listen(integer c, string n, key i, string m) { llOwnerSay((string)llStringLength(m)); } }"}}});
  QStringList texts;
  for (const QJsonValue& v : heard["log"].toArray())
    if (v.toObject()["type"] == "owner_say") texts << v.toObject()["text"].toString();
  QCOMPARE(texts, QStringList{"1024"});
}

QTEST_GUILESS_MAIN(LslChatThrottleTest)
#include "tst_lslchatthrottle.moc"
