// The menu crawler of Script Lab (WP-29). See crawl.h.
// Licensed under the GNU General Public License version 2 or later.
#include "scriptlab/lsl/crawl.h"

#include <QElapsedTimer>
#include <QHash>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <QVector>

#include <algorithm>
#include <cmath>
#include <deque>

#include "scriptlab/lsl/control.h"
#include "scriptlab/lsl/world.h"
#include "scriptlab/rlvstate.h"

namespace lsl
{
namespace Crawl
{
namespace
{
  QJsonObject fail(const QString& message) { return QJsonObject{{"ok", false}, {"error", "lsl_crawl: " + message}}; }

  // one step of a run: a dialog button, the text typed into a text box, or the entry inputs again ("reopen",
  // crawler 2.0: the menu is opened again in the same run instead of starting the whole world again)
  struct Step
  {
    enum Kind { Button, Text, Reopen };
    Kind kind = Button;
    QString object;   // the object that showed it ("" in a world of one script)
    QString to;       // the avatar the dialog was shown to
    QString text;     // the button, or the typed text
    bool isPress() const { return kind != Reopen; }
  };

  // a dialog the crawl found
  struct Node
  {
    QJsonObject dialog;      // its dialog log entry
    QString key;             // the dialog with numbers and "same" patterns left out
    int parent = -1;         // the node whose press showed it first
    Step via;                // that press
    QVector<Step> path;      // the short way there from a fresh start: the parent's path and the press
    QVector<Step> runPath;   // the inputs of the run that found it (used when the short way does not reach it)
    bool useRunPath = false;
    int depth = 0;
    bool textBox = false;
    QStringList buttons;     // each button once, in the order shown (a text box: its one answer)
    QSet<QString> pressed;   // the buttons pressed (crawler 2.0 coverage report)
    QSet<QString> planned;   // pressed or in the run being planned
    int chain = 0;           // new presses a run from here plans (0: the setting); shorter after a run that went wrong early
    int reshown = 0, moved = 0;   // new presses here that showed this menu again, or something else
  };

  struct Settings
  {
    QJsonObject world;   // the lsl_run request without the crawl fields
    QJsonArray baseInputs;
    QJsonArray entry;
    QVector<QPair<QString, QString>> textBox;   // prompt part -> answer
    QVector<QPair<QString, QString>> same;      // replaced before two dialogs are compared
    QStringList close, back;
    int maxRuns = DEFAULT_MAX_RUNS;
    int maxDepth = DEFAULT_MAX_DEPTH;
    double step = DEFAULT_STEP;
    double start = 0.0;   // the time of the first entry input
    int chain = DEFAULT_CHAIN;          // new presses in one run (1: every press in a fresh run, as before 2.0)
    QString noClose = "summary";        // dialog-no-close: one summary finding, one per dialog ("each") or none
    int room = 0;                       // inputs a run has for presses after the entry
    bool snapshot = true;               // WP-08 task 39: start the world once and copy it for every run
    // OpenCollar test round 3 (19 Dec 2026): buttons never pressed (whole button, any case), so a crawl can stay below a
    // submenu ("skip": ["BACK"]), and the simulated seconds all runs together may use
    QStringList skip;
    double maxSeconds = MAX_TOTAL_SECONDS;
  };

  bool readWords(const QJsonObject& r, const char* field, QStringList& out, QString& problem)
  {
    if (!r.contains(field)) return true;
    const QJsonArray list = r.value(field).toArray();
    if (!r.value(field).isArray() || list.size() > MAX_RULES)
    {
      problem = QString("\"%1\" must be a list of at most %2 button words.").arg(field).arg(MAX_RULES);
      return false;
    }
    out.clear();
    for (const QJsonValue& v : list)
    {
      const QString w = v.toString().trimmed();
      if (!v.isString() || w.isEmpty() || w.size() > 40)
      {
        problem = QString("each word in \"%1\" must be text of 1 to 40 characters.").arg(field);
        return false;
      }
      out << w;
    }
    return true;
  }

  bool readPairs(const QJsonObject& r, const char* field, const char* first, const char* second, bool firstEmptyOk,
                 QVector<QPair<QString, QString>>& out, QString& problem)
  {
    if (!r.contains(field)) return true;
    const QJsonArray list = r.value(field).toArray();
    const QString shape = QString("\"%1\" must be a list of at most %2 objects {\"%3\": text, \"%4\": text}.").arg(field).arg(MAX_RULES).arg(first, second);
    if (!r.value(field).isArray() || list.size() > MAX_RULES)
    {
      problem = shape;
      return false;
    }
    for (const QJsonValue& v : list)
    {
      const QJsonObject o = v.toObject();
      if (!v.isObject() || o.size() != 2 || !o.value(first).isString() || !o.value(second).isString())
      {
        problem = shape;
        return false;
      }
      const QString a = o.value(first).toString(), b = o.value(second).toString();
      if ((!firstEmptyOk && a.isEmpty()) || a.size() > 255 || b.size() > 255)
      {
        problem = QString("in \"%1\", \"%2\" must be text of %3 to 255 characters and \"%4\" at most 255.").arg(field, first).arg(firstEmptyOk ? 0 : 1).arg(second);
        return false;
      }
      out.push_back({a, b});
    }
    return true;
  }

