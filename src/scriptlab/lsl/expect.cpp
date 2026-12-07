// The expectations of a script test (expect.h). Moved here from pinglyscript (src/cli) so that lsl_run and lab_watch
// check them the same way (F9 of the Script Lab test report).
// Licensed under the GNU General Public License version 2 or later.
#include "expect.h"

#include <QJsonDocument>
#include <QSet>

#include <cmath>

#include "sandbox.h"

namespace lsl
{

QString Expect::compact(const QJsonValue& value)
{
  if (value.isString()) return QString::fromUtf8(QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact)).mid(1).chopped(1);
  if (value.isArray()) return QString::fromUtf8(QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact));
  if (value.isObject()) return QString::fromUtf8(QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact));
  if (value.isBool()) return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
  if (value.isDouble())
  {
    const double d = value.toDouble();
    if (std::isfinite(d) && d == std::floor(d) && std::fabs(d) < 1e15) return QString::number(qint64(d));
    return QString::number(d, 'g', 10);
  }
  return QStringLiteral("null");
}

static const QStringList& chatTypes()
{
  static const QStringList types = {"owner_say", "say", "whisper", "shout", "region_say", "region_say_to", "instant_message"};
  return types;
}

// a value in the log matches the wanted one: text contains it (any case), numbers and true/false are equal,
// a list holds every wanted item, an object has every wanted field
static bool matches(const QJsonValue& have, const QJsonValue& want)
{
  if (want.isString()) return have.isString() && have.toString().contains(want.toString(), Qt::CaseInsensitive);
  if (want.isDouble()) return have.isDouble() && std::fabs(have.toDouble() - want.toDouble()) < 1e-6;
  if (want.isBool()) return have.isBool() && have.toBool() == want.toBool();
  if (want.isArray())
  {
    if (!have.isArray()) return false;
    for (const QJsonValue& w : want.toArray())
    {
      bool found = false;
      for (const QJsonValue& h : have.toArray())
        if (matches(h, w)) { found = true; break; }
      if (!found) return false;
    }
    return true;
  }
  if (want.isObject())
  {
    if (!have.isObject()) return false;
    const QJsonObject h = have.toObject();
    const QJsonObject w = want.toObject();
    for (auto it = w.begin(); it != w.end(); ++it)
      if (!h.contains(it.key()) || !matches(h.value(it.key()), it.value())) return false;
    return true;
  }
  return have.isNull();
}

static bool logHas(const QJsonArray& log, const QJsonObject& want)
{
  for (const QJsonValue& e : log)
    if (matches(e, want)) return true;
  return false;
}

static bool said(const QJsonArray& log, const QString& text, bool exact)
{
  for (const QJsonValue& v : log)
  {
    const QJsonObject e = v.toObject();
    if (!chatTypes().contains(e.value("type").toString())) continue;
    const QString t = e.value("text").toString();
    if (exact ? t == text : t.contains(text, Qt::CaseInsensitive)) return true;
  }
  return false;
}

// avatar empty: the owner's viewer. Else the viewer of the avatar of that name or key (answer "rlv_avatars"); found false when
// no avatar of the run wears a viewer by that name
static bool holds(const QJsonObject& answer, const QString& wanted, const QString& avatar, bool& found)
{
  QJsonArray list = answer.value("rlv").toObject().value("state").toObject().value("restrictions").toArray();
  found = true;
  if (!avatar.isEmpty())
  {
    found = false;
    list = QJsonArray();
    for (const QJsonValue& a : answer.value("rlv_avatars").toArray())
    {
      const QJsonObject o = a.toObject();
      if (o.value("name").toString() == avatar || o.value("key").toString() == avatar)
      {
        found = true;
        list = o.value("state").toObject().value("restrictions").toArray();
      }
    }
  }
  for (const QJsonValue& v : list)
  {
    const QJsonObject r = v.toObject();
    const QString option = r.value("option").toString();
    const QString key = option.isEmpty() ? r.value("behaviour").toString() : r.value("behaviour").toString() + ":" + option;
    if (key.compare(wanted, Qt::CaseInsensitive) == 0) return true;
  }
  return false;
}

