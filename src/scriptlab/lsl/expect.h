// The expectations of a script test (F9 of the Script Lab test report): one checker for pinglyscript's test files
// and for the expect option of lsl_run and lab_watch, so both give the same answers (docs/SCRIPT_CLI.md, "Test files").
// QtCore only.
// Licensed under the GNU General Public License version 2 or later.
#ifndef LSL_EXPECT_H
#define LSL_EXPECT_H

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>

namespace lsl
{
namespace Expect
{
  // at most this many expectations in one request or test file
  constexpr int MAX = 200;
  // the keys an expectation can have
  const QStringList& keys();
  // checks one expectation against an lsl_run answer: empty when met, otherwise why not. 'problem' is set instead
  // when the expectation itself is wrong (an unknown key, a wrong value).
  QString check(const QJsonObject& expectation, const QJsonObject& answer, QString& problem);
  // checks a list against an answer: {expects: [{expect, ok, why or problem}], expects_passed, expects_total};
  // 'problem' is set when the list itself is wrong
  QJsonObject checkAll(const QJsonValue& list, const QJsonObject& answer, QString& problem);
  // a JSON value as short text: text without quotes, lists and objects as compact JSON
  QString compact(const QJsonValue& value);
}
}

#endif
