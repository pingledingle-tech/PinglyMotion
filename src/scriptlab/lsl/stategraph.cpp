/*
 * PinglyMotion Script Lab - LSL interpreter: the state graph of a script (stategraph.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "stategraph.h"

#include <set>
#include <tuple>

#include <QJsonArray>

#include "ast.h"

namespace lsl
{
namespace stategraph
{

namespace
{
  struct Change { QString to; int line = 0; };

  // the "state x;" statements of a handler (the checker refuses them in functions: "A function cannot change the state")
  void collect(const Stmt& s, std::vector<Change>& changes)
  {
    if (s.kind == StmtKind::State) changes.push_back(Change{s.name, s.line});
    for (const auto& b : s.body)
      if (b) collect(*b, changes);
  }

  QString dotId(const QString& name)
  {
    QString out = name;
    out.replace(QLatin1Char('\\'), QLatin1String("\\\\"));
    out.replace(QLatin1Char('"'), QLatin1String("\\\""));
    return QLatin1Char('"') + out + QLatin1Char('"');
  }

  qint64 timesTaken(const Edge& e, const Taken* taken)
  {
    if (!taken || e.ignored) return 0;
    const auto it = taken->find({e.from, e.to});
    return it == taken->end() ? 0 : it->second;
  }
}

Graph build(const Script& script)
{
  Graph g;
  std::set<QString> known;
  for (const State& st : script.states)
  {
    g.states.append(st.name);
    known.insert(st.name);
  }
  std::set<std::tuple<QString, QString, QString, int>> seen;
  auto add = [&](const QString& from, const QString& event, const Change& c) {
    if (!known.count(c.to)) return;   // the checker refuses an unknown state; nothing to draw
    if (c.to == from)
    {
      g.notes.append(QStringLiteral("line %1: \"state %2;\" in state %2 does nothing").arg(c.line).arg(c.to));
      return;
    }
    if (!seen.insert({from, event, c.to, c.line}).second) return;
    g.edges.push_back(Edge{from, event, c.to, c.line, event == QLatin1String("state_exit")});
  };
  for (const State& st : script.states)
    for (const EventHandler& h : st.events)
    {
      if (!h.body) continue;
      std::vector<Change> changes;
      collect(*h.body, changes);
      for (const Change& c : changes) add(st.name, h.name, c);
    }
  g.notes.removeDuplicates();

  // reachable from default (the first state) through changes LSL makes
  std::set<QString> reached;
  if (!g.states.isEmpty())
  {
    std::vector<QString> todo{g.states.first()};
    while (!todo.empty())
    {
      const QString s = todo.back();
      todo.pop_back();
      if (!reached.insert(s).second) continue;
      for (const Edge& e : g.edges)
        if (!e.ignored && e.from == s) todo.push_back(e.to);
    }
  }
  for (const QString& s : g.states)
    if (!reached.count(s)) g.unreachable.append(s);
  return g;
}

QStringList text(const Graph& g, const Taken* taken)
{
  QStringList out;
  for (const QString& s : g.states)
  {
    int in = 0, outCount = 0;
    for (const Edge& e : g.edges)
    {
      if (e.ignored) continue;
      if (e.to == s) ++in;
      if (e.from == s) ++outCount;
    }
    QString line = QStringLiteral("STATE %1: %2 in, %3 out").arg(s).arg(in).arg(outCount);
    if (g.unreachable.contains(s)) line += QStringLiteral(", UNREACHABLE (no change leads here from default)");
    out.append(line);
  }
  for (const Edge& e : g.edges)
  {
    QString line = QStringLiteral("CHANGE %1 --%2--> %3 (line %4)").arg(e.from, e.event, e.to).arg(e.line);
    if (e.ignored) line += QStringLiteral(" IGNORED: LSL changes no state in state_exit");
    else if (taken)
    {
      const qint64 n = timesTaken(e, taken);
      line += n > 0 ? QStringLiteral(" taken %1").arg(n) : QStringLiteral(" NEVER TAKEN");
    }
    out.append(line);
  }
  for (const QString& n : g.notes) out.append(QStringLiteral("NOTE ") + n);
  return out;
}

QJsonObject json(const Graph& g, const Taken* taken)
{
  QJsonArray edges;
  int changes = 0, takenCount = 0;
  for (const Edge& e : g.edges)
  {
    QJsonObject o{{"from", e.from}, {"event", e.event}, {"to", e.to}, {"line", e.line}};
    if (e.ignored) o["ignored"] = true;
    else
    {
      ++changes;
      if (taken)
      {
        const qint64 n = timesTaken(e, taken);
        o["taken"] = n;
        if (n > 0) ++takenCount;
      }
    }
    edges.append(o);
  }
  QJsonObject out{{"states", QJsonArray::fromStringList(g.states)}, {"changes", edges},
                  {"unreachable", QJsonArray::fromStringList(g.unreachable)}, {"notes", QJsonArray::fromStringList(g.notes)}};
  if (taken) out["changes_taken"] = QJsonObject{{"hit", takenCount}, {"total", changes}};
  return out;
}

QString dot(const Graph& g, const Taken* taken)
{
  QString out = QStringLiteral("digraph states {\n  rankdir=LR;\n  node [shape=box, style=rounded];\n");
  for (const QString& s : g.states)
  {
    out += QStringLiteral("  ") + dotId(s);
    if (g.unreachable.contains(s)) out += QStringLiteral(" [color=gray, fontcolor=gray]");
    else if (s == g.states.first()) out += QStringLiteral(" [penwidth=2]");
    out += QStringLiteral(";\n");
  }
  for (const Edge& e : g.edges)
  {
    const QString label = e.event + QStringLiteral(" (line %1)").arg(e.line);
    QStringList attrs{QStringLiteral("label=") + dotId(label)};
    if (e.ignored) attrs << QStringLiteral("style=dotted") << QStringLiteral("color=gray");
    else if (taken)
    {
      const qint64 n = timesTaken(e, taken);
      if (n == 0) attrs << QStringLiteral("style=dashed") << QStringLiteral("color=red");
      else attrs[0] = QStringLiteral("label=") + dotId(label + QStringLiteral(" x%1").arg(n));
    }
    out += QStringLiteral("  %1 -> %2 [%3];\n").arg(dotId(e.from), dotId(e.to), attrs.join(QStringLiteral(", ")));
  }
  out += QStringLiteral("}\n");
  return out;
}

} // namespace stategraph
} // namespace lsl
