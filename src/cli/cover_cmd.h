/*
 * PinglyMotion - pinglyscript: code coverage, mutation testing and the state graph of LSL scripts
 *
 * Task 4 of the plan "pinglyscript as test platform" (8 Dec 2026, WP-08 item 31). Three commands of the tool
 * (docs/SCRIPT_CLI.md, "Coverage, mutants and states"):
 *   cover  [script.lsl] --test t.json [--test u.json] [--min P] [--json]
 *   mutate [script.lsl] --test t.json [--max N] [--min-score P] [--json]
 *   states script.lsl... [--test t.json] [--dot] [--json]
 * They run the test files through pinglyscript run (in this process) and read the scripts' syntax trees
 * (src/scriptlab/lsl/coverage.h, mutate.h, stategraph.h). QtCore only.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef PINGLYSCRIPT_COVER_CMD_H
#define PINGLYSCRIPT_COVER_CMD_H

#include <QString>
#include <QStringList>

// arguments without the command name; output: where the text goes (null: standard output). Exit codes as the tool's:
// 0 done, 1 a test failed or a limit (--min, --min-score) was not reached, 2 the command line or a file is wrong.
int pinglyscriptCover(const QStringList& arguments, QString* output = nullptr);
int pinglyscriptMutate(const QStringList& arguments, QString* output = nullptr);
int pinglyscriptStates(const QStringList& arguments, QString* output = nullptr);

#endif
