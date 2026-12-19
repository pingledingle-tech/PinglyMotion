/*
 * PinglyMotion Script Lab - the control command lsl_run: reading its request (inputs and inventories)
 *
 * The readers of the inputs, item contents and inventories of an lsl_run request, and the small checks the
 * other readers share (control_internal.h); control_read_world.cpp reads the rest, control.cpp runs the request.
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

bool wholeNumber(const QJsonValue& v, double low, double high, int& out)
{
  if (!v.isDouble()) return false;
  const double d = v.toDouble();
  if (!std::isfinite(d) || d != std::floor(d) || d < low || d > high) return false;
  out = int(d);
  return true;
}

bool validKey(const QString& key)
{
  if (key.isEmpty() || key.size() > 36) return false;
  for (const QChar c : key)
    if (!(c.isDigit() || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-')) return false;
  return true;
}

bool validName(const QString& name)
{
  if (name.trimmed().isEmpty() || name.size() > 63) return false;
  for (const QChar c : name)
    if (c.category() == QChar::Other_Control) return false;
  return true;
}

// the "change" of a changed input (step 9b-2): a name ("inventory", "CHANGED_OWNER", any case), a list of
// names, or the flags as a whole number; gives the CHANGED_* flags added together
QString readChange(const QJsonValue& v, int& flags)
{
  static const QString message = "\"change\" must be a name such as \"inventory\", \"allowed_drop\", \"color\", \"shape\", \"scale\", \"texture\", \"link\", "
                                 "\"owner\", \"region\", \"teleport\", \"region_start\", \"media\" or \"render_material\" (or \"CHANGED_OWNER\" and so on), "
                                 "a list of names, or the flags as a whole number.";
  static const QStringList names = {"INVENTORY", "ALLOWED_DROP", "COLOR", "SHAPE", "SCALE", "TEXTURE", "LINK", "OWNER", "REGION",
                                    "TELEPORT", "REGION_START", "MEDIA", "RENDER_MATERIAL"};
  auto flagOf = [](const QString& text) -> int
  {
    QString name = text.trimmed().toUpper();
    if (name.startsWith("CHANGED_")) name = name.mid(8);
    if (!names.contains(name)) return 0;
    const BuiltinConstant* c = Builtins::constant("CHANGED_" + name);
    return c ? c->value.i : 0;
  };
  int all = 0;
  for (const QString& n : names) all |= flagOf(n);
  flags = 0;
  if (v.isString())
  {
    flags = flagOf(v.toString());
    return flags != 0 ? QString() : message;
  }
  if (v.isArray())
  {
    const QJsonArray list = v.toArray();
    if (list.isEmpty() || list.size() > 16) return message;
    for (const QJsonValue& item : list)
    {
      const int f = item.isString() ? flagOf(item.toString()) : 0;
      if (f == 0) return message;
      flags |= f;
    }
    return QString();
  }
  if (!wholeNumber(v, 1, all, flags) || (flags & ~all) != 0) { flags = 0; return message; }
  return QString();
}

// the "levels" or "edges" of a control input (step 9b-6): a name (forward, back, left, right, up, down, rot_left,
// rot_right, lbutton, ml_lbutton; also CONTROL_FWD and so on), a list of names, or the flags as a whole number
QString readControls(const QJsonValue& v, const QString& field, int& flags)
{
  static const QString names = "forward, back, left, right, up, down, rot_left, rot_right, lbutton or ml_lbutton";
  const QString message = "\"" + field + "\" must be a name (" + names + "; also CONTROL_FWD and so on), a list of names, or the flags as a whole number.";
  static const QStringList list = {"FWD", "BACK", "LEFT", "RIGHT", "UP", "DOWN", "ROT_LEFT", "ROT_RIGHT", "LBUTTON", "ML_LBUTTON"};
  auto flagOf = [](const QString& text) -> int
  {
    QString name = text.trimmed().toUpper();
    if (name.startsWith("CONTROL_")) name = name.mid(8);
    if (name == "FORWARD") name = "FWD";
    if (!list.contains(name)) return 0;
    return Builtins::constant("CONTROL_" + name)->value.i;
  };
  int all = 0;
  for (const QString& n : list) all |= flagOf(n);
  flags = 0;
  if (v.isString())
  {
    flags = flagOf(v.toString());
    return flags != 0 ? QString() : message;
  }
  if (v.isArray())
  {
    const QJsonArray items = v.toArray();
    if (items.isEmpty() || items.size() > 16) return message;
    for (const QJsonValue& item : items)
    {
      const int f = item.isString() ? flagOf(item.toString()) : 0;
      if (f == 0) return message;
      flags |= f;
    }
    return QString();
  }
  if (!wholeNumber(v, 0, all, flags) || (flags & ~all) != 0) { flags = 0; return message; }
  return QString();
}

// a vector field [x, y, z]: three finite numbers, each within low..high; false when not
bool readVector3(const QJsonValue& v, double low, double high, float out[3])
{
  if (!v.isArray()) return false;
  const QJsonArray p = v.toArray();
  if (p.size() != 3) return false;
  for (int i = 0; i < 3; ++i)
  {
    const double d = p[i].toDouble(std::nan(""));
    if (!p[i].isDouble() || !std::isfinite(d) || d < low || d > high) return false;
    out[i] = float(d);
  }
  return true;
}

// second gap list, step 6, part 2: the fields of the collision-family inputs (collision, land_collision, moving,
// at_target, not_at_target); empty when fine
QString readCollisionFamily(const QJsonObject& o, const QString& where, SandboxInput& in)
{
  static const double MAX_COORD = 65536.0;
  const bool family = in.type == "collision" || in.type == "land_collision" || in.type == "moving";
  if (o.contains("phase"))
  {
    if (!family) return where + "\"phase\" is only for collision, land_collision and moving.";
    if (!o.value("phase").isString()) return where + "\"phase\" must be text.";
    in.stage = o.value("phase").toString();
    if (in.stage != "start" && in.stage != "end")
      return where + "\"phase\" must be \"start\" or \"end\"" + (in.type == "land_collision" || in.type == "collision" ? QString(" (leave it out for the continuous %1).").arg(in.type) : QString("."));
  }
  else if (in.type == "moving")
    return where + QString("a %1 input needs \"phase\": \"start\" or \"end\".").arg(in.type);
  if (o.contains("pos"))
  {
    if (in.type != "land_collision") return where + "\"pos\" is only for land_collision (the event's own vector argument).";
    if (!readVector3(o.value("pos"), -MAX_COORD, MAX_COORD, in.pos))
      return where + "\"pos\" must be [x, y, z], three numbers (the land_collision event's own vector argument).";
  }
  else if (in.type == "land_collision")
    return where + "a land_collision input needs \"pos\": [x, y, z] (the event's own vector argument).";
  if (in.type == "at_target")
  {
    if (!o.contains("tnum") || !wholeNumber(o.value("tnum"), 0, 2147483647.0, in.tnum))
      return where + "an at_target input needs \"tnum\": the target number, a whole number from 0 (llTarget's return value).";
    if (!o.contains("targetpos") || !readVector3(o.value("targetpos"), -MAX_COORD, MAX_COORD, in.targetpos))
      return where + "an at_target input needs \"targetpos\": [x, y, z] (the target position given to llTarget).";
    if (!o.contains("ourpos") || !readVector3(o.value("ourpos"), -MAX_COORD, MAX_COORD, in.ourpos))
      return where + "an at_target input needs \"ourpos\": [x, y, z] (where the object is now).";
  }
  else
    for (const char* field : {"tnum", "targetpos", "ourpos"})
      if (o.contains(field)) return where + "\"" + field + "\" is only for at_target.";
  return QString();
}

// gap list 2, step 4: the fields of money (amount), http_request (url, method, body, headers) and email (address,
// subject, body); empty when fine
QString readMoneyWebMail(const QJsonObject& o, const QString& where, SandboxInput& in)
{
  static const int MAX_URL_CHARS = 2048;
  static const int MAX_HTTP_BODY_CHARS = 16384;
  static const int MAX_EMAIL_CHARS = 4096;
  static const int MAX_HEADERS = 32;
  for (const char* field : {"url", "method", "body", "address", "subject"})
    if (o.contains(field) && !o.value(field).isString()) return where + "\"" + field + "\" must be text.";
  if (in.type == "money")
  {
    if (!o.contains("amount") || !wholeNumber(o.value("amount"), 1, 2147483647.0, in.amount))
      return where + "a money input needs \"amount\": the L$ paid, a whole number from 1 to 2147483647.";
  }
  else if (o.contains("amount")) return where + "\"amount\" is only for money.";
  if (in.type == "http_request")
  {
    if (o.contains("url"))
    {
      in.url = o.value("url").toString();
      if (in.url.isEmpty() || in.url.size() > MAX_URL_CHARS)
        return where + QString("\"url\" must be text of 1 to %1 characters: a URL a script got, with any path and query (leave it out for the object's newest URL).").arg(MAX_URL_CHARS);
    }
    if (o.contains("method"))
    {
      in.method = o.value("method").toString().toUpper();
      if (in.method != "GET" && in.method != "POST" && in.method != "PUT" && in.method != "DELETE")
        return where + "\"method\" must be GET, POST, PUT or DELETE (default GET).";
    }
    if (o.contains("body"))
    {
      if (in.method != "POST" && in.method != "PUT") return where + "\"body\" is only for POST and PUT requests, as in Second Life.";
      in.body = o.value("body").toString();
      if (in.body.size() > MAX_HTTP_BODY_CHARS) return where + QString("\"body\" must be text of at most %1 characters (the script gets the first 2048 bytes).").arg(MAX_HTTP_BODY_CHARS);
    }
    if (o.contains("headers"))
    {
      const QString message = where + QString("\"headers\" must be an object of at most %1 headers, each name (letters, digits and \"-\", 1 to 64) with a text value of at most 1024 characters.").arg(MAX_HEADERS);
      if (!o.value("headers").isObject()) return message;
      const QJsonObject headers = o.value("headers").toObject();
      if (headers.size() > MAX_HEADERS) return message;
      for (auto it = headers.begin(); it != headers.end(); ++it)
      {
        const QString name = it.key();
        bool ok = !name.isEmpty() && name.size() <= 64 && it.value().isString() && it.value().toString().size() <= 1024;
        for (const QChar c : name)
          if (!(c.isDigit() || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-')) ok = false;
        if (!ok) return message;
        in.headers.insert(name.toLower(), it.value().toString());
      }
    }
  }
  else
  {
    for (const char* field : {"url", "method", "headers"})
      if (o.contains(field)) return where + "\"" + field + "\" is only for http_request.";
  }
  if (in.type == "email")
  {
    in.address = o.value("address").toString();
    in.subject = o.value("subject").toString();
    in.body = o.value("body").toString();
    if (in.address.size() > 255) return where + "\"address\" must be text of at most 255 characters (the sender).";
    if (in.subject.size() > 255) return where + "\"subject\" must be text of at most 255 characters.";
    if (in.body.size() > MAX_EMAIL_CHARS) return where + QString("\"body\" (the message) must be text of at most %1 characters.").arg(MAX_EMAIL_CHARS);
  }
  else
  {
    for (const char* field : {"address", "subject"})
      if (o.contains(field) && !(in.type == "remote_data" && std::string(field) == "address"))
        return where + "\"" + field + "\" is only for email" + (std::string(field) == "address" ? " and remote_data." : ".");
    if (in.type == "remote_data")
    {
      in.address = o.value("address").toString();
      if (in.address.size() > 255) return where + "\"address\" must be text of at most 255 characters (the sender).";
    }
    if (o.contains("body") && in.type != "http_request") return where + "\"body\" is only for http_request and email.";
  }
  return QString();
}

bool readNumbers(const QJsonValue& v, int count, double low, double high, float* out);

// one input of lsl_run or the event of lsl_event; empty when fine
QString readInput(const QJsonObject& o, const QStringList& known, const QString& where, SandboxInput& in)
{
  for (auto it = o.begin(); it != o.end(); ++it)
    if (!known.contains(it.key()))
      return where + "unknown field \"" + clip(it.key(), 40) + "\". Fields: " + known.mid(known.first() == "command" ? 1 : 0).join(", ") + ".";
  if (o.contains("at"))
  {
    if (!o.value("at").isDouble()) return where + "\"at\" must be a number of seconds.";
    in.at = o.value("at").toDouble();
    if (!std::isfinite(in.at) || in.at < 0 || in.at > MAX_SECONDS + MAX_TOTAL_SKIP) return where + QString("\"at\" must be between 0 and %1 (more than %2 only with time_jump inputs before it).").arg(MAX_SECONDS + MAX_TOTAL_SKIP).arg(MAX_SECONDS);
  }
  if (o.contains("type") && !o.value("type").isString()) return where + "\"type\" must be text.";
  in.type = o.value("type").toString("chat");
  static const QStringList types = {"chat", "touch", "dialog", "textbox", "attach", "detach", "changed", "sit", "stand", "control", "money", "http_request", "email", "remote_data",
                                     "collision", "land_collision", "moving", "at_target", "not_at_target", "step", "drop", "experience",
                                     "relay_release", "relay_ping", "damage", "game_control", "time_jump", "take", "rez", "copy", "give", "reset", "cross", "relog"};
  if (!types.contains(in.type))
    return where + "\"type\" must be \"chat\", \"touch\", \"dialog\", \"textbox\", \"attach\", \"detach\", \"changed\", \"sit\", \"stand\", \"control\", \"money\", \"http_request\", "
                    "\"email\", \"remote_data\", \"collision\", \"land_collision\", \"moving\", \"at_target\", \"not_at_target\", \"step\", \"drop\", \"experience\", "
                    "\"relay_release\", \"relay_ping\", \"damage\", \"game_control\", \"time_jump\", \"take\", \"rez\", \"copy\", \"give\", \"reset\", \"cross\" or \"relog\".";
  if (o.contains("channel") && !wholeNumber(o.value("channel"), -2147483648.0, 2147483647.0, in.channel))
    return where + "\"channel\" must be a whole number.";
  for (const char* field : {"name", "id", "text", "object", "kind", "button"})
    if (o.contains(field) && !o.value(field).isString()) return where + "\"" + field + "\" must be text.";
  in.name = o.value("name").toString().left(255);
  in.id = o.value("id").toString().left(36);
  in.text = World::clip(o.value("text").toString());
  in.object = o.value("object").toString().left(63);
  if (o.contains("kind"))
  {
    in.kind = o.value("kind").toString();
    if (in.type != "chat" && in.type != "remote_data" && in.type != "experience") return where + "\"kind\" is only for chat, remote_data and experience.";
    if (in.type == "chat" && in.kind != "say" && in.kind != "whisper" && in.kind != "shout") return where + "\"kind\" must be \"say\", \"whisper\" or \"shout\".";
    if (in.type == "remote_data" && in.kind != "request" && in.kind != "reply") return where + "\"kind\" must be \"request\" or \"reply\".";
    if (in.type == "experience" && in.kind != "allow" && in.kind != "deny" && in.kind != "set" && in.kind != "delete")
      return where + "\"kind\" must be \"allow\", \"deny\", \"set\" or \"delete\".";
  }
  else if (in.type == "experience") return where + "an experience input needs \"kind\": \"allow\" or \"deny\" (the avatar in \"id\" answers), \"set\" or \"delete\" (the store changes, with \"key\").";
  else if (in.type == "remote_data") in.kind = "request";
  // step 19: experience. "key" and "value" are the store's: set needs both, delete needs "key"
  for (const char* field : {"key", "value"})
    if (o.contains(field) && in.type != "experience") return where + "\"" + field + "\" is only for experience.";
  if (in.type == "experience")
  {
    const bool store = in.kind == "set" || in.kind == "delete";
    if (!store && (o.contains("key") || o.contains("value"))) return where + "\"key\" and \"value\" are only for the experience kinds set and delete.";
    if (store)
    {
      if (!o.value("key").isString() || o.value("key").toString().toUtf8().size() < 1 || o.value("key").toString().toUtf8().size() > ExperienceState::MAX_KEY_BYTES)
        return where + QString("an experience %1 input needs \"key\": the store's key, text of 1 to %2 bytes.").arg(in.kind).arg(ExperienceState::MAX_KEY_BYTES);
      in.storeKey = o.value("key").toString();
      if (in.kind == "set")
      {
        if (!o.value("value").isString() || o.value("value").toString().toUtf8().size() > ExperienceState::MAX_VALUE_BYTES)
          return where + QString("an experience set input needs \"value\": text of at most %1 bytes.").arg(ExperienceState::MAX_VALUE_BYTES);
        in.storeValue = o.value("value").toString();
      }
      else if (o.contains("value")) return where + "\"value\" is only for the experience kind set.";
    }
  }
  // steps 16 and 17: remote data (XML-RPC): sender in "address", the integer in "idata", the string in "text", the
  // message in "id", the channel in "channel_key" (a request only; empty: the object's open channel)
  for (const char* field : {"idata", "channel_key"})
    if (o.contains(field) && in.type != "remote_data") return where + "\"" + field + "\" is only for remote_data.";
  if (in.type == "remote_data")
  {
    if (o.contains("idata") && !wholeNumber(o.value("idata"), -2147483648.0, 2147483647.0, in.idata))
      return where + "\"idata\" must be a whole number.";
    if (o.contains("channel_key"))
    {
      if (!o.value("channel_key").isString() || !validKey(o.value("channel_key").toString()))
        return where + "\"channel_key\" must be a key: 1 to 36 letters, digits or \"-\".";
      if (in.kind != "request") return where + "\"channel_key\" is only for a remote_data request.";
      in.channelKey = o.value("channel_key").toString();
    }
  }
  if (in.type == "dialog")
  {
    if (o.contains("button")) in.text = World::clip(o.value("button").toString());
    if (in.text.isEmpty()) return where + "a dialog answer needs \"button\": the text of the button pressed.";
  }
  else if (o.contains("button")) return where + "\"button\" is only for a dialog answer.";
  // F4 of the Script Lab test report: the answer typed into the object's newest llTextBox, without knowing its channel
  // issue 647: "text": "" is an empty submission (a script's keep/default path); only a missing "text" is wrong
  if (in.type == "textbox" && !o.contains("text"))
    return where + "a text box answer needs \"text\": what the avatar types into the object's newest llTextBox (\"\" submits an empty box).";
  if (o.contains("link"))
  {
    if (in.type != "touch" && in.type != "sit" && in.type != "money" && in.type != "collision")
      return where + "\"link\" is only for touch (the prim touched), sit (the prim sat on), money (the prim paid) and collision (the prim hit).";
    if (!wholeNumber(o.value("link"), 1, Sandbox::MAX_PRIMS, in.link))
      return where + QString("\"link\" must be a whole number from 1 to %1 (the prim touched; 1 is the root).").arg(Sandbox::MAX_PRIMS);
  }
  const QString moneyWebMail = readMoneyWebMail(o, where, in);
  if (!moneyWebMail.isEmpty()) return moneyWebMail;
  const QString collisionFamily = readCollisionFamily(o, where, in);
  if (!collisionFamily.isEmpty()) return collisionFamily;
  if (o.contains("hold"))
  {
    if (in.type != "touch") return where + "\"hold\" is only for touch (the seconds the touch is held).";
    in.hold = o.value("hold").toDouble(-1.0);
    if (!o.value("hold").isDouble() || !std::isfinite(in.hold) || in.hold < 0.0 || in.hold > Sandbox::MAX_TOUCH_HOLD)
      return where + QString("\"hold\" must be a number of seconds from 0 to %1 (how long the touch is held; 0 is a click).").arg(Sandbox::MAX_TOUCH_HOLD);
  }
  // 7 Dec 2026 (owner's script checker gap 1): where the touch hit, for llDetectedTouchFace, llDetectedTouchST,
  // llDetectedTouchUV, llDetectedTouchNormal, llDetectedTouchBinormal and llDetectedTouchPos
  for (const char* field : {"face", "st", "uv", "normal", "binormal", "touch_pos"})
  {
    if (!o.contains(field)) continue;
    if (in.type != "touch") return where + "\"" + field + "\" is only for touch (where the touch hit the prim).";
    in.hasTouchHit = true;
  }
  if (o.contains("face"))
  {
    int face = 0;
    if (!wholeNumber(o.value("face"), -1, TouchHit::MAX_FACE, face))
      return where + QString("\"face\" must be a whole number from 0 to %1 (the face touched), or -1 (TOUCH_INVALID_FACE).").arg(TouchHit::MAX_FACE);
    in.touchHit.face = face;
  }
  // st and uv: two numbers (the third is 0) or three; ST is 0 to 1 on the face, UV may repeat past 1 (texture repeats)
  struct TexField { const char* name; float* out; double low; double high; const char* what; };
  for (const TexField& f : {TexField{"st", in.touchHit.st, 0.0, 1.0, "from 0 to 1 (the place on the face, <0.5, 0.5> is the middle)"},
                            TexField{"uv", in.touchHit.uv, -1000.0, 1000.0, "(the texture coordinates touched)"}})
  {
    if (!o.contains(f.name)) continue;
    const QJsonArray list = o.value(f.name).toArray();
    float v[3] = {0.0f, 0.0f, 0.0f};
    if (!o.value(f.name).isArray() || (list.size() != 2 && list.size() != 3) || !readNumbers(o.value(f.name), int(list.size()), f.low, f.high, v))
      return where + QString("\"%1\" must be a list of two or three numbers %2.").arg(f.name, f.what);
    for (int k = 0; k < 3; ++k) f.out[k] = v[k];
  }
  for (const char* field : {"normal", "binormal"})
  {
    if (!o.contains(field)) continue;
    float v[3];
    if (!readNumbers(o.value(field), 3, -1.0, 1.0, v))
      return where + "\"" + field + "\" must be a list of three numbers from -1 to 1 (a direction).";
    float* out = std::string(field) == "normal" ? in.touchHit.normal : in.touchHit.binormal;
    for (int k = 0; k < 3; ++k) out[k] = v[k];
  }
  if (o.contains("touch_pos"))
  {
    if (!readNumbers(o.value("touch_pos"), 3, -4096.0, 4096.0, in.touchHit.pos))
      return where + "\"touch_pos\" must be a list of three numbers (the place in the region that was touched).";
    in.touchHit.hasPos = true;
  }
  // several avatars touching at once: "with" lists the other avatars (name and/or id) that touch in the same event
  if (o.contains("with"))
  {
    if (in.type != "touch") return where + "\"with\" is only for touch (other avatars touching in the same event).";
    if (!o.value("with").isArray()) return where + "\"with\" must be a list of avatars, each an object with \"name\" and/or \"id\".";
    const QJsonArray others = o.value("with").toArray();
    if (others.size() > Sandbox::MAX_TOUCHERS - 1)
      return where + QString("\"with\" can name at most %1 more avatars (%2 touch together at most).").arg(Sandbox::MAX_TOUCHERS - 1).arg(Sandbox::MAX_TOUCHERS);
    for (const QJsonValue& v : others)
    {
      if (!v.isObject()) return where + "each avatar in \"with\" must be an object with \"name\" and/or \"id\".";
      const QJsonObject a = v.toObject();
      for (const QString& field : a.keys())
        if (field != "name" && field != "id") return where + "an avatar in \"with\" has only \"name\" and \"id\".";
      QString aname = a.value("name").toString(), akey = a.value("id").toString();
      if ((a.contains("name") && !a.value("name").isString()) || (a.contains("id") && !a.value("id").isString()))
        return where + "\"name\" and \"id\" of an avatar in \"with\" must be text.";
      if (a.contains("id") && !validKey(akey))
        return where + "\"id\" of an avatar in \"with\" must be a key: 1 to 36 letters, digits or \"-\".";
      if (akey.isEmpty()) return where + "each avatar in \"with\" needs an \"id\" (its key); \"name\" is optional.";
      in.alsoTouching.emplace_back(akey, World::clip(aname));
    }
  }
  // Pingle-Works wish 5: a jump of the whole clock
  if (o.contains("skip"))
  {
    if (in.type != "time_jump") return where + "\"skip\" is only for time_jump (the seconds the clock moves forward at once).";
    in.skip = o.value("skip").toDouble(-1.0);
    if (!o.value("skip").isDouble() || !std::isfinite(in.skip) || in.skip < 0.001 || in.skip > MAX_TOTAL_SKIP)
      return where + QString("\"skip\" must be a number of seconds from 0.001 to %1 (100 days).").arg(MAX_TOTAL_SKIP, 0, 'f', 0);
  }
  else if (in.type == "time_jump") return where + "a time_jump input needs \"skip\": the seconds the clock moves forward at once (for a day: 86400).";
  // 15 Dec 2026 (sltiming.h): a region crossing; "region" is the new region's name, "pause" how long the scripts wait
  for (const char* field : {"region", "pause", "teleport"})
    if (o.contains(field) && in.type != "cross") return where + "\"" + field + "\" is only for cross (a region crossing).";
  if (o.contains("region"))
  {
    in.region = o.value("region").toString();
    if (!o.value("region").isString() || in.region.size() > 35 || !validName(in.region)) return where + "\"region\" must be the new region's name: text of 1 to 35 characters.";
  }
  if (o.contains("pause"))
  {
    in.pause = o.value("pause").toDouble(-1.0);
    if (!o.value("pause").isDouble() || !std::isfinite(in.pause) || in.pause < 0.0 || in.pause > SandboxInput::MAX_CROSS_PAUSE)
      return where + QString("\"pause\" must be a number of seconds from 0 to %1 (how long the scripts wait while the region changes; Second Life: about 1 to 2).").arg(SandboxInput::MAX_CROSS_PAUSE);
  }
  if (o.contains("teleport"))
  {
    if (!o.value("teleport").isBool()) return where + "\"teleport\" must be true or false (true: a teleport, changed gets CHANGED_TELEPORT and CHANGED_REGION).";
    in.teleport = o.value("teleport").toBool();
  }
  // 18 Dec 2026, the owner's third chat log: the owner logs out and in again ("offline" seconds away, "detach_event":
  // attach(NULL_KEY) at the logout, "name_wait": seconds after the login when avatar names are still "")
  for (const char* field : {"offline", "detach_event", "name_wait"})
    if (o.contains(field) && in.type != "relog") return where + "\"" + field + "\" is only for relog (the owner logs out and in again).";
  if (o.contains("offline"))
  {
    in.offline = o.value("offline").toDouble(-1.0);
    if (!o.value("offline").isDouble() || !std::isfinite(in.offline) || in.offline < 0.1 || in.offline > SandboxInput::MAX_RELOG_OFFLINE)
      return where + QString("\"offline\" must be the seconds the owner is logged out, 0.1 to %1.").arg(SandboxInput::MAX_RELOG_OFFLINE);
  }
  if (o.contains("detach_event"))
  {
    if (!o.value("detach_event").isBool()) return where + "\"detach_event\" must be true or false (whether the worn scripts get attach(NULL_KEY) at the logout).";
    in.detachEvent = o.value("detach_event").toBool();
  }
  if (o.contains("name_wait"))
  {
    in.nameWait = o.value("name_wait").toDouble(-1.0);
    if (!o.value("name_wait").isDouble() || !std::isfinite(in.nameWait) || in.nameWait < 0.0 || in.nameWait > SandboxInput::MAX_NAME_WAIT)
      return where + QString("\"name_wait\" must be the seconds after the login when avatar names are still empty, 0 to %1.").arg(SandboxInput::MAX_NAME_WAIT);
  }
  // second gap list, step 6, part 3: the simple motion model's own step
  if (o.contains("dt"))
  {
    if (in.type != "step") return where + "\"dt\" is only for step (the seconds the motion model advances).";
    in.dt = o.value("dt").toDouble(-1.0);
    if (!o.value("dt").isDouble() || !std::isfinite(in.dt) || in.dt < 0.0 || in.dt > Sandbox::MAX_STEP_SECONDS)
      return where + QString("\"dt\" must be a number of seconds from 0 to %1.").arg(Sandbox::MAX_STEP_SECONDS);
  }
  else if (in.type == "step") return where + "a step input needs \"dt\": the seconds the motion model advances.";
  // several-objects job: an avatar drops an item into the object ("item": its name, "item_type": its type, default notecard)
  if (o.contains("item_type") && in.type != "drop") return where + "\"item_type\" is only for drop.";
  if (o.contains("item") && in.type != "drop" && in.type != "rez" && in.type != "give") return where + "\"item\" is only for drop, rez and give.";
  // WP-09 part 4: an avatar ("name"/"id", empty: the owner) gives the object item "item" from their inventory to the avatar "to"
  if (o.contains("to") && in.type != "give") return where + "\"to\" is only for give.";
  if (in.type == "give")
  {
    if (!o.value("item").isString() || !validName(o.value("item").toString()))
      return where + "a give input needs \"item\": the name of an item in the giver's inventory, text of 1 to 63 characters.";
    in.item = o.value("item").toString();
    if (!o.value("to").isString() || o.value("to").toString().isEmpty() || o.value("to").toString().size() > 63)
      return where + "a give input needs \"to\": the name or key of the avatar who gets it (the owner, or an avatar of the avatars list).";
    in.to = o.value("to").toString();
    if (o.contains("object")) return where + "a give input names the item with \"item\", not \"object\".";
  }
  // WP-09 part 2: the owner rezzes an object item from the owner's inventory again ("item"), at "position" when given
  if (o.contains("position") && in.type != "rez") return where + "\"position\" is only for rez.";
  if (in.type == "rez")
  {
    if (!o.value("item").isString() || !validName(o.value("item").toString()))
      return where + "a rez input needs \"item\": the name of an object in the inventory of the avatar who rezzes it (the owner unless \"name\"/\"id\" say), text of 1 to 63 characters.";
    in.item = o.value("item").toString();
    if (o.contains("object")) return where + "a rez input names the item with \"item\", not \"object\".";
    if (o.contains("position"))
    {
      if (!readNumbers(o.value("position"), 3, 0.0, 4096.0, in.position) || in.position[0] > 256.0f || in.position[1] > 256.0f)
        return where + "\"position\" must be [x, y, z] in region metres (x and y 0 to 256, z 0 to 4096).";
      in.hasPosition = true;
    }
  }
  if (in.type == "drop")
  {
    if (!o.value("item").isString() || !validName(o.value("item").toString()))
      return where + "a drop input needs \"item\": the name of the item dropped, text of 1 to 63 characters.";
    in.item = o.value("item").toString();
    if (o.contains("item_type"))
    {
      in.itemType = o.value("item_type").isString() ? Inventory::typeFromName(o.value("item_type").toString()) : -2;
      if (in.itemType == -2)
        return where + "\"item_type\" must be one of texture, sound, landmark, clothing, object, notecard, script, bodypart, animation, gesture, setting, material.";
    }
  }
  if (in.type == "changed")
  {
    if (!o.contains("change")) return where + "a changed input needs \"change\": what changed, such as \"inventory\", \"owner\", \"link\" or \"region_start\".";
    const QString problem = readChange(o.value("change"), in.change);
    if (!problem.isEmpty()) return where + problem;
  }
  else if (o.contains("change")) return where + "\"change\" is only for changed.";
  if (in.type == "control")
  {
    for (const char* field : {"levels", "edges"})
      if (o.contains(field))
      {
        const QString problem = readControls(o.value(field), field, field[0] == 'l' ? in.levels : in.edges);
        if (!problem.isEmpty()) return where + problem;
      }
    if (in.levels == 0 && in.edges == 0)
      return where + "a control input needs \"levels\" (the controls held now) or \"edges\" (the controls that changed), such as \"forward\".";
  }
  else if (o.contains("levels") || o.contains("edges")) return where + "\"levels\" and \"edges\" are only for control.";
  // group 4: damage (a hit on the object, or on its wearer for an attachment; the sender is name/id) and game_control (a controller)
  for (const char* field : {"damage", "damage_type"})
    if (o.contains(field) && in.type != "damage") return where + "\"" + field + "\" is only for damage.";
  for (const char* field : {"mode", "buttons", "axes"})
    if (o.contains(field) && in.type != "game_control") return where + "\"" + field + "\" is only for game_control.";
  if (in.type == "damage")
  {
    const double d = o.value("damage").toDouble(std::nan(""));
    if (!o.value("damage").isDouble() || !std::isfinite(d) || d <= 0.0 || d > 1000000.0)
      return where + "a damage input needs \"damage\": the amount, a number above 0 (up to 1000000).";
    in.damage = d;
    if (o.contains("damage_type") && !wholeNumber(o.value("damage_type"), -1, 1000, in.damageType))
      return where + "\"damage_type\" must be a whole number such as 5 (DAMAGE_TYPE_FIRE); leave it out for 0 (DAMAGE_TYPE_GENERIC).";
  }
  if (in.type == "game_control")
  {
    if (o.contains("mode") && !wholeNumber(o.value("mode"), 0, 4, in.mode))
      return where + "\"mode\" must be a whole number from 0 to 4 (GAME_CONTROL_MODE_AVATAR 0, MOUSELOOK 1, FLYCAM 2, CAPTIVE 3, CURSOR 4).";
    if (o.contains("buttons") && !wholeNumber(o.value("buttons"), 0, 2147483647.0, in.buttons))
      return where + "\"buttons\" must be a whole number, the GAME_CONTROL_BUTTON_* masks added together.";
    in.axes = {0, 0, 0, 0, 0, 0};
    if (o.contains("axes"))
    {
      if (!o.value("axes").isArray() || o.value("axes").toArray().size() != 6)
        return where + "\"axes\" must be a list of six numbers from -1 to 1 (the canonical controller axes).";
      const QJsonArray axes = o.value("axes").toArray();
      for (int i = 0; i < 6; ++i)
      {
        const double v = axes[i].toDouble(std::nan(""));
        if (!axes[i].isDouble() || !std::isfinite(v) || v < -1.0 || v > 1.0) return where + "\"axes\" must be a list of six numbers from -1 to 1.";
        in.axes[i] = v;
      }
    }
    else if (in.buttons == 0) return where + "a game_control input needs \"buttons\" or \"axes\".";
  }
  if (o.contains("point"))
  {
    if (in.type != "attach") return where + "\"point\" is only for attach.";
    if (!wholeNumber(o.value("point"), 1, Sandbox::MAX_ATTACH_POINT, in.point))
      return where + QString("\"point\" must be a whole number from 1 to %1.").arg(Sandbox::MAX_ATTACH_POINT);
  }
  return QString();
}

// WP-09: the characters of the scripts inside object items of one lsl_run (all inventories together); run() sets it to 0
thread_local qint64 t_itemScriptChars = 0;
static constexpr int MAX_ITEM_SCRIPTS = Sandbox::MAX_SCRIPTS_PER_OBJECT;    // scripts inside object items, one inventory together

// "linkset_data" of an object or an object item: {"name": "text value", ...}, the Linkset Data it holds from the start
QString readLinksetPairs(const QJsonValue& value, const QString& at, QList<QPair<QString, QString>>& out)
{
  if (!value.isObject()) return at + "\"linkset_data\" must be an object of names and text values.";
  const QJsonObject pairs = value.toObject();
  LinksetData check;
  for (auto it = pairs.begin(); it != pairs.end(); ++it)
  {
    if (!it.value().isString()) return at + "\"linkset_data\": the value of \"" + clip(it.key(), 40) + "\" must be text.";
    if (it.key().isEmpty() || check.write(it.key(), it.value().toString()) == LinksetData::EMemory)
      return at + QString("\"linkset_data\" needs names that are not empty and at most %1 bytes in all.").arg(LinksetData::MAX_BYTES);
    out.append(qMakePair(it.key(), it.value().toString()));
  }
  return QString();
}

// WP-09 parts 3 and 4: the permissions of an object or an item: "copy", "modify", "transfer" (true or false, default true) and
// "next_owner": {"copy", "modify", "transfer"} (default: transfer only, as Second Life gives a new object)
QString readPerms(const QJsonObject& e, const QString& at, Perms& out)
{
  for (const char* field : {"copy", "modify", "transfer"})
    if (e.contains(field) && !e.value(field).isBool()) return at + "\"" + field + "\" must be true or false.";
  out.copy = e.value("copy").toBool(true);
  out.modify = e.value("modify").toBool(true);
  out.transfer = e.value("transfer").toBool(true);
  if (!e.contains("next_owner")) return QString();
  const QString shape = at + "\"next_owner\" must be {\"copy\", \"modify\", \"transfer\"}, each true or false (what the next owner may do).";
  if (!e.value("next_owner").isObject()) return shape;
  const QJsonObject n = e.value("next_owner").toObject();
  for (auto it = n.begin(); it != n.end(); ++it)
    if ((it.key() != "copy" && it.key() != "modify" && it.key() != "transfer") || !it.value().isBool()) return shape;
  out.nextCopy = n.value("copy").toBool(false);
  out.nextModify = n.value("modify").toBool(false);
  out.nextTransfer = n.value("transfer").toBool(true);
  return QString();
}

// WP-09 parts 1 and 2: the contents of an object item ("scripts", "linkset_data", "prims", "description", "copy",
// "state_entry"); every script is compiled here, so a run never starts with a rezzable item that cannot run
QString readContents(const QJsonObject& e, const QString& at, int& itemScripts, std::shared_ptr<const ObjectContents>& out)
{
  std::shared_ptr<ObjectContents> c(new ObjectContents);
  const QJsonValue list = e.value("scripts");
  if (!list.isArray() || list.toArray().isEmpty() || list.toArray().size() > Sandbox::MAX_SCRIPTS_PER_OBJECT)
    return at + QString("\"scripts\" must hold 1 to %1 scripts, each {\"name\", \"source\", \"link\" (optional)}.").arg(Sandbox::MAX_SCRIPTS_PER_OBJECT);
  int highest = 1;
  const QJsonArray scripts = list.toArray();
  for (int j = 0; j < scripts.size(); ++j)
  {
    const QString sat = at + QString("script %1: ").arg(j + 1);
    if (!scripts[j].isObject()) return sat + "must be an object with name and source.";
    const QJsonObject se = scripts[j].toObject();
    static const QStringList fields = {"name", "source", "link", "running", "language"};
    for (auto it = se.begin(); it != se.end(); ++it)
      if (!fields.contains(it.key())) return sat + "unknown field \"" + clip(it.key(), 40) + "\". Fields: " + fields.join(", ") + ".";
    if (se.contains("running") && !se.value("running").isBool()) return sat + "\"running\" must be true or false.";
    if (!se.value("name").isString() || !validName(se.value("name").toString()))
      return sat + "\"name\" must be text of 1 to 63 characters (the script's name, as llGetScriptName gives it).";
    if (!se.value("source").isString()) return sat + "missing \"source\": the script as text.";
    const QString source = se.value("source").toString();
    if (source.size() > Lexer::MAX_SOURCE_CHARS) return sat + QString("\"source\" is too long (at most %1 characters).").arg(Lexer::MAX_SOURCE_CHARS);
    t_itemScriptChars += source.size();
    if (t_itemScriptChars > MAX_TOTAL_SOURCE_CHARS)
      return at + QString("the scripts inside object items are too long together (at most %1 characters).").arg(MAX_TOTAL_SOURCE_CHARS);
    if (++itemScripts > MAX_ITEM_SCRIPTS) return at + QString("the object items of one inventory hold at most %1 scripts together.").arg(MAX_ITEM_SCRIPTS);
    ScriptEntry entry;
    entry.name = se.value("name").toString();
    entry.running = se.value("running").toBool(true);
    if (se.contains("link") && !wholeNumber(se.value("link"), 1, Sandbox::MAX_PRIMS, entry.link))
      return sat + QString("\"link\" must be a whole number from 1 to %1 (the prim the script is in; 1 is the root).").arg(Sandbox::MAX_PRIMS);
    for (const ScriptEntry& other : c->scripts)
      if (other.name == entry.name) return sat + "two scripts are named \"" + clip(entry.name, 63) + "\"; each script of an object needs its own name.";
    bool slua = false;
    const QString languageProblem = readLanguage(se, sat, slua);
    if (!languageProblem.isEmpty()) return languageProblem;
    Parser::Result parsed = parseScript(source, slua);
    if (!parsed.ok())
    {
      const Diagnostic& d = parsed.errors.front();
      return sat + QString("the script does not compile (line %1, column %2: %3), so nothing was run.").arg(d.line).arg(d.column).arg(d.message);
    }
    entry.script = std::shared_ptr<const Script>(std::move(parsed.script));
    highest = qMax(highest, entry.link);
    c->scripts.push_back(entry);
  }
  c->prims = highest;
  if (e.contains("prims") && !wholeNumber(e.value("prims"), highest, Sandbox::MAX_PRIMS, c->prims))
    return at + QString("\"prims\" must be a whole number from %1 (the highest link of its scripts) to %2.").arg(highest).arg(Sandbox::MAX_PRIMS);
  if (e.contains("linkset_data"))
  {
    const QString problem = readLinksetPairs(e.value("linkset_data"), at, c->linksetData);
    if (!problem.isEmpty()) return problem;
  }
  if (e.contains("state_entry") && !e.value("state_entry").isBool()) return at + "\"state_entry\" must be true or false.";
  c->stateEntry = e.value("state_entry").toBool(false);
  out = c;
  return QString();
}

// WP-09: a name a rezzed object can have in logs and inputs: the name of an object item with scripts, or that name with a
// number after it ("Carrot 2" for the second carrot while the first is still there)
// WP-09 part 3: a copy of an object given in the request is named the same way ("Box 2")
bool rezzable(const std::vector<ObjectSpec>& specs, const QString& name)
{
  auto numbered = [&name](const QString& base) {
    if (!name.startsWith(base + " ")) return false;
    bool number = false;
    const int n = name.mid(base.size() + 1).toInt(&number);
    return number && n >= 2;
  };
  for (const ObjectSpec& spec : specs)
  {
    if (numbered(spec.name)) return true;
    for (const InventoryItem& item : spec.inventory)
    {
      if (!item.contents) continue;
      if (name == item.name || numbered(item.name)) return true;
    }
  }
  return false;
}

// step 9b-4: "inventory" of an object: [{name, type, key, lines}]; empty when fine
QString readInventory(const QJsonValue& v, const QString& where, std::vector<InventoryItem>& out)
{
  static const int MAX_GIVEN = Inventory::MAX_GIVEN_ITEMS;
  static_assert(Inventory::MAX_ITEMS == Inventory::MAX_GIVEN_ITEMS + Sandbox::MAX_SCRIPTS_PER_OBJECT, "given items and scripts share the inventory");
  static const int MAX_OBJECT_CHARS = 131072;   // all notecard lines of one object together
  const QString shape = where + "\"inventory\" must be a list of items, each {\"name\", \"type\" (texture, sound, landmark, clothing, object, notecard, script, "
                                 "bodypart, animation, gesture, setting or material), \"key\" (optional), \"lines\" (a notecard's lines), \"creator\" and "
                                 "\"description\" (optional)}.";
  if (!v.isArray()) return shape;
  const QJsonArray list = v.toArray();
  if (list.size() > MAX_GIVEN) return where + QString("\"inventory\" holds at most %1 items (an object holds %2 with its scripts).").arg(MAX_GIVEN).arg(Inventory::MAX_ITEMS);
  qint64 chars = 0;
  int itemScripts = 0;
  for (int i = 0; i < list.size(); ++i)
  {
    const QString at = where + QString("inventory item %1: ").arg(i + 1);
    if (!list[i].isObject()) return shape;
    const QJsonObject e = list[i].toObject();
    static const QStringList fields = {"name", "type", "key", "lines", "creator", "description", "position", "scripts", "linkset_data", "prims", "copy",
                                       "state_entry", "modify", "transfer", "next_owner"};
    for (auto it = e.begin(); it != e.end(); ++it)
      if (!fields.contains(it.key())) return at + "unknown field \"" + clip(it.key(), 40) + "\". Fields: " + fields.join(", ") + ".";
    InventoryItem item;
    if (!e.value("name").isString() || !validName(e.value("name").toString()))
      return at + "\"name\" must be text of 1 to 63 characters.";
    item.name = e.value("name").toString();
    if (!e.contains("type") && !e.contains("lines")) return at + "missing \"type\" (texture, sound, landmark, clothing, object, notecard, script, bodypart, animation, gesture, setting or material).";
    if (e.contains("type"))
    {
      item.type = e.value("type").isString() ? Inventory::typeFromName(e.value("type").toString()) : -2;
      if (item.type == -2) return at + "\"type\" must be one of texture, sound, landmark, clothing, object, notecard, script, bodypart, animation, gesture, setting, material.";
    }
    if (e.contains("key"))
    {
      if (!e.value("key").isString() || !validKey(e.value("key").toString())) return at + "\"key\" must be a key: 1 to 36 letters, digits or \"-\".";
      item.key = e.value("key").toString();
    }
    if (e.contains("creator"))
    {
      if (!e.value("creator").isString() || !validKey(e.value("creator").toString())) return at + "\"creator\" must be a key: 1 to 36 letters, digits or \"-\".";
      item.creator = e.value("creator").toString();
    }
    if (e.contains("description"))
    {
      if (!e.value("description").isString() || e.value("description").toString().size() > 127)
        return at + "\"description\" must be text of at most 127 characters.";
      item.description = e.value("description").toString();
    }
    if (e.contains("position"))
    {
      if (item.type != 3) return at + "\"position\" is only for a landmark.";
      const QJsonValue pos = e.value("position");
      if (!pos.isArray() || pos.toArray().size() != 3) return at + "\"position\" must be a list of three numbers (x, y, z).";
      for (int k = 0; k < 3; ++k)
      {
        const QJsonValue n = pos.toArray().at(k);
        if (!n.isDouble() || !std::isfinite(n.toDouble()) || std::fabs(n.toDouble()) > 1.0e7) return at + "\"position\" must be a list of three numbers (x, y, z).";
        item.landmark[k] = float(n.toDouble());
      }
    }
    // WP-09 parts 1 and 2: an object item with scripts can be rezzed as a live object
    for (const char* field : {"scripts", "linkset_data", "prims", "state_entry"})
      if (e.contains(field) && (item.type != 6 || !e.contains("scripts")))
        return at + "\"" + field + "\" is only for an object item with \"scripts\" (type object).";
    if (e.contains("scripts"))
    {
      const QString problem = readContents(e, at, itemScripts, item.contents);
      if (!problem.isEmpty()) return problem;
    }
    {
      const QString problem = readPerms(e, at, item.perms);   // WP-09 parts 3 and 4: every item has permissions
      if (!problem.isEmpty()) return problem;
    }
    if (e.contains("lines"))
    {
      if (item.type != 7) return at + "\"lines\" is only for a notecard.";
      if (!e.value("lines").isArray()) return at + "\"lines\" must be a list of text lines.";
      const QJsonArray lines = e.value("lines").toArray();
      if (lines.size() > Inventory::MAX_NOTECARD_LINES) return at + QString("a notecard has at most %1 lines.").arg(Inventory::MAX_NOTECARD_LINES);
      qint64 own = 0;
      for (const QJsonValue& line : lines)
      {
        if (!line.isString()) return at + "\"lines\" must be a list of text lines.";
        own += line.toString().size();
        item.lines << line.toString();
      }
      if (own > Inventory::MAX_NOTECARD_CHARS) return at + QString("a notecard has at most %1 characters in all.").arg(Inventory::MAX_NOTECARD_CHARS);
      chars += own;
      if (chars > MAX_OBJECT_CHARS) return where + QString("the notecards of one object have at most %1 characters in all.").arg(MAX_OBJECT_CHARS);
    }
    for (const InventoryItem& other : out)
      if (other.name == item.name) return at + "two items are named \"" + clip(item.name, 63) + "\"; each needs its own name.";
    out.push_back(item);
  }
  return QString();
}

bool readNumbers(const QJsonValue& v, int count, double low, double high, float* out)
{
  const QJsonArray p = v.toArray();
  if (!v.isArray() || p.size() != count) return false;
  for (int i = 0; i < count; ++i)
  {
    const double d = p[i].toDouble(std::nan(""));
    if (!p[i].isDouble() || !std::isfinite(d) || d < low || d > high) return false;
    out[i] = float(d);
  }
  return true;
}

// Pingle-Works report after WP-14: a "balance" (the owner's at the top of lsl_run, or an avatar's): whole L$, 0 or more
bool readBalance(const QJsonValue& v, qint64& out, QString& problem)
{
  const double n = v.toDouble(-1.0);
  if (!v.isDouble() || !std::isfinite(n) || n != std::floor(n) || n < 0 || n > double(MoneyBook::MAX_BALANCE))
  {
    problem = QString("\"balance\" must be a whole number of L$ from 0 to %1.").arg(MoneyBook::MAX_BALANCE);
    return false;
  }
  out = qint64(n);
  return true;
}

} // namespace detail
} // namespace Control
} // namespace lsl