  bool readNumber(const QJsonObject& r, const char* field, double low, double high, bool whole, double& out, QString& problem)
  {
    if (!r.contains(field)) return true;
    const double n = r.value(field).toDouble(std::nan(""));
    if (!r.value(field).isDouble() || !std::isfinite(n) || n < low || n > high || (whole && n != std::floor(n)))
    {
      problem = QString("\"%1\" must be a %2 from %3 to %4.").arg(field, whole ? "whole number" : "number").arg(low).arg(high);
      return false;
    }
    out = n;
    return true;
  }

  QString readSettings(const QJsonObject& request, Settings& s)
  {
    // "Ignore" is the button the viewer adds to every dialog in Second Life (crawler 2.0)
    s.close = QStringList{"Close", "Cancel", "Exit", "Quit", "Done", "OK", "X", "Ignore", "Lukk", "Avbryt"};
    s.back = QStringList{"Back", "Main", "Menu", "Return", "Up", "Tilbake", "Meny", "<", "◀", "←"};
    QString problem;
    if (!request.value("entry").isArray() || request.value("entry").toArray().isEmpty() || request.value("entry").toArray().size() > MAX_ENTRY)
      return QString("\"entry\" must be a list of 1 to %1 inputs that open the menu, as in lsl_run's inputs, for example [{\"type\":\"touch\"}].").arg(MAX_ENTRY);
    s.entry = request.value("entry").toArray();
    for (const QJsonValue& v : s.entry)
      if (!v.isObject()) return "each input in \"entry\" must be an object, as in lsl_run's inputs.";
    if (!readPairs(request, "textbox", "prompt", "text", true, s.textBox, problem)) return problem;
    if (!readPairs(request, "same", "text", "as", false, s.same, problem)) return problem;
    if (!readWords(request, "close", s.close, problem) || !readWords(request, "back", s.back, problem) || !readWords(request, "skip", s.skip, problem))
      return problem;
    double runs = s.maxRuns, depth = s.maxDepth;
    if (!readNumber(request, "max_runs", 1, MAX_RUNS, true, runs, problem) || !readNumber(request, "max_depth", 1, MAX_DEPTH, true, depth, problem) ||
        !readNumber(request, "step", 0.1, 60, false, s.step, problem))
      return problem;
    double chain = s.chain;
    if (!readNumber(request, "chain", 1, MAX_CHAIN, true, chain, problem)) return problem;
    if (!readNumber(request, "max_seconds", MIN_TOTAL_SECONDS, MAX_TOTAL_SECONDS_LIMIT, false, s.maxSeconds, problem)) return problem;
    s.chain = int(chain);
    if (request.contains("no_close"))
    {
      s.noClose = request.value("no_close").toString();
      if (s.noClose != "summary" && s.noClose != "each" && s.noClose != "off") return "\"no_close\" must be \"summary\", \"each\" or \"off\".";
    }
    if (request.contains("snapshot"))
    {
      if (!request.value("snapshot").isBool()) return "\"snapshot\" must be true (start the world once, the default) or false (start it for every run).";
      s.snapshot = request.value("snapshot").toBool();
    }
    s.maxRuns = int(runs);
    s.maxDepth = int(depth);
    s.world = request;
    for (const char* key : {"command", "entry", "textbox", "same", "close", "back", "skip", "max_runs", "max_depth", "step", "chain", "no_close", "seconds", "log_limit",
                            "snapshot", "max_seconds"})
      s.world.remove(key);
    if (s.world.contains("inputs") && !s.world.value("inputs").isArray()) return "\"inputs\" must be a list, as in lsl_run.";
    s.baseInputs = s.world.take("inputs").toArray();
    double last = 0.0;
    for (const QJsonValue& v : s.baseInputs)
      last = qMax(last, v.toObject().value("at").toDouble(0.0));
    s.start = last + s.step;
    // an "at" in an entry input is kept as its earliest time, so a big object can finish starting first (OpenCollar
    // stress test, 6 Dec 2026, item 9: the collar needs about 33 simulated seconds before it answers a touch)
    double entryEnd = s.start;
    for (const QJsonValue& v : s.entry)
    {
      const QJsonValue at = v.toObject().value("at");
      if (at.isDouble() && std::isfinite(at.toDouble())) entryEnd = qMax(entryEnd, at.toDouble());
      entryEnd += s.step;
    }
    const int most = Control::MAX_INPUTS - int(s.baseInputs.size()) - int(s.entry.size());
    if (most < 1) return QString("\"inputs\" and \"entry\" together leave no room for presses (at most %1 inputs in a run).").arg(Control::MAX_INPUTS);
    s.maxDepth = qMin(s.maxDepth, most);
    const double end = entryEnd + s.maxDepth * s.step;
    if (end > Control::MAX_SECONDS)
      return QString("the presses would end after %1 simulated seconds (at most %2): use a smaller \"step\" or \"max_depth\".").arg(end, 0, 'f', 0).arg(Control::MAX_SECONDS);
    s.room = qMin(most, int(std::floor((Control::MAX_SECONDS - entryEnd) / s.step + 1e-9)));
    return QString();
  }

