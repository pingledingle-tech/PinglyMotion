/*
 * PinglyMotion Script Lab - how much of each script the runs touched (code coverage on the page «Improve a setup»)
 *
 * The folder run and the replay of the recording count what runs (lsl::coverage::Recorder); this puts the counts
 * together with each script's syntax tree: per script the lines and ways of the conditions reached, and what was
 * never reached, in plain words. LSL only (an SLua script is run, not measured). Measured in the sandbox, not in
 * Second Life.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LABCOVERAGE_H
#define LABCOVERAGE_H

#include <QString>
#include <QStringList>
#include <QVector>

#include "labfolder.h"
#include "lsl/coverage.h"

namespace LabCoverage
{
  struct Script
  {
    QString name;          // the script's name
    QString file;          // its file in the folder
    bool measured = false; // false: SLua or a script that does not parse (notMeasured says why)
    QString notMeasured;
    int lines = 0, linesHit = 0;
    int branches = 0, branchesHit = 0;
    QString missedLines;   // "4-7, 12" (empty: every line ran)
    int firstMissedLine = 0;
    QStringList missed;    // what was never reached, in words: lines, handlers, functions, conditions, states
    double percent() const { return lines == 0 ? 100.0 : 100.0 * linesHit / lines; }
  };

  // one entry per script of the linkset, in its order
  QVector<Script> measure(const LabFolder::Linkset& linkset, const lsl::coverage::Recorder& recorder);

  // "12 of 15 lines (80.0 percent)"
  QString lineWords(const Script& s);
  // the line over the table: all scripts together, "9 of 12 lines (75.0 percent) in 2 scripts"
  QString totalWords(const QVector<Script>& scripts);
}

#endif
