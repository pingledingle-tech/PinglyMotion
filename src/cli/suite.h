/*
 * PinglyMotion - Pingly LSL/RLV Script Checker: "pinglyscript suite", the Test Center core
 *
 * pinglyscriptSuite tests a whole folder at once: it finds every script and test file in it, runs the
 * command each needs (check, rlv, run, crawl, scenario) through pinglyscriptRun, and keeps the results on
 * the user's own machine in <folder>/.pinglytest/ (one JSON file per run, the last JUnit XML, a cache by
 * file content). Nothing is sent anywhere. docs/SCRIPT_CLI.md, "Test Center", has the rules.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef PINGLYSCRIPT_SUITE_H
#define PINGLYSCRIPT_SUITE_H

#include <QString>
#include <QStringList>

#include <functional>

namespace suite
{
  // one line of the answer, written where pinglyscript writes (standard output or the caller's text)
  using Print = std::function<void(const QString&)>;

  // runs "pinglyscript suite <args>"; returns the exit code (0 passed, 1 a case failed, 2 the command was wrong)
  int run(const QStringList& args, const Print& print);

  // the store folder's name inside the tested folder
  inline const char* storeName() { return ".pinglytest"; }
}

#endif
