/*
 * PinglyMotion - Pingly LSL/RLV Script Checker: the answer of "pinglyscript suite" as JUnit XML
 *
 * JUnit XML is the test-result format most tools read (VS Code test extensions, Jenkins, GitLab, many
 * editors). junitXml turns the JSON answer of the suite (src/cli/suite.cpp) into one <testsuites>
 * document: one <testcase> per case, classname "pinglyscript.<kind>", name the file; a failed case has
 * <failure> with its finding lines, a case whose command was wrong has <error>. A case taken from the
 * cache keeps its result and says "cached" in <system-out>.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef PINGLYSCRIPT_REPORT_JUNIT_H
#define PINGLYSCRIPT_REPORT_JUNIT_H

#include <QByteArray>
#include <QJsonObject>
#include <QString>

namespace suite
{
  // the JUnit XML document (UTF-8) of one suite answer
  QByteArray junitXml(const QJsonObject& answer);

  // text made safe for XML: & < > " ' escaped, control characters other than tab and newline left out
  QString xmlEscape(const QString& text);
}

#endif
