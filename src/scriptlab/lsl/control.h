/*
 * PinglyMotion Script Lab - the control commands lsl_check, lsl_lint, lsl_run and lsl_event
 *
 * Kept here, not in controlapi.cpp, so the Script Lab code stays in one
 * folder; controlapi.cpp only forwards the two commands (docs/CONTROL.md).
 * Both take untrusted input (an AI tool writes the script) and check every
 * field before use.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_CONTROL_H
#define LSL_CONTROL_H

#include <QJsonObject>
#include <QString>

#include <memory>

class RlvState;

namespace lsl
{
class Session;

namespace Control
{
  static constexpr int MAX_INPUTS = 200;
  static constexpr int MAX_SECONDS = 3600;
  static constexpr int DEFAULT_SECONDS = 10;
  // "time_jump" inputs (Pingle-Works wish 5): all skips of one lsl_run together at most this many seconds (100 days)
  static constexpr double MAX_TOTAL_SKIP = 8640000.0;
  static constexpr int MIN_SCRIPT_MEMORY = 1024;   // lowest "script_memory" (bytes)
  static constexpr int DEFAULT_EVENT_SECONDS = 1;
  // all scripts of one lsl_run together (each one also at most Lexer::MAX_SOURCE_CHARS)
  static constexpr int MAX_TOTAL_SOURCE_CHARS = 4194304;   // WP-08 task 25: a big collar (30 scripts of 30 KB) fits; a sandbox guard
  // "seed" of lsl_run with "order": "shuffle" (Anafin HUD test, gap 3): 0 to 2^32 - 1
  static constexpr unsigned int MAX_SEED = 4294967295u;

  // {"command":"lsl_check","source":"..."}: errors and warnings with line and column
  QJsonObject check(const QJsonObject& request);
  // {"command":"lsl_lint","source":"..."}: static warnings (line, column, id, message) without running
  // the script; a script that does not compile gets its errors (as lsl_check) and no warnings
  QJsonObject lint(const QJsonObject& request);
  // {"command":"lsl_run","source":"...","seconds":10,"inputs":[...],"keep_rlv":false}: the event log.
  // Instead of "source", "objects" runs several scripts in one world (step 5):
  // [{"name":"hud","source":"...","position":[128,128,20],"attached":35}, ...].
  // llOwnerSay("@...") goes to rlv (the sandbox's RLV state, the one rlv_state shows); without it
  // the run uses a state of its own. Unless "keep_rlv" is true the state is emptied before the run.
  // "order" ("fixed", "reverse" or "shuffle" with "seed") changes the order the scripts run in; the world keeps it.
  // With rlv and session, the world is kept in session for lsl_event.
  QJsonObject run(const QJsonObject& request, RlvState* rlv = nullptr, Session* session = nullptr);

  // WP-08 task 39, the crawl's world snapshot: the world started once and kept at a time ("until"), and the compiled
  // scripts. The first run(request, rlv, nullptr, &snapshot) takes it: the request (without the inputs the runs add
  // later) runs to until and the answer is only {"ok": true, "snapshot": true}, or why it could not be kept. Every later
  // run with it starts from that world: the inputs at or before until are taken as delivered, the rest are added. A
  // request with "chaos", "memory_curve" or a session is never taken.
  class Snapshot
  {
    public:
      explicit Snapshot(double until);
      ~Snapshot();
      Snapshot(const Snapshot&) = delete;
      Snapshot& operator=(const Snapshot&) = delete;
      double until() const { return m_until; }
      bool ready() const;
      QString problem() const { return m_problem; }
      struct Data;
      std::unique_ptr<Data> d;
      QString m_problem;
    private:
      double m_until;
  };
  QJsonObject run(const QJsonObject& request, RlvState* rlv, Session* session, Snapshot* snapshot);
  // {"command":"lsl_event","type":"touch","object":"hud","seconds":1}: sends one event to the world
  // of the last lsl_run (kept in session) and runs it on; answers the log of this command only.
  QJsonObject event(const QJsonObject& request, Session* session);
}
}

#endif
