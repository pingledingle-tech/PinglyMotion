/*
 * PinglyMotion Script Lab - LSL interpreter: the state graph of a script
 *
 * Task 4 of the plan "pinglyscript as test platform" (8 Dec 2026, WP-08 item 31). Every state of a script and every
 * "state x;" change, read from the syntax tree: from which state and event handler, to which state, on which line
 * (the checker refuses "state x;" in a function). States no change can reach from default are listed. With the counts
 * of a coverage run (coverage::Hits::stateChanges) each change says how often a test took it. The graph can be
 * written as text, JSON or Graphviz DOT. QtCore only.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_STATEGRAPH_H
#define LSL_STATEGRAPH_H

#include <map>
#include <utility>
#include <vector>

#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace lsl
{

struct Script;

namespace stategraph
{

struct Edge
{
  QString from, event, to;
  int line = 0;          // the line of "state to;"
  bool ignored = false;  // in state_exit: LSL does not change state there
};

struct Graph
{
  QStringList states;            // "default" first
  std::vector<Edge> edges;       // a change to the state the script is already in is left out (it does nothing)
  QStringList unreachable;       // states no change can reach from default
  QStringList notes;             // "line 9: state ready; in state ready does nothing"
};

Graph build(const Script& script);

using Taken = std::map<std::pair<QString, QString>, qint64>;   // (from, to) -> times, from coverage::Hits

// text lines: one per state and one per change ("default --touch_start--> running (line 12) taken 3")
QStringList text(const Graph& g, const Taken* taken = nullptr);
QJsonObject json(const Graph& g, const Taken* taken = nullptr);
// Graphviz DOT; a change never taken is dashed, an unreachable state grey
QString dot(const Graph& g, const Taken* taken = nullptr);

} // namespace stategraph
} // namespace lsl

#endif
