// The menu crawler of Script Lab (WP-29). See crawl.h.
// Licensed under the GNU General Public License version 2 or later.
#include "scriptlab/lsl/crawl.h"

#include <QElapsedTimer>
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

  // one press: a dialog button, or the text typed into a text box
  struct Step
  {
    bool textBox = false;
    QString object;   // the object that showed it ("" in a world of one script)
    QString to;       // the avatar the dialog was shown to
    QString text;     // the button, or the typed text
  };

  struct Node
  {
    QVector<Step> path;
    QJsonObject dialog;   // its dialog log entry
    QString key;          // the dialog with numbers and "same" patterns left out
    int depth = 0;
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
    s.close = QStringList{"Close", "Cancel", "Exit", "Quit", "Done", "OK", "X", "Lukk", "Avbryt"};
    s.back = QStringList{"Back", "Main", "Menu", "Return", "Up", "Tilbake", "Meny", "<", "◀", "←"};
    QString problem;
    if (!request.value("entry").isArray() || request.value("entry").toArray().isEmpty() || request.value("entry").toArray().size() > MAX_ENTRY)
      return QString("\"entry\" must be a list of 1 to %1 inputs that open the menu, as in lsl_run's inputs, for example [{\"type\":\"touch\"}].").arg(MAX_ENTRY);
    s.entry = request.value("entry").toArray();
    for (const QJsonValue& v : s.entry)
      if (!v.isObject()) return "each input in \"entry\" must be an object, as in lsl_run's inputs.";
    if (!readPairs(request, "textbox", "prompt", "text", true, s.textBox, problem)) return problem;
    if (!readPairs(request, "same", "text", "as", false, s.same, problem)) return problem;
    if (!readWords(request, "close", s.close, problem) || !readWords(request, "back", s.back, problem)) return problem;
    double runs = s.maxRuns, depth = s.maxDepth;
    if (!readNumber(request, "max_runs", 1, MAX_RUNS, true, runs, problem) || !readNumber(request, "max_depth", 1, MAX_DEPTH, true, depth, problem) ||
        !readNumber(request, "step", 0.1, 60, false, s.step, problem))
      return problem;
    s.maxRuns = int(runs);
    s.maxDepth = int(depth);
    s.world = request;
    for (const char* key : {"command", "entry", "textbox", "same", "close", "back", "max_runs", "max_depth", "step", "seconds", "log_limit"})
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
      parts << (st.textBox ? QString("[typed \"%1\"]").arg(st.text) : isBlank(st.text) ? QString("\"%1\"").arg(st.text) : st.text);
    return parts.join(" > ");
  }

  QJsonArray pathJson(const QVector<Step>& path)
  {
    QJsonArray list;
    for (const Step& st : path)
    {
      QJsonObject o{{st.textBox ? "text" : "button", st.text}};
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

  // what one run shows after its last press
  struct Outcome
  {
    QJsonObject failed;    // the run itself failed (compile errors, a wrong option)
    QJsonObject rejected;  // the input of the last press, when the sandbox refused it
    QJsonArray rejectedAll;  // every refused input after the start of the entry
    QJsonObject dialog;    // the newest dialog after the last press, if any
    bool visible = false;  // anything the avatar sees or hears after the last press
    QJsonArray errors;     // error, limit and unsupported entries after the start of the entry
    bool limited = false;  // a script was stopped by a limit (an endless loop, too much memory)
  };

  Outcome runPath(const Settings& s, const QVector<Step>& path, Rlv::Mode mode, double& usedSeconds)
  {
    QJsonObject request = s.world;
    QJsonArray inputs = s.baseInputs;
    double at = s.start;
    for (const QJsonValue& v : s.entry)
    {
      QJsonObject in = v.toObject();
      if (in.value("at").isDouble() && std::isfinite(in.value("at").toDouble())) at = qMax(at, in.value("at").toDouble());
      in["at"] = at;
      inputs.append(in);
      at += s.step;
    }
    for (const Step& st : path)
    {
      QJsonObject in{{"type", st.textBox ? "textbox" : "dialog"}, {"at", at}, {st.textBox ? "text" : "button", st.text}};
      if (!st.object.isEmpty()) in["object"] = st.object;
      if (!st.to.isEmpty()) in["id"] = st.to;
      inputs.append(in);
      at += s.step;
    }
    const double lastAt = at - s.step;
    request["inputs"] = inputs;
    request["seconds"] = at;
    request["log_limit"] = World::MAX_LOG_LIMIT;
    request["command"] = "lsl_run";
    usedSeconds += at;
    RlvState rlv;
    rlv.setMode(mode);
    const QJsonObject answer = Control::run(request, &rlv, nullptr);
    Outcome out;
    if (!answer.value("ok").toBool())
    {
      out.failed = answer;
      return out;
    }
    static const QSet<QString> quiet = {"input", "event", "listen", "listen_remove", "timer_set", "sleep", "debug", "startup", "script_state",
                                        "linkset_data", "state", "message_linked", "script_start"};
    const QJsonArray log = answer.value("log").toArray();
    for (const QJsonValue& v : log)
    {
      const QJsonObject e = v.toObject();
      const double t = e.value("t").toDouble();
      const QString type = e.value("type").toString();
      if (t + 1e-9 < s.start) continue;
      if ((type == "error" || type == "limit" || type == "unsupported") && e.contains("message"))
      {
        QJsonObject err = e;
        err["after_last_press"] = t + 1e-9 >= lastAt;
        out.errors.append(err);
        if (type == "limit") out.limited = true;
      }
      if (type == "input" && e.contains("error"))
      {
        out.rejectedAll.append(e);
        if (t + 1e-9 >= lastAt) out.rejected = e;
      }
      if (t + 1e-9 < lastAt) continue;
      if (type == "dialog") out.dialog = e;
      if (!quiet.contains(type)) out.visible = true;
    }
    return out;
  }
}

QJsonObject crawl(const QJsonObject& request, Rlv::Mode mode)
{
  Settings s;
  const QString problem = readSettings(request, s);
  if (!problem.isEmpty()) return fail(problem);

  QJsonArray dialogs, findings;
  QSet<QString> seenFindings;
  int errors = 0, warnings = 0;
  auto add = [&](const char* severity, const QString& code, const QString& message, const QVector<Step>& path) {
    const QString id = code + QLatin1Char('\n') + message;
    if (seenFindings.contains(id)) return;
    seenFindings.insert(id);
    if (QLatin1String(severity) == QLatin1String("error")) ++errors;
    else ++warnings;
    if (findings.size() >= MAX_FINDINGS) return;
    findings.append(QJsonObject{{"severity", severity}, {"code", code}, {"message", message}, {"path", pathJson(path)}, {"where", pathText(path)}});
  };
  QSet<QString> seenErrors;
  auto addErrors = [&](const Outcome& o, const QVector<Step>& path) {
    for (const QJsonValue& v : o.errors)
    {
      const QJsonObject e = v.toObject();
      const QString kind = e.value("type").toString();
      const QString where = e.contains("object") ? QString(" (object %1%2)").arg(e.value("object").toString(),
                                                     e.contains("script") ? ", script " + e.value("script").toString() : QString())
                                                 : QString();
      const QString message = QString("line %1: %2%3").arg(e.value("line").toInt()).arg(e.value("message").toString(), where);
      if (seenErrors.contains(kind + message)) continue;
      seenErrors.insert(kind + message);
      add(kind == "unsupported" ? "warning" : "error", "runtime-" + kind, message, path);
    }
  };

  int runs = 0, limitRuns = 0;
  double usedSeconds = 0.0;
  QElapsedTimer clock;
  clock.start();
  // the real-time limit grows with max_runs (OpenCollar stress test, 6 Dec 2026, item 7: 20 seconds stopped a crawl of a
  // big object after about 225 runs, whatever --max-runs said): 20 seconds, or 150 ms per allowed run, at most 15 minutes
  const qint64 wallLimit = qBound(qint64(MAX_MILLISECONDS), qint64(s.maxRuns) * 150, qint64(MAX_WALL_MILLISECONDS));
  bool complete = true;
  QString limitNote;
  QSet<QString> visited;
  std::deque<Node> queue;
  auto addDialog = [&](const QJsonObject& d, const QVector<Step>& path, int depth) {
    QJsonObject o{{"message", d.value("message")}, {"buttons", d.value("buttons")}, {"path", pathJson(path)}, {"where", pathText(path)}, {"depth", depth}};
    if (d.contains("object")) o["object"] = d.value("object");
    if (d.value("text_box").toBool()) o["text_box"] = true;
    dialogs.append(o);
    if (d.value("text_box").toBool()) return;
    QStringList buttons;
    for (const QJsonValue& b : d.value("buttons").toArray()) buttons << b.toString();
    const QString shown = QString("\"%1\" [%2]").arg(World::clip(d.value("message").toString()).left(80), buttons.join(", "));
    if (!std::any_of(buttons.begin(), buttons.end(), [&](const QString& b) { return matches(b, s.close); }))
      add("warning", "dialog-no-close", "The dialog " + shown + " has no button that closes it (such as Close or Cancel).", path);
    if (depth > 0 && !std::any_of(buttons.begin(), buttons.end(), [&](const QString& b) { return matches(b, s.back); }))
      add("warning", "dialog-no-back", "The dialog " + shown + " is below the first menu but has no button back (such as Back).", path);
  };

  // the entry: it must open a dialog
  ++runs;
  const Outcome first = runPath(s, {}, mode, usedSeconds);
  if (!first.failed.isEmpty())
  {
    QJsonObject out = first.failed;
    out["error"] = "lsl_crawl: the world did not run: " + first.failed.value("error").toString();
    return out;
  }
  addErrors(first, {});
  for (const QJsonValue& v : first.rejectedAll)
    add("error", "input-rejected", QString("The entry %1 input at t=%2 was rejected: %3").arg(v.toObject().value("input").toString()).arg(v.toObject().value("t").toDouble()).arg(v.toObject().value("error").toString()), {});
  if (first.dialog.isEmpty())
    add("error", "no-dialog", "The entry inputs opened no dialog (llDialog or llTextBox), so there is no menu to press.", {});
  else
  {
    Node root{{}, first.dialog, dialogKey(first.dialog, s), 0};
    visited.insert(root.key);
    addDialog(first.dialog, {}, 0);
    queue.push_back(root);
  }

  while (!queue.empty() && complete)
  {
    const Node node = queue.front();
    queue.pop_front();
    // the presses of this dialog: every button once, or the answer of a text box
    QVector<Step> actions;
    const QString object = node.dialog.value("object").toString(), to = node.dialog.value("to").toString();
    if (node.dialog.value("text_box").toBool())
      actions.push_back({true, object, to, answerFor(node.dialog, s)});
    else
    {
      QSet<QString> pressed;
      for (const QJsonValue& b : node.dialog.value("buttons").toArray())
      {
        if (pressed.contains(b.toString())) continue;
        pressed.insert(b.toString());
        actions.push_back({false, object, to, b.toString()});
      }
    }
    for (const Step& action : actions)
    {
      if (runs >= s.maxRuns || usedSeconds >= MAX_TOTAL_SECONDS || limitRuns >= MAX_LIMIT_RUNS || clock.elapsed() >= wallLimit)
      {
        complete = false;
        if (runs >= s.maxRuns) limitNote = QString("the limit of %1 runs (max_runs)").arg(s.maxRuns);
        else if (usedSeconds >= MAX_TOTAL_SECONDS) limitNote = QString("the limit of %1 simulated seconds for all runs together").arg(MAX_TOTAL_SECONDS, 0, 'f', 0);
        else if (limitRuns >= MAX_LIMIT_RUNS) limitNote = QString("%1 runs that a limit stopped (an endless loop or too much memory)").arg(MAX_LIMIT_RUNS);
        else limitNote = QString("the time limit of %1 seconds").arg(wallLimit / 1000);
        break;
      }
      QVector<Step> path = node.path;
      path.push_back(action);
      ++runs;
      const Outcome o = runPath(s, path, mode, usedSeconds);
      if (o.limited) ++limitRuns;
      if (!o.failed.isEmpty())
      {
        add("error", "run", o.failed.value("error").toString(), path);
        continue;
      }
      addErrors(o, path);
      const QString label = action.textBox ? QString("The text box answer \"%1\"").arg(action.text) : QString("The button \"%1\"").arg(action.text);
      if (!o.rejected.isEmpty())
      {
        add("error", "input-rejected", label + " was rejected: " + o.rejected.value("error").toString(), path);
        continue;
      }
      const bool blank = !action.textBox && isBlank(action.text);
      const QString key = o.dialog.isEmpty() ? QString() : dialogKey(o.dialog, s);
      if (blank)
      {
        if (key != node.key)
          add("warning", "blank-slot", QString("The blank button \"%1\" %2 instead of showing the same dialog again.")
                                         .arg(action.text, o.dialog.isEmpty() ? "closes the menu" : "shows another dialog"), path);
        continue;
      }
      if (!o.visible && !(!action.textBox && matches(action.text, s.close)))
        add("warning", "button-silent", label + " gives no answer: nothing is said or shown after it is pressed.", path);
      if (key.isEmpty() || visited.contains(key)) continue;
      if (node.depth + 1 > s.maxDepth)
      {
        complete = false;
        limitNote = QString("the depth limit of %1 presses (max_depth)").arg(s.maxDepth);
        continue;
      }
      visited.insert(key);
      addDialog(o.dialog, path, node.depth + 1);
      queue.push_back({path, o.dialog, key, node.depth + 1});
    }
  }
  if (!complete)
    add("warning", "crawl-incomplete", "The crawl stopped at " + limitNote + "; some buttons were not pressed.", {});

  return QJsonObject{{"ok", true},
                     {"level", "simulated"},
                     {"simulation", "Simulation: a sandbox with a simulated clock, not Second Life. Test the final script in Second Life too."},
                     {"runs", runs},
                     {"complete", complete},
                     {"dialogs", dialogs},
                     {"findings", findings},
                     {"errors", errors},
                     {"warnings", warnings},
                     {"passed", errors == 0}};
}
}
}
