/*
 * PinglyMotion - Pingly LSL/RLV Script Checker (command pinglyscript): the commands as one function
 *
 * pinglyscriptRun runs one command line of pinglyscript ("check", "run", "rlv", ...; the arguments
 * after the program name) and returns its exit code (0 passed, 1 failed, 2 the command was wrong).
 * With output given, everything the command prints goes into that text instead of standard output.
 * The command-line program calls it from main; the Script Lab web page (WP-15, src/scriptweb/) calls
 * it with output, so the page and the tool give the same answers from the same code.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef PINGLYSCRIPT_H
#define PINGLYSCRIPT_H

#include <QString>
#include <QStringList>

int pinglyscriptRun(const QStringList& arguments, QString* output = nullptr);

#endif
