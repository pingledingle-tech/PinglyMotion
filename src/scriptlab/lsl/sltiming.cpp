/*
 * PinglyMotion Script Lab - how time behaves in a Second Life region (sltiming.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "sltiming.h"

#include <algorithm>
#include <cmath>

#include <QJsonArray>
#include <QStringList>

namespace lsl
{

quint64 SlRandom::next()
{
  // splitmix64 (Sebastiano Vigna, public domain)
  quint64 z = (m_state += 0x9E3779B97F4A7C15ULL);
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31);
}

double SlRandom::uniform()
{
  return double(next() >> 11) * (1.0 / 9007199254740992.0);   // 53 bits
}

void SlTiming::makeDipsUntil(double t) const
{
  if (!dips) return;
  SlRandom r(quint64(seed) * 0x2545F4914F6CDD1DULL + 0xD1B54A32D192ED03ULL);
  // the stream is played again from the start, so the dips never depend on the order of the questions
  for (size_t i = 0; i < m_dipCache.size(); ++i) r.uniform();
  double start = m_dipCache.empty() ? 0.0 : m_dipCache.back().first;
  while ((m_dipCache.empty() || start <= t) && start < 1.0e7)
  {
    start += r.between(dipEveryMin, dipEveryMax);
    m_dipCache.emplace_back(start, start + dipSeconds);
  }
}

std::vector<std::pair<double, double>> SlTiming::dipsBefore(double t) const
{
  std::vector<std::pair<double, double>> out;
  if (!dips) return out;
  makeDipsUntil(t);
  for (const auto& d : m_dipCache)
    if (d.first < t) out.push_back(d);
  return out;
}

bool SlTiming::inDip(double t) const
{
  if (!dips || !std::isfinite(t)) return false;
  makeDipsUntil(t);
  // the last dip that starts at or before t
  auto it = std::upper_bound(m_dipCache.begin(), m_dipCache.end(), t, [](double v, const std::pair<double, double>& d) { return v < d.first; });
  if (it == m_dipCache.begin()) return false;
  --it;
  return t < it->second;
}

double SlTiming::timerLateness(SlRandom& r) const
{
  if (!timerLate) return 0.0;
  if (timerRareEvery > 0 && r.next() % quint64(timerRareEvery) == 0) return timerRareMs / 1000.0;
  // half of a normal curve: its median is 0.6745 sigma and 95 % lie within 1.96 sigma (6 ms typical gives 18 ms)
  const double sigma = timerMedianMs / 0.6745;
  const double u1 = 1.0 - r.uniform(), u2 = r.uniform();
  const double z = std::sqrt(-2.0 * std::log(u1)) * std::cos(6.283185307179586 * u2);
  return std::fabs(z) * sigma / 1000.0;
}

double SlTiming::scriptTimeAfter(double sinceKick) const
{
  if (!scriptTime) return 0.0;
  const double dt = std::max(SCRIPT_TIME_WINDOW, sinceKick);
  return SCRIPT_TIME_FLOOR + SCRIPT_TIME_ARRIVAL / dt;
}

QJsonObject SlTiming::describe(double until) const
{
  QJsonObject out{{"frames", frames}, {"script_time", scriptTime}, {"seed", double(seed)}};
  if (busy()) out["scripts_run"] = scriptsRun;
  if (timerLate) out["timer_late"] = QJsonObject{{"median_ms", timerMedianMs}, {"rare_ms", timerRareMs}, {"rare_every", timerRareEvery}};
  else out["timer_late"] = false;
  if (dips)
  {
    QJsonArray list;
    for (const auto& d : dipsBefore(until))
    {
      if (list.size() >= 100) break;
      list.append(QJsonArray{d.first, d.second});
    }
    out["dips"] = QJsonObject{{"fps", dipFps}, {"dilation", dipDilation}, {"times", list}};
  }
  else out["dips"] = false;
  return out;
}

namespace
{
bool number(const QJsonObject& o, const char* field, double low, double high, double& value)
{
  if (!o.contains(field)) return true;
  const double d = o.value(field).toDouble(std::nan(""));
  if (!o.value(field).isDouble() || !std::isfinite(d) || d < low || d > high) return false;
  value = d;
  return true;
}

QString unknown(const QJsonObject& o, const QStringList& fields, const QString& where)
{
  for (auto it = o.begin(); it != o.end(); ++it)
    if (!fields.contains(it.key())) return where + "unknown field \"" + it.key().left(40) + "\". Fields: " + fields.join(", ") + ".";
  return QString();
}
} // namespace

QString SlTiming::read(const QJsonValue& v, SlTiming& out)
{
  out = SlTiming();
  if (v.isString())
  {
    const QString mode = v.toString();
    if (mode == "sl") { out.timerLate = out.dips = true; return QString(); }
    if (mode == "busy") { out.timerLate = out.dips = true; out.scriptsRun = BUSY_SCRIPTS_RUN; return QString(); }
    if (mode == "overloaded") { out.timerLate = out.dips = true; out.scriptsRun = OVERLOADED_SCRIPTS_RUN; return QString(); }
    if (mode == "plain") { out.frames = out.scriptTime = false; return QString(); }
  }
  static const QStringList fields = {"frames", "script_time", "timer_late", "dips", "scripts_run", "seed"};
  if (!v.isObject())
    return "\"timing\" must be \"sl\" (everything like the measured Second Life region), \"busy\" (the same in a busy region), \"overloaded\" (the same in the worst region measured), \"plain\" (no frames, no script time, "
           "the sandbox before 15 Dec 2026) or an object with any of " + fields.join(", ") + ".";
  const QJsonObject o = v.toObject();
  QString problem = unknown(o, fields, "Timing: ");
  if (!problem.isEmpty()) return problem;
  for (const char* field : {"frames", "script_time"})
    if (o.contains(field) && !o.value(field).isBool()) return QString("Timing: \"%1\" must be true or false.").arg(field);
  out.frames = o.value("frames").toBool(true);
  out.scriptTime = o.value("script_time").toBool(true);
  if (!number(o, "scripts_run", 1.0, 100.0, out.scriptsRun))
    return "Timing: \"scripts_run\" must be 1 to 100 (percent of the scripts that run in one frame; 100 in a healthy region).";
  if (o.contains("seed"))
  {
    double s = 0.0;
    if (!number(o, "seed", 0.0, 4294967295.0, s) || s != std::floor(s)) return "Timing: \"seed\" must be a whole number from 0 to 4294967295.";
    out.seed = quint32(s);
  }
  if (o.contains("timer_late"))
  {
    const QJsonValue t = o.value("timer_late");
    if (t.isBool()) out.timerLate = t.toBool();
    else if (t.isObject())
    {
      const QJsonObject lo = t.toObject();
      problem = unknown(lo, {"median_ms", "rare_ms", "rare_every"}, "Timing, timer_late: ");
      if (!problem.isEmpty()) return problem;
      out.timerLate = true;
      double rareEvery = out.timerRareEvery;
      if (!number(lo, "median_ms", 0.0, 1000.0, out.timerMedianMs)) return "Timing, timer_late: \"median_ms\" must be 0 to 1000 (milliseconds).";
      if (!number(lo, "rare_ms", 0.0, 5000.0, out.timerRareMs)) return "Timing, timer_late: \"rare_ms\" must be 0 to 5000 (milliseconds).";
      if (!number(lo, "rare_every", 0.0, 1000000.0, rareEvery) || rareEvery != std::floor(rareEvery))
        return "Timing, timer_late: \"rare_every\" must be a whole number from 0 (never) to 1000000.";
      out.timerRareEvery = int(rareEvery);
    }
    else return "Timing: \"timer_late\" must be true, false or an object with median_ms, rare_ms and rare_every.";
  }
  if (o.contains("dips"))
  {
    const QJsonValue d = o.value("dips");
    if (d.isBool()) out.dips = d.toBool();
    else if (d.isObject())
    {
      const QJsonObject dobj = d.toObject();
      problem = unknown(dobj, {"every_min", "every_max", "seconds", "fps", "dilation"}, "Timing, dips: ");
      if (!problem.isEmpty()) return problem;
      out.dips = true;
      if (!number(dobj, "every_min", 60.0, 86400.0, out.dipEveryMin)) return "Timing, dips: \"every_min\" must be 60 to 86400 (seconds between dips).";
      if (dobj.contains("every_min") && !dobj.contains("every_max")) out.dipEveryMax = std::max(out.dipEveryMax, out.dipEveryMin);
      if (!number(dobj, "every_max", 60.0, 86400.0, out.dipEveryMax) || out.dipEveryMax < out.dipEveryMin)
        return "Timing, dips: \"every_max\" must be 60 to 86400 seconds and not less than every_min.";
      if (!number(dobj, "seconds", 0.1, 600.0, out.dipSeconds) || out.dipSeconds >= out.dipEveryMin)
        return "Timing, dips: \"seconds\" must be 0.1 to 600 and shorter than every_min.";
      if (!number(dobj, "fps", 1.0, 45.0, out.dipFps)) return "Timing, dips: \"fps\" must be 1 to 45.";
      if (!number(dobj, "dilation", 0.01, 1.0, out.dipDilation)) return "Timing, dips: \"dilation\" must be 0.01 to 1.";
    }
    else return "Timing: \"dips\" must be true, false or an object with every_min, every_max, seconds, fps and dilation.";
  }
  return QString();
}

} // namespace lsl
