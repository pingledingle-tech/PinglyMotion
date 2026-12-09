/*
 * PinglyMotion Script Lab - LSL interpreter: contract tests between scripts (contract.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "contract.h"

#include <cmath>

#include <QJsonObject>
#include <QRegularExpression>
#include <QStringList>

#include "world.h"

static QString clipTo(const QString& text, int length) { return text.size() > length ? text.left(length) + "..." : text; }

namespace lsl
{
namespace Contract
{
namespace
{
  const QStringList& chatTypes()
  {
    static const QStringList types = {"say", "whisper", "shout", "region_say", "region_say_to"};
    return types;
  }

  bool whole(const QJsonValue& v, double low, double high)
  {
    const double n = v.toDouble(std::nan(""));
    return v.isDouble() && std::isfinite(n) && n >= low && n <= high && n == std::floor(n);
  }

  QString checkPattern(const QJsonObject& c, const char* field, const QString& where)
  {
    if (!c.contains(field)) return QString();
    if (!c.value(field).isString() || c.value(field).toString().size() > 500) return where + QString("\"%1\" must be a regular expression of at most 500 characters.").arg(field);
    const QRegularExpression re(c.value(field).toString());
    if (!re.isValid()) return where + QString("\"%1\" is not a valid regular expression: %2.").arg(field, re.errorString());
    return QString();
  }

  // one contract; empty when fine
  QString readOne(const QJsonValue& v, int index)
  {
    const QString where = QString("Contract %1: ").arg(index + 1);
    if (!v.isObject()) return where + "must be an object with \"link_message\" or \"chat\".";
    const QJsonObject c = v.toObject();
    static const QStringList known = {"name", "link_message", "chat", "text", "parts", "id", "required"};
    for (auto it = c.begin(); it != c.end(); ++it)
      if (!known.contains(it.key())) return where + "unknown field \"" + World::clip(it.key()) + "\". Fields: " + known.join(", ") + ".";
    if (c.contains("name") && (!c.value("name").isString() || c.value("name").toString().size() > 80)) return where + "\"name\" must be text of at most 80 characters.";
    if (c.contains("link_message") == c.contains("chat")) return where + "give either \"link_message\" ({\"num\": 500}) or \"chat\" ({\"channel\": -8888}).";
    const bool link = c.contains("link_message");
    const QJsonValue sel = c.value(link ? "link_message" : "chat");
    if (!sel.isObject()) return where + QString("\"%1\" must be an object.").arg(link ? "link_message" : "chat");
    const QJsonObject s = sel.toObject();
    for (auto it = s.begin(); it != s.end(); ++it)
      if (it.key() != QLatin1String(link ? "num" : "channel") && it.key() != QLatin1String("from"))
        return where + QString("\"%1\" knows only \"%2\" and \"from\".").arg(link ? "link_message" : "chat", link ? "num" : "channel");
    if (!whole(s.value(link ? "num" : "channel"), -2147483648.0, 2147483647.0))
      return where + QString("\"%1\" needs \"%2\": a whole number.").arg(link ? "link_message" : "chat", link ? "num" : "channel");
    if (s.contains("from") && (!s.value("from").isString() || s.value("from").toString().isEmpty()))
      return where + "\"from\" must be the name of the object or script that sends the message.";
    for (const char* field : {"text", "id"})
    {
      const QString p = checkPattern(c, field, where);
      if (!p.isEmpty()) return p;
    }
    if (c.contains("id") && !link) return where + "\"id\" is only for link_message (the key llMessageLinked sends).";
    if (c.contains("parts"))
    {
      const QJsonObject p = c.value("parts").toObject();
      if (!c.value("parts").isObject() || !p.value("separator").isString() || p.value("separator").toString().isEmpty() || p.value("separator").toString().size() > 10)
        return where + "\"parts\" must be {\"separator\": \"|\", \"min\": 2, \"max\": 3}: a separator of 1 to 10 characters and how many parts the text has.";
      for (auto it = p.begin(); it != p.end(); ++it)
        if (it.key() != QLatin1String("separator") && it.key() != QLatin1String("min") && it.key() != QLatin1String("max")) return where + "\"parts\" knows only separator, min and max.";
      if ((p.contains("min") && !whole(p.value("min"), 1, 1000)) || (p.contains("max") && !whole(p.value("max"), 1, 1000)) ||
          p.value("min").toInt(1) > p.value("max").toInt(1000))
        return where + "\"parts\" \"min\" and \"max\" must be whole numbers from 1 to 1000, min not above max.";
    }
    if (c.contains("required") && !c.value("required").isBool()) return where + "\"required\" must be true or false.";
    return QString();
  }

  QString nameOf(const QJsonObject& c, int index)
  {
    return c.value("name").toString().isEmpty() ? QString("contract %1").arg(index + 1) : "contract \"" + c.value("name").toString() + "\"";
  }

  // why the message breaks the contract, or empty
  QString broken(const QJsonObject& c, const QString& text, const QString& id)
  {
    if (c.contains("text") && !QRegularExpression(c.value("text").toString()).match(text).hasMatch())
      return QString("the text \"%1\" does not match %2").arg(clipTo(text, 120), c.value("text").toString());
    if (c.contains("parts"))
    {
      const QJsonObject p = c.value("parts").toObject();
      const int n = int(text.split(p.value("separator").toString()).size());
      const int low = p.value("min").toInt(1), high = p.value("max").toInt(1000);
      if (n < low || n > high)
        return QString("the text \"%1\" has %2 part%3 split at \"%4\", not %5").arg(clipTo(text, 120)).arg(n).arg(n == 1 ? "" : "s", p.value("separator").toString(),
                                                                                       low == high ? QString::number(low) : QString("%1 to %2").arg(low).arg(high));
    }
    if (c.contains("id") && !QRegularExpression(c.value("id").toString()).match(id).hasMatch())
      return QString("the key \"%1\" does not match %2").arg(clipTo(id, 60), c.value("id").toString());
    return QString();
  }
}

QString read(const QJsonValue& contracts)
{
  if (!contracts.isArray() || contracts.toArray().isEmpty() || contracts.toArray().size() > MAX_CONTRACTS)
    return QString("\"contracts\" must be a list of 1 to %1 contracts, each {\"link_message\": {\"num\": 500}, \"text\": \"...\"} or {\"chat\": {\"channel\": -8888}, ...}.").arg(MAX_CONTRACTS);
  const QJsonArray list = contracts.toArray();
  for (int i = 0; i < list.size(); ++i)
  {
    const QString problem = readOne(list.at(i), i);
    if (!problem.isEmpty()) return problem;
  }
  return QString();
}

QJsonArray check(const QJsonValue& contracts, const QJsonArray& log)
{
  QJsonArray findings;
  const QJsonArray list = contracts.toArray();
  for (int i = 0; i < list.size(); ++i)
  {
    const QJsonObject c = list.at(i).toObject();
    const bool link = c.contains("link_message");
    const QJsonObject s = c.value(link ? "link_message" : "chat").toObject();
    const int number = s.value(link ? "num" : "channel").toInt();
    const QString from = s.value("from").toString();
    int seen = 0, bad = 0;
    for (const QJsonValue& v : log)
    {
      const QJsonObject e = v.toObject();
      const QString type = e.value("type").toString();
      if (link ? type != QLatin1String("message_linked") : !chatTypes().contains(type)) continue;
      if (e.value(link ? "num" : "channel").toInt() != number) continue;
      // "from" names the object or the script; a run of one script has neither in its log, so every message is its
      if (!from.isEmpty() && (e.contains("object") || e.contains("script")) && e.value("object").toString() != from && e.value("script").toString() != from) continue;
      ++seen;
      const QString why = broken(c, e.value("text").toString(), e.value("id").toString());
      if (why.isEmpty()) continue;
      if (++bad > MAX_SHOWN) continue;
      QString sender;
      if (e.contains("object")) sender = " from \"" + e.value("object").toString() + (e.contains("script") ? "/" + e.value("script").toString() : QString()) + "\"";
      QJsonObject f{{"code", "contract-broken"}, {"severity", "error"},
                    {"message", QString("At t=%1 a %2%3 breaks %4: %5.").arg(e.value("t").toDouble()).arg(link ? QString("link message %1").arg(number) : QString("message on channel %1").arg(number), sender, nameOf(c, i), why)}};
      if (e.contains("object")) f["object"] = e.value("object").toString();
      findings.append(f);
    }
    if (bad > MAX_SHOWN)
      findings.append(QJsonObject{{"code", "contract-broken"}, {"severity", "error"},
                                  {"message", QString("%1 more message%2 broke %3 (%4 of %5 in all).").arg(bad - MAX_SHOWN).arg(bad - MAX_SHOWN == 1 ? "" : "s", nameOf(c, i)).arg(bad).arg(seen)}});
    if (seen == 0 && c.value("required").toBool())
      findings.append(QJsonObject{{"code", "contract-unused"}, {"severity", "error"},
                                  {"message", QString("No %1%2 was sent in the run, but %3 says it must be.").arg(link ? QString("link message %1").arg(number) : QString("message on channel %1").arg(number),
                                                                                                          from.isEmpty() ? QString() : " from \"" + from + "\"", nameOf(c, i))}});
  }
  return findings;
}
}
}
