/*
 * PinglyMotion Script Lab - the control command lsl_run: reading its request (avatars, world and objects)
 *
 * The readers of the avatars, shared folder, relay, region, experience, estate, web replies, transfers,
 * planned answers and objects of an lsl_run request (control_internal.h); control_read.cpp reads the inputs
 * and inventories, control.cpp runs the request.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <cmath>

#include <QJsonArray>
#include <QRandomGenerator>

#include "builtins.h"
#include "control.h"
#include "interp.h"
#include "lexer.h"
#include "lint.h"
#include "parser.h"
#include "rlvworld.h"
#include "sandbox.h"
#include "session.h"
#include "scriptlab/rlvstate.h"
#include "../lua/sluascript.h"
#include "control_internal.h"

namespace lsl
{
namespace Control
{
namespace detail
{

// step 9b-7: "avatars" of lsl_run: [{name, key, position, velocity, rotation, in_group}]; empty when fine
QString readAvatars(const QJsonValue& v, std::vector<AvatarSpec>& out)
{
  if (!v.isArray()) return "\"avatars\" must be a list of avatars, each {\"name\", \"key\", \"position\", \"velocity\", \"rotation\", \"in_group\", \"friend\", \"height\", \"born\", \"online\", \"login\", \"logout\", \"rlv\"}.";
  const QJsonArray list = v.toArray();
  if (list.size() > Sandbox::MAX_AVATARS) return QString("\"avatars\" holds at most %1 avatars.").arg(Sandbox::MAX_AVATARS);
  static const QStringList fields = {"name", "key", "position", "velocity", "rotation", "in_group", "friend", "height", "born", "online", "login", "logout", "rlv", "balance", "accepts_objects"};
  for (int i = 0; i < list.size(); ++i)
  {
    const QString where = QString("Avatar %1: ").arg(i + 1);
    if (!list[i].isObject()) return where + "must be an object with a name.";
    const QJsonObject o = list[i].toObject();
    for (auto it = o.begin(); it != o.end(); ++it)
      if (!fields.contains(it.key())) return where + "unknown field \"" + clip(it.key(), 40) + "\". Fields: " + fields.join(", ") + ".";
    AvatarSpec a;
    if (!o.value("name").isString() || !validName(o.value("name").toString())) return where + "\"name\" must be text of 1 to 63 characters.";
    a.name = o.value("name").toString();
    if (o.contains("key"))
    {
      if (!o.value("key").isString() || !validKey(o.value("key").toString())) return where + "\"key\" must be a key: 1 to 36 letters, digits or \"-\".";
      a.key = o.value("key").toString();
    }
    if (o.contains("position"))
    {
      const QJsonArray p = o.value("position").toArray();
      bool ok = o.value("position").isArray() && p.size() == 3;
      for (int k = 0; ok && k < 3; ++k)
      {
        const double d = p[k].toDouble(std::nan(""));
        ok = p[k].isDouble() && std::isfinite(d) && d >= 0.0 && d <= (k < 2 ? 256.0 : 4096.0);
        if (ok) a.position[k] = float(d);
      }
      if (!ok) return where + "\"position\" must be [x, y, z] in metres: x and y 0 to 256, z 0 to 4096.";
    }
    if (o.contains("velocity") && !readNumbers(o.value("velocity"), 3, -1000.0, 1000.0, a.velocity))
      return where + "\"velocity\" must be [x, y, z] in metres per second, each -1000 to 1000.";
    if (o.contains("rotation") && !readNumbers(o.value("rotation"), 4, -1000.0, 1000.0, a.rotation))
      return where + "\"rotation\" must be [x, y, z, s], four numbers.";
    if (o.contains("accepts_objects"))
    {
      // WP-09 part 4: false when the avatar refuses objects offered by llTransferOwnership
      if (!o.value("accepts_objects").isBool()) return where + "\"accepts_objects\" must be true or false.";
      a.acceptsObjects = o.value("accepts_objects").toBool();
    }
    if (o.contains("in_group"))
    {
      if (!o.value("in_group").isBool()) return where + "\"in_group\" must be true or false.";
      a.inGroup = o.value("in_group").toBool();
    }
    if (o.contains("friend"))
    {
      if (!o.value("friend").isBool()) return where + "\"friend\" must be true or false (whether the avatar is a friend of the owner, for llIsFriend).";
      a.isFriend = o.value("friend").toBool();
    }
    if (o.contains("rlv"))
    {
      // Several avatars with RLV: true (the owner's dialect), "rlv" or "rlva" gives the avatar its own RLV viewer
      const QJsonValue r = o.value("rlv");
      if (r.isBool()) a.rlv = r.toBool();
      else if (r.isString() && (r.toString().toLower() == QLatin1String("rlv") || r.toString().toLower() == QLatin1String("rlva")))
      {
        a.rlv = true;
        a.rlvMode = r.toString().toLower();
      }
      else return where + "\"rlv\" must be true (the avatar wears its own RLV viewer), \"rlv\" or \"rlva\" (the viewer's dialect), or false.";
    }
    if (o.contains("height"))
    {
      const double h = o.value("height").toDouble(std::nan(""));
      if (!o.value("height").isDouble() || !std::isfinite(h) || h < 0.5 || h > 3.0)
        return where + "\"height\" must be the avatar's height in metres, 0.5 to 3 (default 1.8).";
      a.height = float(h);
    }
    if (o.contains("born"))
    {
      // 29 Dec 2026: the account's first day, for scripts that ask how old an account is
      const QString day = o.value("born").toString();
      const QDate date = QDate::fromString(day, "yyyy-MM-dd");
      if (!date.isValid() || date.toString("yyyy-MM-dd") != day || date.year() < 2002 || date.year() > 2100)
        return where + "\"born\" must be the day the account was made, \"YYYY-MM-DD\", for example \"2009-05-17\".";
      a.born = day;
    }
    // Anafin HUD test, gap 4: online at the start (default true, or false when the avatar logs in before any logout),
    // and the simulated times it logs in and out
    for (const char* field : {"login", "logout"})
      if (o.contains(field))
      {
        const double t = o.value(field).toDouble(std::nan(""));
        if (!o.value(field).isDouble() || !std::isfinite(t) || t < 0.0 || t > AvatarSpec::MAX_PRESENCE_TIME)
          return where + QString("\"%1\" must be the simulated second the avatar logs %2, 0 to %3.").arg(field, QString(field).mid(3)).arg(AvatarSpec::MAX_PRESENCE_TIME);
        (QLatin1String(field) == QLatin1String("login") ? a.login : a.logout) = t;
      }
    if (a.login >= 0.0 && a.login == a.logout) return where + "\"login\" and \"logout\" must be different times.";
    const bool loginFirst = a.login >= 0.0 && (a.logout < 0.0 || a.login < a.logout);
    const bool logoutFirst = a.logout >= 0.0 && (a.login < 0.0 || a.logout < a.login);
    if (o.contains("online"))
    {
      if (!o.value("online").isBool()) return where + "\"online\" must be true or false (whether the avatar is online at the start).";
      a.online = o.value("online").toBool();
      if (a.online && loginFirst) return where + "an avatar that is online at the start cannot log in before it logs out.";
      if (!a.online && logoutFirst) return where + "an avatar that is offline at the start cannot log out before it logs in.";
    }
    else a.online = !loginFirst;
    if (o.contains("balance"))
    {
      QString problem;
      if (!readBalance(o.value("balance"), a.balance, problem)) return where + problem;
    }
    out.push_back(a);
  }
  return QString();
}

// Kokua findings (3 Dec 2026): "rlv_folders" of lsl_run, the #RLV folder: {"folders": [{"name": "PinglyTest",
// "items": [{"name": "ting", "point": "right hand" or 6, "worn": false, "object": "<object name or key>"}],
// "folders": [...]}]}. The root may have "items" too. Empty when fine.
QString readSharedFolder(const QJsonObject& o, RlvState::SharedFolder& out, int depth, bool root)
{
  if (depth > RlvState::MAX_SHARED_DEPTH) return QString("\"rlv_folders\": folders go more than %1 levels deep.").arg(RlvState::MAX_SHARED_DEPTH);
  for (auto it = o.begin(); it != o.end(); ++it)
    if (it.key() != "folders" && it.key() != "items" && (root || it.key() != "name"))
      return "\"rlv_folders\": unknown field \"" + clip(it.key(), 40) + "\". Fields: " + (root ? "folders, items." : "name, folders, items.");
  if (!root)
  {
    if (!o.value("name").isString()) return "\"rlv_folders\": every folder needs a \"name\" (text).";
    out.name = o.value("name").toString();
  }
  if (o.contains("items"))
  {
    if (!o.value("items").isArray()) return "\"rlv_folders\": \"items\" must be a list.";
    const QJsonArray items = o.value("items").toArray();
    if (items.size() > RlvState::MAX_SHARED_ITEMS) return QString("\"rlv_folders\": at most %1 items.").arg(RlvState::MAX_SHARED_ITEMS);
    for (const QJsonValue& v : items)
    {
      const QJsonObject io = v.toObject();
      if (!v.isObject() || !io.value("name").isString()) return "\"rlv_folders\": every item needs a \"name\" (text).";
      for (auto it = io.begin(); it != io.end(); ++it)
        if (it.key() != "name" && it.key() != "point" && it.key() != "worn" && it.key() != "object")
          return "\"rlv_folders\": unknown item field \"" + clip(it.key(), 40) + "\". Fields: name, point, worn, object.";
      RlvState::SharedItem item;
      item.name = io.value("name").toString();
      if (io.contains("point"))
      {
        const QJsonValue pv = io.value("point");
        const int index = pv.isString() ? Rlv::attachmentPoints(Rlv::Mode::Rlv).indexOf(pv.toString().toLower()) : -1;
        if (pv.isString() && index > 0) item.point = index;
        else if (pv.isDouble() && pv.toDouble() == std::floor(pv.toDouble()) && pv.toDouble() >= 1 && pv.toDouble() <= 55) item.point = pv.toInt();
        else return "\"rlv_folders\": item \"" + clip(item.name, 40) + "\": \"point\" must be an attachment point name (such as \"right hand\") or a number from 1 to 55.";
      }
      if (io.contains("worn") && !io.value("worn").isBool()) return "\"rlv_folders\": \"worn\" must be true or false.";
      item.worn = io.value("worn").toBool(false);
      if (io.contains("object") && !io.value("object").isString()) return "\"rlv_folders\": \"object\" must be the name or key of an object of the run.";
      item.object = io.value("object").toString();
      out.items.push_back(item);
    }
  }
  if (o.contains("folders"))
  {
    if (!o.value("folders").isArray()) return "\"rlv_folders\": \"folders\" must be a list.";
    const QJsonArray folders = o.value("folders").toArray();
    if (folders.size() > RlvState::MAX_SHARED_FOLDERS) return QString("\"rlv_folders\": at most %1 folders.").arg(RlvState::MAX_SHARED_FOLDERS);
    for (const QJsonValue& v : folders)
    {
      if (!v.isObject()) return "\"rlv_folders\": every folder must be an object with \"name\".";
      RlvState::SharedFolder child;
      const QString problem = readSharedFolder(v.toObject(), child, depth + 1, false);
      if (!problem.isEmpty()) return problem;
      out.folders.push_back(child);
    }
  }
  return QString();
}

// an item's "object" may be an object name of the run: it becomes that object's key (the id the RLV state knows)
void resolveItemObjects(RlvState::SharedFolder& f, const QMap<QString, QString>& keyByName)
{
  for (RlvState::SharedItem& item : f.items)
    if (keyByName.contains(item.object)) item.object = keyByName.value(item.object);
  for (RlvState::SharedFolder& c : f.folders) resolveItemObjects(c, keyByName);
}

// job 23: "relay" of lsl_run: true, false, or {"mode": "auto"|"ask"|"deny", "answers": ["accept"|"decline", ...]}; empty when fine
QString readRelay(const QJsonValue& v, bool& on, RlvRelay::Settings& out)
{
  const QString shape = "\"relay\" must be true, false or {\"mode\": \"auto\", \"ask\" or \"deny\", \"answers\": [\"accept\" or \"decline\", ...]}.";
  if (v.isBool())
  {
    on = v.toBool();
    return QString();
  }
  if (!v.isObject()) return shape;
  const QJsonObject o = v.toObject();
  for (auto it = o.begin(); it != o.end(); ++it)
    if (it.key() != "mode" && it.key() != "answers") return "Relay: unknown field \"" + clip(it.key(), 40) + "\". Fields: mode, answers.";
  if (o.contains("mode") && (!o.value("mode").isString() || !RlvRelay::modeFromName(o.value("mode").toString(), out.mode)))
    return "Relay: \"mode\" must be \"auto\" (accept every object), \"ask\" (ask the avatar; the answers list answers) or \"deny\" (refuse every object).";
  if (o.contains("answers"))
  {
    if (out.mode != RlvRelay::Mode::Ask) return "Relay: \"answers\" is only for the mode \"ask\".";
    const QJsonArray list = o.value("answers").toArray();
    if (!o.value("answers").isArray() || list.size() > RlvRelay::MAX_ANSWERS)
      return QString("Relay: \"answers\" must be a list of at most %1 entries, each \"accept\" or \"decline\".").arg(RlvRelay::MAX_ANSWERS);
    for (const QJsonValue& a : list)
    {
      if (a.toString() != "accept" && a.toString() != "decline")
        return QString("Relay: \"answers\" must be a list of at most %1 entries, each \"accept\" or \"decline\".").arg(RlvRelay::MAX_ANSWERS);
      out.answers << a.toString();
    }
  }
  on = true;
  return QString();
}

// gap list 2, step 3: "region" of lsl_run: {name, corner, ground, water, day_length, time_of_day, unix_start, channel,
// land, agent_limit, product, parcels}; empty when fine
QString readRegion(const QJsonValue& v, RegionSettings& out)
{
  static const QStringList fields = {"name", "corner", "ground", "water", "day_length", "time_of_day", "unix_start", "channel", "land",
                                     "agent_limit", "product", "parcels"};
  if (!v.isObject()) return "\"region\" must be an object with any of " + fields.join(", ") + ".";
  const QJsonObject o = v.toObject();
  for (auto it = o.begin(); it != o.end(); ++it)
    if (!fields.contains(it.key())) return "Region: unknown field \"" + clip(it.key(), 40) + "\". Fields: " + fields.join(", ") + ".";
  auto number = [&](const char* field, double low, double high, double& value)
  {
    if (!o.contains(field)) return true;
    const double d = o.value(field).toDouble(std::nan(""));
    if (!o.value(field).isDouble() || !std::isfinite(d) || d < low || d > high) return false;
    value = d;
    return true;
  };
  if (o.contains("name"))
  {
    const QString name = o.value("name").toString();
    if (!o.value("name").isString() || name.size() > 35 || !validName(name)) return "Region: \"name\" must be text of 1 to 35 characters.";
    out.name = name;
  }
  if (o.contains("corner"))
  {
    const QJsonArray c = o.value("corner").toArray();
    bool ok = o.value("corner").isArray() && c.size() == 3;
    for (int k = 0; ok && k < 3; ++k)
    {
      const double d = c[k].toDouble(std::nan(""));
      ok = c[k].isDouble() && std::isfinite(d) && d == std::floor(d) && d >= 0.0 && d <= (k < 2 ? 16777216.0 : 0.0);
      if (ok) out.corner[k] = float(d);
    }
    if (!ok) return "Region: \"corner\" must be [x, y, 0] in whole metres, x and y 0 to 16777216.";
  }
  // 18 Dec 2026: the server channel (its version goes with it) and the kind of land
  if (o.contains("channel"))
  {
    QStringList names;
    bool found = false;
    for (const RegionSettings::Channel& c : RegionSettings::CHANNELS)
    {
      names << QString("\"%1\"").arg(c.name);
      if (o.value("channel").toString() == QLatin1String(c.name))
      {
        out.simChannel = c.name;
        out.simVersion = c.version;
        found = true;
      }
    }
    if (!found) return "Region: \"channel\" must be one of " + names.join(", ") + ".";
  }
  if (o.contains("land") && !out.setLand(o.value("land").toString()))
    return "Region: \"land\" must be \"mainland\" (44 avatars, 22500 land impact) or \"estate\" (Estate / Full Region 30k, 110 avatars).";
  // 19 Dec 2026: the product (after land, which also sets it, and before agent_limit: an Openspace takes 12 avatars)
  if (o.contains("product") && !out.setProduct(o.value("product").toString()))
    return "Region: \"product\" must be \"full\" (Estate / Full Region, 20000 land impact), \"full30k\" (30000), \"homestead\" (5000) or \"openspace\" (1000, 12 avatars).";
  // 19 Dec 2026, the owner's fourth chat log: the estate sets its own limit (110, 50, 40 and 12 were seen), so a test can
  // give it; after land, which sets agent_limit_max
  if (o.contains("agent_limit"))
  {
    const double d = o.value("agent_limit").toDouble(std::nan(""));
    if (!o.value("agent_limit").isDouble() || !std::isfinite(d) || d != std::floor(d) || d < 1.0 || d > out.agentLimitMax)
      return QString("Region: \"agent_limit\" must be a whole number of avatars, 1 to %1 (agent_limit_max).").arg(out.agentLimitMax);
    out.agentLimit = int(d);
  }
  // 19 Dec 2026: several parcels (parcels.h)
  if (o.contains("parcels"))
  {
    const QString problem = Parcels::read(o.value("parcels"), out.parcels);
    if (!problem.isEmpty()) return problem;
  }
  double ground = out.ground, water = out.water, day = out.dayLength, time = out.timeOfDay, start = double(out.unixStart);
  if (!number("ground", 0.0, 4096.0, ground)) return "Region: \"ground\" must be the ground height in metres, 0 to 4096.";
  if (!number("water", 0.0, 4096.0, water)) return "Region: \"water\" must be the water height in metres, 0 to 4096.";
  if (!number("day_length", 60.0, 2592000.0, day)) return "Region: \"day_length\" must be the seconds of one day, 60 to 2592000.";
  if (!number("time_of_day", 0.0, 2592000.0, time) || time >= day)
    return "Region: \"time_of_day\" must be the seconds since the region's midnight at the start, 0 up to (not including) day_length.";
  if (!number("unix_start", 0.0, 2000000000.0, start) || start != std::floor(start))
    return "Region: \"unix_start\" must be the UTC time at the start in whole seconds since 1970, 0 to 2000000000.";
  out.ground = float(ground);
  out.water = float(water);
  out.dayLength = day;
  out.timeOfDay = time;
  out.unixStart = qint64(start);
  return QString();
}

// step 19: a list of keys (at most 64) in field "field" of o; empty when fine
QString readKeyList(const QJsonObject& o, const char* field, const QString& where, QStringList& out)
{
  const QString message = where + QString("\"%1\" must be a list of at most 64 keys, each 1 to 36 letters, digits or \"-\".").arg(field);
  if (!o.value(field).isArray()) return message;
  const QJsonArray list = o.value(field).toArray();
  if (list.size() > 64) return message;
  for (const QJsonValue& item : list)
  {
    if (!item.isString() || !validKey(item.toString())) return message;
    if (!out.contains(item.toString())) out.append(item.toString());
  }
  return QString();
}

// step 19: "experience" of lsl_run: {key, name, owner, group, state, members, blocked, store, store_enabled, quota}; empty when fine.
// Giving it puts every script of the world into that experience.
QString readExperience(const QJsonValue& v, ExperienceState& out)
{
  static const QStringList fields = {"key", "name", "owner", "group", "state", "members", "blocked", "store", "store_enabled", "quota"};
  static const int MAX_PAIRS = 1000;
  const QString where = "Experience: ";
  if (!v.isObject()) return "\"experience\" must be an object with any of " + fields.join(", ") + ".";
  const QJsonObject o = v.toObject();
  for (auto it = o.begin(); it != o.end(); ++it)
    if (!fields.contains(it.key())) return where + "unknown field \"" + clip(it.key(), 40) + "\". Fields: " + fields.join(", ") + ".";
  out = ExperienceState();
  out.present = true;
  for (const char* field : {"key", "owner", "group"})
    if (o.contains(field) && (!o.value(field).isString() || !validKey(o.value(field).toString())))
      return where + QString("\"%1\" must be a key: 1 to 36 letters, digits or \"-\".").arg(field);
  if (o.contains("key")) out.key = o.value("key").toString();
  if (o.contains("owner")) out.owner = o.value("owner").toString();
  if (o.contains("group")) out.group = o.value("group").toString();
  if (o.contains("name"))
  {
    if (!o.value("name").isString() || !validName(o.value("name").toString())) return where + "\"name\" must be text of 1 to 63 characters.";
    out.name = o.value("name").toString();
  }
  if (o.contains("state"))
  {
    const QString state = o.value("state").toString();
    if (!o.value("state").isString() || (state != "enabled" && state != "disabled" && state != "suspended"))
      return where + "\"state\" must be \"enabled\", \"disabled\" or \"suspended\" (default enabled).";
    out.state = state == "disabled" ? ExperienceState::Disabled : (state == "suspended" ? ExperienceState::Suspended : ExperienceState::None);
  }
  for (const char* field : {"members", "blocked"})
    if (o.contains(field))
    {
      const QString problem = readKeyList(o, field, where, field[0] == 'm' ? out.members : out.blocked);
      if (!problem.isEmpty()) return problem;
    }
  for (const QString& key : out.members)
    if (out.blocked.contains(key)) return where + "the avatar " + clip(key, 36) + " is in both \"members\" and \"blocked\".";
  if (o.contains("store_enabled"))
  {
    if (!o.value("store_enabled").isBool()) return where + "\"store_enabled\" must be true or false.";
    out.storeEnabled = o.value("store_enabled").toBool();
  }
  if (o.contains("quota"))
  {
    int quota = 0;
    if (!wholeNumber(o.value("quota"), 1, double(ExperienceState::DEFAULT_QUOTA), quota))
      return where + QString("\"quota\" must be the bytes the store may hold, a whole number from 1 to %1.").arg(ExperienceState::DEFAULT_QUOTA);
    out.quota = quota;
  }
  if (o.contains("store"))
  {
    if (!o.value("store").isObject()) return where + "\"store\" must be an object of key and value pairs, each value text.";
    const QJsonObject store = o.value("store").toObject();
    if (store.size() > MAX_PAIRS) return where + QString("\"store\" holds at most %1 pairs.").arg(MAX_PAIRS);
    for (auto it = store.begin(); it != store.end(); ++it)
    {
      const int keyBytes = it.key().toUtf8().size();
      if (keyBytes < 1 || keyBytes > ExperienceState::MAX_KEY_BYTES)
        return where + QString("a key of \"store\" must be 1 to %1 bytes (UTF-8).").arg(ExperienceState::MAX_KEY_BYTES);
      if (!it.value().isString() || it.value().toString().toUtf8().size() > ExperienceState::MAX_VALUE_BYTES)
        return where + QString("the value of \"%1\" in \"store\" must be text of at most %2 bytes (UTF-8).").arg(clip(it.key(), 40)).arg(ExperienceState::MAX_VALUE_BYTES);
      out.store.insert(it.key(), it.value().toString());
    }
    if (out.used() > out.quota) return where + "\"store\" is larger than \"quota\".";
  }
  return QString();
}

// step 19: "estate" of lsl_run: {owner, managers, allowed_agents, allowed_groups, banned_agents, mainland}; empty when fine
QString readEstate(const QJsonValue& v, EstateState& out)
{
  static const QStringList fields = {"owner", "managers", "allowed_agents", "allowed_groups", "banned_agents", "mainland"};
  const QString where = "Estate: ";
  if (!v.isObject()) return "\"estate\" must be an object with any of " + fields.join(", ") + ".";
  const QJsonObject o = v.toObject();
  for (auto it = o.begin(); it != o.end(); ++it)
    if (!fields.contains(it.key())) return where + "unknown field \"" + clip(it.key(), 40) + "\". Fields: " + fields.join(", ") + ".";
  out = EstateState();
  if (o.contains("owner"))
  {
    if (!o.value("owner").isString() || !validKey(o.value("owner").toString()))
      return where + "\"owner\" must be a key: 1 to 36 letters, digits or \"-\" (the estate owner; default: the owner of the world).";
    out.owner = o.value("owner").toString();
  }
  if (o.contains("managers"))
  {
    const QString problem = readKeyList(o, "managers", where, out.managers);
    if (!problem.isEmpty()) return problem;
  }
  if (o.contains("allowed_agents"))
  {
    const QString problem = readKeyList(o, "allowed_agents", where, out.allowedAgents);
    if (!problem.isEmpty()) return problem;
  }
  if (o.contains("allowed_groups"))
  {
    const QString problem = readKeyList(o, "allowed_groups", where, out.allowedGroups);
    if (!problem.isEmpty()) return problem;
  }
  if (o.contains("banned_agents"))
  {
    const QString problem = readKeyList(o, "banned_agents", where, out.bannedAgents);
    if (!problem.isEmpty()) return problem;
  }
  if (o.contains("mainland"))
  {
    if (!o.value("mainland").isBool()) return where + "\"mainland\" must be true or false (a mainland region: llManageEstateAccess does not work there).";
    out.mainland = o.value("mainland").toBool();
  }
  return QString();
}

// step 9b-9: "http" of lsl_run: canned replies to llHTTPRequest, [{url, method, status, body}]; empty when fine
QString readHttp(const QJsonValue& v, std::vector<HttpReply>& out)
{
  static const int MAX_URL_CHARS = 2048;
  static const int MAX_BODY_CHARS = 65536;
  if (!v.isArray()) return "\"http\" must be a list of canned replies, each {\"url\", \"method\", \"status\", \"body\", \"delay\"}.";
  const QJsonArray list = v.toArray();
  if (list.size() > Sandbox::MAX_HTTP_REPLIES) return QString("\"http\" holds at most %1 canned replies.").arg(Sandbox::MAX_HTTP_REPLIES);
  static const QStringList fields = {"url", "method", "status", "body", "delay"};
  for (int i = 0; i < list.size(); ++i)
  {
    const QString where = QString("HTTP reply %1: ").arg(i + 1);
    if (!list[i].isObject()) return where + "must be an object with a url.";
    const QJsonObject o = list[i].toObject();
    for (auto it = o.begin(); it != o.end(); ++it)
      if (!fields.contains(it.key())) return where + "unknown field \"" + clip(it.key(), 40) + "\". Fields: " + fields.join(", ") + ".";
    HttpReply r;
    if (!o.value("url").isString() || o.value("url").toString().isEmpty() || o.value("url").toString().size() > MAX_URL_CHARS)
      return where + QString("\"url\" must be text of 1 to %1 characters: the exact URL, or a prefix ending in * (\"*\" alone answers every URL).").arg(MAX_URL_CHARS);
    r.url = o.value("url").toString();
    if (o.contains("method"))
    {
      const QString method = o.value("method").toString().toUpper();
      if (!o.value("method").isString() || (method != "GET" && method != "POST" && method != "PUT" && method != "DELETE"))
        return where + "\"method\" must be GET, POST, PUT or DELETE (omit it to answer every method).";
      r.method = method;
    }
    if (o.contains("status") && !wholeNumber(o.value("status"), 100, 599, r.status))
      return where + "\"status\" must be a whole number from 100 to 599 (default 200).";
    if (o.contains("body"))
    {
      if (!o.value("body").isString() || o.value("body").toString().size() > MAX_BODY_CHARS)
        return where + QString("\"body\" must be text of at most %1 characters.").arg(MAX_BODY_CHARS);
      r.body = o.value("body").toString();
    }
    if (o.contains("delay"))
    {
      r.delay = o.value("delay").toDouble(-1.0);
      if (!o.value("delay").isDouble() || !std::isfinite(r.delay) || r.delay < 0.0 || r.delay > HttpReply::MAX_DELAY)
        return where + QString("\"delay\" must be the simulated seconds until the reply comes, 0 to %1 (from %2 on it never comes and the request gets status 499 after %2 seconds).")
                         .arg(HttpReply::MAX_DELAY).arg(HttpReply::HTTP_TIMEOUT);
    }
    out.push_back(r);
  }
  return QString();
}

// Anafin HUD test: "transfers" of lsl_run: how the llTransferLindenDollars calls are answered, in call order,
// [{result, delay}]; empty when fine
QString readTransfers(const QJsonValue& v, std::vector<TransferPlan>& out)
{
  QStringList results = {"ok", "none"};
  for (const char* failure : TransferPlan::FAILURES) results << failure;
  if (!v.isArray()) return "\"transfers\" must be a list of answers to llTransferLindenDollars, each {\"result\", \"delay\"}.";
  const QJsonArray list = v.toArray();
  if (list.size() > TransferPlan::MAX_PLANS) return QString("\"transfers\" holds at most %1 answers.").arg(TransferPlan::MAX_PLANS);
  static const QStringList fields = {"result", "delay"};
  for (int i = 0; i < list.size(); ++i)
  {
    const QString where = QString("Transfer %1: ").arg(i + 1);
    if (!list[i].isObject()) return where + "must be an object with result and/or delay.";
    const QJsonObject o = list[i].toObject();
    for (auto it = o.begin(); it != o.end(); ++it)
      if (!fields.contains(it.key())) return where + "unknown field \"" + clip(it.key(), 40) + "\". Fields: " + fields.join(", ") + ".";
    TransferPlan plan;
    if (o.contains("result"))
    {
      if (!o.value("result").isString() || !results.contains(o.value("result").toString()))
        return where + "\"result\" must be one of " + results.join(", ") + " (default ok; none: no transaction_result comes).";
      plan.result = o.value("result").toString();
    }
    if (o.contains("delay"))
    {
      const double d = o.value("delay").toDouble(std::nan(""));
      if (!o.value("delay").isDouble() || !std::isfinite(d) || d < 0.0 || d > TransferPlan::MAX_DELAY)
        return where + QString("\"delay\" must be the simulated seconds until transaction_result comes, 0 to %1 (default 0).").arg(TransferPlan::MAX_DELAY);
      plan.delay = d;
    }
    out.push_back(plan);
  }
  return QString();
}

// Anafin HUD test, gaps 4 and 6: one answer {result, delay} of the permissions or replies option; empty when fine
QString readAnswer(const QJsonValue& v, const QString& where, const QStringList& results, const QString& comes, AnswerPlan& plan)
{
  if (!v.isObject()) return where + "must be an object with result and/or delay.";
  const QJsonObject o = v.toObject();
  static const QStringList fields = {"result", "delay"};
  for (auto it = o.begin(); it != o.end(); ++it)
    if (!fields.contains(it.key())) return where + "unknown field \"" + clip(it.key(), 40) + "\". Fields: " + fields.join(", ") + ".";
  if (o.contains("result"))
  {
    if (!o.value("result").isString() || !results.contains(o.value("result").toString()))
      return where + "\"result\" must be one of " + results.join(", ") + " (default " + results.first() + "; none: no answer comes).";
    plan.result = o.value("result").toString();
  }
  if (o.contains("delay"))
  {
    const double d = o.value("delay").toDouble(std::nan(""));
    if (!o.value("delay").isDouble() || !std::isfinite(d) || d < 0.0 || d > AnswerPlan::MAX_DELAY)
      return where + QString("\"delay\" must be the simulated seconds until %1, 0 to %2 (default 0).").arg(comes).arg(AnswerPlan::MAX_DELAY);
    if (plan.result == "none") return where + "\"delay\" cannot be used with result none (no answer comes).";
    plan.delay = d;
  }
  return QString();
}

// "permissions" of lsl_run: how the owner answers llRequestPermissions, in call order, [{result, delay}]; empty when fine
QString readPermissions(const QJsonValue& v, AnswerPlans& out)
{
  if (!v.isArray()) return "\"permissions\" must be a list of the owner's answers to llRequestPermissions, each {\"result\", \"delay\"}.";
  const QJsonArray list = v.toArray();
  if (list.size() > AnswerPlan::MAX_PLANS) return QString("\"permissions\" holds at most %1 answers.").arg(AnswerPlan::MAX_PLANS);
  for (int i = 0; i < list.size(); ++i)
  {
    AnswerPlan plan;
    const QString problem = readAnswer(list[i], QString("Permission answer %1: ").arg(i + 1), {"grant", "deny", "none"}, "the owner answers", plan);
    if (!problem.isEmpty()) return problem;
    out.list.push_back(plan);
  }
  return QString();
}

// "replies" of lsl_run: {rlv, dataserver}, each one answer {result, delay} for every reply of that kind, or a list of
// answers in call order; empty when fine
QString readReplies(const QJsonValue& v, AnswerPlans& rlv, AnswerPlans& dataserver)
{
  static const QStringList kinds = {"rlv", "dataserver"};
  if (!v.isObject()) return "\"replies\" must be an object with rlv and/or dataserver.";
  const QJsonObject o = v.toObject();
  for (auto it = o.begin(); it != o.end(); ++it)
    if (!kinds.contains(it.key())) return "\"replies\": unknown kind \"" + clip(it.key(), 40) + "\". Kinds: " + kinds.join(", ") + ".";
  for (const QString& kind : kinds)
  {
    if (!o.contains(kind)) continue;
    AnswerPlans& plans = kind == "rlv" ? rlv : dataserver;
    const QString what = kind == "rlv" ? "the RLV viewer's reply comes" : "the dataserver reply comes";
    const QJsonValue value = o.value(kind);
    if (value.isObject())
    {
      plans.every = true;
      const QString problem = readAnswer(value, "\"replies\" " + kind + ": ", {"ok", "none"}, what, plans.all);
      if (!problem.isEmpty()) return problem;
      continue;
    }
    if (!value.isArray())
      return "\"replies\" " + kind + ": must be one answer {\"result\", \"delay\"} for every reply, or a list of answers in call order.";
    const QJsonArray list = value.toArray();
    if (list.size() > AnswerPlan::MAX_PLANS) return QString("\"replies\" %1: holds at most %2 answers.").arg(kind).arg(AnswerPlan::MAX_PLANS);
    for (int i = 0; i < list.size(); ++i)
    {
      AnswerPlan plan;
      const QString problem = readAnswer(list[i], QString("\"replies\" %1, answer %2: ").arg(kind).arg(i + 1), {"ok", "none"}, what, plan);
      if (!problem.isEmpty()) return problem;
      plans.list.push_back(plan);
    }
  }
  return QString();
}

// step 9b-1: "description", "scale" and "start_parameter" of an object (and, step 9b-4, "inventory"; "creator"); empty when fine
QString readObjectState(const QJsonObject& o, const QString& where, ObjectSpec& spec)
{
  if (o.contains("description"))
  {
    if (!o.value("description").isString() || o.value("description").toString().size() > 127)
      return where + "\"description\" must be text of at most 127 characters (what llGetObjectDesc answers).";
    spec.description = o.value("description").toString();
  }
  if (o.contains("scale"))
  {
    const QJsonArray p = o.value("scale").toArray();
    bool ok = o.value("scale").isArray() && p.size() == 3;
    for (int i = 0; ok && i < 3; ++i)
    {
      const double v = p[i].toDouble(std::nan(""));
      ok = p[i].isDouble() && std::isfinite(v) && v >= 0.001 && v <= 64.0;
      if (ok) spec.scale[i] = float(v);
    }
    if (!ok) return where + "\"scale\" must be [x, y, z] in metres, each 0.001 to 64 (what llGetScale answers).";
  }
  if (o.contains("start_parameter") && !wholeNumber(o.value("start_parameter"), -2147483648.0, 2147483647.0, spec.startParameter))
    return where + "\"start_parameter\" must be a whole number (what llGetStartParameter answers; 0 when rezzed by an avatar).";
  if (o.contains("creator"))
  {
    // 6 Dec script checker list, item 6: who made the object, so a script that checks llGetCreator (a copy guard, a
    // serial number tied to its maker) can be tested without a stand-in; default the object's owner
    if (!o.value("creator").isString() || !validKey(o.value("creator").toString()))
      return where + "\"creator\" must be a key: 1 to 36 letters, digits or \"-\" (who made the object, as llGetCreator answers).";
    spec.creatorKey = o.value("creator").toString();
  }
  if (o.contains("inventory")) return readInventory(o.value("inventory"), where, spec.inventory);
  return QString();
}


// Pingle-Works report after WP-14: "start_delay" of a script, an object or a one-script run: the simulated seconds
// until the script starts, as a script that is loaded into an object (or rezzed with it) starts a moment later in
// Second Life. Until then it gets no events (they are dropped, as for a script that does not run yet).
QString readStartDelay(const QJsonObject& o, const QString& where, double& out)
{
  if (!o.contains("start_delay")) return QString();
  const double d = o.value("start_delay").toDouble(std::nan(""));
  if (!o.value("start_delay").isDouble() || !std::isfinite(d) || d < 0.0 || d > Sandbox::MAX_START_DELAY)
    return where + QString("\"start_delay\" must be the simulated seconds before the script starts, 0 to %1.").arg(Sandbox::MAX_START_DELAY);
  out = d;
  return QString();
}

QString readObject(const QJsonObject& o, const QString& where, ObjectSpec& spec, std::vector<ScriptSource>& scripts)
{
  static const QStringList known = {"name", "source", "language", "scripts", "prims", "key", "owner", "owner_name", "position", "attached",
                                     "description", "scale", "start_parameter", "inventory", "meshes", "linkset_data", "running", "start_delay",
                                     "copy", "modify", "transfer", "next_owner", "creator", "stays"};
  for (auto it = o.begin(); it != o.end(); ++it)
    if (!known.contains(it.key())) return where + "unknown field \"" + clip(it.key(), 40) + "\". Fields: " + known.join(", ") + ".";
  if (!o.value("name").isString() || !validName(o.value("name").toString()))
    return where + "\"name\" must be text of 1 to 63 characters (the object's name, as llGetObjectName gives it).";
  {
    const QString problem = readPerms(o, where, spec.perms);   // WP-09 parts 3 and 4
    if (!problem.isEmpty()) return problem;
  }
  spec.name = o.value("name").toString();
  if (o.contains("prims") && !wholeNumber(o.value("prims"), 1, Sandbox::MAX_PRIMS, spec.prims))
    return where + QString("\"prims\" must be a whole number from 1 to %1 (how many prims the object has).").arg(Sandbox::MAX_PRIMS);
  if (o.contains("source") && o.contains("scripts"))
    return where + "give either \"source\" (one script) or \"scripts\" (several scripts), not both.";
  if (o.contains("language") && o.contains("scripts"))
    return where + "with \"scripts\", give \"language\" to each script, not to the object.";
  if (o.contains("start_delay") && o.contains("scripts"))
    return where + "with \"scripts\", give \"start_delay\" to each script, not to the object.";
  if (o.contains("running") && o.contains("scripts"))
    return where + "\"running\" belongs to \"source\" (one script); with \"scripts\" give it in each script.";
  if (o.contains("linkset_data"))
  {
    const QString problem = readLinksetPairs(o.value("linkset_data"), where, spec.linksetData);
    if (!problem.isEmpty()) return problem;
  }
  if (o.contains("scripts"))
  {
    if (!o.value("scripts").isArray()) return where + "\"scripts\" must be a list of scripts, each with name and source.";
    const QJsonArray list = o.value("scripts").toArray();
    if (list.isEmpty() || list.size() > Sandbox::MAX_SCRIPTS_PER_OBJECT)
      return where + QString("\"scripts\" must hold 1 to %1 scripts%2").arg(Sandbox::MAX_SCRIPTS_PER_OBJECT).arg(Sandbox::GUARD_NOTE);
    int highest = 1;
    for (int i = 0; i < list.size(); ++i)
    {
      const QString at = where + QString("script %1: ").arg(i + 1);
      if (!list[i].isObject()) return at + "must be an object with name and source.";
      const QJsonObject e = list[i].toObject();
      static const QStringList fields = {"name", "source", "link", "running", "start_delay", "language", "copy", "modify", "transfer", "next_owner"};
      for (auto it = e.begin(); it != e.end(); ++it)
        if (!fields.contains(it.key())) return at + "unknown field \"" + clip(it.key(), 40) + "\". Fields: " + fields.join(", ") + ".";
      if (e.contains("running") && !e.value("running").isBool()) return at + "\"running\" must be true or false.";
      ScriptSource script;
      // 8 Dec 2026 (sandbox gap item 3): the script's own permissions; without them it has the object's
      if (e.contains("copy") || e.contains("modify") || e.contains("transfer") || e.contains("next_owner"))
      {
        const QString problem = readPerms(e, at, script.perms);
        if (!problem.isEmpty()) return problem;
        script.hasPerms = true;
      }
      script.running = e.value("running").toBool(true);
      const QString languageProblem = readLanguage(e, at, script.slua);
      if (!languageProblem.isEmpty()) return languageProblem;
      const QString delayProblem = readStartDelay(e, at, script.startDelay);
      if (!delayProblem.isEmpty()) return delayProblem;
      if (!e.value("name").isString() || !validName(e.value("name").toString()))
        return at + "\"name\" must be text of 1 to 63 characters (the script's name, as llGetScriptName gives it).";
      script.name = e.value("name").toString();
      if (!e.value("source").isString()) return at + "missing \"source\": the script as text.";
      script.source = e.value("source").toString();
      if (script.source.size() > Lexer::MAX_SOURCE_CHARS) return at + QString("\"source\" is too long (at most %1 characters).").arg(Lexer::MAX_SOURCE_CHARS);
      if (e.contains("link") && !wholeNumber(e.value("link"), 1, Sandbox::MAX_PRIMS, script.link))
        return at + QString("\"link\" must be a whole number from 1 to %1 (the prim the script is in; 1 is the root).").arg(Sandbox::MAX_PRIMS);
      for (const ScriptSource& other : scripts)
        if (other.name == script.name) return at + "two scripts are named \"" + clip(script.name, 63) + "\"; each script of an object needs its own name.";
      highest = qMax(highest, script.link);
      scripts.push_back(script);
    }
    if (!o.contains("prims")) spec.prims = highest;
    else if (highest > spec.prims)
      return where + QString("a script is in link %1, but \"prims\" is %2.").arg(highest).arg(spec.prims);
  }
  else
  {
    if (!o.value("source").isString()) return where + "missing \"source\": the object's LSL script as text (or \"scripts\" for several).";
    ScriptSource script;
    script.source = o.value("source").toString();
    const QString languageProblem = readLanguage(o, where, script.slua);
    if (!languageProblem.isEmpty()) return languageProblem;
    if (script.source.size() > Lexer::MAX_SOURCE_CHARS) return where + QString("\"source\" is too long (at most %1 characters).").arg(Lexer::MAX_SOURCE_CHARS);
    if (o.contains("running") && !o.value("running").isBool()) return where + "\"running\" must be true or false.";
    script.running = o.value("running").toBool(true);
    const QString delayProblem = readStartDelay(o, where, script.startDelay);
    if (!delayProblem.isEmpty()) return delayProblem;
    scripts.push_back(script);
  }
  for (const char* field : {"key", "owner"})
    if (o.contains(field) && (!o.value(field).isString() || !validKey(o.value(field).toString())))
      return where + "\"" + field + "\" must be a key: 1 to 36 letters, digits or \"-\".";
  spec.key = o.value("key").toString();
  spec.ownerKey = o.value("owner").toString();
  if (o.contains("owner_name"))
  {
    if (!o.value("owner_name").isString() || !validName(o.value("owner_name").toString()))
      return where + "\"owner_name\" must be text of 1 to 63 characters.";
    if (spec.ownerKey.isEmpty()) return where + "\"owner_name\" needs \"owner\" (the owner's key).";
    spec.ownerName = o.value("owner_name").toString();
  }
  if (o.contains("position"))
  {
    const QJsonArray p = o.value("position").toArray();
    bool ok = o.value("position").isArray() && p.size() == 3;
    for (int i = 0; ok && i < 3; ++i)
    {
      const double v = p[i].toDouble(std::nan(""));
      ok = p[i].isDouble() && std::isfinite(v) && v >= 0.0 && v <= (i < 2 ? 256.0 : 4096.0);
      if (ok) spec.position[i] = float(v);
    }
    if (!ok) return where + "\"position\" must be [x, y, z] in metres: x and y 0 to 256, z 0 to 4096.";
  }
  if (o.contains("attached") && !wholeNumber(o.value("attached"), 0, Sandbox::MAX_ATTACH_POINT, spec.attached))
    return where + QString("\"attached\" must be an attachment point from 1 to %1, or 0 (not attached).").arg(Sandbox::MAX_ATTACH_POINT);
  if (o.contains("stays"))
  {
    // OpenCollar test round 3 (19 Dec 2026): the object stays in its region when the owner crosses or teleports away
    if (!o.value("stays").isBool()) return where + "\"stays\" must be true or false (true: the rezzed object stays in its region when the owner crosses or teleports away).";
    spec.stays = o.value("stays").toBool();
    if (spec.stays && spec.attached > 0) return where + "\"stays\" is only for a rezzed object: a worn object always goes with its avatar.";
  }
  if (o.contains("meshes"))
  {
    // WP-10 B2: [{"link": 1, "faces": 3}, ...], the prims that are meshes and their faces (one per material)
    const QString help = QString("\"meshes\" must be a list of {\"link\": 1 to %1, \"faces\": 1 to %2}, one for each prim that is a mesh.")
                           .arg(spec.prims).arg(PrimState::MAX_FACES);
    if (!o.value("meshes").isArray() || o.value("meshes").toArray().size() > spec.prims) return where + help;
    for (const QJsonValue& v : o.value("meshes").toArray())
    {
      if (!v.isObject()) return where + help;
      const QJsonObject e = v.toObject();
      for (auto it = e.begin(); it != e.end(); ++it)
        if (it.key() != "link" && it.key() != "faces") return where + help;
      ObjectSpec::Mesh mesh;
      if (!wholeNumber(e.value("link"), 1, spec.prims, mesh.link) || !wholeNumber(e.value("faces"), 1, PrimState::MAX_FACES, mesh.faces))
        return where + help;
      for (const ObjectSpec::Mesh& other : spec.meshes)
        if (other.link == mesh.link) return where + QString("\"meshes\" names link %1 twice.").arg(mesh.link);
      spec.meshes.push_back(mesh);
    }
  }
  return readObjectState(o, where, spec);
}

} // namespace detail
} // namespace Control
} // namespace lsl
