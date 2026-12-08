/*
 * PinglyMotion - Pingly LSL/RLV Script Checker: the answer of "pinglyscript suite" as JUnit XML
 * (see report_junit.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "cli/report_junit.h"

#include <QJsonArray>
#include <QStringList>

namespace suite
{
  QString xmlEscape(const QString& text)
  {
    QString out;
    out.reserve(text.size() + 16);
    for (const QChar c : text)
    {
      const char16_t u = c.unicode();
      if (u == '&') out += QLatin1String("&amp;");
      else if (u == '<') out += QLatin1String("&lt;");
      else if (u == '>') out += QLatin1String("&gt;");
      else if (u == '"') out += QLatin1String("&quot;");
      else if (u == '\'') out += QLatin1String("&apos;");
      else if (u < 0x20 && u != '\t' && u != '\n') continue;   // not allowed in XML 1.0
      else if (u == 0xFFFE || u == 0xFFFF) continue;
      else out += c;
    }
    return out;
  }

  namespace
  {
    QString findingText(const QJsonObject& f)
    {
      QString place = f.value("file").toString();
      if (f.value("line").toInt() > 0) place += QStringLiteral(":%1:%2").arg(f.value("line").toInt()).arg(qMax(1, f.value("column").toInt()));
      return QStringLiteral("%1: %2 %3: %4").arg(place, f.value("severity").toString(), f.value("code").toString(), f.value("message").toString());
    }

    QString seconds(double s) { return QString::number(qMax(0.0, s), 'f', 3); }
  }

  QByteArray junitXml(const QJsonObject& answer)
  {
    const QJsonArray cases = answer.value("cases").toArray();
    int failures = 0, errors = 0;
    double total = 0.0;
    for (const QJsonValue& v : cases)
    {
      const QString result = v.toObject().value("result").toString();
      if (result == QLatin1String("failed")) ++failures;
      else if (result == QLatin1String("error")) ++errors;
      total += v.toObject().value("seconds").toDouble();
    }
    QString x;
    x += QLatin1String("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
    const QString head = QStringLiteral("tests=\"%1\" failures=\"%2\" errors=\"%3\" time=\"%4\"").arg(cases.size()).arg(failures).arg(errors).arg(seconds(total));
    x += QStringLiteral("<testsuites name=\"pinglyscript\" %1>\n").arg(head);
    x += QStringLiteral("  <testsuite name=\"pinglyscript suite %1\" %2 timestamp=\"%3\">\n")
           .arg(xmlEscape(answer.value("folder").toString()), head, xmlEscape(answer.value("started").toString()));
    x += QLatin1String("    <properties>\n");
    const QStringList props{"version", "level", "simulation"};
    for (const QString& p : props)
      if (answer.contains(p))
        x += QStringLiteral("      <property name=\"%1\" value=\"%2\"/>\n").arg(p, xmlEscape(answer.value(p).toString()));
    x += QLatin1String("    </properties>\n");
    for (const QJsonValue& v : cases)
    {
      const QJsonObject c = v.toObject();
      x += QStringLiteral("    <testcase classname=\"pinglyscript.%1\" name=\"%2\" time=\"%3\"")
             .arg(xmlEscape(c.value("kind").toString()), xmlEscape(c.value("name").toString()), seconds(c.value("seconds").toDouble()));
      const QString result = c.value("result").toString();
      QStringList lines;
      for (const QJsonValue& f : c.value("findings").toArray()) lines << findingText(f.toObject());
      const bool cached = c.value("cached").toBool();
      if (result == QLatin1String("passed") && !cached && lines.isEmpty())
      {
        x += QLatin1String("/>\n");
        continue;
      }
      x += QLatin1String(">\n");
      const QString summary = xmlEscape(c.value("summary").toString());
      if (result == QLatin1String("failed"))
        x += QStringLiteral("      <failure message=\"%1\" type=\"%2\">%3</failure>\n").arg(summary, xmlEscape(c.value("kind").toString()), xmlEscape(lines.join(QLatin1Char('\n'))));
      else if (result == QLatin1String("error"))
        x += QStringLiteral("      <error message=\"%1\" type=\"command\">%2</error>\n").arg(summary, xmlEscape(lines.join(QLatin1Char('\n'))));
      QStringList out;
      if (cached) out << QStringLiteral("cached: unchanged since an earlier run, result taken from .pinglytest/cache.json");
      if (result == QLatin1String("passed")) out << lines;   // warnings of a passed case
      if (!out.isEmpty()) x += QStringLiteral("      <system-out>%1</system-out>\n").arg(xmlEscape(out.join(QLatin1Char('\n'))));
      x += QLatin1String("    </testcase>\n");
    }
    x += QLatin1String("  </testsuite>\n</testsuites>\n");
    return x.toUtf8();
  }
}
