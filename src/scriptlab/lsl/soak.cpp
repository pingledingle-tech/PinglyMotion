/*
 * PinglyMotion Script Lab - LSL interpreter: the memory curve of a long run (soak.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "soak.h"

#include <cmath>

#include <QJsonObject>

#include "interp.h"
#include "sandbox.h"

namespace lsl
{
namespace Soak
{
namespace
{
  double rounded(double v) { return std::round(v * 1000.0) / 1000.0; }

  double mean(const std::vector<double>& v, size_t from, size_t to)
  {
    double sum = 0.0;
    for (size_t i = from; i < to; ++i) sum += v[i];
    return to > from ? sum / double(to - from) : 0.0;
  }
}

bool growing(const std::vector<double>& values, double least)
{
  if (int(values.size()) < MIN_SAMPLES) return false;
  int up = 0, down = 0;
  for (size_t i = 1; i < values.size(); ++i)
  {
    if (values[i] > values[i - 1]) ++up;
    else if (values[i] < values[i - 1]) ++down;
  }
  const size_t third = values.size() / 3;
  const double first = mean(values, 0, third), last = mean(values, values.size() - third, values.size());
  return up >= 3 && down * 4 <= up && last - first >= least && values.back() - values.front() >= least;
}

void Recorder::sample(const Sandbox& sandbox, double t)
{
  const QJsonArray report = sandbox.memoryReport();   // the object and script names, in the order of the scripts
  for (int i = 0; i < sandbox.scriptCount() && i < int(report.size()); ++i)
  {
    Curve& c = m_curves[i];
    if (c.script.isEmpty())
    {
      c.object = report.at(i).toObject().value("object").toString();
      c.script = report.at(i).toObject().value("script").toString();
    }
    if (int(c.memory.size()) >= MAX_SAMPLES) continue;
    const Interpreter& in = sandbox.scriptInterpreter(i);
    c.limit = in.memoryLimit();
    c.memory.emplace_back(rounded(t), in.memoryEstimate());
    c.listens.emplace_back(rounded(t), in.openListens());
  }
}

QJsonArray Recorder::curves() const
{
  QJsonArray out;
  for (const auto& [slot, c] : m_curves)
  {
    QJsonArray memory, listens;
    std::vector<double> bytes;
    for (const auto& [t, b] : c.memory)
    {
      memory.append(QJsonArray{t, double(b)});
      bytes.push_back(double(b));
    }
    for (const auto& [t, n] : c.listens) listens.append(QJsonArray{t, n});
    QJsonObject o{{"object", c.object}, {"script", c.script}, {"limit", double(c.limit)}, {"memory", memory}, {"listens", listens}};
    const bool grows = growing(bytes, double(MIN_GROWTH));
    o["growing"] = grows;
    if (c.memory.size() >= 2 && c.memory.back().first > c.memory.front().first)
    {
      const double rate = double(c.memory.back().second - c.memory.front().second) / (c.memory.back().first - c.memory.front().first);
      o["bytes_per_hour"] = std::round(rate * 3600.0);
      if (grows && rate > 0.0) o["full_after"] = rounded(c.memory.back().first + double(c.limit - c.memory.back().second) / rate);
    }
    out.append(o);
  }
  return out;
}

QJsonArray Recorder::findings() const
{
  QJsonArray out;
  for (const QJsonValue& v : curves())
  {
    const QJsonObject c = v.toObject();
    const QString who = c.value("object").toString().isEmpty() || c.value("object") == c.value("script")
                          ? "Script \"" + c.value("script").toString() + "\""
                          : "Script \"" + c.value("script").toString() + "\" in object \"" + c.value("object").toString() + "\"";
    const QJsonArray memory = c.value("memory").toArray();
    if (c.value("growing").toBool())
    {
      const QJsonArray first = memory.first().toArray(), last = memory.last().toArray();
      const double hours = (c.value("full_after").toDouble() - last.at(0).toDouble()) / 3600.0;
      QJsonObject f{{"code", "memory-growing"},
                    {"message", QString("%1 grew from %2 to %3 bytes between t=%4 and t=%5 (about %6 bytes an hour). At that rate it reaches its "
                                        "limit of %7 bytes about %8 hours later and stops with a stack-heap collision in Second Life. Look for a list "
                                        "or text that only grows (an estimate, within 5 percentage points in the eight scripts measured in Second Life).")
                                  .arg(who).arg(first.at(1).toDouble()).arg(last.at(1).toDouble()).arg(first.at(0).toDouble()).arg(last.at(0).toDouble())
                                  .arg(c.value("bytes_per_hour").toDouble()).arg(c.value("limit").toDouble()).arg(std::max(0.0, std::round(hours * 10.0) / 10.0))}};
      if (!c.value("object").toString().isEmpty()) f["object"] = c.value("object").toString();
      out.append(f);
    }
    std::vector<double> listens;
    for (const QJsonValue& p : c.value("listens").toArray()) listens.push_back(p.toArray().at(1).toDouble());
    if (growing(listens, double(MIN_LISTEN_GROWTH)))
    {
      QJsonObject f{{"code", "listens-growing"},
                    {"message", QString("%1 had %2 open listeners at the start of the curve and %3 at its end, and the number kept growing. "
                                        "llListen fails at 65 in Second Life: remove the old listener before a new one.")
                                  .arg(who).arg(listens.front()).arg(listens.back())}};
      if (!c.value("object").toString().isEmpty()) f["object"] = c.value("object").toString();
      out.append(f);
    }
  }
  return out;
}
}
}
