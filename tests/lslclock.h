/*
 * PinglyMotion - test helper: a Script Lab real-time limit that does not depend on the machine
 *
 * The LSL interpreter stops a script after Limits::maxWallMs of real time. On a busy machine (tests
 * running side by side, a sanitizer build) that limit used to be reached before the step, memory or
 * recursion limit a test was checking, so the test failed although the program was right.
 *
 * LslClock::Frozen stops the clock while it lives: the real-time limit is never reached, every other
 * limit works as always. LslClock::Stepping makes each reading of the clock move it on by a fixed
 * number of milliseconds, so the real-time limit is reached after a known number of readings, without
 * waiting and on any machine. QtCore only.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef PINGLYMOTION_TESTS_LSLCLOCK_H
#define PINGLYMOTION_TESTS_LSLCLOCK_H

#include <atomic>

#include <QtGlobal>

#include "scriptlab/lsl/interp.h"

namespace LslClock
{
  // the clock stands still while this lives
  class Frozen
  {
  public:
    Frozen() : m_old(lsl::WallClock::setSource(&zero)) {}
    ~Frozen() { lsl::WallClock::setSource(m_old); }
    Frozen(const Frozen&) = delete;
    Frozen& operator=(const Frozen&) = delete;

  private:
    static qint64 zero() { return 0; }
    lsl::WallClock::Source m_old;
  };

  // each reading moves the clock on by stepMs while this lives; now() is the time it has reached
  class Stepping
  {
  public:
    explicit Stepping(qint64 stepMs) : m_old((step() = stepMs, time() = 0, lsl::WallClock::setSource(&read))) {}
    ~Stepping() { lsl::WallClock::setSource(m_old); }
    Stepping(const Stepping&) = delete;
    Stepping& operator=(const Stepping&) = delete;
    static qint64 now() { return time().load(); }

  private:
    static std::atomic<qint64>& time() { static std::atomic<qint64> t{0}; return t; }
    static std::atomic<qint64>& step() { static std::atomic<qint64> s{0}; return s; }
    static qint64 read() { return time().fetch_add(step().load()) + step().load(); }
    lsl::WallClock::Source m_old;
  };
}

#endif
