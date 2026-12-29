/*
 * PinglyMotion - tests for the "timing" option of Script Lab (15 Dec 2026): how time behaves in a Second Life region,
 * from the project owner's own measurements (src/scriptlab/lsl/sltiming.h).
 *
 * What is fixed here:
 *  - frames (on by default): the owner's measured job (100 rounds building a text and a list) moves llGetTime by one
 *    server frame (1/45 s); a small event does not move it; "plain" turns it off.
 *  - script_time (on by default): OBJECT_SCRIPT_TIME is about 1 ms after the start, then falls as the time used since
 *    arrival divided by the seconds since arrival (17 Dec 2026: 0.48, 0.24, 0.16, 0.12, 0.10 ms one second apart after a
 *    crossing, as measured), towards 0.001 ms; an attach makes it high again; "plain" gives 0.
 *  - timer_late (off by default): timer events come late by a seeded amount, typical 6 ms, 95 % within 18 ms, now and
 *    then 300 ms; the timer keeps its own beat (a late tick does not move the next); the same seed gives the same run.
 *  - dips (off by default): llGetRegionFPS and llGetRegionTimeDilation drop to 37 / 0.65 during a dip, every 10 to 20
 *    minutes; the answer lists the dips.
 *  - cross input: the scripts wait for "pause" seconds (their events wait too), then changed(CHANGED_REGION) comes and
 *    llGetRegionName answers the new region.
 *  - bad timing options and cross inputs are refused with a message.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <algorithm>
#include <cmath>

#include <QJsonArray>
#include <QJsonObject>
#include <QTest>

#include "scriptlab/lsl/control.h"
#include "scriptlab/lsl/sltiming.h"
#include "scriptlab/rlvstate.h"

using namespace lsl;

class LslTimingTest : public QObject
{
  Q_OBJECT

  private slots:
    void theMeasuredJobTakesOneFrame();
    void aSmallEventTakesNoTime();
    void plainTurnsTheModelsOff();
    void scriptTimeIsHighAfterStartAndFalls();
    void scriptTimeIsHighAgainAfterAnAttach();
    void scriptTimeAfterACrossingIsTotalOverTime();
    void timersAreOnTimeByDefault();
    void lateTimersFollowTheMeasurements();
    void lateTimersKeepTheirBeat();
    void theSameSeedGivesTheSameRun();
    void dipsLowerFpsAndDilation();
    void noDipsByDefault();
    void aCrossingPausesTheScripts();
    void aBusyRegionSlowsTheScripts();
    void anArrivalSlowsTheRegion();
    void refusesBadOptions();
    void lateTimeDistribution();

  private:
    static QJsonObject run(const QString& source, double seconds, const QJsonValue& timing = QJsonValue(), const QJsonArray& inputs = QJsonArray());
    static QStringList says(const QJsonArray& log, const QString& prefix);
};

namespace
{
const char* const JOB = "float job() { float t0 = llGetTime(); integer i; string s; list l; float f;"
                        " for (i = 0; i < 100; ++i) { s = (string)i + s; l += i; f += llSqrt(i); }"
                        " return (llGetTime() - t0) * 1000.0; }"
                        " default { state_entry() { llOwnerSay(\"job \" + (string)job()); } }";
const char* const SCRIPT_TIME = "default { state_entry() { llSetTimerEvent(30.0); }"
                                " timer() { llOwnerSay(\"st \" + (string)(llList2Float(llGetObjectDetails(llGetKey(), [OBJECT_SCRIPT_TIME]), 0) * 1000.0)); }"
                                " attach(key id) { llOwnerSay(\"at \" + (string)(llList2Float(llGetObjectDetails(llGetKey(), [OBJECT_SCRIPT_TIME]), 0) * 1000.0)); } }";
const char* const TICKS = "default { state_entry() { llResetTime(); llSetTimerEvent(1.0); } timer() { llOwnerSay(\"tick \" + (string)llGetTime()); } }";
}

QJsonObject LslTimingTest::run(const QString& source, double seconds, const QJsonValue& timing, const QJsonArray& inputs)
{
  QJsonObject request{{"command", "lsl_run"}, {"source", source}, {"seconds", seconds}, {"inputs", inputs}, {"log_limit", 50000}};
  if (!timing.isUndefined() && !timing.isNull()) request["timing"] = timing;
  RlvState rlv;
  return Control::run(request, &rlv);
}

QStringList LslTimingTest::says(const QJsonArray& log, const QString& prefix)
{
  QStringList out;
  for (const QJsonValue& v : log)
    if (v.toObject()["type"].toString() == "owner_say" && v.toObject()["text"].toString().startsWith(prefix))
      out << v.toObject()["text"].toString().mid(prefix.size());
  return out;
}

void LslTimingTest::theMeasuredJobTakesOneFrame()
{
  const QJsonObject a = run(JOB, 1);
  QVERIFY2(a["ok"].toBool(), qPrintable(a["error"].toString()));
  const QStringList job = says(a["log"].toArray(), "job ");
  QCOMPARE(job.size(), 1);
  QVERIFY2(std::fabs(job[0].toDouble() - 1000.0 / 45.0) < 0.01, qPrintable(job[0]));
  // the job is between one and two slices of work, so it crosses exactly one frame boundary
  QVERIFY(a["steps"].toDouble() > double(SlTiming::SLICE_STEPS));
  QVERIFY(a["steps"].toDouble() < double(2 * SlTiming::SLICE_STEPS));
  QVERIFY(!a.contains("timing"));   // the answer only describes the timing when the test gives it
}

void LslTimingTest::aSmallEventTakesNoTime()
{
  const QJsonObject a = run("default { state_entry() { float t0 = llGetTime(); integer i; for (i = 0; i < 10; ++i) {} llOwnerSay(\"d \" + (string)(llGetTime() - t0)); } }", 1);
  QCOMPARE(says(a["log"].toArray(), "d "), QStringList{"0.000000"});
}

void LslTimingTest::plainTurnsTheModelsOff()
{
  QJsonObject a = run(JOB, 1, "plain");
  QCOMPARE(says(a["log"].toArray(), "job "), QStringList{"0.000000"});
  QCOMPARE(a["timing"].toObject()["frames"].toBool(), false);
  a = run(SCRIPT_TIME, 31, "plain");
  QCOMPARE(says(a["log"].toArray(), "st "), QStringList{"0.000000"});
  a = run(JOB, 1, QJsonObject{{"frames", false}});
  QCOMPARE(says(a["log"].toArray(), "job "), QStringList{"0.000000"});
}

void LslTimingTest::scriptTimeIsHighAfterStartAndFalls()
{
  const QJsonObject a = run(SCRIPT_TIME, 300);
  const QStringList st = says(a["log"].toArray(), "st ");
  QCOMPARE(st.size(), 10);
  // every 30 s: 0.001 ms plus 0.48 ms spread over the seconds since the start (30 s: 0.017 ms; five minutes: 0.0026 ms)
  for (int i = 0; i < st.size(); ++i)
  {
    const double want = 0.001 + 0.48 / (30.0 * (i + 1));
    QVERIFY2(std::fabs(st[i].toDouble() - want) < 0.0002, qPrintable(QString("%1: %2, want %3").arg(i).arg(st[i]).arg(want)));
    if (i > 0) QVERIFY(st[i].toDouble() < st[i - 1].toDouble());
  }
}

void LslTimingTest::scriptTimeAfterACrossingIsTotalOverTime()
{
  // the owner's measure HUD after a crossing (17 Dec 2026): 0.48, 0.21, 0.14, 0.11, 0.09 ms one second apart; a falling
  // 1 / seconds gives 0.48, 0.24, 0.16, 0.12, 0.10 (an exponential fall with a 30 s time constant would stay near 0.45)
  const char* const SECONDS = "integer n; default { state_entry() { } changed(integer c) { if (c & CHANGED_REGION) { n = 0; llSetTimerEvent(1.0); } }"
                              " timer() { llOwnerSay(\"x \" + (string)(llList2Float(llGetObjectDetails(llGetKey(), [OBJECT_SCRIPT_TIME]), 0) * 1000.0));"
                              " if (++n == 5) llSetTimerEvent(0.0); } }";
  const QJsonObject a = run(SECONDS, 20, QJsonValue(), QJsonArray{QJsonObject{{"at", 5}, {"type", "cross"}, {"pause", 0}}});
  QVERIFY2(a["ok"].toBool(), qPrintable(a["error"].toString()));
  const QStringList x = says(a["log"].toArray(), "x ");
  QCOMPARE(x.size(), 5);
  const double measured[5] = {0.48, 0.21, 0.14, 0.11, 0.09};
  for (int i = 0; i < 5; ++i)
    QVERIFY2(std::fabs(x[i].toDouble() - measured[i]) < 0.035, qPrintable(QString("%1: %2, measured %3").arg(i).arg(x[i]).arg(measured[i])));
}

void LslTimingTest::scriptTimeIsHighAgainAfterAnAttach()
{
  const QJsonObject a = run(SCRIPT_TIME, 400, QJsonValue(), QJsonArray{QJsonObject{{"at", 300}, {"type", "attach"}, {"point", 9}}});
  const QStringList at = says(a["log"].toArray(), "at ");
  QCOMPARE(at.size(), 1);
  QVERIFY2(at[0].toDouble() > 0.9, qPrintable(at[0]));
  const QStringList st = says(a["log"].toArray(), "st ");
  QVERIFY2(st.last().toDouble() > 0.005, qPrintable(st.last()));   // 390 s: 90 s after the attach, 0.0063 ms, not yet at the floor
}

void LslTimingTest::timersAreOnTimeByDefault()
{
  const QJsonObject a = run(TICKS, 5.5);
  QCOMPARE(says(a["log"].toArray(), "tick "), (QStringList{"1.000000", "2.000000", "3.000000", "4.000000", "5.000000"}));
}

void LslTimingTest::lateTimersFollowTheMeasurements()
{
  const QJsonObject a = run(TICKS, 2000.5, QJsonObject{{"timer_late", true}});
  QVERIFY2(a["ok"].toBool(), qPrintable(a["error"].toString()));
  const QStringList ticks = says(a["log"].toArray(), "tick ");
  QCOMPARE(ticks.size(), 2000);
  std::vector<double> lateMs;
  for (int i = 0; i < ticks.size(); ++i) lateMs.push_back((ticks[i].toDouble() - (i + 1)) * 1000.0);
  for (double ms : lateMs) QVERIFY2(ms >= -0.5 && ms < 301.0, qPrintable(QString::number(ms)));
  std::vector<double> sorted = lateMs;
  std::sort(sorted.begin(), sorted.end());
  const double median = sorted[sorted.size() / 2], p95 = sorted[sorted.size() * 95 / 100];
  QVERIFY2(median > 4.0 && median < 8.5, qPrintable(QString::number(median)));
  QVERIFY2(p95 > 13.0 && p95 < 24.0, qPrintable(QString::number(p95)));
  const auto rare = std::count_if(lateMs.begin(), lateMs.end(), [](double ms) { return ms > 250.0; });
  QVERIFY2(rare >= 2 && rare <= 25, qPrintable(QString::number(rare)));
  const QJsonObject timing = a["timing"].toObject();
  QCOMPARE(timing["timer_late"].toObject()["median_ms"].toDouble(), 6.0);
  QCOMPARE(timing["dips"].toBool(true), false);
}

void LslTimingTest::lateTimersKeepTheirBeat()
{
  // a rare 300 ms tick does not move the ticks after it: tick n stays within its own lateness of n seconds
  const QJsonObject a = run(TICKS, 400.5, QJsonObject{{"timer_late", QJsonObject{{"median_ms", 6}, {"rare_ms", 300}, {"rare_every", 3}}}});
  const QStringList ticks = says(a["log"].toArray(), "tick ");
  QCOMPARE(ticks.size(), 400);
  int rare = 0;
  for (int i = 0; i < ticks.size(); ++i)
  {
    const double late = ticks[i].toDouble() - (i + 1);
    QVERIFY2(late > -0.0005 && late < 0.3005, qPrintable(QString("%1 %2").arg(i).arg(late)));
    if (late > 0.29) ++rare;
  }
  QVERIFY2(rare > 80 && rare < 200, qPrintable(QString::number(rare)));
}

void LslTimingTest::theSameSeedGivesTheSameRun()
{
  const QJsonObject one = run(TICKS, 60.5, QJsonObject{{"timer_late", true}, {"seed", 7}});
  const QJsonObject two = run(TICKS, 60.5, QJsonObject{{"timer_late", true}, {"seed", 7}});
  const QJsonObject other = run(TICKS, 60.5, QJsonObject{{"timer_late", true}, {"seed", 8}});
  QCOMPARE(says(one["log"].toArray(), "tick "), says(two["log"].toArray(), "tick "));
  QVERIFY(says(one["log"].toArray(), "tick ") != says(other["log"].toArray(), "tick "));
  QCOMPARE(one["timing"].toObject()["seed"].toDouble(), 7.0);
}

void LslTimingTest::dipsLowerFpsAndDilation()
{
  const QString source = "default { state_entry() { llSetTimerEvent(0.5); }"
                         " timer() { float f = llGetRegionFPS(); if (f < 45.0) llOwnerSay(\"dip \" + (string)f + \" \" + (string)llGetRegionTimeDilation()"
                         " + \" \" + (string)llGetSimStats(SIM_STAT_PHYSICS_FPS)); } }";
  const QJsonObject a = run(source, 3600, QJsonObject{{"dips", true}});
  QVERIFY2(a["ok"].toBool(), qPrintable(a["error"].toString()));
  const QJsonArray times = a["timing"].toObject()["dips"].toObject()["times"].toArray();
  // one dip every 10 to 20 minutes: 2 to 6 in an hour, each 2 seconds long, at least 10 minutes apart
  QVERIFY2(times.size() >= 2 && times.size() <= 6, qPrintable(QString::number(times.size())));
  double before = 0.0;
  for (const QJsonValue& v : times)
  {
    const double start = v.toArray()[0].toDouble(), end = v.toArray()[1].toDouble();
    QVERIFY(start - before >= 600.0 - 1e-6 && start - before <= 1200.0 + 1e-6);
    QCOMPARE(end - start, 2.0);
    before = start;
  }
  const QStringList dips = says(a["log"].toArray(), "dip ");
  QCOMPARE(dips.size(), 4 * times.size());   // a 2 s dip catches four ticks of a 0.5 s timer
  QCOMPARE(dips[0], QString("37.000000 0.650000 37.000000"));
}

void LslTimingTest::noDipsByDefault()
{
  const QJsonObject a = run("default { state_entry() { llSetTimerEvent(1.0); } timer() { if (llGetRegionFPS() < 45.0) llOwnerSay(\"dip\"); } }", 3600);
  QVERIFY(says(a["log"].toArray(), "dip").isEmpty());
  SlTiming t;
  QVERIFY(!t.inDip(700.0));
  QCOMPARE(t.fpsAt(700.0), 45.0);
}

void LslTimingTest::aCrossingPausesTheScripts()
{
  const QString source = "default { state_entry() { llSetTimerEvent(0.5); } timer() { llOwnerSay(\"tick \" + (string)llGetTime()); }"
                         " touch_start(integer n) { llOwnerSay(\"touch \" + (string)llGetTime()); }"
                         " changed(integer c) { if (c & CHANGED_REGION) llOwnerSay(\"region \" + llGetRegionName() + \" \" + (string)llGetTime()"
                         " + \" \" + (string)llGetRegionCorner()); } }";
  const QJsonObject a = run(source, 13, QJsonValue(), QJsonArray{QJsonObject{{"at", 10.1}, {"type", "cross"}, {"region", "East Side"}, {"pause", 1.5}},
                                                                 QJsonObject{{"at", 10.6}, {"type", "touch"}}});
  QVERIFY2(a["ok"].toBool(), qPrintable(a["error"].toString()));
  const QJsonArray log = a["log"].toArray();
  QCOMPARE(says(log, "region "), QStringList{"East Side 11.600000 <256256.00000, 256000.00000, 0.00000>"});
  // nothing runs between 10.1 and 11.6; the touch at 10.6 and the timer waited, and run once the crossing is done
  const QStringList ticks = says(log, "tick ");
  for (const QString& t : ticks) QVERIFY2(t.toDouble() <= 10.0 || t.toDouble() >= 11.6, qPrintable(t));
  QCOMPARE(says(log, "touch "), QStringList{"11.600000"});
  QVERIFY(ticks.contains("12.000000"));
  bool sawInput = false;
  for (const QJsonValue& v : log)
  {
    const QJsonObject e = v.toObject();
    if (e["type"].toString() == "input" && e["input"].toString() == "cross")
    {
      sawInput = true;
      QCOMPARE(e["from_region"].toString(), QString("Sandbox"));
      QCOMPARE(e["region"].toString(), QString("East Side"));
    }
  }
  QVERIFY(sawInput);
  // without "region" the next region has a name of its own
  const QJsonObject b = run(source, 3, QJsonValue(), QJsonArray{QJsonObject{{"at", 1}, {"type", "cross"}}});
  QCOMPARE(says(b["log"].toArray(), "region ").size(), 1);
  QVERIFY(says(b["log"].toArray(), "region ")[0].startsWith("Next Region 2.5"));
}

void LslTimingTest::refusesBadOptions()
{
  const QString source = "default { state_entry() {} }";
  struct Bad { QJsonValue timing; QString part; };
  const Bad bad[] = {{"fast", "\"timing\" must be"},
                     {QJsonObject{{"jitter", true}}, "unknown field \"jitter\""},
                     {QJsonObject{{"frames", 1}}, "\"frames\" must be true or false"},
                     {QJsonObject{{"seed", -1}}, "\"seed\" must be"},
                     {QJsonObject{{"timer_late", "yes"}}, "\"timer_late\" must be"},
                     {QJsonObject{{"timer_late", QJsonObject{{"median_ms", 5000}}}}, "\"median_ms\""},
                     {QJsonObject{{"dips", QJsonObject{{"every_min", 900}, {"every_max", 700}}}}, "\"every_max\""},
                     {QJsonObject{{"dips", QJsonObject{{"fps", 60}}}}, "\"fps\""},
                     {QJsonObject{{"scripts_run", 0}}, "\"scripts_run\" must be"},
                     {QJsonObject{{"scripts_run", 101}}, "\"scripts_run\" must be"},
                     {QJsonObject{{"dips", QJsonObject{{"often", 1}}}}, "unknown field \"often\""}};
  for (const Bad& b : bad)
  {
    const QJsonObject a = run(source, 1, b.timing);
    QVERIFY(!a["ok"].toBool());
    QVERIFY2(a["error"].toString().contains(b.part), qPrintable(a["error"].toString()));
  }
  QJsonObject a = run(source, 1, QJsonValue(), QJsonArray{QJsonObject{{"type", "cross"}, {"pause", 99}}});
  QVERIFY2(a["error"].toString().contains("\"pause\""), qPrintable(a["error"].toString()));
  a = run(source, 1, QJsonValue(), QJsonArray{QJsonObject{{"type", "touch"}, {"region", "X"}}});
  QVERIFY2(a["error"].toString().contains("only for cross"), qPrintable(a["error"].toString()));
  a = run(source, 1, QJsonValue(), QJsonArray{QJsonObject{{"type", "cross"}, {"region", ""}}});
  QVERIFY2(a["error"].toString().contains("\"region\""), qPrintable(a["error"].toString()));
  // "sl" turns everything on
  SlTiming t;
  QVERIFY(SlTiming::read("sl", t).isEmpty());
  QVERIFY(t.frames && t.scriptTime && t.timerLate && t.dips && !t.busy());
  QVERIFY(SlTiming::read("busy", t).isEmpty());
  QVERIFY(t.frames && t.timerLate && t.dips && t.busy());
  QCOMPARE(t.scriptsRun, 89.0);   // an ordinary busy region
  QVERIFY(SlTiming::read("overloaded", t).isEmpty());
  QVERIFY(t.frames && t.timerLate && t.dips);
  QCOMPARE(t.scriptsRun, 21.0);   // the worst region measured
}

void LslTimingTest::aBusyRegionSlowsTheScripts()
{
  // 29 Dec 2026, the worst region measured ("overloaded"), with about 42 000 scripts where 21 percent of them ran in a frame: the measured job took 109 ms
  // (median) instead of 23, and timers came 39 ms late (median) instead of 6
  const QJsonObject busy{{"scripts_run", 21}, {"timer_late", true}};
  QJsonObject a = run(JOB, 1, busy);
  QVERIFY2(a["ok"].toBool(), qPrintable(a["error"].toString()));
  const double job = says(a["log"].toArray(), "job ").value(0).toDouble();
  QVERIFY2(job > 100.0 && job < 118.0, qPrintable(QString::number(job)));
  QCOMPARE(a["timing"].toObject()["scripts_run"].toDouble(), 21.0);

  a = run(TICKS, 400, busy);
  const QStringList ticks = says(a["log"].toArray(), "tick ");
  QVERIFY(ticks.size() > 390);
  std::vector<double> late;
  for (int i = 0; i < ticks.size(); ++i) late.push_back((ticks[i].toDouble() - (i + 1)) * 1000.0);
  std::sort(late.begin(), late.end());
  const double median = late[late.size() / 2];
  QVERIFY2(median > 30.0 && median < 65.0, qPrintable(QString::number(median)));

  // a script can see it, and a healthy region is the default
  const QString stat = "default { state_entry() { llOwnerSay(\"run \" + (string)llRound(llGetSimStats(SIM_STAT_SCRIPT_RUN_PCT)) + \" \" + (string)llRound(llGetRegionFPS())); } }";
  QCOMPARE(says(run(stat, 1, QJsonObject{{"scripts_run", 40}})["log"].toArray(), "run "), QStringList{"40 45"});
  QCOMPARE(says(run(stat, 1)["log"].toArray(), "run "), QStringList{"100 45"});
  // the same seed gives the same run
  QCOMPARE(says(run(TICKS, 30, busy)["log"].toArray(), "tick "), says(run(TICKS, 30, busy)["log"].toArray(), "tick "));
}

void LslTimingTest::anArrivalSlowsTheRegion()
{
  // ten arrivals (29 Dec 2026): 42.4 frames and a time dilation of 0.96 in the first two seconds, then healthy again
  const QString source = "default { changed(integer c) { if (c & CHANGED_REGION) { llOwnerSay(\"r \" + (string)llGetRegionFPS() + \" \" + (string)llGetRegionTimeDilation()); llSetTimerEvent(3.0); } }"
                         " timer() { llSetTimerEvent(0.0); llOwnerSay(\"r \" + (string)llGetRegionFPS() + \" \" + (string)llGetRegionTimeDilation()); } }";
  const QJsonArray cross{QJsonObject{{"at", 5}, {"type", "cross"}, {"teleport", true}}};
  QCOMPARE(says(run(source, 20, QJsonObject{{"dips", true}}, cross)["log"].toArray(), "r "),
           (QStringList{"42.400000 0.960000", "45.000000 1.000000"}));
  QCOMPARE(says(run(source, 20, QJsonValue(), cross)["log"].toArray(), "r "), (QStringList{"45.000000 1.000000", "45.000000 1.000000"}));
}

void LslTimingTest::lateTimeDistribution()
{
  // the model itself, without a script: 6 ms typical gives a 95th percentile near 18 ms
  SlTiming t;
  t.timerLate = true;
  t.timerRareEvery = 0;
  SlRandom r(3);
  std::vector<double> ms;
  for (int i = 0; i < 20000; ++i) ms.push_back(t.timerLateness(r) * 1000.0);
  std::sort(ms.begin(), ms.end());
  QVERIFY2(std::fabs(ms[10000] - 6.0) < 0.4, qPrintable(QString::number(ms[10000])));
  QVERIFY2(std::fabs(ms[19000] - 17.5) < 1.2, qPrintable(QString::number(ms[19000])));
  QVERIFY(ms.front() >= 0.0);
  t.timerLate = false;
  QCOMPARE(t.timerLateness(r), 0.0);
}

QTEST_GUILESS_MAIN(LslTimingTest)
#include "tst_lsltiming.moc"
