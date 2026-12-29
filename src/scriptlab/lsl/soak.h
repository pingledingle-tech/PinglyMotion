/*
 * PinglyMotion Script Lab - LSL interpreter: the memory curve of a long run (soak test)
 *
 * Wave 2 of the plan "pinglyscript as test platform" (8 Dec 2026, WP-08 task 36). With "memory_curve": N in lsl_run
 * (or a test file) the run stops every N simulated seconds and writes down each script's memory (code and values,
 * the same estimate as the memory report) and its open listeners. A script whose memory keeps growing gets the
 * finding "memory-growing", with how fast it grows and when it would reach its limit at that rate; open listeners
 * that keep growing give "listens-growing". Together with time_jump and repeat inputs a run of hours or days takes
 * seconds. QtCore only. A simulation, not Second Life: the memory numbers are estimates (within 5 percentage points in the eight scripts measured in Second Life, 29 Dec 2026).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_SOAK_H
#define LSL_SOAK_H

#include <map>
#include <vector>

#include <QJsonArray>
#include <QString>

namespace lsl
{
class Sandbox;

namespace Soak
{
  constexpr double MIN_STEP = 1.0;        // seconds between two samples
  constexpr int MAX_SAMPLES = 2000;       // samples of one script (a longer run samples less often)
  constexpr int MIN_SAMPLES = 4;          // a curve needs this many samples before it can be called growing
  constexpr qint64 MIN_GROWTH = 1024;     // bytes from the first to the last sample before memory counts as growing
  constexpr int MIN_LISTEN_GROWTH = 5;    // open listeners from the first to the last sample

  class Recorder
  {
  public:
    // writes down every script of the sandbox at time t
    void sample(const Sandbox& sandbox, double t);
    // [{object, script, limit, memory: [[t, bytes]], listens: [[t, n]], growing, bytes_per_hour, full_after}]
    QJsonArray curves() const;
    // {code, message, object} for every script whose memory ("memory-growing") or open listeners ("listens-growing") keep
    // growing; warnings
    QJsonArray findings() const;

  private:
    struct Curve
    {
      QString object, script;
      qint64 limit = 0;
      std::vector<std::pair<double, qint64>> memory;
      std::vector<std::pair<double, int>> listens;
    };
    std::map<int, Curve> m_curves;   // by the script's place in the sandbox
  };

  // whether a series keeps growing: at least MIN_SAMPLES, most steps up and few down, and the last third clearly
  // above the first third (by at least 'least')
  bool growing(const std::vector<double>& values, double least);
}
}

#endif