  // a button word matches: the whole text, or inside the text when the word is not a short plain word ("x", "ok")
  bool matches(const QString& button, const QStringList& words)
  {
    const QString b = button.trimmed().toLower();
    static const QRegularExpression plain("^[a-z0-9]{1,2}$");
    for (const QString& w : words)
    {
      const QString l = w.toLower();
      if (b == l) return true;
      if (!plain.match(l).hasMatch() && b.contains(l)) return true;
    }
    return false;
  }

  // a padding button: empty, spaces, or only dashes and dots
  bool isBlank(const QString& button)
  {
    static const QRegularExpression blank(QStringLiteral("^[\\s\\-\\.·—–_]*$"));
    return blank.match(button).hasMatch();
  }

  QString dialogKey(const QJsonObject& d, const Settings& s)
  {
    QStringList buttons;
    for (const QJsonValue& b : d.value("buttons").toArray()) buttons << b.toString();
    QString text = d.value("object").toString() + QLatin1Char('\n') + (d.value("text_box").toBool() ? "[text box] " : "") + d.value("message").toString() +
                   QLatin1Char('\n') + buttons.join(QLatin1Char('|'));
    for (const auto& p : s.same) text.replace(p.first, p.second);
    static const QRegularExpression number("-?\\d+(?:[.,]\\d+)?");
    text.replace(number, "#");
    return text;
  }

  QString pathText(const QVector<Step>& path)
  {
    QStringList parts{"(open)"};
    for (const Step& st : path)
      parts << (st.kind == Step::Reopen ? QString("(open)")
                : st.kind == Step::Text ? QString("[typed \"%1\"]").arg(st.text)
                : isBlank(st.text)      ? QString("\"%1\"").arg(st.text)
                                        : st.text);
    return parts.join(" > ");
  }

  QJsonArray pathJson(const QVector<Step>& path)
  {
    QJsonArray list;
    for (const Step& st : path)
    {
      if (st.kind == Step::Reopen)
      {
        list.append(QJsonObject{{"open", true}});
        continue;
      }
      QJsonObject o{{st.kind == Step::Text ? "text" : "button", st.text}};
      if (!st.object.isEmpty()) o["object"] = st.object;
      list.append(o);
    }
    return list;
  }

  QString answerFor(const QJsonObject& textBox, const Settings& s)
  {
    const QString message = textBox.value("message").toString();
    for (const auto& rule : s.textBox)
      if (message.contains(rule.first, Qt::CaseInsensitive)) return rule.second;
    return QString();
  }

  // what one step of a run (or the entry) shows, from its first input until the next step
  struct Window
  {
    QJsonObject rejected;    // its input, when the sandbox refused it
    QJsonArray rejectedAll;  // every refused input in it
    QJsonObject dialog;      // the newest dialog in it, if any
    bool visible = false;    // anything the avatar sees or hears in it
    QJsonArray errors;       // error, limit and unsupported entries in it
    bool limited = false;    // a script was stopped by a limit (an endless loop, too much memory)
    bool broken = false;     // a script error or limit: the world may not be as planned after it
  };

  struct Outcome
  {
    QJsonObject failed;        // the run itself failed (compile errors, a wrong option)
    QVector<Window> windows;   // [0] the entry, then one per step
    QJsonObject answer;        // the whole answer of the run (the snapshot check compares it)
  };

  int inputCount(const QVector<Step>& steps, const Settings& s)
  {
    int n = 0;
    for (const Step& st : steps) n += st.kind == Step::Reopen ? int(s.entry.size()) : 1;
    return n;
  }