// linkset data of the first object (or of the named one)
static QJsonObject linksetData(const QJsonObject& answer, const QString& object)
{
  for (const QJsonValue& v : answer.value("objects").toArray())
  {
    const QJsonObject o = v.toObject();
    if (object.isEmpty() || o.value("name").toString() == object) return o.value("linkset_data").toObject().value("pairs").toObject();
  }
  return QJsonObject();
}

const QStringList& Expect::keys()
{
  static const QStringList keys = {"said", "not_said", "exact", "log", "no_log", "state", "stopped", "timer", "listens",
                                   "restriction", "no_restriction", "avatar", "linkset_data", "object", "dialog_buttons", "no_errors", "max_memory", "no_memory_warning", "balance", "note",
                                   "owner", "inventory"};
  return keys;
}

// Field names a log entry can have (the table in docs/CONTROL.md, "lsl_run"). A name outside it, and not in this
// run's log either, is almost always a typo, and for no_log it would make the expectation pass for nothing.
static const QSet<QString>& logFields()
{
  static const QSet<QString> fields = {
  "accept", "action", "address", "agent_rot", "allow", "allow_drop", "alpha", "amount", "animation",
  "animation_override", "animation_start", "answer", "applied", "arc", "args", "at", "at_root", "avatar",
  "bad_value", "body", "break", "break_all", "brush", "buttons", "by", "bytes", "canned", "channel", "clear",
  "close", "closed", "color", "column", "command", "controls", "create", "damage", "data", "dataserver",
  "dataserver_request", "debug", "degrees", "delay", "delete", "delete_found", "deleted", "denied", "description",
  "dest", "die", "email", "email_check", "email_sent", "enabled", "error", "error_expected", "event", "event_dropped", "face",
  "folder", "forward", "found", "from", "how", "frames", "fullbright", "function", "get", "give_inventory", "give_inventory_list",
  "give_money", "given", "glow", "granted", "handle", "headers", "hold", "http_request", "http_server_response",
  "id", "idata", "input", "instant_message", "inventory", "item", "items", "key", "keyframed", "kind", "land_edit", "left",
  "limit", "linden_dollars", "line", "link", "linked", "linkset_data", "listen", "loaded", "loop", "mask",
  "material", "message", "message_linked", "method", "mimetype", "missing", "mode", "money", "name", "name_exists",
  "names", "new", "no_media", "no_reply", "no_source", "none", "not_found", "not_owner", "note", "notecard", "num",
  "object", "object_animation", "objects", "offset", "ok", "online", "op", "open", "other_owner_attachment",
  "owner", "owner_name", "owner_say", "param", "params", "parent", "pass_on", "pattern", "pause", "permissions", "phantom", "physics",
  "ping_pong", "play", "position", "prim", "prim_media", "prims", "query", "range", "rate", "recorded",
  "recorded_only", "refused", "release", "released", "remote_data", "remote_load", "remote_pin", "remove",
  "removed", "replaced", "replies", "reply", "reply_delayed", "reply_lost", "request", "reset", "reset_other",
  "restrictions", "result", "results", "reverse", "rez", "rlv_command", "root", "rotation", "running", "say",
  "script", "script_state", "scripts", "sdata", "seconds", "secure", "send", "sense", "sensor", "sensor_remove",
  "sensor_set", "sent", "separated", "set", "set_region", "sit_target", "sit_text", "size", "st", "size_m", "sleep",
  "start", "state", "status", "stop", "subject", "t", "take", "target", "temp_on_rez", "text", "texture",
  "throttled", "timed_out", "timer_set", "to", "too_far", "too_long", "too_many_scripts", "transaction",
  "transfers", "truncated_at", "type", "unknown_channel", "unknown_message", "unknown_request", "unknown_target",
  "unsit", "unsupported", "url", "url_release", "url_request", "used", "value", "velocity", "write", "wrong_pin"
  };
  return fields;
}

