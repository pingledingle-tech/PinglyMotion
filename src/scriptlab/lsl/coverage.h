/*
 * PinglyMotion Script Lab - LSL interpreter: code coverage of a script
 *
 * Task 4 of the plan "pinglyscript as test platform" (8 Dec 2026, WP-08 item 31). Which statements (lines), which
 * ways of the conditions (branches), which event handlers, functions and states a test reaches. A Map lists what a
 * script has to reach (from its syntax tree); a Recorder (the sink of coverage_hook.h) counts what runs; report()
 * puts the two together. Several runs, and several copies of one script in a run, add up. The Recorder knows a
 * script by a fingerprint of its tree (the kind, line and column of every statement), so a file parsed again
 * later finds its counts. LSL only: an SLua script has no tree here. QtCore only.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_COVERAGE_H
#define LSL_COVERAGE_H

#include <map>
#include <set>
#include <utility>
#include <vector>

#include <QJsonObject>
#include <QString>
#include <QStringList>

#include "coverage_hook.h"

namespace lsl
{

struct Script;

namespace coverage
{

// a place in the script: line and column (both from 1)
inline qint64 placeKey(int line, int column) { return (qint64(line) << 20) | qint64(column & 0xFFFFF); }
inline int placeLine(qint64 key) { return int(key >> 20); }
inline int placeColumn(qint64 key) { return int(key & 0xFFFFF); }

// What a script has to reach.
struct Map
{
  struct Branch { qint64 place = 0; QString kind; bool canBeFalse = true; };   // kind: if, while, do, for
  struct Body { qint64 place = 0; qint64 body = 0; QString state; QString name; };   // handler (state set) or function
  quint64 fingerprint = 0;
  std::set<qint64> statements;    // every statement that is not a block, label or empty statement
  std::set<int> lines;            // the lines those statements start on
  std::vector<Branch> branches;
  std::vector<Body> handlers;     // in the order of the source
  std::vector<Body> functions;
  QStringList states;             // "default" first
};

Map buildMap(const Script& script);

// What ran, for one script (by fingerprint).
struct Hits
{
  std::map<qint64, qint64> statements;               // place -> times run (blocks too)
  std::map<qint64, std::pair<qint64, qint64>> branches;   // place -> (times true, times false)
  std::map<std::pair<QString, QString>, qint64> stateChanges;   // (from, to) -> times
};

class Recorder : public CoverageSink
{
  public:
    Recorder();
    ~Recorder() override;
    // starts counting on this thread (stops on destruction or stop())
    void start();
    void stop();
    // the counts for a script with this fingerprint (empty when it never ran)
    const Hits& hits(quint64 fingerprint) const;
    // forget which script object had which fingerprint (after a run: its scripts are gone, an address may come back)
    void forgetScripts();

    void statement(const Script& script, const Stmt& s) override;
    void branch(const Script& script, const Stmt& s, bool taken) override;
    void stateChange(const Script& script, const QString& from, const QString& to) override;

  private:
    Hits& entry(const Script& script);
    std::map<quint64, Hits> m_hits;
    std::map<const Script*, Hits*> m_known;
    const Script* m_last = nullptr;
    Hits* m_lastHits = nullptr;
    CoverageSink* m_before = nullptr;
    bool m_active = false;
};

// One script's coverage.
struct Report
{
  int statements = 0, statementsHit = 0;
  int lines = 0, linesHit = 0;
  int branches = 0, branchesHit = 0;   // ways: an if has two (true, false)
  int handlers = 0, handlersHit = 0;
  int functions = 0, functionsHit = 0;
  int states = 0, statesHit = 0;
  std::vector<int> missedLines;        // lines with a statement that never ran
  QStringList missedBranches;          // "line 12: the if was never false"
  QStringList missedHandlers;          // "state default, touch_start (line 8)"
  QStringList missedFunctions;         // "notify (line 3)"
  QStringList missedStates;
  std::set<int> hitLines;              // for the mutation test: lines that ran
};

Report report(const Map& map, const Hits& hits);
// "4-7, 12, 15": runs of lines
QString lineRanges(const std::vector<int>& lines);
// the percentage with one decimal ("100.0" when there is nothing to reach)
QString percent(int hit, int total);
QJsonObject reportJson(const Report& r);

} // namespace coverage
} // namespace lsl

#endif