  Outcome runSteps(const Settings& s, const QVector<Step>& steps, Rlv::Mode mode, double& usedSeconds, Control::Snapshot* snapshot,
                   double tail = 0.0)
  {
    QJsonObject request = s.world;
    QJsonArray inputs = s.baseInputs;
    QVector<double> starts;   // the time of the first input of the entry and of each step
    double at = s.start;
    starts << at;
    for (const QJsonValue& v : s.entry)
    {
      QJsonObject in = v.toObject();
      if (in.value("at").isDouble() && std::isfinite(in.value("at").toDouble())) at = qMax(at, in.value("at").toDouble());
      if (inputs.size() == s.baseInputs.size()) starts[0] = at;
      in["at"] = at;
      inputs.append(in);
      at += s.step;
    }
    for (const Step& st : steps)
    {
      starts << at;
      if (st.kind == Step::Reopen)
      {
        // the entry again, one step apart; an "at" in it was only its earliest time in the first opening
        for (const QJsonValue& v : s.entry)
        {
          QJsonObject in = v.toObject();
          in["at"] = at;
          inputs.append(in);
          at += s.step;
        }
        continue;
      }
      QJsonObject in{{"type", st.kind == Step::Text ? "textbox" : "dialog"}, {"at", at}, {st.kind == Step::Text ? "text" : "button", st.text}};
      if (!st.object.isEmpty()) in["object"] = st.object;
      if (!st.to.isEmpty()) in["id"] = st.to;
      inputs.append(in);
      at += s.step;
    }
    request["inputs"] = inputs;
    // tail: the run goes on after the last step, so an answer that comes late still falls in its window
    request["seconds"] = qMin(at + tail, double(Control::MAX_SECONDS));
    request["log_limit"] = World::MAX_LOG_LIMIT;
    request["command"] = "lsl_run";
    usedSeconds += at + tail;
    RlvState rlv;
    rlv.setMode(mode);
    const QJsonObject answer = Control::run(request, &rlv, nullptr, snapshot);
    Outcome out;
    out.answer = answer;
    if (!answer.value("ok").toBool())
    {
      out.failed = answer;
      return out;
    }
    out.windows.resize(starts.size());
    static const QSet<QString> quiet = {"input", "event", "listen", "listen_remove", "timer_set", "sleep", "debug", "startup", "script_state",
                                        "linkset_data", "state", "message_linked", "script_start"};
    const QJsonArray log = answer.value("log").toArray();
    for (const QJsonValue& v : log)
    {
      const QJsonObject e = v.toObject();
      const double t = e.value("t").toDouble();
      const QString type = e.value("type").toString();
      if (t + 1e-9 < s.start) continue;
      // the step whose window holds this entry: the last one that started at or before it (the entry before its first input)
      const int w = qMax(0, int(std::upper_bound(starts.begin(), starts.end(), t + 1e-9) - starts.begin()) - 1);
      Window& win = out.windows[w];
      if ((type == "error" || type == "limit" || type == "unsupported") && e.contains("message"))
      {
        win.errors.append(e);
        if (type == "limit") win.limited = true;
        if (type != "unsupported") win.broken = true;
      }
      if (type == "input" && e.contains("error"))
      {
        win.rejectedAll.append(e);
        win.rejected = e;
      }
      // a dialog of the entry may come at its first input; a press shows nothing it did before it
      if (t + 1e-9 < starts.at(w)) continue;
      if (type == "dialog") win.dialog = e;
      if (!quiet.contains(type)) win.visible = true;
    }
    return out;
  }
}

namespace
{
  // a press planned on a node may go ahead when the dialog shown before it is that menu, perhaps in another state
  // (a button more or less, other numbers or names in the text): the same object and avatar, the same first line
  // and the button to press in it (OpenCollar: the main menu gets a Weld button, Access lists other names)
  bool sameMenu(const QJsonObject& shown, const QJsonObject& planned)
  {
    if (shown.isEmpty()) return false;
    if (shown.value("object") != planned.value("object") || shown.value("to") != planned.value("to")) return false;
    if (shown.value("text_box").toBool() != planned.value("text_box").toBool()) return false;
    static const QRegularExpression number("-?\\d+(?:[.,]\\d+)?");
    const QString a = shown.value("message").toString().section(QLatin1Char('\n'), 0, 0).trimmed().replace(number, "#");
    const QString b = planned.value("message").toString().section(QLatin1Char('\n'), 0, 0).trimmed().replace(number, "#");
    return a == b;
  }

