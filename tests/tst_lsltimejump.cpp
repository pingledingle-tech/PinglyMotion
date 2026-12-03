/*
 * PinglyMotion - tests for the time jump of Script Lab (Pingle-Works wish 5): an input {"type":"time_jump","skip":86400} moves
 * the whole simulated clock forward at once, so day-long rules (daily quota, cooldown, "auto-approve after some hours") can be
 * tested in seconds.
 *
 * What is fixed here:
 *  - Every clock moves: llGetUnixTime, llGetTime and the time stamps of the log.
 *  - A timer that fell due in the skipped time fires once (not once per interval) and then counts its interval from the new time.
 *  - Times in a test (inputs "at", "seconds") are on the same clock, skipped time included; the limit of 3600 is raised by the
 *    skipped seconds of the run. All skips of one run together are at most 100 days.
 *  - lsl_event takes a time_jump too and the world keeps the new time.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QJsonArray>
#include <QJsonObject>
#include <QTest>

#include "scriptlab/lsl/control.h"
#include "scriptlab/lsl/session.h"
#include "scriptlab/rlvstate.h"

using namespace lsl;

class LslTimeJumpTest : public QObject
{
  Q_OBJECT

  private slots:
    void unixTimeMovesByTheSkip();
    void aDueTimerFiresOnceThenKeepsItsInterval();
    void aDayQuotaCanBeTestedInSeconds();
    void lslEventJumpsToo();
    void refusesBadJumps();
    void timeLimitGrowsWithTheSkip();

  private:
    static QStringList says(const QJsonArray& log, const QString& prefix);
    static QJsonObject entry(const QJsonArray& log, const QString& type);
};

namespace
{
const char* const CLOCK = "default { state_entry() { llSetTimerEvent(60.0); }"
                          " timer() { llOwnerSay(\"tick \" + (string)llGetUnixTime()); }"
                          " touch_start(integer n) { llOwnerSay(\"touch \" + (string)llGetUnixTime() + \" \" + (string)llGetTime()); } }";
}

QStringList LslTimeJumpTest::says(const QJsonArray& log, const QString& prefix)
{
  QStringList out;
  for (const QJsonValue& v : log)
    if (v.toObject()["type"].toString() == "owner_say" && v.toObject()["text"].toString().startsWith(prefix)) out << v.toObject()["text"].toString();
  return out;
}

QJsonObject LslTimeJumpTest::entry(const QJsonArray& log, const QString& type)
{
  for (const QJsonValue& v : log)
    if (v.toObject()["type"].toString() == type) return v.toObject();
  return QJsonObject();
}

void LslTimeJumpTest::unixTimeMovesByTheSkip()
{
  RlvState rlv;
  const QJsonObject a = Control::run(QJsonObject{{"command", "lsl_run"}, {"source", "default { touch_start(integer n) { llOwnerSay(\"u \" + (string)llGetUnixTime()); } }"},
                                                  {"seconds", 86500},
                                                  {"inputs", QJsonArray{QJsonObject{{"at", 1}, {"type", "touch"}},
                                                                        QJsonObject{{"at", 2}, {"type", "time_jump"}, {"skip", 86400}},
                                                                        QJsonObject{{"at", 86500}, {"type", "touch"}}}}}, &rlv);
  QVERIFY2(a["ok"].toBool(), qPrintable(a["error"].toString()));
  const QStringList u = says(a["log"].toArray(), "u ");
  QCOMPARE(u.size(), 2);
  QCOMPARE(u[1].mid(2).toLongLong() - u[0].mid(2).toLongLong(), 86499LL);
  const QJsonObject jump = entry(a["log"].toArray(), "time_jump");
  QCOMPARE(jump["skipped"].toDouble(), 86400.0);
  QCOMPARE(jump["from"].toDouble(), 2.0);
  QCOMPARE(jump["to"].toDouble(), 86402.0);
  QVERIFY(a["time"].toDouble() >= 86500.0);
}

void LslTimeJumpTest::aDueTimerFiresOnceThenKeepsItsInterval()
{
  RlvState rlv;
  // jump at 1 s by 1000 s: one tick for the jump, then 1061 and 1121; the end is 1131 s
  const QJsonObject a = Control::run(QJsonObject{{"command", "lsl_run"}, {"source", CLOCK}, {"seconds", 1131},
                                                  {"inputs", QJsonArray{QJsonObject{{"at", 1}, {"type", "time_jump"}, {"skip", 1000}}}}}, &rlv);
  QVERIFY2(a["ok"].toBool(), qPrintable(a["error"].toString()));
  const QStringList ticks = says(a["log"].toArray(), "tick ");
  QCOMPARE(ticks.size(), 3);
  QCOMPARE(ticks[1].mid(5).toLongLong() - ticks[0].mid(5).toLongLong(), 60LL);
  QCOMPARE(ticks[2].mid(5).toLongLong() - ticks[1].mid(5).toLongLong(), 60LL);
}

void LslTimeJumpTest::aDayQuotaCanBeTestedInSeconds()
{
  // a daily quota: three uses a day; the day is read from llGetUnixTime
  const char* quota = "integer day; integer used;"
                      "default { touch_start(integer n) { integer today = llGetUnixTime() / 86400;"
                      " if (today != day) { day = today; used = 0; }"
                      " if (used >= 3) llOwnerSay(\"quota used up\"); else { ++used; llOwnerSay(\"ok \" + (string)used); } } }";
  QJsonArray inputs;
  for (int i = 1; i <= 4; ++i) inputs.append(QJsonObject{{"at", i}, {"type", "touch"}});
  inputs.append(QJsonObject{{"at", 5}, {"type", "time_jump"}, {"skip", 86400}});
  inputs.append(QJsonObject{{"at", 86406}, {"type", "touch"}});
  RlvState rlv;
  const QJsonObject a = Control::run(QJsonObject{{"command", "lsl_run"}, {"source", quota}, {"seconds", 86410}, {"inputs", inputs}}, &rlv);
  QVERIFY2(a["ok"].toBool(), qPrintable(a["error"].toString()));
  QStringList all;
  for (const QJsonValue& v : a["log"].toArray())
    if (v.toObject()["type"].toString() == "owner_say") all << v.toObject()["text"].toString();
  QCOMPARE(all, QStringList({"ok 1", "ok 2", "ok 3", "quota used up", "ok 1"}));
}

void LslTimeJumpTest::lslEventJumpsToo()
{
  RlvState rlv;
  Session session;
  const QJsonObject start = Control::run(QJsonObject{{"command", "lsl_run"}, {"source", CLOCK}, {"seconds", 1}}, &rlv, &session);
  QVERIFY(start["ok"].toBool());
  const QJsonObject jumped = Control::event(QJsonObject{{"command", "lsl_event"}, {"type", "time_jump"}, {"skip", 7200}}, &session);
  QVERIFY2(jumped["ok"].toBool(), qPrintable(jumped["error"].toString()));
  QCOMPARE(says(jumped["log"].toArray(), "tick ").size(), 1);
  QVERIFY(jumped["time"].toDouble() >= 7200.0);
  const QJsonObject touched = Control::event(QJsonObject{{"command", "lsl_event"}, {"type", "touch"}}, &session);
  QVERIFY(touched["ok"].toBool());
  const QStringList t = says(touched["log"].toArray(), "touch ");
  QCOMPARE(t.size(), 1);
  QVERIFY(t[0].section(' ', 2, 2).toDouble() >= 7200.0);   // llGetTime counts the skipped time
  QVERIFY(Control::event(QJsonObject{{"command", "lsl_event"}, {"type", "time_jump"}}, &session)["error"].toString().contains("needs \"skip\""));
}

void LslTimeJumpTest::refusesBadJumps()
{
  RlvState rlv;
  auto run = [&](const QJsonObject& input) {
    return Control::run(QJsonObject{{"command", "lsl_run"}, {"source", CLOCK}, {"inputs", QJsonArray{input}}}, &rlv);
  };
  QVERIFY(run(QJsonObject{{"type", "time_jump"}})["error"].toString().contains("needs \"skip\""));
  QVERIFY(run(QJsonObject{{"type", "time_jump"}, {"skip", 0}})["error"].toString().contains("from 0.001"));
  QVERIFY(run(QJsonObject{{"type", "time_jump"}, {"skip", "day"}})["error"].toString().contains("number of seconds"));
  QVERIFY(run(QJsonObject{{"type", "time_jump"}, {"skip", 9000000}})["error"].toString().contains("100 days"));
  QVERIFY(run(QJsonObject{{"type", "touch"}, {"skip", 5}})["error"].toString().contains("only for time_jump"));
  // together over 100 days
  const QJsonObject two = Control::run(QJsonObject{{"command", "lsl_run"}, {"source", CLOCK},
                                                   {"inputs", QJsonArray{QJsonObject{{"type", "time_jump"}, {"skip", 8000000}},
                                                                         QJsonObject{{"type", "time_jump"}, {"skip", 8000000}}}}}, &rlv);
  QVERIFY(two["error"].toString().contains("together"));
}

void LslTimeJumpTest::timeLimitGrowsWithTheSkip()
{
  RlvState rlv;
  // without a jump the old limit stands
  QVERIFY(Control::run(QJsonObject{{"command", "lsl_run"}, {"source", CLOCK}, {"seconds", 3601}}, &rlv)["error"].toString().contains("between 0 and 3600"));
  QVERIFY(Control::run(QJsonObject{{"command", "lsl_run"}, {"source", CLOCK},
                                   {"inputs", QJsonArray{QJsonObject{{"at", 4000}, {"type", "touch"}}}}}, &rlv)["error"].toString().contains("at"));
  // a jump of an hour raises it by an hour
  const QJsonObject ok = Control::run(QJsonObject{{"command", "lsl_run"}, {"source", CLOCK}, {"seconds", 7200},
                                                  {"inputs", QJsonArray{QJsonObject{{"at", 1}, {"type", "time_jump"}, {"skip", 3600}}}}}, &rlv);
  QVERIFY2(ok["ok"].toBool(), qPrintable(ok["error"].toString()));
  const QJsonObject tooFar = Control::run(QJsonObject{{"command", "lsl_run"}, {"source", CLOCK}, {"seconds", 7300},
                                                      {"inputs", QJsonArray{QJsonObject{{"at", 1}, {"type", "time_jump"}, {"skip", 3600}}}}}, &rlv);
  QVERIFY(tooFar["error"].toString().contains("7200"));
}

QTEST_GUILESS_MAIN(LslTimeJumpTest)
#include "tst_lsltimejump.moc"