// the first field of a log expectation that no log entry can have, or an empty string
static QString unknownLogField(const QJsonArray& log, const QJsonObject& want)
{
  for (auto it = want.begin(); it != want.end(); ++it)
  {
    if (logFields().contains(it.key())) continue;
    bool seen = false;
    for (const QJsonValue& v : log)
      if (v.toObject().contains(it.key())) { seen = true; break; }
    if (!seen) return it.key();
  }
  return QString();
}

// an input of the test that the sandbox refused: an "input" log entry with "error"
bool Expect::isRejectedInput(const QJsonObject& entry)
{
  return entry.value("type").toString() == QLatin1String("input") && entry.contains("error");
}

// a message the sandbox wrote on DEBUG_CHANNEL for a script: in Second Life the script warning window shows it as a
// script error (llDialog with 13 buttons, an animation that is not there). Chat a script says on DEBUG_CHANNEL itself
// is a "say" entry, not this.
bool Expect::isDebugError(const QJsonObject& entry)
{
  return entry.value("type").toString() == QLatin1String("debug");
}

bool Expect::isRefusedRlv(const QJsonObject& entry)
{
  return entry.value("type").toString() == QLatin1String("rlv_command") && (entry.value("refused").toBool() || entry.value("limit").toBool());
}

QJsonObject Expect::markExpectedRejections(const QJsonArray& expects, const QJsonObject& answer)
{
  QJsonArray wants;
  QJsonArray debugWants;
  QJsonArray rlvWants;
  for (const QJsonValue& v : expects)
  {
    const QJsonObject want = v.toObject().value("log").toObject();
    if (want.value("type").toString() == QLatin1String("input") && want.contains("error")) wants.append(want);
    if (want.value("type").toString() == QLatin1String("debug")) debugWants.append(want);
    if (want.value("type").toString() == QLatin1String("rlv_command")) rlvWants.append(want);
  }
  if (wants.isEmpty() && debugWants.isEmpty() && rlvWants.isEmpty()) return answer;
  QJsonArray log = answer.value("log").toArray();
  for (int i = 0; i < log.size(); ++i)
  {
    QJsonObject entry = log.at(i).toObject();
    if (isRejectedInput(entry))
    {
      for (const QJsonValue& w : wants)
        if (matches(entry, w)) { entry["rejection_expected"] = true; log[i] = entry; break; }
    }
    else if (isDebugError(entry))
    {
      for (const QJsonValue& w : debugWants)
        if (matches(entry, w)) { entry["error_expected"] = true; log[i] = entry; break; }
    }
    else if (isRefusedRlv(entry))
    {
      for (const QJsonValue& w : rlvWants)
        if (matches(entry, w)) { entry["refusal_expected"] = true; log[i] = entry; break; }
    }
  }
  QJsonObject marked = answer;
  marked["log"] = log;
  return marked;
}