  bool fits(const QJsonObject& shown, const QJsonObject& planned, const QString& plannedKey, const QString& shownKey, const Step& press)
  {
    if (shown.isEmpty()) return false;
    if (shownKey == plannedKey) return true;
    if (!sameMenu(shown, planned)) return false;
    if (press.kind == Step::Text) return true;
    return shown.value("buttons").toArray().contains(press.text);
  }
}

QJsonObject crawl(const QJsonObject& request, Rlv::Mode mode)
{
  Settings s;
  const QString problem = readSettings(request, s);
  if (!problem.isEmpty()) return fail(problem);

  QJsonArray findings;
  QSet<QString> seenFindings;
  int errors = 0, warnings = 0;
  auto add = [&](const char* severity, const QString& code, const QString& message, const QVector<Step>& path, const QVector<Step>& runPath) {
    const QString id = code + QLatin1Char('\n') + message;
    if (seenFindings.contains(id)) return;
    seenFindings.insert(id);
    if (QLatin1String(severity) == QLatin1String("error")) ++errors;
    else ++warnings;
    if (findings.size() >= MAX_FINDINGS) return;
    QJsonObject f{{"severity", severity}, {"code", code}, {"message", message}, {"path", pathJson(path)}, {"where", pathText(path)}};
    // the inputs of the run that found it, when they are not the short way (crawler 2.0: several presses in one run)
    if (runPath.size() != path.size()) f["run_path"] = pathJson(runPath);
    findings.append(f);
  };
  QSet<QString> seenErrors;
  auto addErrors = [&](const Window& w, const QVector<Step>& path, const QVector<Step>& runPath) {
    for (const QJsonValue& v : w.errors)
    {
      const QJsonObject e = v.toObject();
      const QString kind = e.value("type").toString();
      const QString where = e.contains("object") ? QString(" (object %1%2)").arg(e.value("object").toString(),
                                                     e.contains("script") ? ", script " + e.value("script").toString() : QString())
                                                 : QString();
      const QString message = QString("line %1: %2%3").arg(e.value("line").toInt()).arg(e.value("message").toString(), where);
      if (seenErrors.contains(kind + message)) continue;
      seenErrors.insert(kind + message);
      add(kind == "unsupported" ? "warning" : "error", "runtime-" + kind, message, path, runPath);
    }
  };

  int runs = 0, limitRuns = 0, silentChecks = 0;
  double usedSeconds = 0.0;
  QElapsedTimer clock;
  clock.start();
  // the real-time limit grows with max_runs (OpenCollar stress test, 6 Dec 2026, item 7: 20 seconds stopped a crawl of a
  // big object after about 225 runs, whatever --max-runs said): 20 seconds, or 150 ms per allowed run, at most 15 minutes
  const qint64 wallLimit = qBound(qint64(MAX_MILLISECONDS), qint64(s.maxRuns) * 150, qint64(MAX_WALL_MILLISECONDS));
  bool complete = true;
  QString limitNote;
  std::vector<Node> nodes;
  QHash<QString, int> byKey;
  int noCloseCount = 0, noCloseFirst = -1;
  QSet<int> freshOnly;   // nodes whose way in the middle of a run failed once
  bool depthCut = false;  // a dialog deeper than max_depth was left out

  // a dialog seen for the first time becomes a node; the checks of one dialog run once
  auto addNode = [&](const QJsonObject& d, const QString& key, int parent, const Step& via, const QVector<Step>& runPath) {
    Node n;
    n.dialog = d;
    n.key = key;
    n.parent = parent;
    n.via = via;
    if (parent >= 0)
    {
      n.path = nodes[size_t(parent)].path;
      n.path.push_back(via);
      n.depth = nodes[size_t(parent)].depth + 1;
    }
    n.runPath = runPath;
    n.textBox = d.value("text_box").toBool();
    if (n.textBox) n.buttons << answerFor(d, s);
    else
      for (const QJsonValue& b : d.value("buttons").toArray())
        if (!n.buttons.contains(b.toString())) n.buttons << b.toString();
    const int index = int(nodes.size());
    byKey.insert(key, index);
    nodes.push_back(n);
    if (n.textBox) return;
    QStringList buttons;
    for (const QJsonValue& b : d.value("buttons").toArray()) buttons << b.toString();
    const QString shown = QString("\"%1\" [%2]").arg(World::clip(d.value("message").toString()).left(80), buttons.join(", "));
    if (!std::any_of(buttons.begin(), buttons.end(), [&](const QString& b) { return matches(b, s.close); }))
    {
      ++noCloseCount;
      if (noCloseFirst < 0) noCloseFirst = index;
      if (s.noClose == "each") add("warning", "dialog-no-close", "The dialog " + shown + " has no button that closes it (such as Close or Cancel).", n.path, n.path);
    }
    if (n.depth > 0 && !std::any_of(buttons.begin(), buttons.end(), [&](const QString& b) { return matches(b, s.back); }))
      add("warning", "dialog-no-back", "The dialog " + shown + " is below the first menu but has no button back (such as Back).", n.path, n.path);
  };

  // WP-08 task 39: the world starts once, up to just before the entry, and every run starts from a copy of it. The first
  // runs also start fresh and must give the same answer, else every run starts fresh (a part of the state the copy misses
  // would show there). The simulated seconds still count the start, so the limits and the result stay the same.
  std::unique_ptr<Control::Snapshot> snapshot;
  QJsonObject snapshotInfo{{"used", false}};
  int snapshotChecks = SNAPSHOT_CHECK_RUNS;
  if (!s.snapshot) snapshotInfo["reason"] = "turned off (\"snapshot\": false)";
  else
  {
    // just before the first entry input (its "at" is its earliest time: a big object finishes starting first)
    double entryAt = s.start;
    const QJsonValue firstAt = s.entry.first().toObject().value("at");
    if (firstAt.isDouble() && std::isfinite(firstAt.toDouble())) entryAt = qMax(entryAt, firstAt.toDouble());
    const double until = entryAt - s.step / 2.0;
    snapshot.reset(new Control::Snapshot(until));
    QJsonObject take = s.world;
    take["inputs"] = s.baseInputs;
    take["seconds"] = until;
    take["log_limit"] = World::MAX_LOG_LIMIT;
    take["command"] = "lsl_run";
    RlvState rlv;
    rlv.setMode(mode);
    const QJsonObject taken = Control::run(take, &rlv, nullptr, snapshot.get());
    if (!snapshot->ready())
    {
      snapshotInfo["reason"] = !snapshot->problem().isEmpty() ? snapshot->problem() : taken.value("error").toString();
      snapshot.reset();
    }
    else
      snapshotInfo["until"] = until;
  }
  // a run of the crawl: from the snapshot once it is checked; while it is checked, both ways
  auto runOne = [&](const QVector<Step>& steps) -> Outcome {
    if (!snapshot) return runSteps(s, steps, mode, usedSeconds, nullptr);
    if (snapshotChecks <= 0) return runSteps(s, steps, mode, usedSeconds, snapshot.get());
    const Outcome fresh = runSteps(s, steps, mode, usedSeconds, nullptr);
    double ignored = 0.0;
    const Outcome copied = runSteps(s, steps, mode, ignored, snapshot.get());
    if (fresh.answer != copied.answer)
    {
      QString where = "the answers differ";
      const QJsonArray a = fresh.answer.value("log").toArray(), b = copied.answer.value("log").toArray();
      for (int i = 0; i < qMax(a.size(), b.size()); ++i)
        if (i >= a.size() || i >= b.size() || a[i] != b[i])
        {
          where = QString("the logs differ from entry %1 (t=%2)").arg(i + 1).arg((i < a.size() ? a[i] : b[i]).toObject().value("t").toDouble());
          break;
        }
      snapshotInfo["reason"] = "a run from the snapshot was not the same as a fresh run (" + where + ")";
      snapshotInfo.remove("until");
      snapshot.reset();
    }
    else if (--snapshotChecks == 0)
    {
      snapshotInfo["used"] = true;
      snapshotInfo["checked_runs"] = SNAPSHOT_CHECK_RUNS;
    }
    return fresh;
  };

  // the entry: it must open a dialog
  ++runs;
  const Outcome first = runOne({});
  if (!first.failed.isEmpty())
  {
    QJsonObject out = first.failed;
    out["error"] = "lsl_crawl: the world did not run: " + first.failed.value("error").toString();
    return out;
  }
  addErrors(first.windows[0], {}, {});
  for (const QJsonValue& v : first.windows[0].rejectedAll)
    add("error", "input-rejected", QString("The entry %1 input at t=%2 was rejected: %3").arg(v.toObject().value("input").toString()).arg(v.toObject().value("t").toDouble()).arg(v.toObject().value("error").toString()), {}, {});
  if (first.windows[0].dialog.isEmpty())
    add("error", "no-dialog", "The entry inputs opened no dialog (llDialog or llTextBox), so there is no menu to press.", {}, {});
  else
    addNode(first.windows[0].dialog, dialogKey(first.windows[0].dialog, s), -1, Step{}, {});

  // the next button of a node still to press, or -1
  auto skipped = [&](const QString& button) {
    for (const QString& w : s.skip)
      if (button.trimmed().compare(w, Qt::CaseInsensitive) == 0) return true;
    return false;
  };
  auto nextButton = [&](const Node& n) {
    for (int i = 0; i < n.buttons.size(); ++i)
      if (!n.planned.contains(n.buttons.at(i)) && !skipped(n.buttons.at(i))) return i;
    return -1;
  };
  // the way from the first menu to a node, as presses
  auto wayTo = [&](int target) {
    QVector<Step> way;
    for (int i = target; i >= 0 && nodes[size_t(i)].parent >= 0; i = nodes[size_t(i)].parent) way.prepend(nodes[size_t(i)].via);
    return way;
  };
  auto wayNodes = [&](int target) {   // the node each press of wayTo is pressed on
    QVector<int> list;
    for (int i = target; i >= 0 && nodes[size_t(i)].parent >= 0; i = nodes[size_t(i)].parent) list.prepend(nodes[size_t(i)].parent);
    return list;
  };
  auto prefixOf = [&](const Node& n) { return n.useRunPath ? n.runPath : n.path; };
  // the first node (in the order found, so the shallow ones first) with a button left that a run has room for
  auto pickStart = [&](bool& noRoom) {
    noRoom = false;
    for (size_t i = 0; i < nodes.size(); ++i)
    {
      if (nextButton(nodes[i]) < 0) continue;
      if (inputCount(prefixOf(nodes[i]), s) + 1 > s.room)
      {
        noRoom = true;
        continue;
      }
      return int(i);
    }
    return -1;
  };

  while (complete)
  {
    bool noRoom = false;
    const int start = pickStart(noRoom);
    if (start < 0)
    {
      if (noRoom)
      {
        complete = false;
        limitNote = QString("the limit of %1 inputs in one run").arg(Control::MAX_INPUTS);
      }
      break;
    }
    if (runs >= s.maxRuns || usedSeconds >= s.maxSeconds || limitRuns >= MAX_LIMIT_RUNS || clock.elapsed() >= wallLimit)
    {
      complete = false;
      if (runs >= s.maxRuns) limitNote = QString("the limit of %1 runs (max_runs)").arg(s.maxRuns);
      else if (usedSeconds >= s.maxSeconds) limitNote = QString("the limit of %1 simulated seconds for all runs together (\"max_seconds\")").arg(s.maxSeconds, 0, 'f', 0);
      else if (limitRuns >= MAX_LIMIT_RUNS) limitNote = QString("%1 runs that a limit stopped (an endless loop or too much memory)").arg(MAX_LIMIT_RUNS);
      else limitNote = QString("the time limit of %1 seconds").arg(wallLimit / 1000);
      break;
    }

    // plan the run: the way to the start node, then its buttons one by one; after each new press the menu is opened
    // again (the entry inputs) and the way to the next node with a button left is pressed, so one run presses many
    // buttons, whether a button shows the same menu, another menu or closes it (crawler 2.0)
    const QVector<Step> prefix = prefixOf(nodes[size_t(start)]);
    QVector<Step> steps = prefix;
    QVector<int> on(prefix.size(), -1);   // the node a planned press is pressed on (-1: no check)
    QVector<bool> fresh(prefix.size(), false);   // a new press, not a way there
    QVector<int> goal(prefix.size(), start);     // the node a step leads towards
    int used = inputCount(prefix, s), news = 0, cur = start;
    const int chain = nodes[size_t(start)].chain > 0 ? nodes[size_t(start)].chain : s.chain;
    while (cur >= 0 && news < chain)
    {
      Node& n = nodes[size_t(cur)];
      const int b = nextButton(n);
      if (b < 0) break;
      if (used + 1 > s.room) break;
      Step st;
      st.kind = n.textBox ? Step::Text : Step::Button;
      st.object = n.dialog.value("object").toString();
      st.to = n.dialog.value("to").toString();
      st.text = n.buttons.at(b);
      n.planned.insert(st.text);
      steps << st;
      on << cur;
      fresh << true;
      goal << cur;
      ++used;
      ++news;
      if (news >= chain) break;
      // a menu whose buttons mostly show it again (switches, + and -) is pressed on directly, without opening it again
      if (!n.textBox && nextButton(n) >= 0 && (n.reshown + n.moved == 0 ? n.depth > 0 : n.reshown >= n.moved) && !freshOnly.contains(cur))
        continue;
      // the next node with a button left: this one, or the first found; not one whose way failed in a run before
      // (a press on the way changed the world, such as OpenCollar's Lock button; it is reached from a fresh start)
      int next = nextButton(n) >= 0 && !freshOnly.contains(cur) ? cur : -1;
      for (size_t i = 0; next < 0 && i < nodes.size(); ++i)
        if (nextButton(nodes[i]) >= 0 && !freshOnly.contains(int(i))) next = int(i);
      if (next < 0) break;
      const QVector<Step> way = wayTo(next);
      const QVector<int> wayOn = wayNodes(next);
      if (used + int(s.entry.size()) + int(way.size()) + 1 > s.room) break;
      steps << Step{Step::Reopen, QString(), QString(), QString()};
      on << -1;
      fresh << false;
      goal << next;
      for (int i = 0; i < way.size(); ++i)
      {
        steps << way.at(i);
        on << wayOn.at(i);
        fresh << false;
        goal << next;
      }
      used += int(s.entry.size()) + int(way.size());
      cur = next;
    }

    ++runs;
    const Outcome o = runOne(steps);
    if (o.failed.isEmpty())
      for (const Window& w : o.windows)
        if (w.limited)
        {
          ++limitRuns;
          break;
        }
    if (!o.failed.isEmpty())
    {
      // nothing of this run counts; its first new press is taken as done so the crawl moves on
      QVector<Step> path = nodes[size_t(start)].path;
      for (int k = int(prefix.size()); k < steps.size(); ++k)
        if (fresh.at(k))
        {
          path.push_back(steps.at(k));
          nodes[size_t(start)].pressed.insert(steps.at(k).text);
          break;
        }
      add("error", "run", o.failed.value("error").toString(), path, steps);
      for (Node& n : nodes) n.planned = n.pressed;
      continue;
    }

    // the way there must reach the start node (window of the last prefix step, or of the entry)
    const QJsonObject atStart = o.windows[prefix.size()].dialog;
    if (!prefix.isEmpty()) addErrors(o.windows[prefix.size()], prefix, prefix);
    if ((atStart.isEmpty() ? QString() : dialogKey(atStart, s)) != nodes[size_t(start)].key)
    {
      if (!nodes[size_t(start)].useRunPath && nodes[size_t(start)].runPath.size() != nodes[size_t(start)].path.size())
      {
        // the short way showed another dialog: the next run takes the inputs of the run that found it
        nodes[size_t(start)].useRunPath = true;
        for (Node& n : nodes) n.planned = n.pressed;
        continue;
      }
    }

    // read the run step by step; it stops counting at the first step that does not find the dialog it was planned on
    QVector<Step> runPath = prefix;
    int done = 0;   // new presses read before the run stopped counting
    for (int k = int(prefix.size()); k < steps.size(); ++k)
    {
      const Step& st = steps.at(k);
      const Window& w = o.windows[k + 1];
      const QJsonObject before = o.windows[k].dialog;
      if (on.at(k) >= 0 && k > int(prefix.size()))
      {
        // the step before must have shown the dialog this press is for
        const Node& want = nodes[size_t(on.at(k))];
        if (!fits(before, want.dialog, want.key, before.isEmpty() ? QString() : dialogKey(before, s), st))
        {
          freshOnly.insert(goal.at(k));
          break;
        }
      }
      runPath.push_back(st);
      if (st.kind == Step::Reopen)
      {
        addErrors(w, nodes[0].path, runPath);
        if (!w.rejected.isEmpty() || w.broken) break;
        continue;
      }
      const int at = on.at(k);
      QVector<Step> path = nodes[size_t(at)].path;
      path.push_back(st);
      if (!fresh.at(k))
      {
        // a press on the way to a node: only its errors count
        addErrors(w, path, runPath);
        if (!w.rejected.isEmpty() || w.broken) break;
        continue;
      }
      nodes[size_t(at)].pressed.insert(st.text);
      ++done;
      addErrors(w, path, runPath);
      const QString label = st.kind == Step::Text ? QString("The text box answer \"%1\"").arg(st.text) : QString("The button \"%1\"").arg(st.text);
      if (!w.rejected.isEmpty())
      {
        add("error", "input-rejected", label + " was rejected: " + w.rejected.value("error").toString(), path, runPath);
        break;
      }
      const bool blank = st.kind == Step::Button && isBlank(st.text);
      const QString key = w.dialog.isEmpty() ? QString() : dialogKey(w.dialog, s);
      if (key == nodes[size_t(at)].key || sameMenu(w.dialog, nodes[size_t(at)].dialog)) ++nodes[size_t(at)].reshown;
      else ++nodes[size_t(at)].moved;
      if (blank)
      {
        if (key != nodes[size_t(at)].key)
          add("warning", "blank-slot", QString("The blank button \"%1\" %2 instead of showing the same dialog again.")
                                         .arg(st.text, w.dialog.isEmpty() ? "closes the menu" : "shows another dialog"), path, runPath);
      }
      else
      {
        if (!w.visible && !(st.kind == Step::Button && matches(st.text, s.close)))
        {
          // OpenCollar test round 3 (19 Dec 2026): many menus come back a few seconds later, from a timer (OpenCollar's
          // TIMEOUT_REGISTER of 2 to 5 seconds), after the next press of the run; the same presses again with time to
          // answer after the last one decide it (at most MAX_SILENT_CHECKS runs in one crawl)
          bool late = false;
          const bool checked = silentChecks < MAX_SILENT_CHECKS;
          if (checked)
          {
            ++silentChecks;
            const Outcome again = runSteps(s, runPath, mode, usedSeconds, snapshot && snapshotChecks <= 0 ? snapshot.get() : nullptr, SILENT_WAIT);
            late = again.failed.isEmpty() && !again.windows.isEmpty() && again.windows.last().visible;
          }
          if (!late)
            add("warning", "button-silent", label + " gives no answer: nothing is said or shown after it is pressed.", path, runPath);
        }
        if (!key.isEmpty() && !byKey.contains(key))
        {
          if (nodes[size_t(at)].depth + 1 > s.maxDepth)
            depthCut = true;   // the crawl goes on with the other menus
          else
            addNode(w.dialog, key, at, st, runPath);
        }
      }
      // after a script error the world may not be as planned: the rest waits for a later run
      if (w.broken) break;
    }
    // a run that went wrong early wastes the simulated time of the presses after it, so the next run from here plans
    // about twice as many as were read; a run read to the end may plan twice as many again
    Node& began = nodes[size_t(start)];
    began.chain = done >= news ? qMin(s.chain, qMax(1, chain) * 2) : qBound(qMin(4, s.chain), done * 2 + 2, s.chain);
    // what was planned but not reached is pressed in a later run
    for (Node& n : nodes) n.planned = n.pressed;
  }
  if (complete && depthCut)
  {
    complete = false;
    limitNote = QString("the depth limit of %1 presses (max_depth)").arg(s.maxDepth);
  }
  if (!complete)
    add("warning", "crawl-incomplete", "The crawl stopped at " + limitNote + "; some buttons were not pressed.", {}, {});
  if (s.noClose == "summary" && noCloseCount > 0)
  {
    const Node& n = nodes[size_t(noCloseFirst)];
    QStringList buttons;
    for (const QJsonValue& b : n.dialog.value("buttons").toArray()) buttons << b.toString();
    const QString shown = QString("\"%1\" [%2]").arg(World::clip(n.dialog.value("message").toString()).left(80), buttons.join(", "));
    add("warning", "dialog-no-close",
        (noCloseCount == 1 ? QString("The dialog %1 has no button of its own that closes it").arg(shown)
                           : QString("%1 dialogs, such as %2, have no button of their own that closes them").arg(noCloseCount).arg(shown)) +
            " (such as Close or Cancel). The viewer's Ignore button still closes every dialog in Second Life.",
        n.path, n.path);
  }

  if (snapshot && snapshotChecks > 0)
  {
    snapshotInfo["reason"] = "the crawl ended before the snapshot was checked";
    snapshotInfo.remove("until");
  }

  // the dialogs, each with the buttons pressed and not pressed (crawler 2.0 coverage report)
  QJsonArray dialogs;
  int total = 0, pressed = 0, full = 0, skippedCount = 0;
  for (const Node& n : nodes)
  {
    QJsonObject o{{"message", n.dialog.value("message")}, {"buttons", n.dialog.value("buttons")}, {"path", pathJson(n.path)}, {"where", pathText(n.path)}, {"depth", n.depth}};
    if (n.dialog.contains("object")) o["object"] = n.dialog.value("object");
    QJsonArray yes, no, skip;
    for (const QString& b : n.buttons) (n.pressed.contains(b) ? yes : (skipped(b) ? skip : no)).append(b);
    if (n.textBox)
    {
      o["text_box"] = true;
      o["answered"] = !yes.isEmpty();
    }
    else
    {
      o["pressed"] = yes;
      o["not_pressed"] = no;
      if (!skip.isEmpty()) o["skipped"] = skip;   // "skip" in the test: left out on purpose, not counted
    }
    skippedCount += int(skip.size());
    total += int(n.buttons.size() - skip.size());
    pressed += int(yes.size());
    if (no.isEmpty()) ++full;
    dialogs.append(o);
  }
  QJsonObject buttonCount{{"total", total}, {"pressed", pressed}, {"not_pressed", total - pressed},
                          {"percent", total == 0 ? 0 : int(std::floor(100.0 * pressed / total))}};
  if (skippedCount > 0) buttonCount["skipped"] = skippedCount;
  const QJsonObject coverage{{"buttons", buttonCount}, {"dialogs", QJsonObject{{"found", int(nodes.size())}, {"every_button_pressed", full}}}};

  return QJsonObject{{"ok", true},
                     {"level", "simulated"},
                     {"simulation", "Simulation: a sandbox with a simulated clock, not Second Life. Test the final script in Second Life too."},
                     {"runs", runs},
                     {"complete", complete},
                     {"snapshot", snapshotInfo},
                     {"dialogs", dialogs},
                     {"coverage", coverage},
                     {"findings", findings},
                     {"errors", errors},
                     {"warnings", warnings},
                     {"passed", errors == 0}};
}
}
}
