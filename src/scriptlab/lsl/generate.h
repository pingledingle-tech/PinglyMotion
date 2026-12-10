/*
 * PinglyMotion Script Lab - LSL interpreter: generated inputs and chaos for a test run
 *
 * Wave 2 of the plan "pinglyscript as test platform" (8 Dec 2026, WP-08 task 36). Turns a test request into a plain
 * lsl_run request before it runs, so the program, the control commands and pinglyscript all have it:
 * - a "repeat" input stands for many inputs: {"type": "repeat", "at": 5, "times": 100, "every": 0.5, "input": {...}},
 *   with "every": 0 a burst (all at the same moment); "texts" puts its words in turn into the text (chat, text box) or
 *   the button (dialog), "random_text" ({"min", "max", "seed"}) puts a random text there each time;
 * - "chaos" ({"seed", "faults", "count", "from", "until"}) adds faults picked from the seed: viewer resets of an
 *   object's scripts, region restarts, the owner logging off and on again (worn objects detach and attach), random
 *   answers to llRequestPermissions and late or lost RLV and dataserver replies. The same seed gives the same faults.
 * QtCore only. A simulation, not Second Life.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_GENERATE_H
#define LSL_GENERATE_H

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace lsl
{
namespace Generate
{
  constexpr int MAX_TIMES = 5000;           // inputs one repeat input makes
  constexpr int MAX_GENERATED = 5000;       // inputs of a run after every repeat input is expanded
  constexpr int MAX_TEXTS = 200;            // words in "texts"
  constexpr int MAX_RANDOM_TEXT = 1024;     // characters of one random text
  constexpr int MAX_CHAOS_FAULTS = 50;      // "count" of chaos
  constexpr double MAX_RELOG_SECONDS = 30;  // the owner is away at most this long in a relog fault

  // the faults chaos knows, in the order they are listed
  const QStringList& chaosFaults();

  // the request with every "repeat" input expanded and the "chaos" option turned into inputs and answers; 'report' gets
  // what chaos added ({seed, faults: [{at, fault, object}], permissions, replies}), empty without chaos. An empty
  // 'problem' means fine. Run this before the request is read; 'seconds' is the run's length (for chaos "until").
  QJsonObject expand(const QJsonObject& request, double seconds, QJsonObject& report, QString& problem);
}
}

#endif
