/*
 * PinglyMotion Script Lab - LSL interpreter: the coverage hook
 *
 * Task 4 of the plan "pinglyscript as test platform" (8 Dec 2026): code coverage, mutation testing and the state
 * graph (coverage.h, mutate.h, stategraph.h). The interpreter tells a sink, when one is set on this thread, about
 * every statement it runs, every way a condition went and every state change. Nothing is set in a normal run, so
 * the cost there is one test of a pointer per statement. QtCore only.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_COVERAGE_HOOK_H
#define LSL_COVERAGE_HOOK_H

#include <QString>

namespace lsl
{

struct Script;
struct Stmt;

class CoverageSink
{
  public:
    virtual ~CoverageSink() = default;
    // a statement (also a block, so a handler or function body counts when it starts) of the script runs
    virtual void statement(const Script& script, const Stmt& s) = 0;
    // the condition of an if, while, do-while or for statement was true (taken) or false
    virtual void branch(const Script& script, const Stmt& s, bool taken) = 0;
    // "state to;" ran while the script was in state from (from == to does nothing in LSL, and is not reported)
    virtual void stateChange(const Script& script, const QString& from, const QString& to) = 0;
};

// the sink of this thread (null: no coverage). pinglyscript cover sets it around a run (lsl::coverage::Recorder).
inline thread_local CoverageSink* t_coverageSink = nullptr;

} // namespace lsl

#endif
