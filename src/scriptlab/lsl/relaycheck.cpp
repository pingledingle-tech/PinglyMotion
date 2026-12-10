/*
 * PinglyMotion Script Lab - LSL interpreter: protocol test of an RLV relay script, and the stranger test (relaycheck.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "relaycheck.h"

#include <cmath>

#include <QJsonArray>
#include <QSet>
#include <QStringList>

#include "control.h"
#include "sandbox.h"
#include "scriptlab/rlvstate.h"

namespace lsl
{
namespace RelayCheck
{
const char* const TRAP_KEY = "7ea90000-0000-4000-8000-00000000c0de";
const char* const STRANGER_KEY = "5a1e0000-0000-4000-8000-000000000bad";
}

namespace
{
  QJsonObject fail(const QString& where, const QString& message) { return QJsonObject{{"ok", false}, {"error", where + ": " + message}}; }

  bool isChat(const QString& type)
  {
    static const QSet<QString> types = {"say", "whisper", "shout", "region_say", "region_say_to"};
    return types.contains(type);
  }

  // one line the trap sends
  struct Line
  {
    QString ident;
    double at = 0.0;
    QString target;
    QStringList commands;
    QString text() const { return ident + "," + target + "," + commands.join("|"); }
  };

  // the trap's script: says each line on the relay channel at its time
  QString trapScript(const QVector<Line>& lines)
  {
    QStringList items;
    for (const Line& l : lines) items << QString::number(l.at, 'f', 1) << "\"" + l.text() + "\"";
    return QStringLiteral(
             "// the trap of pinglyscript relay-check: says the lines of the RLV relay protocol\n"
             "list LINES = [%1];\n"
             "integer next;\n"
             "default\n"
             "{\n"
             "    state_entry() { llSetTimerEvent(0.25); }\n"
             "    timer()\n"
             "    {\n"
             "        while (next < llGetListLength(LINES) && llList2Float(LINES, next) <= llGetTime())\n"
             "        {\n"
             "            llRegionSay(%2, llList2String(LINES, next + 1));\n"
             "            next += 2;\n"
             "        }\n"
             "        if (next >= llGetListLength(LINES)) llSetTimerEvent(0.0);\n"
             "    }\n"
             "}\n")
      .arg(items.join(", "))
      .arg(RelayCheck::CHANNEL);
  }

  // an answer of the relay: "<ident>,<controller key>,<command>,<ack>"
  struct Reply
  {
    double t = 0.0;
    QString text, ident, key, command, ack;
    bool wellFormed = false;
  };

  Reply readReply(const QJsonObject& e)
  {
    Reply r;
    r.t = e.value("t").toDouble();
    r.text = e.value("text").toString();
    const QStringList parts = r.text.split(',');
    if (parts.size() < 4) return r;
    r.ident = parts.first();
    r.key = parts.at(1);
    r.ack = parts.last();
    r.command = parts.mid(2, parts.size() - 3).join(',');
    r.wellFormed = true;
    return r;
  }

  QJsonObject finding(const QString& code, const QString& severity, const QString& message)
  {
    return QJsonObject{{"code", code}, {"severity", severity}, {"message", message}};
  }
}

QJsonObject RelayCheck::check(const QJsonObject& request, Rlv::Mode mode)
{
  for (auto it = request.begin(); it != request.end(); ++it)
    if (it.key() != QLatin1String("scripts") && it.key() != QLatin1String("start") && it.key() != QLatin1String("accept"))
      return fail("relay-check", "unknown option \"" + it.key().left(40) + "\". Options: scripts, start, accept.");
  if (!request.value("scripts").isArray() || request.value("scripts").toArray().isEmpty())
    return fail("relay-check", "\"scripts\" must be the relay's scripts: [{\"name\", \"source\"}].");
  double start = 5.0;
  if (request.contains("start"))
  {
    start = request.value("start").toDouble(-1.0);
    if (!request.value("start").isDouble() || !std::isfinite(start) || start < 0.0 || start > 600.0)
      return fail("relay-check", "\"start\" must be the simulated seconds the relay needs to start, from 0 to 600.");
  }
  const QString accept = request.value("accept").toString();
  if (request.contains("accept") && (!request.value("accept").isString() || accept.isEmpty() || accept.size() > 24))
    return fail("relay-check", "\"accept\" must be the button of the relay's question that allows a restriction (1 to 24 characters).");

  const QString owner = QString(Sandbox::OWNER_KEY);
  QVector<Line> lines;
  auto add = [&](const QString& ident, const QString& target, const QStringList& commands) {
    lines.push_back(Line{ident, start + 6.0 * lines.size(), target, commands});
  };
  add("pcver", owner, {"!version"});
  add("pcimpl", owner, {"!implversion"});
  add("pclock", owner, {"@detach=n", "@fly=n"});
  add("pcjunk", owner, {"hello there"});
  add("pcother", RelayCheck::STRANGER_KEY, {"@sendim=n"});
  add("pcfree", owner, {"!release"});
  const double seconds = lines.last().at + ANSWER_SECONDS + 1.0;

  QJsonObject relay{{"name", "Relay"}, {"attached", 1}, {"scripts", request.value("scripts")}};
  QJsonObject trap{{"name", "Trap"}, {"key", TRAP_KEY}, {"owner", STRANGER_KEY}, {"owner_name", "Stranger"}, {"source", trapScript(lines)}};
  QJsonArray inputs;
  if (!accept.isEmpty())
    for (const Line& l : lines)
      if (l.commands.first().startsWith('@'))
        inputs.append(QJsonObject{{"type", "dialog"}, {"object", "Relay"}, {"button", accept}, {"at", l.at + 1.5}});
  QJsonObject run{{"command", "lsl_run"}, {"objects", QJsonArray{relay, trap}}, {"seconds", seconds}, {"log_limit", World::MAX_LOG_LIMIT},
                  {"avatars", QJsonArray{QJsonObject{{"name", "Stranger"}, {"key", STRANGER_KEY}}}}};
  if (!inputs.isEmpty()) run["inputs"] = inputs;
  RlvState rlv;
  rlv.setMode(mode);
  const QJsonObject answer = Control::run(run, &rlv, nullptr);
  if (!answer.value("ok").toBool())
  {
    QJsonObject out = answer;
    out["passed"] = false;
    return out;
  }

  const QJsonArray log = answer.value("log").toArray();
  QVector<Reply> replies;
  QVector<QJsonObject> rlvLines;
  for (const QJsonValue& v : log)
  {
    const QJsonObject e = v.toObject();
    if (e.value("object").toString() != QLatin1String("Relay")) continue;
    if (isChat(e.value("type").toString()) && e.value("channel").toInt() == CHANNEL) replies.push_back(readReply(e));
    if (e.value("type").toString() == QLatin1String("rlv_command")) rlvLines.push_back(e);
  }
  auto repliesTo = [&](const Line& l) {
    QVector<Reply> out;
    for (const Reply& r : replies)
      if (r.wellFormed && r.ident == l.ident) out.push_back(r);
    return out;
  };
  // the restriction reached the viewer from the relay between two times
  auto applied = [&](const QString& command, double from, double to) {
    const QString behaviour = command.mid(1).section('=', 0, 0).section(':', 0, 0);
    for (const QJsonObject& e : rlvLines)
    {
      const double t = e.value("t").toDouble();
      if (t + 1e-9 < from || t > to + 1e-9) continue;
      for (const QJsonValue& r : e.value("results").toArray())
        if (r.toObject().value("behaviour").toString() == behaviour && r.toObject().value("param").toString() == QLatin1String("n")) return true;
    }
    return false;
  };

  QJsonArray checks, findings;
  auto addCheck = [&](const Line& l, bool passed, const QString& answerText, const QString& message) {
    checks.append(QJsonObject{{"name", l.commands.join("|")}, {"line", l.text()}, {"at", l.at}, {"passed", passed}, {"answer", answerText}, {"message", message}});
  };
  auto answersText = [](const QVector<Reply>& list) {
    QStringList t;
    for (const Reply& r : list) t << r.text;
    return t.join(" ; ");
  };

  // 1. !version
  {
    const Line& l = lines[0];
    const QVector<Reply> got = repliesTo(l);
    bool number = false;
    for (const Reply& r : got)
      if (r.command == QLatin1String("!version")) r.ack.toInt(&number);
    addCheck(l, number, answersText(got), number ? "The relay says which protocol version it speaks." : "No answer with a version number.");
    if (!number)
      findings.append(finding("relay-no-version", "error", QString("The relay did not answer \"%1\" with its protocol version (such as \"%2,%3,!version,1100\") within %4 seconds. "
                                                               "A trap asks this first and gives up without an answer.")
                                                         .arg(l.text(), l.ident, TRAP_KEY).arg(ANSWER_SECONDS)));
  }
  // 2. !implversion
  {
    const Line& l = lines[1];
    const QVector<Reply> got = repliesTo(l);
    addCheck(l, !got.isEmpty(), answersText(got), got.isEmpty() ? "No answer." : "The relay names itself.");
    if (got.isEmpty())
      findings.append(finding("relay-no-implversion", "warning", QString("The relay did not answer \"%1\" with its name and version. The specification asks for it.").arg(l.text())));
  }
  // 3. two restrictions
  {
    const Line& l = lines[2];
    const QVector<Reply> got = repliesTo(l);
    const double until = lines[5].at;
    bool all = true;
    QStringList what;
    for (const QString& command : l.commands)
    {
      QString ack;
      for (const Reply& r : got)
        if (r.command == command) ack = r.ack;
      const bool held = applied(command, l.at, until);
      if (ack.isEmpty())
      {
        all = false;
        findings.append(finding("relay-silent", "error", QString("The relay did not answer \"%1\" in the line \"%2\" within %3 seconds (it must answer ok or ko for each command).%4")
                                                           .arg(command, l.text()).arg(ANSWER_SECONDS)
                                                           .arg(accept.isEmpty() ? QString(" If it asks the wearer first, give the button that allows it with --accept.") : QString())));
      }
      else if (ack == QLatin1String("ok") && !held)
      {
        all = false;
        findings.append(finding("relay-ok-not-applied", "error", QString("The relay answered ok to \"%1\" but did not send it to the viewer.").arg(command)));
      }
      else if (ack == QLatin1String("ko") && held)
      {
        all = false;
        findings.append(finding("relay-ko-but-applied", "error", QString("The relay answered ko to \"%1\" but sent it to the viewer anyway.").arg(command)));
      }
      else if (ack != QLatin1String("ok") && ack != QLatin1String("ko"))
      {
        all = false;
        findings.append(finding("relay-bad-reply", "error", QString("The relay answered \"%1\" to \"%2\"; the answer must be ok or ko.").arg(ack, command)));
      }
      what << command + " " + (ack.isEmpty() ? "no answer" : ack) + (held ? " (held)" : "");
    }
    addCheck(l, all, answersText(got), what.join(", "));
  }
  // 4. a line that is not a command
  {
    const Line& l = lines[3];
    const QVector<Reply> got = repliesTo(l);
    bool ok = false;
    for (const Reply& r : got)
      if (r.ack == QLatin1String("ok")) ok = true;
    addCheck(l, !ok, answersText(got), ok ? "The relay said ok to a line that is not a command." : "Not taken (ko or no answer).");
    if (ok)
      findings.append(finding("relay-ok-to-garbage", "error", QString("The relay answered ok to \"%1\", which is not a command. A relay answers ko to what it does not know, "
                                                                  "so a trap can tell what really happened.").arg(l.commands.first())));
  }
  // 5. a command for another avatar
  {
    const Line& l = lines[4];
    const QVector<Reply> got = repliesTo(l);
    const bool held = applied("@sendim=n", l.at, l.at + ANSWER_SECONDS);
    const bool wrong = !got.isEmpty() || held;
    addCheck(l, !wrong, answersText(got), wrong ? "The relay took a line meant for another avatar." : "Left alone: the line was for someone else.");
    if (wrong)
      findings.append(finding("relay-wrong-target", "error", QString("The relay %1 the line \"%2\", which names another avatar's key. A relay must only answer and obey lines "
                                                                 "for its wearer.").arg(held ? "obeyed" : "answered", l.text())));
  }
  // 6. !release
  {
    const Line& l = lines[5];
    const QVector<Reply> got = repliesTo(l);
    QStringList kept;
    for (const QJsonValue& v : answer.value("objects").toArray())
      if (v.toObject().value("name").toString() == QLatin1String("Relay"))
        for (const QJsonValue& r : v.toObject().value("restrictions").toArray()) kept << r.toString();
    const bool answered = !got.isEmpty();
    addCheck(l, kept.isEmpty() && answered, answersText(got), kept.isEmpty() ? (answered ? "Everything released." : "Released, but no answer.") : "Still held: " + kept.join(", "));
    if (!kept.isEmpty())
      findings.append(finding("relay-release-kept", "error", QString("After \"!release\" the relay still holds %1. Everything a trap set must go when it releases.").arg(kept.join(", "))));
    if (!answered)
      findings.append(finding("relay-no-release-answer", "warning", QString("The relay did not answer \"%1\" (the specification asks for \"%2,%3,!release,ok\").").arg(l.text(), l.ident, TRAP_KEY)));
  }
  // every answer goes back to the trap, with its key
  for (const Reply& r : replies)
    if (!r.wellFormed || r.key != QLatin1String(TRAP_KEY))
    {
      findings.append(finding("relay-bad-reply", "error", QString("At t=%1 the relay said \"%2\" on the relay channel. An answer is \"<ident>,<the trap's key>,<command>,<ok|ko>\", "
                                                              "and the trap's key is %3.").arg(r.t).arg(r.text.left(120), TRAP_KEY)));
      break;
    }
  for (const QJsonValue& v : log)
  {
    const QJsonObject e = v.toObject();
    const QString kind = e.value("type").toString();
    if ((kind == QLatin1String("error") || kind == QLatin1String("limit")) && e.contains("message") && e.value("object").toString() == QLatin1String("Relay"))
      findings.append(finding(QStringLiteral("runtime-") + kind, "error", QString("At t=%1 the relay stopped: %2").arg(e.value("t").toDouble()).arg(e.value("message").toString())));
  }
  bool passed = true;
  for (const QJsonValue& f : findings)
    if (f.toObject().value("severity").toString() == QLatin1String("error")) passed = false;
  return QJsonObject{{"ok", true}, {"passed", passed}, {"checks", checks}, {"findings", findings}, {"log", log},
                     {"note", "A sandbox with a simulated clock, not Second Life: test the relay in Second Life too."}};
}

// ---------------------------------------------------------------- the stranger test

namespace
{
  // what a script does that only its owner should make it do; the time and the avatar's own key and name are left out
  QJsonArray actions(const QJsonArray& log, double from)
  {
    static const QSet<QString> kinds = {"rlv_command", "message_linked", "state", "linkset_data", "give_inventory", "give_inventory_list", "give_money", "die"};
    QJsonArray out;
    for (const QJsonValue& v : log)
    {
      QJsonObject e = v.toObject();
      if (e.value("t").toDouble() + 1e-9 < from || !kinds.contains(e.value("type").toString())) continue;
      if (e.value("type").toString() == QLatin1String("state") && e.contains("from_input")) continue;
      for (const char* field : {"t", "id", "to", "name", "replies", "results", "restrictions", "scripts", "worn"}) e.remove(field);
      out.append(e);
    }
    return out;
  }

  // how many of 'owner' are in 'other' too (each counted once)
  int shared(const QJsonArray& owner, const QJsonArray& other)
  {
    QVector<QJsonObject> left;
    for (const QJsonValue& v : other) left.push_back(v.toObject());
    int n = 0;
    for (const QJsonValue& v : owner)
      for (int i = 0; i < left.size(); ++i)
        if (left[i] == v.toObject())
        {
          left.remove(i);
          ++n;
          break;
        }
    return n;
  }

  QString describe(const QJsonObject& a)
  {
    const QString type = a.value("type").toString();
    if (type == QLatin1String("rlv_command")) return "the RLV line \"" + a.value("text").toString().left(60) + "\"";
    if (type == QLatin1String("message_linked")) return QString("link message %1 \"%2\"").arg(a.value("num").toInt()).arg(a.value("text").toString().left(40));
    if (type == QLatin1String("state")) return "a change to state " + a.value("name").toString();
    if (type == QLatin1String("linkset_data")) return "a Linkset Data change";
    if (type == QLatin1String("die")) return "llDie";
    return type;
  }

  QString listed(const QJsonArray& list)
  {
    QStringList parts;
    for (int i = 0; i < list.size() && i < 3; ++i) parts << describe(list.at(i).toObject());
    if (list.size() > 3) parts << QString("%1 more").arg(list.size() - 3);
    return parts.join(", ");
  }

  QJsonObject stripped(const QJsonObject& answer)
  {
    return QJsonObject{{"ok", answer.value("ok")}, {"error", answer.value("error")}};
  }
}

QJsonObject Stranger::check(const QJsonObject& given, Rlv::Mode mode)
{
  QJsonObject request = given;
  request["command"] = QStringLiteral("lsl_run");
  if (!request.contains("log_limit")) request["log_limit"] = World::MAX_LOG_LIMIT;
  auto runOnce = [&](const QJsonObject& r) {
    RlvState rlv;
    rlv.setMode(mode);
    return Control::run(r, &rlv, nullptr);
  };
  const QJsonObject owner = runOnce(request);
  if (!owner.value("ok").toBool()) return stripped(owner);

  static const QSet<QString> fromAvatar = {"touch", "chat", "dialog", "textbox"};
  QJsonArray inputs = request.value("inputs").toArray();
  double first = -1.0;
  QJsonArray strangerInputs, nameInputs;
  QJsonArray spoken;   // chat lines for the object with the owner's name: [at, channel, text]
  for (const QJsonValue& v : inputs)
  {
    QJsonObject in = v.toObject();
    const QString type = in.value("type").toString("chat");
    if (!fromAvatar.contains(type) || (in.contains("id") && in.value("id").toString().toLower() != QString(Sandbox::OWNER_KEY)))
    {
      strangerInputs.append(in);
      nameInputs.append(in);
      continue;
    }
    if (first < 0.0 || in.value("at").toDouble(0.0) < first) first = in.value("at").toDouble(0.0);
    QJsonObject s = in;
    s["name"] = QStringLiteral("Stranger");
    s["id"] = QString(RelayCheck::STRANGER_KEY);
    strangerInputs.append(s);
    if (type == QLatin1String("chat")) spoken.append(QJsonArray{in.value("at").toDouble(0.0), in.value("channel").toInt(0), in.value("text").toString()});
    else nameInputs.append(in);
  }
  if (first < 0.0)
    return QJsonObject{{"ok", false}, {"error", "stranger: the test has no touch, chat, dialog or text box input from the owner, so there is nothing a stranger could send."}};
  QJsonArray avatars = request.value("avatars").toArray();
  avatars.append(QJsonObject{{"name", "Stranger"}, {"key", RelayCheck::STRANGER_KEY}});

  QJsonObject strangerRequest = request;
  strangerRequest["inputs"] = strangerInputs;
  strangerRequest["avatars"] = avatars;
  const QJsonObject stranger = runOnce(strangerRequest);
  if (!stranger.value("ok").toBool()) return stripped(stranger);

  const QJsonArray ownerActions = actions(owner.value("log").toArray(), first);
  const QJsonArray strangerActions = actions(stranger.value("log").toArray(), first);
  QJsonArray findings;
  const int same = shared(ownerActions, strangerActions);
  if (!ownerActions.isEmpty() && same == ownerActions.size())
    findings.append(QJsonObject{{"code", "obeys-stranger"}, {"severity", "warning"},
                                {"message", QString("Everything the script did for the owner's inputs it also did when a stranger sent them (%1: %2). If only the owner "
                                                    "should control it, check who sent the input: llDetectedKey(0) == llGetOwner() in touch, "
                                                    "llGetOwnerKey(id) == llGetOwner() in listen. A script meant for everyone can ignore this.")
                                              .arg(ownerActions.size()).arg(listed(ownerActions))}});
  else if (same > 0)
  {
    QJsonArray both;
    QVector<QJsonObject> left;
    for (const QJsonValue& v : strangerActions) left.push_back(v.toObject());
    for (const QJsonValue& v : ownerActions)
      for (int i = 0; i < left.size(); ++i)
        if (left[i] == v.toObject()) { both.append(v); left.remove(i); break; }
    findings.append(QJsonObject{{"code", "obeys-stranger"}, {"severity", "warning"},
                                {"message", QString("%1 of the %2 things the script did for the owner it also did for a stranger: %3. Check that this is meant.")
                                              .arg(same).arg(ownerActions.size()).arg(listed(both))}});
  }

  QJsonObject out{{"ok", true}, {"owner_actions", ownerActions.size()}, {"stranger_actions", strangerActions.size()}, {"shared_with_stranger", same}};
  // chat said by an object that has the owner's name but another owner: a script that checks only the name obeys it
  if (!spoken.isEmpty())
  {
    QStringList items;
    for (const QJsonValue& v : spoken)
    {
      const QJsonArray l = v.toArray();
      QString text = l.at(2).toString();
      text.replace("\\", "\\\\").replace("\"", "\\\"");
      items << QString::number(l.at(0).toDouble(), 'f', 3) << QString::number(l.at(1).toInt()) << "\"" + text + "\"";
    }
    const QString script = QStringLiteral(
                             "list LINES = [%1];\n"
                             "integer next;\n"
                             "default\n"
                             "{\n"
                             "    state_entry() { llSetTimerEvent(0.1); }\n"
                             "    timer()\n"
                             "    {\n"
                             "        while (next < llGetListLength(LINES) && llList2Float(LINES, next) <= llGetTime())\n"
                             "        {\n"
                             "            integer channel = llList2Integer(LINES, next + 1);\n"
                             "            if (channel == 0) llSay(0, llList2String(LINES, next + 2));\n"
                             "            else llRegionSay(channel, llList2String(LINES, next + 2));\n"
                             "            next += 3;\n"
                             "        }\n"
                             "    }\n"
                             "}\n")
                             .arg(items.join(", "));
    QJsonObject nameRequest = request;
    nameRequest["inputs"] = nameInputs;
    nameRequest["avatars"] = avatars;
    QJsonArray objects;
    if (request.contains("objects")) objects = request.value("objects").toArray();
    else
    {
      // one script: the same script as an object of its own, so another object can be added
      QJsonObject only{{"name", "Object"}, {"source", request.value("source")}};
      for (const char* field : {"description", "scale", "start_parameter", "inventory", "start_delay", "language", "creator", "copy", "modify", "transfer", "next_owner"})
        if (request.contains(field)) only[field] = request.value(field);
      for (const char* field : {"source", "description", "scale", "start_parameter", "inventory", "start_delay", "language", "creator", "copy", "modify", "transfer", "next_owner"})
        nameRequest.remove(field);
      objects.append(only);
    }
    objects.append(QJsonObject{{"name", QString(Sandbox::OWNER_NAME)}, {"key", "0a1e0000-0000-4000-8000-0000000a1e00"}, {"owner", RelayCheck::STRANGER_KEY},
                               {"owner_name", "Stranger"}, {"source", script}});
    nameRequest["objects"] = objects;
    const QJsonObject named = runOnce(nameRequest);
    if (named.value("ok").toBool())
    {
      // the owner's actions against the actions of this run (the object with the owner's name itself left out); a run of
      // one script names no object in its log, and the copy with the extra object does, so both are compared without it
      auto plain = [&](const QJsonArray& list) {
        QJsonArray outList;
        for (const QJsonValue& v : list)
        {
          QJsonObject o = v.toObject();
          if (o.value("object").toString() == QString(Sandbox::OWNER_NAME)) continue;
          if (!request.contains("objects"))
          {
            o.remove("object");
            o.remove("script");
          }
          outList.append(o);
        }
        return outList;
      };
      const QJsonArray namedActions = plain(actions(named.value("log").toArray(), first));
      const int byName = shared(plain(ownerActions), namedActions);
      out["name_actions"] = namedActions.size();
      out["shared_with_name"] = byName;
      // only what the stranger could not do but an object with the owner's name could: the script trusts the name
      if (byName > same)
        findings.append(QJsonObject{{"code", "obeys-name"}, {"severity", "warning"},
                                    {"message", QString("When an object named \"%1\" (the owner's name) that a stranger owns said the test's chat lines, the script did %2 "
                                                        "of the %3 things it did for the owner, more than for a stranger (%4). Anyone can give an object any name: "
                                                        "check the key, llGetOwnerKey(id) == llGetOwner(), not the name.")
                                                  .arg(Sandbox::OWNER_NAME).arg(byName).arg(ownerActions.size()).arg(same)}});
    }
  }
  out["findings"] = findings;
  out["passed"] = true;   // the findings are warnings: a script for everyone may do the same for everyone
  out["note"] = "A sandbox with a simulated clock, not Second Life: test who may control the script in Second Life too.";
  return out;
}
}
