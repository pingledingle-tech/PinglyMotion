/*
 * PinglyMotion Script Lab - how time behaves in a Second Life region (15 Dec 2026)
 *
 * The numbers come from the project owner's own measurements in Second Life (14 and 15 Dec 2026, the SL measure kit
 * in tools/slmeasure): a 60 second timer came about 6 ms late as a rule (95 % within 18 ms, once about 300 ms under
 * load); a small fixed job in one event took one server frame (about 22 ms); the region dipped to about 37 frames a
 * second and a time dilation of 0.65 every 10 to 20 minutes; OBJECT_SCRIPT_TIME was 0.5 to 1.2 ms after a start, an
 * attach or a region crossing and fell to 0.001 ms within minutes; a region crossing paused the scripts for 1.1 to
 * 1.8 seconds. Only these summary numbers are used; the measurement logs themselves are private.
 *
 * What the sandbox does with them (the "timing" option of lsl_run and of a pinglyscript test file):
 *   frames       on by default: an event that does a lot of work moves the script's clock one server frame (1/45 s)
 *                for every SLICE_STEPS steps, so llGetTime before and after the work differs as in Second Life
 *   script_time  on by default: OBJECT_SCRIPT_TIME follows a simple model, high after a start, an attach, a rez or a
 *                region crossing, then the time used since arrival divided by the seconds since arrival (an average
 *                over the whole stay, as the owner's logs of 15 and 17 Dec 2026 showed: 0.48, 0.21, 0.14, 0.11,
 *                0.09 ms one second apart after a crossing), down towards a small floor
 *   timer_late   off by default: every timer event comes a few milliseconds late (a seeded random amount), now and
 *                then a lot later; the timer keeps its own beat, so a late tick does not move the next one
 *   dips         off by default: the region dips now and then to a lower frame rate and time dilation
 *                (llGetRegionFPS, llGetRegionTimeDilation and llGetSimStats read it)
 *                Also while "dips" is on, the first 2 seconds after a cross or teleport input run at 42.4 frames and a time
 *                dilation of 0.96 (the median of ten arrivals the project owner measured, 29 Dec 2026)
 *   scripts_run  100 by default: the "Scripts Run" percent of the viewer's statistics, the share of the scripts a region gets
 *                to in one server frame (Linden Lab's knowledge base). In a region with about 42 000 scripts the project owner
 *                measured (29 Dec 2026) a median of 21 percent while the frame rate stayed at 45: the same small job
 *                took 109 ms instead of 23 (4.8 times, as 100 / 21 says) and a timer came 39 ms late instead of 6. With
 *                20 a script gets one turn in every five frames: long work takes five times as long, and every event waits
 *                up to four frames before it starts. That region is an extreme, not a normal busy region:
 *                of ten regions visited it was the only one below 75 percent. "overloaded" is "sl" with 21 percent. "busy"
 *                is "sl" with 89 percent: the median of a region with about 21 600 scripts and 13 avatars (20 Dec 2026, one
 *                visit of three minutes; only the percent was measured there, not the job and the timer)
 * Everything random comes from "seed" (default 1), so the same test gives the same run on every computer.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_SLTIMING_H
#define LSL_SLTIMING_H

#include <vector>

#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QtGlobal>

namespace lsl
{

// a small random stream with a fixed sequence for a seed (splitmix64), the same on every computer
class SlRandom
{
  public:
    explicit SlRandom(quint64 seed = 1) : m_state(seed) {}
    quint64 next();
    double uniform();                       // [0, 1)
    double between(double low, double high) { return low + (high - low) * uniform(); }
  private:
    quint64 m_state;
};

struct SlTiming
{
  static constexpr double FRAME = 1.0 / 45.0;        // one server frame (a healthy region runs 45 a second)
  // steps (statements and expressions) a script may run before its clock moves one frame. The owner's measured job (a
  // loop of 100 rounds that builds a text and a list) takes one frame in Second Life; in the sandbox it takes between
  // one and two slices of this size, so it moves the clock by one frame too (tests/tst_lsltiming.cpp checks that).
  static constexpr qint64 SLICE_STEPS = 1500;
  // OBJECT_SCRIPT_TIME of one script, in seconds: FLOOR (what a quiet script uses every second) plus the work of arriving,
  // ARRIVAL, spread over the seconds since the start, attach, rez or crossing: FLOOR + ARRIVAL / max(seconds, WINDOW).
  // Second Life reports the total time since arrival divided by the time since arrival (the owner's logs of 15 and
  // 17 Dec 2026, nine crossings and teleports: 0.48, 0.21, 0.14, 0.11, 0.09 ms one second apart), so the value falls as
  // 1 / seconds, not with a fixed time constant.
  static constexpr double SCRIPT_TIME_ARRIVAL = 4.8e-4; // 0.48 ms one second after arriving
  static constexpr double SCRIPT_TIME_WINDOW = 0.5;     // seconds: right after arriving the value is about 1 ms (measured 0.5 to 1.2 ms)
  static constexpr double SCRIPT_TIME_FLOOR = 1.0e-6;   // 0.001 ms
  static constexpr double HEALTHY_FPS = 45.0;
  static constexpr double HEALTHY_DILATION = 1.0;

  bool frames = true;
  bool scriptTime = true;

  bool timerLate = false;
  double timerMedianMs = 6.0;      // the typical lateness (half of the timer events come later than this)
  double timerRareMs = 300.0;      // the lateness of a rare very late tick
  int timerRareEvery = 200;        // about one tick in this many is rare (0: never)

  bool dips = false;
  double dipEveryMin = 600.0;      // seconds between two dips: a random time from min to max
  double dipEveryMax = 1200.0;
  double dipSeconds = 2.0;         // how long a dip lasts (the sandbox's choice: the measurements do not show it)
  double dipFps = 37.0;
  double dipDilation = 0.65;

  static constexpr double BUSY_SCRIPTS_RUN = 89.0;         // an ordinary busy region
  static constexpr double OVERLOADED_SCRIPTS_RUN = 21.0;   // the worst region measured
  double scriptsRun = 100.0;       // percent of the scripts that get to run in one frame
  bool busy() const { return scriptsRun < 100.0; }
  // seconds from one turn of a script to its next
  double turn() const { return FRAME * 100.0 / scriptsRun; }
  // how long an event waits for the script's turn, from the stream r: any number of the frames in between is as likely
  double turnWait(SlRandom& r) const { return busy() ? (turn() - FRAME) * r.uniform() : 0.0; }

  quint32 seed = 1;

  static constexpr double ARRIVAL_SECONDS = 2.0;
  static constexpr double ARRIVAL_FPS = 42.4;
  static constexpr double ARRIVAL_DILATION = 0.96;
  double arrivedAt = -1.0;         // when the owner last arrived in a region (Sandbox::deliverCross); negative: not yet
  bool arriving(double t) const { return dips && arrivedAt >= 0.0 && t >= arrivedAt && t < arrivedAt + ARRIVAL_SECONDS; }

  // the region's frame rate and time dilation at simulated time t
  double fpsAt(double t) const { return inDip(t) ? dipFps : (arriving(t) ? ARRIVAL_FPS : HEALTHY_FPS); }
  double dilationAt(double t) const { return inDip(t) ? dipDilation : (arriving(t) ? ARRIVAL_DILATION : HEALTHY_DILATION); }
  bool inDip(double t) const;
  // the dips (start, end) that begin before time t, in order
  std::vector<std::pair<double, double>> dipsBefore(double t) const;

  // a timer lateness in seconds from the stream r (0 when timer_late is off)
  double timerLateness(SlRandom& r) const;
  // OBJECT_SCRIPT_TIME of one running script, seconds, kick seconds after its last start, attach, rez or crossing
  double scriptTimeAfter(double sinceKick) const;

  // what the answer of a run says about the timing (only the parts that differ from the default)
  QJsonObject describe(double until) const;
  bool isDefault() const { return frames && scriptTime && !timerLate && !dips && !busy(); }

  // "timing" of lsl_run: "sl" (everything on), "busy" ("sl" in an ordinary busy region), "overloaded" ("sl" in the worst region measured), "plain" (everything off: the sandbox before 15 Dec 2026) or an object
  // {frames, script_time, timer_late, dips, scripts_run, seed}; timer_late and dips are true or an object of their numbers.
  // Empty when fine, else the message.
  static QString read(const QJsonValue& v, SlTiming& out);

  private:
    mutable std::vector<std::pair<double, double>> m_dipCache;   // the dips made so far from the seed
    void makeDipsUntil(double t) const;
};

} // namespace lsl

#endif