// checks one expectation against the run's answer; empty when met, otherwise why not.
// 'problem' is set instead when the expectation itself is wrong.
QString Expect::check(const QJsonObject& e, const QJsonObject& answer, QString& problem)
{
  for (auto it = e.begin(); it != e.end(); ++it)
    if (!Expect::keys().contains(it.key()))
    {
      problem = QStringLiteral("unknown key \"%1\". Keys: %2.").arg(it.key().left(40), Expect::keys().join(QStringLiteral(", ")));
      return QString();
    }
  const QJsonArray log = answer.value("log").toArray();
  const bool exact = e.value("exact").toBool(false);
  QStringList failed;
  bool any = false;
  if (e.contains("said"))
  {
    any = true;
    if (!e.value("said").isString()) { problem = "\"said\" must be text."; return QString(); }
    if (!said(log, e.value("said").toString(), exact)) failed << QStringLiteral("no chat line %1 \"%2\"").arg(exact ? "equal to" : "containing", e.value("said").toString());
  }
  if (e.contains("not_said"))
  {
    any = true;
    if (!e.value("not_said").isString()) { problem = "\"not_said\" must be text."; return QString(); }
    if (said(log, e.value("not_said").toString(), exact)) failed << QStringLiteral("a chat line %1 \"%2\" was said").arg(exact ? "equal to" : "containing", e.value("not_said").toString());
  }
  if (e.contains("log"))
  {
    any = true;
    if (!e.value("log").isObject()) { problem = "\"log\" must be an object, for example {\"type\":\"dialog\"}."; return QString(); }
    { const QString bad = unknownLogField(log, e.value("log").toObject());
      if (!bad.isEmpty()) { problem = QStringLiteral("\"log\" names the field \"%1\", which no log entry has (a typo? see the log table in CONTROL.md).").arg(bad.left(40)); return QString(); } }
    if (!logHas(log, e.value("log").toObject())) failed << QStringLiteral("no log entry matching %1").arg(compact(e.value("log")));
  }
  if (e.contains("no_log"))
  {
    any = true;
    if (!e.value("no_log").isObject()) { problem = "\"no_log\" must be an object, for example {\"type\":\"error\"}."; return QString(); }
    { const QString bad = unknownLogField(log, e.value("no_log").toObject());
      if (!bad.isEmpty()) { problem = QStringLiteral("\"no_log\" names the field \"%1\", which no log entry has (a typo? see the log table in CONTROL.md).").arg(bad.left(40)); return QString(); } }
    if (logHas(log, e.value("no_log").toObject())) failed << QStringLiteral("a log entry matches %1").arg(compact(e.value("no_log")));
  }
  if (e.contains("no_errors"))
  {
    any = true;
    bool stoppedBadly = false;
    for (const QJsonValue& v : log)
    {
      const QJsonObject entry = v.toObject();
      const QString kind = entry.value("type").toString();
      if (entry.contains("message") && (kind == QLatin1String("error") || kind == QLatin1String("limit"))) stoppedBadly = true;
    }
    if (e.value("no_errors").toBool(true) && stoppedBadly) failed << QStringLiteral("the script stopped with an error");
    // issue 648: a test input that never reached a script (a dialog answer with no dialog open, a wrong object)
    // fails too, unless a "log" expectation of the same test asks for exactly that rejection
    if (e.value("no_errors").toBool(true))
      for (const QJsonValue& v : log)
      {
        const QJsonObject entry = v.toObject();
        if (isRejectedInput(entry) && !entry.value("rejection_expected").toBool())
          failed << QStringLiteral("the %1 input at t=%2 was rejected: %3").arg(entry.value("input").toString(), compact(entry.value("t")), entry.value("error").toString().chopped(entry.value("error").toString().endsWith('.') ? 1 : 0));
      }
    // job 1 of the 6 Dec script checker list: an error Second Life shows on the debug channel (llDialog with more
    // than 12 buttons, a missing animation or item) fails too, unless a "log" expectation names it
    if (e.value("no_errors").toBool(true))
      for (const QJsonValue& v : log)
      {
        const QJsonObject entry = v.toObject();
        if (!isDebugError(entry) || entry.value("error_expected").toBool()) continue;
        const QString text = entry.value("text").toString();
        failed << QStringLiteral("a script error was shown on the debug channel at t=%1%2: %3")
                    .arg(compact(entry.value("t")), entry.contains("line") ? QStringLiteral(" (line %1)").arg(entry.value("line").toInt()) : QString(),
                         text.endsWith('.') ? text.chopped(1) : text);
      }
  }
  // OpenCollar stress test, 6 Dec 2026, items 1 and 2: an RLV line the viewer refused, or one the sandbox's cap of
  // RLV lines did not run, fails too, unless a "log" expectation of the same test names that rlv_command entry
  if (e.contains("no_errors") && e.value("no_errors").toBool(true))
    for (const QJsonValue& v : log)
    {
      const QJsonObject entry = v.toObject();
      if (!isRefusedRlv(entry) || entry.value("refusal_expected").toBool()) continue;
      failed << QStringLiteral("the RLV line \"%1\" at t=%2 was %3").arg(entry.value("text").toString().left(80), compact(entry.value("t")),
                                                                       entry.value("limit").toBool() ? QStringLiteral("not run (too many RLV lines)") : QStringLiteral("refused"));
    }
  if (e.contains("max_memory"))
  {
    any = true;
    const QJsonValue v = e.value("max_memory");
    if (!v.isDouble() || v.toDouble() < 1 || v.toDouble() != std::floor(v.toDouble()))
    { problem = "\"max_memory\" must be a whole number of bytes, for example 52000."; return QString(); }
    // the estimated code plus the most the values used at any time, of every script (a rough estimate, as Script Lab's memory report)
    for (const QJsonValue& m : answer.value("memory").toArray())
    {
      const QJsonObject mo = m.toObject();
      if (mo.value("memory_peak").toDouble() > v.toDouble())
        failed << QStringLiteral("%1 reached about %2 bytes of memory, more than %3").arg(mo.value("script").toString()).arg(qint64(mo.value("memory_peak").toDouble())).arg(qint64(v.toDouble()));
    }
  }
  if (e.contains("no_memory_warning"))
  {
    any = true;
    if (e.value("no_memory_warning").toBool(true))
      for (const QJsonValue& m : answer.value("memory_warnings").toArray())
        failed << QStringLiteral("%1 came close to its memory limit (%2)").arg(m.toObject().value("script").toString(), m.toObject().value("memory_warning").toString());
  }
  if (e.contains("state"))
  {
    any = true;
    if (!answer.contains("state")) { problem = "\"state\" only works with one script (not with \"objects\")."; return QString(); }
    if (answer.value("state").toString() != e.value("state").toString())
      failed << QStringLiteral("the state is \"%1\", not \"%2\"").arg(answer.value("state").toString(), e.value("state").toString());
  }
  if (e.contains("stopped"))
  {
    any = true;
    if (answer.value("stopped").toBool() != e.value("stopped").toBool())
      failed << QStringLiteral("stopped is %1").arg(compact(answer.value("stopped")));
  }
  if (e.contains("timer"))
  {
    any = true;
    if (!answer.contains("timer")) { problem = "\"timer\" only works with one script (not with \"objects\")."; return QString(); }
    if (!matches(answer.value("timer"), e.value("timer"))) failed << QStringLiteral("the timer is %1").arg(compact(answer.value("timer")));
  }
  if (e.contains("listens"))
  {
    any = true;
    if (!answer.contains("open_listens")) { problem = "\"listens\" only works with one script (not with \"objects\")."; return QString(); }
    if (!matches(answer.value("open_listens"), e.value("listens"))) failed << QStringLiteral("%1 listens are open").arg(compact(answer.value("open_listens")));
  }
  if (e.contains("avatar") && !e.contains("restriction") && !e.contains("no_restriction") && !e.contains("balance") && !e.contains("inventory"))
  {
    problem = QStringLiteral("\"avatar\" goes with \"restriction\", \"no_restriction\" (whose RLV viewer to look at), \"balance\" (whose L$) or \"inventory\" (whose inventory).");
    return QString();
  }
  if (e.contains("owner"))
  {
    // WP-09 part 4: who owns the object at the end (its name or key; "object" names the object, else the first)
    any = true;
    if (!e.value("owner").isString() || e.value("owner").toString().isEmpty()) { problem = "\"owner\" must be the name or key of an avatar."; return QString(); }
    const QString object = e.value("object").toString();
    const QString want = e.value("owner").toString();
    bool found = false;
    for (const QJsonValue& v : answer.value("objects").toArray())
    {
      const QJsonObject o = v.toObject();
      if (!object.isEmpty() && o.value("name").toString() != object) continue;
      found = true;
      if (o.value("owner").toString() != want && o.value("owner_name").toString() != want)
        failed << QStringLiteral("%1 is owned by %2").arg(o.value("name").toString(),
                                                          o.value("owner_name").toString().isEmpty() ? o.value("owner").toString() : o.value("owner_name").toString());
      break;
    }
    if (!found) { problem = QStringLiteral("there is no object \"%1\" in this run.").arg(object); return QString(); }
  }
  if (e.contains("inventory"))
  {
    // WP-09 parts 2 to 4: an item is in an inventory at the end: an avatar's ("avatar", the owner unless named) or an object's ("object")
    any = true;
    if (!e.value("inventory").isString() || e.value("inventory").toString().isEmpty()) { problem = "\"inventory\" must be the name of an item."; return QString(); }
    if (e.contains("avatar") && e.contains("object")) { problem = "\"inventory\" looks in an avatar's inventory (\"avatar\") or an object's (\"object\"), not both."; return QString(); }
    const QString want = e.value("inventory").toString();
    QJsonArray items;
    QString whose;
    if (e.contains("object"))
    {
      const QString object = e.value("object").toString();
      bool found = false;
      for (const QJsonValue& v : answer.value("objects").toArray())
        if (v.toObject().value("name").toString() == object) { items = v.toObject().value("inventory").toArray(); found = true; break; }
      if (!found) { problem = QStringLiteral("there is no object \"%1\" in this run.").arg(object); return QString(); }
      whose = object;
    }
    else
    {
      const QString avatar = e.value("avatar").toString();
      whose = avatar.isEmpty() ? QStringLiteral("the owner") : avatar;
      for (const QJsonValue& v : answer.value("inventories").toArray())
      {
        const QJsonObject inv = v.toObject();
        const bool hit = avatar.isEmpty() ? inv.value("key").toString() == QLatin1String(Sandbox::OWNER_KEY)
                                          : (inv.value("name").toString() == avatar || inv.value("key").toString() == avatar);
        if (hit) items = inv.value("items").toArray();
      }
    }
    bool has = false;
    for (const QJsonValue& v : items)
      if (v.toObject().value("name").toString() == want) has = true;
    if (!has) failed << QStringLiteral("the inventory of %1 has no item \"%2\"").arg(whose, want);
  }
  if (e.contains("balance"))
  {
    // Pingle-Works report after WP-14: the L$ an avatar has at the end (the owner unless "avatar" names one)
    any = true;
    const double want = e.value("balance").toDouble(-1.0);
    if (!e.value("balance").isDouble() || want < 0 || want != std::floor(want)) { problem = "\"balance\" must be a whole number of L$."; return QString(); }
    const QString avatar = e.value("avatar").toString();
    const QJsonArray balances = answer.value("balances").toArray();
    if (balances.isEmpty()) { problem = "\"balance\" needs balances in the run: give \"balance\" (the owner's L$) or an avatar's \"balance\"."; return QString(); }
    bool found = false;
    for (const QJsonValue& v : balances)
    {
      const QJsonObject b = v.toObject();
      const bool hit = avatar.isEmpty() ? b.value("key").toString() == QLatin1String(Sandbox::OWNER_KEY)
                                        : (b.value("name").toString() == avatar || b.value("key").toString() == avatar);
      if (!hit) continue;
      found = true;
      if (b.value("balance").toDouble() != want)
        failed << QStringLiteral("%1 has L$%2 at the end").arg(b.value("name").toString(), compact(b.value("balance")));
    }
    if (!found) { problem = QStringLiteral("no balance is counted for %1 in this run.").arg(avatar.isEmpty() ? QStringLiteral("the owner") : avatar); return QString(); }
  }
  if (e.contains("restriction") || e.contains("no_restriction"))
  {
    const QString avatar = e.value("avatar").toString();
    if (e.contains("avatar") && (!e.value("avatar").isString() || avatar.isEmpty()))
    {
      problem = QStringLiteral("\"avatar\" must be the name or key of an avatar of the run that has \"rlv\": true.");
      return QString();
    }
    const QString whose = avatar.isEmpty() ? QString() : QStringLiteral(" of %1").arg(avatar);
    bool found = true;
    if (e.contains("restriction"))
    {
      any = true;
      const bool yes = holds(answer, e.value("restriction").toString(), avatar, found);
      if (!found) { problem = QStringLiteral("no avatar \"%1\" wears an RLV viewer in this run (give it \"rlv\": true in \"avatars\").").arg(avatar); return QString(); }
      if (!yes) failed << QStringLiteral("the RLV restriction %1 is not held%2 at the end").arg(e.value("restriction").toString(), whose);
    }
    if (e.contains("no_restriction"))
    {
      any = true;
      const bool yes = holds(answer, e.value("no_restriction").toString(), avatar, found);
      if (!found) { problem = QStringLiteral("no avatar \"%1\" wears an RLV viewer in this run (give it \"rlv\": true in \"avatars\").").arg(avatar); return QString(); }
      if (yes) failed << QStringLiteral("the RLV restriction %1 is still held%2 at the end").arg(e.value("no_restriction").toString(), whose);
    }
  }
  if (e.contains("linkset_data"))
  {
    any = true;
    if (!e.value("linkset_data").isObject()) { problem = "\"linkset_data\" must be an object of keys and values."; return QString(); }
    const QJsonObject data = linksetData(answer, e.value("object").toString());
    const QJsonObject want = e.value("linkset_data").toObject();
    for (auto it = want.begin(); it != want.end(); ++it)
      if (!data.contains(it.key()) || data.value(it.key()).toString() != it.value().toString())
        failed << QStringLiteral("linkset data \"%1\" is %2").arg(it.key(), data.contains(it.key()) ? compact(data.value(it.key())) : QStringLiteral("not set"));
  }
  if (e.contains("dialog_buttons"))
  {
    any = true;
    const QJsonArray buttons = answer.value("dialog").toObject().value("buttons").toArray();
    const QJsonArray want = e.value("dialog_buttons").toArray();
    bool same = buttons.size() == want.size();
    for (int i = 0; same && i < want.size(); ++i) same = buttons.at(i).toString() == want.at(i).toString();
    if (!same) failed << QStringLiteral("the last dialog's buttons are %1").arg(compact(buttons));
  }
  if (!any) problem = QStringLiteral("it checks nothing. Keys: %1.").arg(Expect::keys().join(QStringLiteral(", ")));
  return failed.join(QStringLiteral("; "));
}


