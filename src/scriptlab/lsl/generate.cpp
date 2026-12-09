/*
 * PinglyMotion Script Lab - LSL interpreter: generated inputs and chaos for a test run (generate.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "generate.h"

#include <algorithm>
#include <cmath>

#include <QJsonValue>

#include "world.h"

namespace lsl
{
namespace Generate
{
namespace
{
  // a small random number generator of our own (xorshift64*), so one seed gives the same faults on every computer and
  // with every Qt version
  class Random
  {
  public:
    explicit Random(quint64 seed) : m_state(seed * 0x9E3779B97F4A7C15ull + 0x2545F4914F6CDD1Dull) { if (m_state == 0) m_state = 1; next(); }
    quint64 next()
    {
      m_state ^= m_state >> 12;
      m_state ^= m_state << 25;
      m_state ^= m_state >> 27;
      return m_state * 0x2545F4914F6CDD1Dull;
    }
    // a whole number from 0 to n - 1
    int below(int n) { return n <= 1 ? 0 : int(next() % quint64(n)); }
    // a number from low to high
    double between(double low, double high) { return low + (high - low) * double(next() >> 11) / double(1ull << 53); }

  private:
    quint64 m_state;
  };

  double round3(double v) { return std::round(v * 1000.0) / 1000.0; }

  bool wholeIn(const QJsonValue& v, double low, double high, double& out)
  {
    const double n = v.toDouble(std::nan(""));
    if (!v.isDouble() || !std::isfinite(n) || n < low || n > high || n != std::floor(n)) return false;
    out = n;
    return true;
  }

  bool numberIn(const QJsonValue& v, double low, double high, double& out)
  {
    const double n = v.toDouble(std::nan(""));
    if (!v.isDouble() || !std::isfinite(n) || n < low || n > high) return false;
    out = n;
    return true;
  }

  // the field a generated text goes into: the button of a dialog input, else the text
  QString textField(const QJsonObject& input) { return input.value("type").toString() == QLatin1String("dialog") ? "button" : "text"; }

  QString randomText(Random& random, int low, int high)
  {
    // printable ASCII, a few characters that often break parsers (| , = " \ and a space) and one letter outside ASCII
    static const QString alphabet = QStringLiteral("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 |,=:;\"\\@#-_.!?<>[]{}()*&%$/") + QChar(0x00E6) + QChar(0x00F8);
    const int length = low + random.below(high - low + 1);
    QString text;
    text.reserve(length);
    for (int i = 0; i < length; ++i) text += alphabet.at(random.below(int(alphabet.size())));
    return text;
  }

  // one "repeat" input to its inputs; empty when fine
  QString expandRepeat(const QJsonObject& r, const QString& where, QJsonArray& out)
  {
    static const QStringList known = {"type", "at", "times", "every", "input", "texts", "random_text"};
    for (auto it = r.begin(); it != r.end(); ++it)
      if (!known.contains(it.key())) return where + "unknown field \"" + World::clip(it.key()) + "\" in a repeat input. Fields: " + known.join(", ") + ".";
    double times = 0.0, every = 1.0, at = 0.0;
    if (!wholeIn(r.value("times"), 1, MAX_TIMES, times)) return where + QString("a repeat input needs \"times\": a whole number from 1 to %1.").arg(MAX_TIMES);
    if (r.contains("every") && !numberIn(r.value("every"), 0.0, 3600.0, every))
      return where + "\"every\" must be the seconds between two inputs, from 0 (a burst: all at the same moment) to 3600.";
    if (r.contains("at") && !numberIn(r.value("at"), 0.0, 1e9, at)) return where + "\"at\" must be a number of seconds.";
    if (!r.value("input").isObject()) return where + "a repeat input needs \"input\": the input to repeat, such as {\"type\": \"touch\"}.";
    const QJsonObject input = r.value("input").toObject();
    if (input.value("type").toString() == QLatin1String("repeat")) return where + "the input of a repeat input cannot be a repeat input.";
    if (input.contains("at")) return where + "give \"at\" on the repeat input, not inside its \"input\".";
    QStringList texts;
    if (r.contains("texts"))
    {
      const QJsonArray list = r.value("texts").toArray();
      if (!r.value("texts").isArray() || list.isEmpty() || list.size() > MAX_TEXTS)
        return where + QString("\"texts\" must be a list of 1 to %1 texts, put in turn into each input.").arg(MAX_TEXTS);
      for (const QJsonValue& v : list)
      {
        if (!v.isString()) return where + "each entry of \"texts\" must be text.";
        texts << v.toString();
      }
    }
    int low = 0, high = 0;
    bool random = false;
    quint64 seed = 1;
    if (r.contains("random_text"))
    {
      if (!texts.isEmpty()) return where + "give either \"texts\" or \"random_text\", not both.";
      const QJsonObject o = r.value("random_text").toObject();
      double a = 0, b = 40, s = 1;
      if (!r.value("random_text").isObject() || (o.contains("min") && !wholeIn(o.value("min"), 0, MAX_RANDOM_TEXT, a)) ||
          (o.contains("max") && !wholeIn(o.value("max"), 0, MAX_RANDOM_TEXT, b)) || (o.contains("seed") && !wholeIn(o.value("seed"), 0, 4294967295.0, s)) || a > b)
        return where + QString("\"random_text\" must be {\"min\": 0, \"max\": 40, \"seed\": 1}: lengths from 0 to %1 (min not above max) and a whole number seed.").arg(MAX_RANDOM_TEXT);
      for (auto it = o.begin(); it != o.end(); ++it)
        if (it.key() != QLatin1String("min") && it.key() != QLatin1String("max") && it.key() != QLatin1String("seed"))
          return where + "\"random_text\" knows only min, max and seed.";
      low = int(a);
      high = int(b);
      seed = quint64(s);
      random = true;
    }
    Random generator(seed);
    const QString field = textField(input);
    for (int i = 0; i < int(times); ++i)
    {
      QJsonObject one = input;
      one["at"] = round3(at + i * every);
      if (!texts.isEmpty()) one[field] = texts.at(i % texts.size());
      if (random) one[field] = randomText(generator, low, high);
      out.append(one);
    }
    return QString();
  }

  // the names of the objects of the run and whether each is worn; a single "source" is one worn object without a name
  struct Target
  {
    QString name;
    bool worn = false;
  };

  QVector<Target> targets(const QJsonObject& request)
  {
    QVector<Target> list;
    if (!request.contains("objects")) return {Target{QString(), true}};
    for (const QJsonValue& v : request.value("objects").toArray())
    {
      const QJsonObject o = v.toObject();
      if (!o.value("name").isString()) continue;
      list.push_back(Target{o.value("name").toString(), o.value("attached").toInt() > 0});
    }
    return list;
  }

  QJsonObject inputFor(const QString& type, const QString& object, double at)
  {
    QJsonObject in{{"type", type}, {"at", round3(at)}};
    if (!object.isEmpty()) in["object"] = object;
    return in;
  }

  // the chaos option; empty when fine
  QString addChaos(QJsonObject& request, double seconds, QJsonArray& inputs, QJsonObject& report)
  {
    const QJsonValue value = request.take("chaos");
    if (!value.isObject()) return "\"chaos\" must be an object: {\"seed\": 7, \"faults\": [...], \"count\": 3, \"from\": 1, \"until\": 60}.";
    const QJsonObject c = value.toObject();
    static const QStringList known = {"seed", "faults", "count", "from", "until"};
    for (auto it = c.begin(); it != c.end(); ++it)
      if (!known.contains(it.key())) return "\"chaos\": unknown field \"" + World::clip(it.key()) + "\". Fields: " + known.join(", ") + ".";
    double seed = 0, count = 3, from = 1.0, until = seconds;
    if (!wholeIn(c.value("seed"), 0, 4294967295.0, seed)) return "\"chaos\" needs \"seed\": a whole number from 0 to 4294967295. The same seed gives the same faults.";
    if (c.contains("count") && !wholeIn(c.value("count"), 0, MAX_CHAOS_FAULTS, count))
      return QString("\"chaos\" \"count\" must be the number of faults in time (resets, region restarts, relogs), from 0 to %1.").arg(MAX_CHAOS_FAULTS);
    if (c.contains("from") && !numberIn(c.value("from"), 0.0, 1e9, from)) return "\"chaos\" \"from\" must be a number of seconds.";
    if (c.contains("until") && !numberIn(c.value("until"), 0.0, 1e9, until)) return "\"chaos\" \"until\" must be a number of seconds.";
    if (until < from) return "\"chaos\": \"until\" must not come before \"from\".";
    QStringList faults = chaosFaults();
    if (c.contains("faults"))
    {
      const QJsonArray list = c.value("faults").toArray();
      if (!c.value("faults").isArray() || list.isEmpty()) return "\"chaos\" \"faults\" must be a list of faults: " + chaosFaults().join(", ") + ".";
      faults.clear();
      for (const QJsonValue& v : list)
      {
        if (!chaosFaults().contains(v.toString())) return "\"chaos\": unknown fault \"" + World::clip(v.toString()) + "\". Faults: " + chaosFaults().join(", ") + ".";
        if (!faults.contains(v.toString())) faults << v.toString();
      }
    }
    Random random{quint64(seed)};
    const QVector<Target> objects = targets(request);
    QVector<Target> worn;
    for (const Target& t : objects)
      if (t.worn) worn.push_back(t);
    QStringList timed;
    for (const QString& f : faults)
      if ((f == QLatin1String("reset") || f == QLatin1String("region_restart")) || (f == QLatin1String("relog") && !worn.isEmpty())) timed << f;
    QJsonArray done;
    if (!timed.isEmpty() && !objects.isEmpty())
    {
      QVector<double> times;
      for (int i = 0; i < int(count); ++i) times << round3(random.between(from, until));
      std::sort(times.begin(), times.end());
      for (double at : times)
      {
        const QString fault = timed.at(random.below(int(timed.size())));
        if (fault == QLatin1String("reset"))
        {
          const Target& t = objects.at(random.below(int(objects.size())));
          inputs.append(inputFor("reset", t.name, at));
          QJsonObject d{{"at", at}, {"fault", fault}};
          if (!t.name.isEmpty()) d["object"] = t.name;
          done.append(d);
        }
        else if (fault == QLatin1String("region_restart"))
        {
          // every object of the region gets changed(CHANGED_REGION_START)
          for (const Target& t : objects)
          {
            QJsonObject in = inputFor("changed", t.name, at);
            in["change"] = QStringLiteral("region_start");
            inputs.append(in);
          }
          done.append(QJsonObject{{"at", at}, {"fault", fault}});
        }
        else
        {
          // the owner logs off: every worn object detaches, and attaches again when the owner is back
          const double back = round3(at + random.between(1.0, MAX_RELOG_SECONDS));
          for (const Target& t : worn)
          {
            inputs.append(inputFor("detach", t.name, at));
            inputs.append(inputFor("attach", t.name, back));
          }
          done.append(QJsonObject{{"at", at}, {"fault", fault}, {"back", back}});
        }
      }
    }
    QJsonObject out{{"seed", seed}, {"faults", done}};
    // random answers, only where the test gave none of its own
    if (faults.contains("permissions") && !request.contains("permissions"))
    {
      QJsonArray list;
      for (int i = 0; i < AnswerPlan::MAX_PLANS; ++i)
      {
        const int pick = random.below(20);
        const QString result = pick < 12 ? "grant" : (pick < 17 ? "deny" : "none");
        QJsonObject a{{"result", result}};
        if (result != QLatin1String("none")) a["delay"] = round3(random.between(0.0, 20.0));
        list.append(a);
      }
      request["permissions"] = list;
      out["permissions"] = list.size();
    }
    if (faults.contains("replies") && !request.contains("replies"))
    {
      QJsonObject replies;
      for (const char* kind : {"rlv", "dataserver"})
      {
        QJsonArray list;
        for (int i = 0; i < AnswerPlan::MAX_PLANS; ++i)
        {
          const bool lost = random.below(5) == 0;
          QJsonObject a{{"result", lost ? "none" : "ok"}};
          if (!lost) a["delay"] = round3(random.between(0.0, 10.0));
          list.append(a);
        }
        replies[kind] = list;
      }
      request["replies"] = replies;
      out["replies"] = 2 * AnswerPlan::MAX_PLANS;
    }
    report = out;
    return QString();
  }
}

const QStringList& chaosFaults()
{
  static const QStringList faults = {"reset", "region_restart", "relog", "permissions", "replies"};
  return faults;
}

QJsonObject expand(const QJsonObject& request, double seconds, QJsonObject& report, QString& problem)
{
  report = QJsonObject();
  problem.clear();
  QJsonObject out = request;
  if (!request.contains("chaos"))
  {
    bool repeat = false;
    for (const QJsonValue& v : request.value("inputs").toArray())
      if (v.toObject().value("type").toString() == QLatin1String("repeat")) repeat = true;
    if (!repeat) return request;   // nothing to do: the request stays exactly as it was
  }
  QJsonArray inputs;
  if (request.contains("inputs") && !request.value("inputs").isArray())
  {
    problem = "\"inputs\" must be a list of objects.";
    return request;
  }
  const QJsonArray given = request.value("inputs").toArray();
  for (int i = 0; i < given.size(); ++i)
  {
    const QJsonObject in = given.at(i).toObject();
    if (in.value("type").toString() != QLatin1String("repeat"))
    {
      inputs.append(given.at(i));
      continue;
    }
    problem = expandRepeat(in, QString("Input %1: ").arg(i + 1), inputs);
    if (!problem.isEmpty()) return request;
    if (inputs.size() > MAX_GENERATED)
    {
      problem = QString("Input %1: the repeat inputs make more than %2 inputs.").arg(i + 1).arg(MAX_GENERATED);
      return request;
    }
  }
  if (request.contains("chaos"))
  {
    problem = addChaos(out, seconds, inputs, report);
    if (!problem.isEmpty()) return request;
  }
  // stable by time, so the inputs of one moment keep their order
  QVector<QJsonObject> sorted;
  for (const QJsonValue& v : inputs) sorted.push_back(v.toObject());
  std::stable_sort(sorted.begin(), sorted.end(), [](const QJsonObject& a, const QJsonObject& b) { return a.value("at").toDouble(0.0) < b.value("at").toDouble(0.0); });
  QJsonArray list;
  for (const QJsonObject& o : sorted) list.append(o);
  if (list.size() > MAX_GENERATED)
  {
    problem = QString("The run has more than %1 inputs with the generated ones.").arg(MAX_GENERATED);
    return request;
  }
  out["inputs"] = list;
  return out;
}
}
}
