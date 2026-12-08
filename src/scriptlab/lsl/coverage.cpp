/*
 * PinglyMotion Script Lab - LSL interpreter: code coverage of a script (coverage.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "coverage.h"

#include <QJsonArray>

#include "ast.h"

namespace lsl
{
namespace coverage
{

namespace
{
  // FNV-1a over the numbers that make the fingerprint
  struct Fingerprint
  {
    quint64 value = 1469598103934665603ULL;
    void add(qint64 n)
    {
      for (int i = 0; i < 8; ++i)
      {
        value ^= quint64((n >> (8 * i)) & 0xFF);
        value *= 1099511628211ULL;
      }
    }
  };

  const char* branchKind(StmtKind kind)
  {
    switch (kind)
    {
      case StmtKind::If: return "if";
      case StmtKind::While: return "while";
      case StmtKind::DoWhile: return "do";
      case StmtKind::For: return "for";
      default: return "";
    }
  }

  void walk(const Stmt& s, Map& map, Fingerprint& print)
  {
    print.add(int(s.kind));
    print.add(placeKey(s.line, s.column));
    const qint64 place = placeKey(s.line, s.column);
    if (s.kind != StmtKind::Block && s.kind != StmtKind::Label && s.kind != StmtKind::Empty)
    {
      map.statements.insert(place);
      map.lines.insert(s.line);
    }
    if (s.kind == StmtKind::If || s.kind == StmtKind::While || s.kind == StmtKind::DoWhile || (s.kind == StmtKind::For && s.expr))
      map.branches.push_back(Map::Branch{place, QString::fromLatin1(branchKind(s.kind)), true});
    for (const auto& b : s.body)
      if (b) walk(*b, map, print);
  }
}

Map buildMap(const Script& script)
{
  Map map;
  Fingerprint print;
  for (const Function& f : script.functions)
  {
    print.add(placeKey(f.line, f.column));
    if (!f.body) continue;
    map.functions.push_back(Map::Body{placeKey(f.line, f.column), placeKey(f.body->line, f.body->column), QString(), f.name});
    walk(*f.body, map, print);
  }
  for (const State& st : script.states)
  {
    map.states.append(st.name);
    print.add(placeKey(st.line, st.column));
    for (const EventHandler& h : st.events)
    {
      print.add(placeKey(h.line, h.column));
      if (!h.body) continue;
      map.handlers.push_back(Map::Body{placeKey(h.line, h.column), placeKey(h.body->line, h.body->column), st.name, h.name});
      walk(*h.body, map, print);
    }
  }
  map.fingerprint = print.value;
  return map;
}

// ---------------------------------------------------------------- recorder

Recorder::Recorder() = default;

Recorder::~Recorder()
{
  stop();
}

void Recorder::start()
{
  if (m_active) return;
  m_before = t_coverageSink;
  t_coverageSink = this;
  m_active = true;
}

void Recorder::stop()
{
  if (!m_active) return;
  t_coverageSink = m_before;
  m_active = false;
}

const Hits& Recorder::hits(quint64 fingerprint) const
{
  static const Hits none;
  const auto it = m_hits.find(fingerprint);
  return it == m_hits.end() ? none : it->second;
}

void Recorder::forgetScripts()
{
  m_known.clear();
  m_last = nullptr;
  m_lastHits = nullptr;
}

Hits& Recorder::entry(const Script& script)
{
  if (&script == m_last) return *m_lastHits;
  auto it = m_known.find(&script);
  if (it == m_known.end())
  {
    const quint64 print = buildMap(script).fingerprint;
    it = m_known.emplace(&script, &m_hits[print]).first;
  }
  m_last = &script;
  m_lastHits = it->second;
  return *m_lastHits;
}

void Recorder::statement(const Script& script, const Stmt& s)
{
  ++entry(script).statements[placeKey(s.line, s.column)];
}

void Recorder::branch(const Script& script, const Stmt& s, bool taken)
{
  auto& counts = entry(script).branches[placeKey(s.line, s.column)];
  if (taken) ++counts.first;
  else ++counts.second;
}

void Recorder::stateChange(const Script& script, const QString& from, const QString& to)
{
  ++entry(script).stateChanges[{from, to}];
}

// ---------------------------------------------------------------- report

Report report(const Map& map, const Hits& hits)
{
  Report r;
  auto ran = [&hits](qint64 place) {
    const auto it = hits.statements.find(place);
    return it != hits.statements.end() && it->second > 0;
  };
  r.statements = int(map.statements.size());
  for (qint64 place : map.statements)
    if (ran(place))
    {
      ++r.statementsHit;
      r.hitLines.insert(placeLine(place));
    }
  r.lines = int(map.lines.size());
  for (int line : map.lines)
  {
    if (r.hitLines.count(line)) ++r.linesHit;
    else r.missedLines.push_back(line);
  }
  for (const Map::Branch& b : map.branches)
  {
    const auto it = hits.branches.find(b.place);
    const qint64 yes = it == hits.branches.end() ? 0 : it->second.first;
    const qint64 no = it == hits.branches.end() ? 0 : it->second.second;
    r.branches += 2;
    r.branchesHit += (yes > 0 ? 1 : 0) + (no > 0 ? 1 : 0);
    const QString where = QStringLiteral("line %1: ").arg(placeLine(b.place));
    const bool loop = b.kind != QLatin1String("if");
    if (yes == 0 && no == 0) r.missedBranches.append(where + QStringLiteral("the %1 never ran").arg(b.kind));
    else if (yes == 0) r.missedBranches.append(where + (loop ? QStringLiteral("the %1 condition was never true").arg(b.kind) : QStringLiteral("the if was never true")));
    else if (no == 0) r.missedBranches.append(where + (loop ? QStringLiteral("the %1 condition was never false").arg(b.kind) : QStringLiteral("the if was never false")));
  }
  std::set<QString> statesHit;
  for (const Map::Body& h : map.handlers)
  {
    ++r.handlers;
    if (ran(h.body))
    {
      ++r.handlersHit;
      statesHit.insert(h.state);
    }
    else r.missedHandlers.append(QStringLiteral("state %1, %2 (line %3)").arg(h.state, h.name).arg(placeLine(h.place)));
  }
  for (const Map::Body& f : map.functions)
  {
    ++r.functions;
    if (ran(f.body)) ++r.functionsHit;
    else r.missedFunctions.append(QStringLiteral("%1 (line %2)").arg(f.name).arg(placeLine(f.place)));
  }
  if (!hits.statements.empty() && !map.states.isEmpty()) statesHit.insert(map.states.first());
  for (const auto& change : hits.stateChanges) statesHit.insert(change.first.second);
  r.states = map.states.size();
  for (const QString& s : map.states)
  {
    if (statesHit.count(s)) ++r.statesHit;
    else r.missedStates.append(s);
  }
  return r;
}

QString lineRanges(const std::vector<int>& lines)
{
  QStringList parts;
  size_t i = 0;
  while (i < lines.size())
  {
    size_t j = i;
    while (j + 1 < lines.size() && lines[j + 1] == lines[j] + 1) ++j;
    parts.append(j == i ? QString::number(lines[i]) : QStringLiteral("%1-%2").arg(lines[i]).arg(lines[j]));
    i = j + 1;
  }
  return parts.join(QStringLiteral(", "));
}

QString percent(int hit, int total)
{
  if (total <= 0) return QStringLiteral("100.0");
  return QString::number(100.0 * hit / total, 'f', 1);
}

QJsonObject reportJson(const Report& r)
{
  auto part = [](int hit, int total) { return QJsonObject{{"hit", hit}, {"total", total}, {"percent", percent(hit, total).toDouble()}}; };
  QJsonArray missedLines;
  for (int line : r.missedLines) missedLines.append(line);
  return QJsonObject{{"lines", part(r.linesHit, r.lines)},
                     {"statements", part(r.statementsHit, r.statements)},
                     {"branches", part(r.branchesHit, r.branches)},
                     {"handlers", part(r.handlersHit, r.handlers)},
                     {"functions", part(r.functionsHit, r.functions)},
                     {"states", part(r.statesHit, r.states)},
                     {"missed_lines", missedLines},
                     {"missed_branches", QJsonArray::fromStringList(r.missedBranches)},
                     {"missed_handlers", QJsonArray::fromStringList(r.missedHandlers)},
                     {"missed_functions", QJsonArray::fromStringList(r.missedFunctions)},
                     {"missed_states", QJsonArray::fromStringList(r.missedStates)}};
}

} // namespace coverage
} // namespace lsl