QJsonObject Expect::checkAll(const QJsonValue& list, const QJsonObject& answer, QString& problem)
{
  if (!list.isArray()) { problem = QStringLiteral("\"expect\" must be a list of expectations."); return QJsonObject(); }
  const QJsonArray expects = list.toArray();
  if (expects.size() > MAX) { problem = QStringLiteral("At most %1 expectations.").arg(MAX); return QJsonObject(); }
  QJsonArray results;
  int met = 0;
  const QJsonObject marked = markExpectedRejections(expects, answer);
  for (int i = 0; i < expects.size(); ++i)
  {
    if (!expects.at(i).isObject()) { problem = QStringLiteral("expect %1: must be an object.").arg(i + 1); return QJsonObject(); }
    QString wrong;
    const QString why = check(expects.at(i).toObject(), marked, wrong);
    if (!wrong.isEmpty()) { problem = QStringLiteral("expect %1 %2: %3").arg(i + 1).arg(compact(expects.at(i)), wrong); return QJsonObject(); }
    QJsonObject r{{"expect", expects.at(i)}, {"ok", why.isEmpty()}};
    if (!why.isEmpty()) r["why"] = why;
    else ++met;
    results.append(r);
  }
  return QJsonObject{{"expects", results}, {"expects_passed", met}, {"expects_total", int(expects.size())}};
}

} // namespace lsl
