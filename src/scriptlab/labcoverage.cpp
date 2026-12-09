/*
 * PinglyMotion Script Lab - code coverage per script (labcoverage.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "labcoverage.h"

#include <QCoreApplication>

#include "lsl/ast.h"
#include "lsl/parser.h"

namespace
{
  QString tr(const char* text) { return QCoreApplication::translate("LabCoverage", text); }
}

QVector<LabCoverage::Script> LabCoverage::measure(const LabFolder::Linkset& linkset, const lsl::coverage::Recorder& recorder)
{
  QVector<Script> out;
  for (const LabFolder::Script& s : linkset.scripts)
  {
    Script one;
    one.name = s.name;
    one.file = s.file;
    if (s.slua)
    {
      one.notMeasured = tr("An SLua script is run, not measured.");
      out.append(one);
      continue;
    }
    const lsl::Parser::Result parsed = lsl::Parser::parse(s.source);
    if (!parsed.ok())
    {
      one.notMeasured = tr("The script has a mistake, so nothing was measured.");
      out.append(one);
      continue;
    }
    const lsl::coverage::Map map = lsl::coverage::buildMap(*parsed.script);
    const lsl::coverage::Report r = lsl::coverage::report(map, recorder.hits(map.fingerprint));
    one.measured = true;
    one.lines = r.lines;
    one.linesHit = r.linesHit;
    one.branches = r.branches;
    one.branchesHit = r.branchesHit;
    one.missedLines = lsl::coverage::lineRanges(r.missedLines);
    one.firstMissedLine = r.missedLines.empty() ? 0 : r.missedLines.front();
    if (!one.missedLines.isEmpty()) one.missed << tr("Lines never run: %1").arg(one.missedLines);
    for (const QString& m : r.missedHandlers) one.missed << tr("Event never handled: %1").arg(m);
    for (const QString& m : r.missedFunctions) one.missed << tr("Function never called: %1").arg(m);
    for (const QString& m : r.missedBranches) one.missed << m;
    for (const QString& m : r.missedStates) one.missed << tr("State never entered: %1").arg(m);
    out.append(one);
  }
  return out;
}

QString LabCoverage::lineWords(const Script& s)
{
  if (!s.measured) return s.notMeasured;
  return tr("%1 of %2 lines (%3 percent)").arg(s.linesHit).arg(s.lines).arg(lsl::coverage::percent(s.linesHit, s.lines));
}

QString LabCoverage::totalWords(const QVector<Script>& scripts)
{
  int lines = 0, hit = 0, n = 0;
  for (const Script& s : scripts)
    if (s.measured)
    {
      lines += s.lines;
      hit += s.linesHit;
      ++n;
    }
  if (n == 0) return QString();
  return tr("%1 of %2 lines (%3 percent) in %4 scripts").arg(hit).arg(lines).arg(lsl::coverage::percent(hit, lines)).arg(n);
}
