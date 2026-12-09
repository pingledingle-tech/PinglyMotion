/*
 * PinglyMotion Script Lab - LSL interpreter: the built-in functions of the WP-08 gap job
 *
 * The functions of Linden Lab's lsl-definitions that the sandbox did not run before, in groups, one group per pull
 * request. What each function does follows the lsl-definitions text and the Second Life wiki, written from that
 * description, no code copied. Where the rezless project (MIT, see CREDITS.md) measured an answer in Second Life, the
 * comment says so; every other answer is simulated and says so in the reference list. See builtins.cpp for the tables
 * and builtins_internal.h for the helpers.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "builtins_internal.h"
#include "rsa.h"

#include <array>
#include <cmath>

#include <QDateTime>

namespace lsl
{

using namespace builtin_detail;

namespace
{

const char* const NAK_TEXT = "\n\x15\n";
const char* const EOF_TEXT = "\n\n\n";

bool looksLikeUuid(const QString& s)
{
  static const QRegularExpression re("^[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}$");
  return re.match(s).hasMatch();
}

// an inventory item of this type, found by its name or by its key (a notecard or material can be named by either)
const InventoryItem* itemByNameOrKey(World& w, const QString& nameOrKey, int type)
{
  const InventoryItem* item = w.inventory().find(nameOrKey);
  if (item && item->type == type) return item;
  for (const InventoryItem& i : w.inventory().items())
    if (i.type == type && i.key.compare(nameOrKey, Qt::CaseInsensitive) == 0) return &i;
  return nullptr;
}

const InventoryItem* itemByKey(World& w, const QString& key, int type)
{
  for (const InventoryItem& i : w.inventory().items())
    if (i.type == type && i.key.compare(key, Qt::CaseInsensitive) == 0) return &i;
  return nullptr;
}

// a notecard line as the dataserver and the sync read give it: the first 255 bytes, never cut inside a character
QString cutNotecardLine(const QString& line)
{
  QByteArray bytes = line.toUtf8();
  if (bytes.size() <= 255) return line;
  bytes.truncate(255);
  QString text = QString::fromUtf8(bytes);
  while (text.endsWith(QChar(0xFFFD))) text.chop(1);
  return text;
}

float srgbFromLinear(float c)
{
  // the IEC 61966-2-1 curve; below the knee (and for negative values) it is a straight line
  return c <= 0.0031308f ? 12.92f * c : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f;
}

float linearFromSrgb(float c)
{
  return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
}


// ---------------------------------------------------------------- sky (group 2)
//
// The sandbox has one region and one parcel. The settings below are canned values with the shapes the lsl-definitions
// tooltips describe (typical daylight, not measured); what a script sets with llSetEnvironment is kept per level (region or
// parcel) and read back by llGetEnvironment. The sun and moon turn with the region's clock (RegionSettings), and rezless
// measured how Second Life gives them: the sun direction is the sun rotation applied to <-1, 0, 0> (rotation
// <0, 0.31095, 0, 0.95043> gave direction <-0.80662, 0, 0.59108>), and the moon stands opposite the sun.

enum { ENV_OK = 1, ENV_NOT_EXPERIENCE = -1, ENV_NO_EXPERIENCE_PERMISSION = -2, ENV_NO_ENVIRONMENT = -3, ENV_INVALID_AGENT = -4,
       ENV_INVALID_RULE = -5, ENV_VALIDATION_FAIL = -6, ENV_NO_EXPERIENCE_LAND = -7, ENV_NO_PERMISSIONS = -9 };
const int ENVIRONMENT_DAYINFO_ID = 200;
const int DEFAULT_DAY_OFFSET = 57600;   // simulated: Second Life's default offset (16 hours) is the one value the wiki's examples show

struct EnvDef
{
  int id;
  const char* shape;   // one letter per value: i integer, f float, v vector, r rotation, s string
  bool readOnly;
};

const EnvDef ENV_DEFS[] = {
  {0, "v", false},  {1, "i", true},       {2, "vfffvvvi", false}, {3, "iii", false}, {4, "fff", false},     {5, "f", false},
  {6, "ff", false}, {8, "vvv", false},    {9, "rffivvv", false},  {10, "fff", false}, {11, "fff", false},    {13, "f", false},
  {14, "rfvivvv", false}, {15, "fff", false}, {16, "fffff", false}, {17, "ffffff", false}, {18, "fffff", false},
  {19, "s", false}, {20, "s", false},     {21, "s", false},       {22, "vv", false}, {23, "fffff", false},  {24, "f", false},
  {100, "f", false}, {101, "vff", false}, {102, "ff", false},     {103, "i", true},  {104, "v", false},     {105, "ff", false},
  {106, "vv", false}, {107, "s", false},  {ENVIRONMENT_DAYINFO_ID, "iii", true}};

const EnvDef* envDef(int id)
{
  for (const EnvDef& d : ENV_DEFS) if (d.id == id) return &d;
  return nullptr;
}

// the canned value of one parameter (the sun and moon values are made from the clock by the caller)
QJsonArray envDefault(int id)
{
  auto vec = [](double x, double y, double z) { return QJsonArray{x, y, z}; };
  QJsonArray out;
  auto add = [&](const QJsonArray& v) { for (const QJsonValue& x : v) out.append(x); };
  switch (id)
  {
    case 0: add(vec(0.25, 0.25, 0.25)); break;
    case 1: out = QJsonArray{1}; break;
    case 2: add(vec(0.5, 0.5, 0.5)); out.append(0.27); out.append(0.42); out.append(1.0); add(vec(0.2, 0.01, 0.0)); add(vec(1.0, 1.0, 1.0)); add(vec(1.0, 1.0, 1.0)); out.append(1); break;
    case 3: out = QJsonArray{1, 1, 1}; break;
    case 4: out = QJsonArray{0.96, 15000.0, 4000.0}; break;
    case 5: out = QJsonArray{1.0}; break;
    case 6: out = QJsonArray{5.0, 0.0}; break;
    case 8: add(vec(0.0, 0.0, 1.0)); add(vec(1.0, 1.0, 1.0)); add(vec(0.25, 0.25, 0.25)); break;
    case 9: out = QJsonArray{0.0, 0.0, 0.0, 1.0}; out.append(1.0); out.append(0.5); out.append(1); add(vec(0.0, 0.0, -1.0)); add(vec(0.2, 0.2, 0.2)); add(vec(0.1, 0.1, 0.1)); break;
    case 10: out = QJsonArray{6360.0, 6360.0, 6420.0}; break;
    case 11: out = QJsonArray{0.0, 800.0, 0.0}; break;
    case 13: out = QJsonArray{0.0}; break;
    case 14: out = QJsonArray{0.0, 0.0, 0.0, 1.0}; out.append(1.0); add(vec(1.0, 1.0, 1.0)); out.append(1); add(vec(0.0, 0.0, 1.0)); add(vec(0.25, 0.25, 0.25)); add(vec(1.0, 1.0, 1.0)); break;
    case 15: out = QJsonArray{1000.0, 2000.0, 3000.0}; break;
    case 16: out = QJsonArray{0.0, 0.0, 0.0, 0.0, 0.0}; break;
    case 17: out = QJsonArray{0.0, 0.0, 0.0, 0.0, 0.0, 0.0}; break;
    case 18: out = QJsonArray{0.0, 0.0, 0.0, 0.0, 0.0}; break;
    case 19: case 20: case 21: case 107: out = QJsonArray{"00000000-0000-0000-0000-000000000000"}; break;
    case 22: add(vec(0.25, 0.4, 0.7)); add(vec(0.2, 0.3, 0.5)); break;
    case 23: out = QJsonArray{1.0, 0.2, 1.0, 1.0, 1.0}; break;
    case 24: out = QJsonArray{0.0}; break;
    case 100: out = QJsonArray{0.04}; break;
    case 101: add(vec(0.02, 0.05, 0.2)); out.append(4.0); out.append(0.25); break;
    case 102: out = QJsonArray{0.5, 0.4}; break;
    case 103: out = QJsonArray{1}; break;
    case 104: add(vec(2.0, 2.0, 2.0)); break;
    case 105: out = QJsonArray{0.15, 0.5}; break;
    case 106: add(vec(1.05, -0.42, 0.0)); add(vec(1.11, -1.16, 0.0)); break;
    default: break;
  }
  return out;
}

// the values of an environment parameter as LSL values, in the shape's order
void envValues(const QString& shape, const QJsonArray& json, std::vector<Value>& out)
{
  int at = 0;
  for (QChar t : shape)
  {
    auto num = [&]() { return float(json.at(at++).toDouble()); };
    switch (t.toLatin1())
    {
      case 'i': out.push_back(Value::integer(qint32(json.at(at++).toDouble()))); break;
      case 'f': out.push_back(Value::number(num())); break;
      case 'v': { const float x = num(), y = num(), z = num(); out.push_back(Value::vector(x, y, z)); break; }
      case 'r': { const float x = num(), y = num(), z = num(), w = num(); out.push_back(Value::rotation(x, y, z, w)); break; }
      default: out.push_back(Value::string(json.at(at++).toString())); break;
    }
  }
}

// a script's value for one slot of a shape as JSON numbers; false when its type is wrong (an integer is accepted for a float)
bool envJson(QChar shape, const Value& v, QJsonArray& out)
{
  switch (shape.toLatin1())
  {
    case 'i': if (v.type != Type::Integer) return false; out.append(v.i); return true;
    case 'f':
      if (v.type != Type::Float && v.type != Type::Integer) return false;
      out.append(v.type == Type::Integer ? double(v.i) : double(v.f[0]));
      return true;
    case 'v': if (v.type != Type::Vector) return false; for (int k = 0; k < 3; ++k) out.append(double(v.f[k])); return true;
    case 'r': if (v.type != Type::Rotation) return false; for (int k = 0; k < 4; ++k) out.append(double(v.f[k])); return true;
    default: if (v.type != Type::String && v.type != Type::Key) return false; out.append(v.s); return true;
  }
}

// the sun's angle of the day in radians and the length of the day, at the sandbox's clock
double dayAngle(const RegionSettings& r, double now, int dayLength)
{
  const double t = r.timeOfDay + now;
  const double len = dayLength > 0 ? double(dayLength) : r.dayLength;
  return 2.0 * 3.14159265358979323846 * (t - std::floor(t / len) * len) / len;
}

// rotation about the y axis, with the sign of the scalar part made positive
Value yRotation(double theta)
{
  double y = std::sin(theta / 2.0), s = std::cos(theta / 2.0);
  if (s < 0.0) { y = -y; s = -s; }
  return Value::rotation(0.0f, float(y), 0.0f, float(s));
}

Value rotatedVector(const Value& q, float vx, float vy, float vz)
{
  const float tx = 2.0f * (q.f[1] * vz - q.f[2] * vy), ty = 2.0f * (q.f[2] * vx - q.f[0] * vz), tz = 2.0f * (q.f[0] * vy - q.f[1] * vx);
  return Value::vector(vx + q.f[3] * tx + (q.f[1] * tz - q.f[2] * ty), vy + q.f[3] * ty + (q.f[2] * tx - q.f[0] * tz),
                       vz + q.f[3] * tz + (q.f[0] * ty - q.f[1] * tx));
}

Value cleanVector(Value v)
{
  for (int i = 0; i < 3; ++i)
  {
    const float r = std::round(v.f[i]);
    if (std::fabs(v.f[i] - r) < 1.0e-6f) v.f[i] = r == 0.0f ? 0.0f : r;
  }
  return v;
}

} // namespace

Value Interpreter::callBuiltinGap(Fn fn, const QString& name, std::vector<Value>& a, bool& handled)
{
  handled = true;
  [[maybe_unused]] const qint32 DEBUG_CHANNEL = 0x7FFFFFFF;
  [[maybe_unused]] const QString NULL_KEY = "00000000-0000-0000-0000-000000000000";
  auto debug = [&](const QString& text)
  {
    m_world.log(m_now, QJsonObject{{"type", "debug"}, {"channel", DEBUG_CHANNEL}, {"text", text}});
  };
  auto pathfindingDebug = debug;
  // one log entry of a pathfinding function: what the sandbox did (or why nothing happened)
  auto pathfindingNote = [&](const QString& function, const QString& text)
  {
    if (!m_world.logFull()) m_world.log(m_now, QJsonObject{{"type", "pathfinding"}, {"function", function}, {"note", "Simulated: " + text + "."}});
  };
  // a pathfinding call on an object that is no character: Second Life shows the owner this error and the script goes on, with
  // no path_update (rezless measured on the beta grid; llExecCharacterCmd names itself llExecPathingCmd there)
  auto noCharacter = [&](const QString& function)
  {
    debug("You must call llCreateCharacter before " + function + ".");
  };
  // path_update goes to every script in the root prim of the character, whichever prim asked (rezless measured)
  auto pathUpdate = [&](int type)
  {
    if (!m_world.routePathUpdate(type)) pathUpdateEvent(type);
  };

  switch (fn)
  {
    // -------------------------------------------- colour conversion (simulated: the standard sRGB curve)
    case Fn::Linear2sRGB:
      return Value::vector(srgbFromLinear(a[0].f[0]), srgbFromLinear(a[0].f[1]), srgbFromLinear(a[0].f[2]));
    case Fn::SRGB2Linear:
      return Value::vector(linearFromSrgb(a[0].f[0]), linearFromSrgb(a[0].f[1]), linearFromSrgb(a[0].f[2]));

    // -------------------------------------------- notecards from the region cache
    // A notecard is in the cache after an asynchronous read of it (llGetNotecardLine, llGetNumberOfNotecardLines,
    // llFindNotecardTextCount); before that the sync reads give NAK. rezless measured both facts (notecard-cache tests)
    // and that a missing notecard says "Could not find notecard 'x'." and gives NAK; the sandbox keeps the cache for
    // the whole run (Second Life's cache also expires). Matches are counted and listed with line and column from 1, as
    // rezless measured for llFindNotecardTextSync ("o" in three places gave {2,4,1, 3,8,1, 3,9,1}).
    case Fn::GetNotecardLineSync:
    case Fn::FindNotecardTextSync:
    {
      const bool find = fn == Fn::FindNotecardTextSync;
      const InventoryItem* item = itemByNameOrKey(m_world, a[0].s, 7);
      const QString nak = QString::fromLatin1(NAK_TEXT);
      auto notCached = [&]() { return find ? Value::makeList({Value::string(nak)}) : Value::string(nak); };
      if (!item)
      {
        debug("Could not find notecard '" + World::clip(a[0].s) + "'.");
        return notCached();
      }
      if (!m_world.gap().cachedNotecards.contains(item->name)) return notCached();
      if (!find)
      {
        const int line = a[1].i;
        return Value::string(line >= 0 && line < item->lines.size() ? cutNotecardLine(item->lines[line]) : QString::fromLatin1(EOF_TEXT));
      }
      const QRegularExpression re(a[1].s);
      Value out = Value::defaultFor(Type::List);
      if (!re.isValid()) return out;   // rezless measured: the pattern "(" gives []
      qint64 skip = qMax<qint64>(0, a[2].i);
      const qint64 limit = a[3].i < 1 ? 64 : a[3].i;
      for (int line = 0; line < item->lines.size() && qint64(out.list.size()) / 3 < limit; ++line)
      {
        step(m_line, m_column);
        QRegularExpressionMatchIterator it = re.globalMatch(item->lines[line]);
        while (it.hasNext() && qint64(out.list.size()) / 3 < limit)
        {
          const QRegularExpressionMatch m = it.next();
          if (m.capturedLength() == 0) continue;   // an empty match is not counted (simulated)
          if (skip > 0) { --skip; continue; }
          out.list.push_back(Value::integer(line + 1));
          out.list.push_back(Value::integer(m.capturedStart() + 1));
          out.list.push_back(Value::integer(m.capturedLength()));
        }
      }
      checkSize(out);
      return out;
    }
    case Fn::FindNotecardTextCount:
    {
      const InventoryItem* item = itemByNameOrKey(m_world, a[0].s, 7);
      if (!item)
      {
        debug("Could not find notecard '" + World::clip(a[0].s) + "'.");
        return Value::key(NULL_KEY);
      }
      const QString id = nextKey();
      m_world.gap().cachedNotecards.insert(item->name);
      const QRegularExpression re(a[1].s);
      int count = 0;
      if (re.isValid())
        for (const QString& line : item->lines)
        {
          step(m_line, m_column);
          QRegularExpressionMatchIterator it = re.globalMatch(line);
          while (it.hasNext()) if (it.next().capturedLength() > 0) ++count;
        }
      if (!m_world.logFull())
        m_world.log(m_now, QJsonObject{{"type", "dataserver_request"}, {"function", name}, {"notecard", World::clip(item->name)},
                                       {"pattern", World::clip(a[1].s)}, {"query", id}});
      queueDataserver(id, QString::number(count));
      return Value::key(id);
    }

    // -------------------------------------------- Linkset Data with a passphrase (simulated from the wiki text)
    case Fn::LinksetDataWriteProtected:
    case Fn::LinksetDataDeleteProtected:
    {
      LinksetData& data = m_world.linksetData();
      const bool del = fn == Fn::LinksetDataDeleteProtected;
      const bool existed = data.pairs().contains(a[0].s);
      const bool remove = del || a[1].s.isEmpty();
      const int result = del ? data.removeProtected(a[0].s, a[1].s) : data.writeProtected(a[0].s, a[1].s, a[2].s);
      m_world.log(m_now, QJsonObject{{"type", "linkset_data"}, {"op", remove ? "delete" : "write"}, {"name", World::clip(a[0].s)},
                                     {"protected", true}, {"result", LinksetData::resultName(result)}, {"used", data.used()}});
      if (result == LinksetData::Ok)
      {
        // the value of a protected pair never goes into the event
        if (remove && existed) m_world.linksetDataChanged(m_now, LinksetData::ActionDelete, a[0].s, QString());
        else if (!remove) m_world.linksetDataChanged(m_now, LinksetData::ActionUpdate, a[0].s, QString());
      }
      return Value::integer(result);
    }
    case Fn::LinksetDataReadProtected: return Value::string(m_world.linksetData().readProtected(a[0].s, a[1].s));
    case Fn::LinksetDataCountFound:
    {
      const QRegularExpression re(a[0].s);
      if (a[0].s.size() > LINKSET_PATTERN_MAX_CHARS || !re.isValid())
      {
        debug(QString("%1: the pattern is not a regular expression of at most %2 characters, so nothing matched.").arg(name).arg(LINKSET_PATTERN_MAX_CHARS));
        return Value::integer(0);
      }
      int count = 0;
      const LinksetData& data = m_world.linksetData();
      for (auto it = data.pairs().constBegin(); it != data.pairs().constEnd(); ++it)
      {
        step(m_line, m_column);
        if (re.match(it.key()).hasMatch()) ++count;
      }
      return Value::integer(count);
    }

    // -------------------------------------------- sound on one link (record only: nothing is played)
    case Fn::LinkPlaySound:
    case Fn::LinkStopSound:
    case Fn::LinkAdjustSoundVolume:
    case Fn::LinkSetSoundQueueing:
    case Fn::LinkSetSoundRadius:
    {
      for (int link : primLinks(m_world, a[0].i))
      {
        QJsonArray args{shownLink(m_world, link)};
        if (fn == Fn::LinkPlaySound) args << World::clip(a[1].s) << rnd5(clamp01(a[2].f[0])) << a[3].i;
        else if (fn == Fn::LinkAdjustSoundVolume) args << rnd5(clamp01(a[1].f[0]));
        else if (fn == Fn::LinkSetSoundQueueing) args << (a[1].i != 0);
        else if (fn == Fn::LinkSetSoundRadius) args << rnd5(qMax(0.0f, a[1].f[0]));
        m_world.recordOnly(m_now, name, args);
      }
      return Value();
    }

    // -------------------------------------------- PBR render materials
    // A material is named by an inventory item of type material or by its UUID; the null key or an empty text clears the
    // face. llGetRenderMaterial gives the item's name when the item is in the inventory, else the key, and the null key for
    // a face with none or past the face count (rezless measured the null key). Whether a name that is neither an item nor
    // a UUID is refused, and how, is not measured: the sandbox says so on the debug channel and changes nothing.
    case Fn::SetRenderMaterial:
    case Fn::SetLinkRenderMaterial:
    {
      const bool linkForm = fn == Fn::SetLinkRenderMaterial;
      const QString& material = a[linkForm ? 1 : 0].s;
      const int face = a[linkForm ? 2 : 1].i;
      QString key;
      if (!material.isEmpty() && material != NULL_KEY)
      {
        if (const InventoryItem* item = itemByNameOrKey(m_world, material, 57)) key = item->key;
        else if (looksLikeUuid(material)) key = material.toLower();
        else
        {
          debug(name + ": the material '" + World::clip(material) + "' is not in the inventory and not a key.");
          return Value();
        }
      }
      for (int link : primLinks(m_world, linkForm ? a[0].i : LINK_THIS))
      {
        PrimState& p = primOf(m_world, link);
        for (int f : facesOf(p, face)) p.faces[f].renderMaterial = key;
        logPrim(m_world, m_now, "render_material", link, QJsonObject{{"face", face}, {"material", key.isEmpty() ? NULL_KEY : key}});
      }
      return Value();
    }
    case Fn::GetRenderMaterial:
    {
      const PrimState& own = primOf(m_world, qMax(1, m_world.linkNumber()));
      const std::vector<int> faces = facesOf(own, a[0].i);
      if (faces.empty()) return Value::string(NULL_KEY);
      const QString key = own.faces[faces.front()].renderMaterial;
      if (key.isEmpty()) return Value::string(NULL_KEY);
      const InventoryItem* item = itemByKey(m_world, key, 57);
      return Value::string(item ? item->name : key);
    }
    case Fn::IsLinkGLTFMaterial:
    {
      const std::vector<int> links = primLinks(m_world, a[0].i);
      for (int link : links)
        for (int f : facesOf(primOf(m_world, link), a[1].i))
          if (!primOf(m_world, link).faces[f].renderMaterial.isEmpty()) return Value::integer(1);
      return Value::integer(0);
    }

    // -------------------------------------------- sky, sun, moon and the day cycle (group 2)
    case Fn::GetDayLength:
    case Fn::GetRegionDayLength:
    case Fn::GetDayOffset:
    case Fn::GetRegionDayOffset:
    {
      const bool parcel = fn == Fn::GetDayLength || fn == Fn::GetDayOffset;
      const bool length = fn == Fn::GetDayLength || fn == Fn::GetRegionDayLength;
      const SharedState& g = m_world.shared();
      int v = length ? int(m_world.region().dayLength) : DEFAULT_DAY_OFFSET;
      const int region = length ? g.regionEnv.dayLength : g.regionEnv.dayOffset;
      const int own = length ? g.parcelEnv.dayLength : g.parcelEnv.dayOffset;
      if (region >= 0) v = region;
      if (parcel && own >= 0) v = own;
      return Value::integer(v);
    }
    case Fn::GetRegionTimeOfDay:
    {
      // the same clock as llGetTimeOfDay (rezless measured that the two read alike)
      const SharedState& g = m_world.shared();
      const double angle = dayAngle(m_world.region(), m_now, g.regionEnv.dayLength);
      const double len = g.regionEnv.dayLength > 0 ? double(g.regionEnv.dayLength) : m_world.region().dayLength;
      return Value::number(float(angle / (2.0 * 3.14159265358979323846) * len));
    }
    case Fn::GetSunRotation:
    case Fn::GetRegionSunRotation:
    case Fn::GetMoonRotation:
    case Fn::GetRegionMoonRotation:
    case Fn::GetMoonDirection:
    case Fn::GetRegionMoonDirection:
    case Fn::GetRegionSunDirection:
    {
      const bool parcel = fn == Fn::GetSunRotation || fn == Fn::GetMoonRotation || fn == Fn::GetMoonDirection;
      const bool moon = fn == Fn::GetMoonRotation || fn == Fn::GetRegionMoonRotation || fn == Fn::GetMoonDirection || fn == Fn::GetRegionMoonDirection;
      const bool direction = fn == Fn::GetMoonDirection || fn == Fn::GetRegionMoonDirection || fn == Fn::GetRegionSunDirection;
      const SharedState& g = m_world.shared();
      const int id = moon ? 9 : 14;
      Value rotation;
      bool set = false;
      for (const SharedState::EnvLevel* level : {parcel ? &g.parcelEnv : nullptr, &g.regionEnv})
      {
        if (!level || !level->params.contains(id)) continue;
        std::vector<Value> vals;
        envValues(envDef(id)->shape, level->params.value(id), vals);
        rotation = vals[0];
        set = true;
        break;
      }
      if (!set)
      {
        const int len = parcel && g.parcelEnv.dayLength > 0 ? g.parcelEnv.dayLength : g.regionEnv.dayLength;
        const double theta = -(dayAngle(m_world.region(), m_now, len) + 3.14159265358979323846 / 2.0) + (moon ? 3.14159265358979323846 : 0.0);
        rotation = yRotation(theta);
      }
      if (!direction) return rotation;
      return cleanVector(rotatedVector(rotation, -1.0f, 0.0f, 0.0f));
    }

    // -------------------------------------------- environment settings (simulated)
    case Fn::GetEnvironment:
    {
      const float x = a[0].f[0], y = a[0].f[1];
      const bool region = x == -1.0f && y == -1.0f;
      if (!region && (x < 0.0f || y < 0.0f || x >= RegionSettings::SIZE || y >= RegionSettings::SIZE))
        return Value::makeList({Value::integer(ENV_NO_ENVIRONMENT)});
      const SharedState& g = m_world.shared();
      std::vector<Value> out;
      for (const Value& p : a[1].list)
      {
        step(m_line, m_column);
        const EnvDef* def = p.type == Type::Integer ? envDef(p.i) : nullptr;
        if (!def) return Value::makeList({Value::integer(ENV_INVALID_RULE)});
        if (def->id == ENVIRONMENT_DAYINFO_ID)
        {
          const int length = (!region && g.parcelEnv.dayLength > 0) ? g.parcelEnv.dayLength : (g.regionEnv.dayLength > 0 ? g.regionEnv.dayLength : int(m_world.region().dayLength));
          const int offset = (!region && g.parcelEnv.dayOffset >= 0) ? g.parcelEnv.dayOffset : (g.regionEnv.dayOffset >= 0 ? g.regionEnv.dayOffset : DEFAULT_DAY_OFFSET);
          const double angle = dayAngle(m_world.region(), m_now, length);
          out.push_back(Value::integer(length));
          out.push_back(Value::integer(offset));
          out.push_back(Value::integer(int(angle / (2.0 * 3.14159265358979323846) * length)));
          continue;
        }
        QJsonArray values;
        if (!region && g.parcelEnv.params.contains(def->id)) values = g.parcelEnv.params.value(def->id);
        else if (g.regionEnv.params.contains(def->id)) values = g.regionEnv.params.value(def->id);
        else values = envDefault(def->id);
        envValues(def->shape, values, out);
        // the sun and the moon turn with the clock until a script sets them
        if (def->id == 14 || def->id == 9 || def->id == 8)
        {
          const bool set = (!region && g.parcelEnv.params.contains(def->id)) || g.regionEnv.params.contains(def->id);
          if (!set)
          {
            const double theta = -(dayAngle(m_world.region(), m_now, g.regionEnv.dayLength) + 3.14159265358979323846 / 2.0);
            const Value sunRot = yRotation(theta), moonRot = yRotation(theta + 3.14159265358979323846);
            const Value sunDir = cleanVector(rotatedVector(sunRot, -1.0f, 0.0f, 0.0f)), moonDir = cleanVector(rotatedVector(moonRot, -1.0f, 0.0f, 0.0f));
            const size_t n = out.size();
            if (def->id == 14) { out[n - 7] = sunRot; out[n - 3] = sunDir; }
            else if (def->id == 9) { out[n - 7] = moonRot; out[n - 3] = moonDir; }
            else out[n - 3] = sunDir.f[2] >= 0.0f ? sunDir : moonDir;
          }
        }
      }
      Value result = Value::makeList(std::move(out));
      checkSize(result);
      return result;
    }
    case Fn::SetEnvironment:
    case Fn::SetAgentEnvironment:
    {
      const bool agent = fn == Fn::SetAgentEnvironment;
      SharedState& g = m_world.shared();
      SharedState::EnvLevel* level = nullptr;
      if (agent)
      {
        const ExperienceState& x = m_world.experience();
        if (!x.present) return Value::integer(ENV_NOT_EXPERIENCE);
        if (x.state != ExperienceState::None) return Value::integer(ENV_NO_EXPERIENCE_LAND);
        if (!m_world.agents().contains(a[0].s)) return Value::integer(ENV_INVALID_AGENT);
        if (!x.members.contains(a[0].s)) return Value::integer(ENV_NO_EXPERIENCE_PERMISSION);
        level = &g.agentEnv[a[0].s];
      }
      else
      {
        const float x = a[0].f[0], y = a[0].f[1];
        const bool region = x == -1.0f && y == -1.0f;
        if (!region && (x < 0.0f || y < 0.0f || x >= RegionSettings::SIZE || y >= RegionSettings::SIZE)) return Value::integer(ENV_NO_ENVIRONMENT);
        const QString parcelOwner = m_world.region().parcelOwner;
        if (!parcelOwner.isEmpty() && parcelOwner != m_world.ownerKey()) return Value::integer(ENV_NO_PERMISSIONS);
        level = region ? &g.regionEnv : &g.parcelEnv;
      }
      const std::vector<Value>& rules = a[agent ? 2 : 1].list;
      if (rules.empty())
      {
        *level = SharedState::EnvLevel();   // an empty list removes the overrides
        if (agent) g.agentEnv.remove(a[0].s);
        m_world.log(m_now, QJsonObject{{"type", "environment"}, {"op", "clear"}});
        return Value::integer(ENV_OK);
      }
      // all rules are checked before any is applied
      QMap<int, QJsonArray> parsed;
      for (size_t i = 0; i < rules.size();)
      {
        step(m_line, m_column);
        const EnvDef* def = rules[i].type == Type::Integer ? envDef(rules[i].i) : nullptr;
        if (!def || def->readOnly) return Value::integer(ENV_INVALID_RULE);
        const QString shape = def->shape;
        ++i;
        QJsonArray json;
        for (QChar t : shape)
        {
          if (i >= rules.size() || !envJson(t, rules[i], json)) return Value::integer(ENV_VALIDATION_FAIL);
          ++i;
        }
        parsed.insert(def->id, json);
      }
      for (auto it = parsed.constBegin(); it != parsed.constEnd(); ++it) level->params.insert(it.key(), it.value());
      m_world.log(m_now, QJsonObject{{"type", "environment"}, {"op", "set"}, {"params", int(parsed.size())}});
      return Value::integer(ENV_OK);
    }
    case Fn::ReplaceEnvironment:
    case Fn::ReplaceAgentEnvironment:
    {
      const bool agent = fn == Fn::ReplaceAgentEnvironment;
      SharedState& g = m_world.shared();
      SharedState::EnvLevel* level = nullptr;
      if (agent)
      {
        const ExperienceState& x = m_world.experience();
        if (!x.present) return Value::integer(ENV_NOT_EXPERIENCE);
        if (x.state != ExperienceState::None) return Value::integer(ENV_NO_EXPERIENCE_LAND);
        if (!m_world.agents().contains(a[0].s)) return Value::integer(ENV_INVALID_AGENT);
        if (!x.members.contains(a[0].s)) return Value::integer(ENV_NO_EXPERIENCE_PERMISSION);
        level = &g.agentEnv[a[0].s];
      }
      else
      {
        const float x = a[0].f[0], y = a[0].f[1];
        const bool region = x == -1.0f && y == -1.0f;
        if (!region && (x < 0.0f || y < 0.0f || x >= RegionSettings::SIZE || y >= RegionSettings::SIZE)) return Value::integer(ENV_NO_ENVIRONMENT);
        const QString parcelOwner = m_world.region().parcelOwner;
        if (!parcelOwner.isEmpty() && parcelOwner != m_world.ownerKey()) return Value::integer(ENV_NO_PERMISSIONS);
        if (a[2].i < -1 || a[2].i > 4) return Value::integer(ENV_INVALID_RULE);
        level = region ? &g.regionEnv : &g.parcelEnv;
      }
      const QString& setting = a[agent ? 2 : 1].s;
      QString key;
      if (!setting.isEmpty() && setting != NULL_KEY)
      {
        if (const InventoryItem* item = itemByNameOrKey(m_world, setting, 56)) key = item->key;
        else if (looksLikeUuid(setting)) key = setting.toLower();
        else return Value::integer(ENV_NO_ENVIRONMENT);
      }
      level->replacement = key;
      if (!agent)
      {
        if (a[3].i != -1) level->dayLength = a[3].i;
        if (a[4].i != -1) level->dayOffset = a[4].i;
      }
      m_world.log(m_now, QJsonObject{{"type", "environment"}, {"op", "replace"}, {"environment", key.isEmpty() ? NULL_KEY : key}});
      return Value::integer(ENV_OK);
    }
    case Fn::SetGroundTexture:
    {
      // the script owner must be an estate manager (or the estate owner); not on mainland. Simulated: the status is
      // ENV_OK, ENV_NO_PERMISSIONS, ENV_INVALID_RULE or ENV_VALIDATION_FAIL
      const EstateState& e = m_world.estate();
      const QString estateOwner = e.owner.isEmpty() ? m_world.ownerKey() : e.owner;
      if (e.mainland || !(m_world.ownerKey() == estateOwner || e.managers.contains(m_world.ownerKey()))) return Value::integer(ENV_NO_PERMISSIONS);
      const std::vector<Value>& rules = a[0].list;
      QMap<int, QJsonArray> parsed;
      for (size_t i = 0; i < rules.size();)
      {
        step(m_line, m_column);
        if (rules[i].type != Type::Integer) return Value::integer(ENV_INVALID_RULE);
        const int id = rules[i].i;
        QString shape;
        if (id >= 0 && id <= 3) shape = "s";
        else if (id >= 4 && id <= 7) shape = "ff";
        else if ((id >= 8 && id <= 11) || (id >= 16 && id <= 19)) shape = "v";
        else if (id >= 12 && id <= 15) shape = "f";
        else return Value::integer(ENV_INVALID_RULE);
        ++i;
        QJsonArray json;
        for (QChar t : shape)
        {
          if (i >= rules.size() || !envJson(t, rules[i], json)) return Value::integer(ENV_VALIDATION_FAIL);
          ++i;
        }
        parsed.insert(id, json);
      }
      for (auto it = parsed.constBegin(); it != parsed.constEnd(); ++it) m_world.shared().groundTextures.insert(it.key(), it.value());
      m_world.log(m_now, QJsonObject{{"type", "environment"}, {"op", "ground_texture"}, {"params", int(parsed.size())}});
      return Value::integer(ENV_OK);
    }

    // -------------------------------------------- sitting (group 3)
    // SIT_FLAG_ALLOW_UNSIT (2) is on in a new prim and a script can set the flags 2, 4, 16 and 32; bit 1 is read-only and
    // follows the sit target. rezless measured all of that (a new box reads 2, flags 18 read 18, 19 after llSitTarget, and
    // llSetLinkSitFlags(3, -1) reads 54).
    case Fn::GetLinkSitFlags:
    {
      const std::vector<int> links = primLinks(m_world, a[0].i);
      if (links.size() != 1) return Value::integer(0);
      const PrimState& p = primOf(m_world, links.front());
      return Value::integer((p.sitFlags & 0x36) | (p.sitTargetSet ? 1 : 0));
    }
    case Fn::SetLinkSitFlags:
      for (int link : primLinks(m_world, a[0].i))
      {
        primOf(m_world, link).sitFlags = a[1].i & 0x36;
        logPrim(m_world, m_now, "sit_flags", link, QJsonObject{{"flags", a[1].i & 0x36}});
      }
      return Value();
    case Fn::SitOnLink:
    {
      // checks in the order of the wiki's error list; the avatar is recorded as seated but not moved in the model
      const ExperienceState& x = m_world.experience();
      if (!x.present || x.state != ExperienceState::None) return Value::integer(-1);   // SIT_NOT_EXPERIENCE
      if (!m_world.agents().contains(a[0].s)) return Value::integer(-4);              // SIT_INVALID_AGENT
      if (!x.members.contains(a[0].s)) return Value::integer(-2);                     // SIT_NO_EXPERIENCE_PERMISSION
      const std::vector<int> links = primLinks(m_world, a[1].i);
      if (links.size() != 1) return Value::integer(-5);                               // SIT_INVALID_LINK
      if (m_world.attachPoint() != 0) return Value::integer(-7);                      // SIT_INVALID_OBJECT
      const int count = qMax(1, m_world.numberOfPrims());
      for (int link = links.front(); link <= count; ++link)
      {
        if (!primOf(m_world, link).sitTargetSet || !m_world.sitterOnTarget(link).isEmpty()) continue;
        m_world.gap().forcedSits[a[0].s] = link;
        m_world.log(m_now, QJsonObject{{"type", "sit"}, {"op", "sit_on_link"}, {"avatar", a[0].s}, {"link", shownLink(m_world, link)},
                                       {"note", "Recorded only: the avatar is not moved in the sandbox."}});
        return Value::integer(1);                                                     // SIT_OK
      }
      return Value::integer(-3);                                                      // SIT_NO_SIT_TARGET
    }

    // -------------------------------------------- viewer and world
    case Fn::MapBeacon:
      m_world.recordOnly(m_now, name, recordArgs(a));
      return Value();
    case Fn::OpenFloater:
      m_world.recordOnly(m_now, name, recordArgs(a));
      return Value::integer(0);
    case Fn::WorldPosToHUD:
    {
      // simulated: the sandbox's camera (llGetCameraPos: <128, 128, 20>, looking along +x, 60 degrees, 16:9); the answer is the
      // offset on the screen in screen widths and heights (0 at the middle), x = 0
      if (!(m_permissions & 0x400))
      {
        debug("Script trying to track camera but PERMISSION_TRACK_CAMERA permission not set");
        return Value::vector(0.0f, 0.0f, 0.0f);
      }
      const double lx = double(a[0].f[0]) - 128.0, ly = double(a[0].f[1]) - 128.0, lz = double(a[0].f[2]) - 20.0;
      if (lx <= 0.0) return Value::vector(0.0f, 0.0f, 0.0f);
      const double tanV = std::tan(1.0471976 / 2.0), tanH = tanV * 16.0 / 9.0;
      return Value::vector(0.0f, float(-(ly / lx) / tanH * 0.5), float((lz / lx) / tanV * 0.5));
    }
    case Fn::GetVisualParams:
    {
      // simulated: every avatar of the sandbox has the neutral shape, so every asked parameter is 0.0
      if (!m_world.agents().contains(a[0].s, Qt::CaseInsensitive)) return Value::makeList({Value::string("NOT FOUND")});
      std::vector<Value> out(a[1].list.size(), Value::number(0.0f));
      return Value::makeList(std::move(out));
    }
    case Fn::TargetedEmail:
    {
      const int target = a[0].i;
      if (target < 1 || target > 3)
      {
        debug("llTargetedEmail: the target must be TARGETED_EMAIL_ROOT_CREATOR, TARGETED_EMAIL_OBJECT_OWNER or both, so no email was sent.");
        return Value();
      }
      QStringList to;
      if (target & 0x02) to << "object owner";
      if (target & 0x01) to << "root creator";
      float p[3];
      m_world.position(p);
      if (!m_world.logFull())
        m_world.log(m_now, QJsonObject{{"type", "email_sent"}, {"address", to.join(" and ")}, {"from", m_world.objectKey() + "@lsl.secondlife.com"},
                                       {"subject", World::clip(a[1].s)}, {"message", World::clip(a[2].s)}, {"result", "recorded"},
                                       {"note", "Simulated: no email was sent."}});
      m_now = qMin(m_now + EMAIL_DELAY, 1.0e7);
      m_world.log(m_now, QJsonObject{{"type", "sleep"}, {"seconds", EMAIL_DELAY}, {"forced", "llTargetedEmail"}});
      return Value();
    }
    case Fn::SetParcelForSale:
    {
      // PARCEL_SALE_OK 0, _NO_PERMISSIONS 2, _INVALID_PRICE 4, _BAD_PARAMS 5 (the wiki list); the parcel is the sandbox's one parcel
      const QString owner = m_world.region().parcelOwner;
      if (!(m_permissions & 0x80000) || (!owner.isEmpty() && owner != m_world.ownerKey())) return Value::integer(2);
      SharedState::ParcelSale sale;
      const std::vector<Value>& rules = a[1].list;
      for (size_t i = 0; i < rules.size(); i += 2)
      {
        if (i + 1 >= rules.size() || rules[i].type != Type::Integer) return Value::integer(5);
        const Value& v = rules[i + 1];
        if (rules[i].i == 1 && v.type == Type::Integer) sale.price = v.i;
        else if (rules[i].i == 2 && (v.type == Type::Key || v.type == Type::String)) sale.agent = v.s;
        else if (rules[i].i == 3 && v.type == Type::Integer) sale.objects = v.i != 0;
        else return Value::integer(5);
      }
      if (a[0].i != 0)
      {
        const bool hasAgent = !sale.agent.isEmpty() && sale.agent != NULL_KEY;
        if (sale.price <= 0 && !hasAgent) return Value::integer(4);
        if (sale.price < 0) return Value::integer(4);
        sale.forSale = true;
      }
      else sale = SharedState::ParcelSale();
      m_world.shared().sale = sale;
      m_world.log(m_now, QJsonObject{{"type", "parcel"}, {"op", "for_sale"}, {"for_sale", sale.forSale}, {"price", sale.price}});
      return Value::integer(0);
    }
    case Fn::GetAttachedListFiltered:
    {
      // the wiki: [FILTER_INCLUDE, point] (may repeat; ATTACH_ANY_HUD -1 is every HUD point; none: every point) and
      // [FILTER_FLAGS, FILTER_FLAG_HUDS]. HUDs come back only with that flag, and only when the script has an experience
      // that is on in the region and the avatar has accepted it (the sandbox takes it that the HUD has a script of the
      // same experience). A pair it does not know is skipped (guessed: the wiki does not say what happens)
      if (!m_world.agents().contains(a[0].s, Qt::CaseInsensitive)) return Value::makeList({Value::string("NOT FOUND")});
      const std::vector<Value>& rules = a[1].list;
      QList<int> include;
      int flags = 0;
      bool unknown = false;
      for (size_t i = 0; i < rules.size(); i += 2)
      {
        const bool pair = i + 1 < rules.size() && rules[i].type == Type::Integer && rules[i + 1].type == Type::Integer;
        if (pair && rules[i].i == 1) include << rules[i + 1].i;
        else if (pair && rules[i].i == 2) flags |= rules[i + 1].i;
        else unknown = true;
      }
      const ExperienceState& x = m_world.experience();
      const bool huds = (flags & 1) && x.present && x.state == ExperienceState::None && x.members.contains(a[0].s);
      std::vector<Value> out;
      for (const auto& worn : m_world.attachmentsOf(a[0].s))
      {
        const bool hud = worn.second >= 31 && worn.second <= 38;
        if (hud && !huds) continue;
        if (!include.isEmpty() && !include.contains(worn.second) && !(hud && include.contains(-1))) continue;
        out.push_back(Value::key(worn.first));
      }
      if (unknown && !m_world.logFull())
        m_world.log(m_now, QJsonObject{{"type", "attached_list"}, {"note", "llGetAttachedListFiltered: an option pair the sandbox does not know was skipped (the wiki does not say what Second Life does)."}});
      Value result = Value::makeList(std::move(out));
      checkSize(result);
      return result;
    }

    // -------------------------------------------- experiences (simulated: the wiki gives no text for these four)
    case Fn::ClearExperience:
    case Fn::ClearExperiencePermissions:
    {
      ExperienceState& x = m_world.experience();
      const bool own = fn == Fn::ClearExperiencePermissions || a[1].s == x.key;
      if (x.present && own) x.members.removeAll(a[0].s);
      return Value();
    }
    case Fn::GetExperienceList:
    {
      const ExperienceState& x = m_world.experience();
      std::vector<Value> out;
      if (x.present && x.members.contains(a[0].s)) out.push_back(Value::key(x.key));
      return Value::makeList(std::move(out));
    }
    case Fn::SetExperienceKey:
    {
      // XP_ERROR_NO_EXPERIENCE (5) without an experience, its state (8, 9) when it is off, XP_ERROR_NOT_PERMITTED (4) for another key
      const ExperienceState& x = m_world.experience();
      if (!x.present) return Value::integer(5);
      if (x.state != ExperienceState::None) return Value::integer(x.state);
      return Value::integer(a[0].s == x.key ? 0 : 4);
    }

    // -------------------------------------------- inventory, ownership, rezzing
    case Fn::GetInventoryAcquireTime:
    {
      const InventoryItem* item = m_world.inventory().find(a[0].s);
      if (!item)
      {
        debug("Couldn't find item '" + World::clip(a[0].s) + "'");
        return Value::string(QString());
      }
      // simulated: every item came with the object, at the region's start time
      return Value::string(QDateTime::fromSecsSinceEpoch(m_world.region().unixStart, Qt::UTC).toString("yyyy-MM-ddTHH:mm:ssZ"));
    }
    case Fn::GiveAgentInventory:
    {
      // TRANSFER_OK 0, _BAD_OPTS -1, _NO_TARGET -2, _NO_ITEMS -4, _BAD_ROOT -5 (the lsl-definitions list); options are
      // [TRANSFER_DEST, text, TRANSFER_FLAGS, integer]. The wiki: no-copy items are left out, no-transfer items too when
      // the agent is not the owner, missing items fail without an error, a destination has at most four levels split by
      // "|" and may not be a system folder such as the Trash. Each item is given like llGiveInventory gives it, so an
      // avatar of the sandbox keeps the objects (the folder and other items are logged)
      const std::vector<Value>& rules = a[3].list;
      QStringList dest;
      bool hasDest = false;
      for (size_t i = 0; i < rules.size(); i += 2)
      {
        if (i + 1 >= rules.size() || rules[i].type != Type::Integer || !(rules[i].i == 0 || rules[i].i == 1) ||
            rules[i + 1].type != (rules[i].i == 0 ? Type::String : Type::Integer))
          return Value::integer(-1);
        if (rules[i].i != 0) continue;
        hasDest = true;
        dest.clear();
        for (const QString& part : rules[i + 1].s.split('|'))
          if (!part.trimmed().isEmpty()) dest << part.trimmed();
      }
      if (hasDest)
      {
        // guessed: which system folders are refused, and whether five levels are refused or cut (refused here)
        static const QStringList refused{"trash", "lost and found", "current outfit", "my outfits", "received items", "marketplace listings", "inbox"};
        if (dest.isEmpty() || dest.size() > 4 || refused.contains(dest.first().toLower())) return Value::integer(-5);
      }
      if (!m_world.agents().contains(a[0].s)) return Value::integer(-2);
      const bool toOwner = a[0].s.toLower() == m_world.ownerKey().toLower();
      QJsonArray given, skipped;
      QStringList seen;
      for (const Value& v : a[2].list)
      {
        if (v.type != Type::String && v.type != Type::Key) continue;
        const InventoryItem* found = m_world.inventory().find(v.s);
        if (!found || seen.contains(found->name)) continue;
        seen << found->name;
        if (!found->perms.copy || (!toOwner && !found->perms.transfer))
        {
          skipped.append(World::clip(found->name));
          continue;
        }
        InventoryItem item = *found;
        if (item.creator.isEmpty()) item.creator = m_world.ownerKey();
        const QString result = m_world.giveInventory(m_now, a[0].s, item);
        if (result == "given") given.append(World::clip(item.name));
        else skipped.append(World::clip(item.name));
      }
      if (given.isEmpty()) return Value::integer(-4);
      if (!m_world.logFull())
      {
        QJsonObject entry{{"type", "inventory"}, {"op", "give_folder"}, {"agent", a[0].s}, {"folder", World::clip(a[1].s)}, {"items", given},
                          {"note", "Simulated: an avatar of the sandbox keeps the objects; the folder and other items are only logged."}};
        if (hasDest) entry["destination"] = dest.join('|');
        if (!skipped.isEmpty()) entry["left_out"] = skipped;
        m_world.log(m_now, entry);
      }
      return Value::integer(0);
    }
    case Fn::TransferOwnership:
    {
      // TRANSFER_OK 0, _NO_TARGET -2, _NO_ATTACHMENT -7, _BAD_OPTS -1 (a flag other than TAKE and COPY)
      // WP-09 part 4: in the sandbox the owner really changes (after this round of scripts), see Sandbox::transferOwnership;
      // TRANSFER_NO_PERMS -6 for a no-transfer object, or a no-copy object with TRANSFER_FLAG_COPY
      const int sandboxAnswer = m_world.transferOwnership(m_now, a[0].s, a[1].i);
      if (sandboxAnswer != World::NOT_SIMULATED)
      {
        if (!m_world.logFull())
          m_world.log(m_now, QJsonObject{{"type", "ownership"}, {"op", "transfer"}, {"agent", a[0].s}, {"flags", a[1].i}, {"result", sandboxAnswer}});
        return Value::integer(sandboxAnswer);
      }
      if (a[1].i & ~0x6) return Value::integer(-1);
      if (!m_world.agents().contains(a[0].s)) return Value::integer(-2);
      if (m_world.attachPoint() != 0) return Value::integer(-7);
      m_world.log(m_now, QJsonObject{{"type", "ownership"}, {"op", "transfer"}, {"agent", a[0].s}, {"flags", a[1].i},
                                     {"note", "Recorded only: the owner of the object does not change in a run without the sandbox."}});
      return Value::integer(0);
    }
    case Fn::GetObjectLinkKey:
    {
      ObjectDetails d;
      if (!m_world.details(a[0].s, d) || d.avatar || a[1].i < 1 || a[1].i > d.prims) return Value::key(NULL_KEY);
      return Value::key(a[1].i == 1 ? d.key : Inventory::derivedKey(d.key, "link/" + QString::number(a[1].i)));
    }
    case Fn::RezObjectWithParams:
    {
      const InventoryItem* item = m_world.inventory().find(a[0].s);
      if (!item || item->type != 6)
      {
        debug("Couldn't find object '" + World::clip(a[0].s) + "'");
        return Value::key(NULL_KEY);
      }
      // the shapes of the rules (REZ_*): 0 start parameter, 1 flags, 2 position, 3 rotation, 4 velocity, 5 acceleration, 6 torque,
      // 7 omega, 8 damage, 9 sound, 10 collision sound, 11 locked axes, 12 damage type, 13 start string
      static const char* const SHAPES[] = {"i", "i", "vii", "ri", "vii", "vi", "vi", "viff", "f", "sfi", "sf", "v", "i", "s"};
      float pos[3];
      m_world.position(pos);
      int startParam = 0, flags = 0, ruleCount = 0;
      QString startString;
      const std::vector<Value>& rules = a[1].list;
      for (size_t i = 0; i < rules.size();)
      {
        step(m_line, m_column);
        const int id = rules[i].type == Type::Integer ? rules[i].i : -1;
        if (id < 0 || id > 13)
        {
          debug(name + ": unknown rez parameter.");
          return Value::key(NULL_KEY);
        }
        ++i;
        QJsonArray json;
        const QString shape = SHAPES[id];
        for (QChar t : shape)
          if (i >= rules.size() || !envJson(t, rules[i++], json))
          {
            debug(name + ": a rez parameter has the wrong values.");
            return Value::key(NULL_KEY);
          }
        ++ruleCount;
        if (id == 0) startParam = json.at(0).toInt();
        else if (id == 1) flags = json.at(0).toInt();
        else if (id == 13) startString = json.at(0).toString();
        else if (id == 2)
        {
          const bool relative = json.at(3).toInt() != 0;
          for (int k = 0; k < 3; ++k) pos[k] = float(json.at(k).toDouble()) + (relative ? pos[k] : 0.0f);
        }
      }
      float here[3];
      m_world.position(here);
      const double dx = double(pos[0]) - here[0], dy = double(pos[1]) - here[1], dz = double(pos[2]) - here[2];
      QJsonObject entry{{"type", "rez"}, {"item", World::clip(item->name)}, {"position", vecJson(pos)}, {"param", startParam}, {"flags", flags},
                        {"rules", ruleCount}, {"function", name}};
      if (!startString.isEmpty()) entry["param_string"] = World::clip(startString);
      if (std::sqrt(dx * dx + dy * dy + dz * dz) > 10.0)   // Second Life rezzes within 10 m of the rezzing object
      {
        entry["result"] = "too_far";
        if (!m_world.logFull()) m_world.log(m_now, entry);
        return Value::key(NULL_KEY);
      }
      // WP-09 part 1: an item with scripts (or an object taken back) becomes a live object (see llRezObject)
      const QString itemName = item->name;
      QString id, problem;
      const bool live = m_world.rezObject(m_now, *item, pos, startParam, startString, id, problem);
      if (!live)
      {
        if (problem != "not_simulated")
        {
          entry["result"] = "sandbox_limit";
          entry["note"] = problem;
          if (!m_world.logFull()) m_world.log(m_now, entry);
          return Value::key(NULL_KEY);
        }
        id = nextKey();
      }
      m_world.gap().rezzed.insert(id, itemName);
      entry["result"] = "ok";
      entry["object"] = id;
      if (!m_world.logFull()) m_world.log(m_now, entry);
      if (!live) queueEvent(Event{"object_rez", {Value::key(id)}, QString(), QString()});   // a live object: the sandbox queues it once the object exists
      return Value::key(id);
    }
    case Fn::DerezObject:
    {
      // TRUE when the object was rezzed by this object and is still there; flags DEREZ_DIE 0, _MAKE_TEMP 1, _TO_INVENTORY 2
      GapState& g = m_world.gap();
      if (a[1].i < 0 || a[1].i > 2 || !g.rezzed.contains(a[0].s)) return Value::integer(0);
      const QString item = g.rezzed.take(a[0].s);
      if (a[1].i != 1)   // MAKE_TEMP leaves the object in place
      {
        m_world.log(m_now, QJsonObject{{"type", "rez"}, {"op", a[1].i == 0 ? "derez" : "derez_to_inventory"}, {"object", a[0].s}, {"item", World::clip(item)}});
        // WP-09: a live object of the sandbox is deleted, or goes back into this object's inventory with its state
        m_world.derezObject(m_now, a[0].s, a[1].i);
      }
      else g.rezzed.insert(a[0].s, item);
      return Value::integer(1);
    }
    case Fn::DetectedRezzer:
    {
      if (a[0].i < 0 || a[0].i >= qint32(m_detected.size())) return Value::key(NULL_KEY);
      // WP-09: a live object of the sandbox knows its rezzer
      ObjectDetails d;
      if (m_world.details(m_detected[size_t(a[0].i)].key, d) && !d.avatar && !d.rezzer.isEmpty()) return Value::key(d.rezzer);
      return Value::key(m_world.gap().rezzed.contains(m_detected[size_t(a[0].i)].key) ? m_world.objectKey() : NULL_KEY);
    }

    // -------------------------------------------- group 4: damage, health, game controller (simulated)
    case Fn::Damage:
    {
      const QString target = a[0].s.toLower();
      const double amount = double(a[1].f[0]);
      // WP-08 task 30: negative damage heals (the wiki, llDamage: "Negative damage can be used to heal instead"); 0 does nothing
      if (amount == 0.0 || !std::isfinite(amount)) return Value();
      // the wiki: at most 10 calls in 30 seconds per receiver, except on the avatar wearing this attachment or sitting on this
      // object, or when the damage is negative; more shout an error on DEBUG_CHANNEL (the text is the sandbox's own; the wiki
      // gives none) and do nothing
      const bool ownWearer = target == m_world.ownerKey().toLower() && m_world.attachPoint() > 0;
      if (amount > 0.0 && !ownWearer && !m_world.sitsOnObject(a[0].s) && !m_world.shared().allowDamage(target, m_now))
      {
        debug(QString("llDamage: too many damage requests for %1: at most %2 in %3 seconds per receiver.")
                .arg(a[0].s).arg(SharedState::DAMAGE_CALLS).arg(int(SharedState::DAMAGE_SECONDS)));
        return Value();
      }
      // the Sandbox: an object of the world (this one too), a seated avatar's seat, or an avatar (what it wears gets the
      // events; its health is the avatar's, shared by everything it wears) (Sandbox::damageOther)
      if (m_world.damageOther(m_now, a[0].s, amount, a[2].i)) return Value();
      // a plain World (one script alone)
      const bool self = target == m_world.objectKey().toLower() || target == m_world.primKey().toLower() || ownWearer;
      if (self) damageEvent(m_world.objectKey(), m_world.objectName(), amount, a[2].i, QString(), !ownWearer);
      else if (target == m_world.ownerKey().toLower())
      {
        double before = 0.0, after = 0.0;
        m_world.shared().hitAvatar(target, amount, m_now, before, after);
        if (!m_world.logFull())
          m_world.log(m_now, QJsonObject{{"type", "damage"}, {"target", m_world.ownerKey()}, {"health", after},
                                         {"note", "Simulated: only the health changes; nothing the avatar wears has scripts here."}});
      }
      else if (!m_world.logFull())
        m_world.log(m_now, QJsonObject{{"type", "damage"}, {"target", a[0].s},
                                       {"note", m_world.gap().rezzed.contains(a[0].s)
                                                  ? "Simulated: an object's health is its PRIM_HEALTH, which damage does not change; that object's scripts get no damage events here."
                                                  : "Simulated: no avatar or object of the sandbox has that key, so nothing was damaged."}});
      return Value();
    }
    case Fn::AdjustDamage:
    {
      // the wiki: from any event other than on_damage an error is shouted on DEBUG_CHANNEL (the text is the sandbox's own;
      // the wiki gives none); indexes out of range fail silently
      if (!m_damageAdjustable)
      {
        debug("llAdjustDamage can only be called in the on_damage event.");
        return Value();
      }
      if (a[0].i >= 0 && a[0].i < qint32(m_detected.size()))
      {
        Detected& d = m_detected[size_t(a[0].i)];
        d.damage = a[1].f[0];
        d.damageAdjusted = true;
        if (size_t(a[0].i) < m_damageInFlight.size()) m_damageInFlight[size_t(a[0].i)] = d;
      }
      return Value();
    }
    case Fn::DetectedDamage:
    {
      if (a[0].i < 0 || a[0].i >= qint32(m_detected.size()) || !m_detected[size_t(a[0].i)].damageEvent) return Value::makeList({});
      const Detected& d = m_detected[size_t(a[0].i)];
      return Value::makeList({Value::number(d.damage), Value::integer(d.damageType), Value::number(d.originalDamage)});
    }
    case Fn::GetHealth:
    {
      // WP-08 task 29: one health whichever way it is asked. An avatar's is kept for the whole region; an object's is its
      // PRIM_HEALTH (the wiki: objects start with 0, damage never changes it), the same as OBJECT_HEALTH. An unknown key: 0.
      double kept = 0.0;
      if (m_world.healthOf(a[0].s, kept)) return Value::number(float(kept));
      const QString k = a[0].s.toLower();
      if (k == m_world.ownerKey().toLower()) return Value::number(float(m_world.shared().healthOfAvatar(k, m_now)));
      if (k == m_world.objectKey().toLower() || k == m_world.primKey().toLower())
        return Value::number(m_world.primStore().prim(qMax(1, m_world.linkNumber()), m_world.numberOfPrims()).health);
      return Value::number(0.0f);
    }
    case Fn::GetGameControlMode: return Value::integer(m_world.shared().gameControl.value(a[0].s.toLower()).mode);
    case Fn::GetGameControlModeButtons: return Value::integer(m_world.shared().gameControl.value(a[0].s.toLower()).buttons);
    case Fn::GetGameControlModeAxes:
    {
      std::vector<Value> out;
      for (double v : m_world.shared().gameControl.value(a[0].s.toLower()).axes) out.push_back(Value::number(float(v)));
      return Value::makeList(out);
    }

    // -------------------------------------------- pathfinding (simulated: one flat region, no obstacles, no navmesh)
    case Fn::CreateCharacter:
    case Fn::UpdateCharacter:
    {
      CharacterState& c = m_world.character();
      const QString fname = fn == Fn::CreateCharacter ? "llCreateCharacter" : "llUpdateCharacter";
      if (fn == Fn::UpdateCharacter && !c.exists) { pathfindingNote(fname, "the object is not a pathfinding character, so nothing changes"); return Value(); }
      // llUpdateCharacter changes only the settings it names. A second llCreateCharacter starts again from the defaults but keeps
      // the character's radius and length (rezless measured: the speed fell back to the default, the size stayed)
      CharacterState t = c;
      if (fn == Fn::CreateCharacter)
      {
        t = CharacterState();
        if (c.exists) { t.radius = c.radius; t.length = c.length; }
      }
      const QString error = Pathfinding::applyCharacterOptions(t, a[0].list);
      if (!error.isEmpty()) { pathfindingDebug(fname + ": " + error); return Value(); }
      t.exists = true;
      c = t;
      if (!m_world.logFull())
        m_world.log(m_now, QJsonObject{{"type", "pathfinding"}, {"function", fname}, {"speed", c.desiredSpeed}, {"max_speed", c.maxSpeed},
                                       {"note", "Simulated: the sandbox keeps the settings; it moves the character in a straight line at its desired speed."}});
      return Value();
    }
    case Fn::DeleteCharacter:
    {
      m_world.character() = CharacterState();
      return Value();
    }
    case Fn::NavigateTo:
    {
      CharacterState& c = m_world.character();
      if (!c.exists) { noCharacter("llNavigateTo"); return Value(); }
      const QString error = Pathfinding::applyNavigateOptions(c, a[1].list);
      if (!error.isEmpty()) { pathfindingDebug("llNavigateTo: " + error); return Value(); }
      float here[3];
      m_world.position(here);
      const float goal[3] = {a[0].f[0], a[0].f[1], a[0].f[2]};
      c.mode = CharacterState::None;
      if (!Pathfinding::insideRegion(here)) { pathUpdate(Pathfinding::PU_FAILURE_INVALID_START); return Value(); }
      // the sandbox region has no neighbour (llEdgeOfWorld is TRUE), so a goal outside it is no goal
      if (!Pathfinding::insideRegion(goal)) { pathUpdate(Pathfinding::PU_FAILURE_INVALID_GOAL); return Value(); }
      c.mode = CharacterState::Navigate;
      c.points = {{goal[0], goal[1], goal[2]}};
      c.slowdownSent = false;
      pathfindingNote("llNavigateTo", "walking in a straight line (the sandbox has no navmesh); the character moves in \"step\" inputs");
      return Value();
    }
    case Fn::PatrolPoints:
    {
      CharacterState& c = m_world.character();
      if (!c.exists) { noCharacter("llPatrolPoints"); return Value(); }
      std::vector<std::array<float, 3>> points;
      for (const Value& v : a[0].list)
      {
        if (v.type != Type::Vector) { pathfindingDebug("llPatrolPoints: the list must hold only vectors"); return Value(); }
        points.push_back({v.f[0], v.f[1], v.f[2]});
      }
      if (points.size() < 2) { pathfindingDebug("llPatrolPoints: at least two positions are needed"); return Value(); }
      const QString error = Pathfinding::applyPatrolOptions(c, a[1].list);
      if (!error.isEmpty()) { pathfindingDebug("llPatrolPoints: " + error); return Value(); }
      c.mode = CharacterState::Patrol;
      c.points = points;
      c.next = 0;
      pathfindingNote("llPatrolPoints", "walking the points in order and starting again at the first (a guess); nothing is raised on the way");
      return Value();
    }
    case Fn::WanderWithin:
    {
      CharacterState& c = m_world.character();
      if (!c.exists) { noCharacter("llWanderWithin"); return Value(); }
      const QString error = Pathfinding::applyWanderOptions(c, a[2].list);
      if (!error.isEmpty()) { pathfindingDebug("llWanderWithin: " + error); return Value(); }
      c.mode = CharacterState::Wander;
      for (int i = 0; i < 3; ++i) { c.origin[i] = a[0].f[i]; c.halfExtent[i] = std::fabs(a[1].f[i]); }
      float first[3] = {c.origin[0], c.origin[1], c.origin[2]};
      for (int i = 0; i < 2; ++i)
      {
        c.random = c.random * 1664525u + 1013904223u;
        const float r = float(c.random >> 8) / 16777216.0f;
        first[i] = qBound(1.0f, c.origin[i] + (r * 2.0f - 1.0f) * c.halfExtent[i], Pathfinding::REGION_SIZE - 1.0f);
      }
      c.points = {{first[0], first[1], first[2]}};
      pathfindingNote("llWanderWithin", "walking to random points of the box (the same ones in every run); nothing is raised on the way");
      return Value();
    }
    case Fn::Pursue:
    case Fn::Evade:
    {
      const QString fname = fn == Fn::Pursue ? "llPursue" : "llEvade";
      CharacterState& c = m_world.character();
      if (!c.exists) { noCharacter(fname); return Value(); }
      if (fn == Fn::Pursue)
      {
        const QString error = Pathfinding::applyPursueOptions(c, a[1].list);
        if (!error.isEmpty()) { pathfindingDebug(fname + ": " + error); return Value(); }
      }
      ObjectDetails d;
      if (!m_world.details(a[0].s, d)) { c.mode = CharacterState::None; pathUpdate(Pathfinding::PU_FAILURE_TARGET_GONE); return Value(); }
      c.target = a[0].s;
      c.mode = fn == Fn::Pursue ? CharacterState::Pursue : CharacterState::Evade;
      c.reachedSent = false;
      c.spottedSent = false;
      pathfindingNote(fname, fn == Fn::Pursue ? "walking toward the target (PURSUIT_INTERCEPT and PURSUIT_FUZZ_FACTOR are kept, not used)"
                                             : "walking away from the target; open ground has nowhere to hide, so only PU_EVADE_SPOTTED comes");
      return Value();
    }
    case Fn::FleeFrom:
    {
      CharacterState& c = m_world.character();
      if (!c.exists) { noCharacter("llFleeFrom"); return Value(); }
      if (!(a[1].f[0] > 0.0f)) return Value();
      c.mode = CharacterState::Flee;
      for (int i = 0; i < 3; ++i) c.from[i] = a[0].f[i];
      c.fleeDistance = double(a[1].f[0]);
      pathfindingNote("llFleeFrom", "walking straight away from the position until the distance is reached (PU_GOAL_REACHED is a guess)");
      return Value();
    }
    case Fn::ExecCharacterCmd:
    {
      CharacterState& c = m_world.character();
      if (!c.exists) { noCharacter("llExecPathingCmd"); return Value(); }
      if (a[0].i == 0 || a[0].i == 2) { c.mode = CharacterState::None; pathfindingNote("llExecCharacterCmd", "stopped"); }
      else if (a[0].i == 1)
      {
        const std::vector<Value>& o = a[1].list;
        if (o.empty() || (o[0].type != Type::Float && o[0].type != Type::Integer))
        {
          pathfindingDebug("llExecCharacterCmd: CHARACTER_CMD_JUMP needs the height as the first option");
          return Value();
        }
        ++c.jumps;
        pathfindingNote("llExecCharacterCmd", "jump recorded; the sandbox does not move the character up");
      }
      return Value();
    }
    case Fn::GetClosestNavPoint:
    {
      double radius = 20.0;
      const QString error = Pathfinding::checkNavPointOptions(a[1].list, &radius);
      if (!error.isEmpty()) { pathfindingDebug("llGetClosestNavPoint: " + error); return Value::makeList({}); }
      const float point[3] = {a[0].f[0], a[0].f[1], a[0].f[2]};
      float found[3];
      if (!Pathfinding::closestNavPoint(point, m_world.region().ground, radius, found)) return Value::makeList({});
      return Value::makeList({Value::vector(found[0], found[1], found[2])});
    }
    case Fn::GetStaticPath:
    {
      // [waypoints..., status]: the lsl-definitions say the answer uses the PU_ codes; the sandbox's navmesh is the flat region
      // a radius outside 0.125 .. 5 gives an empty list (rezless measured: -1, 0.1 and 6 gave [], 0.125 and 5 an answer)
      if (!(a[2].f[0] >= 0.125f && a[2].f[0] <= 5.0f)) return Value::makeList({});
      const QString error = Pathfinding::checkStaticPathOptions(a[3].list);
      if (!error.isEmpty()) { pathfindingDebug("llGetStaticPath: " + error); return Value::makeList({Value::integer(Pathfinding::PU_FAILURE_OTHER)}); }
      const float start[3] = {a[0].f[0], a[0].f[1], a[0].f[2]}, end[3] = {a[1].f[0], a[1].f[1], a[1].f[2]};
      if (!Pathfinding::insideRegion(start)) return Value::makeList({Value::integer(Pathfinding::PU_FAILURE_INVALID_START)});
      if (!Pathfinding::insideRegion(end)) return Value::makeList({Value::integer(Pathfinding::PU_FAILURE_INVALID_GOAL)});
      const float ground = m_world.region().ground;
      return Value::makeList({Value::vector(start[0], start[1], ground), Value::vector(end[0], end[1], ground), Value::integer(Pathfinding::PU_GOAL_REACHED)});
    }

    // -------------------------------------------- god mode (the owner of a sandbox object never has the god bit)
    case Fn::GodLikeRezObject:
    case Fn::SetInventoryPermMask:
    case Fn::SetObjectPermMask:
    {
      const char* fname = fn == Fn::GodLikeRezObject ? "llGodLikeRezObject" : (fn == Fn::SetInventoryPermMask ? "llSetInventoryPermMask" : "llSetObjectPermMask");
      QJsonArray args;
      for (const Value& v : a) args.append(v.type == Type::Integer ? QJsonValue(v.i) : QJsonValue(World::clip(toLslString(v))));
      if (!m_world.logFull())
        m_world.log(m_now, QJsonObject{{"type", "god_mode"}, {"function", QString::fromLatin1(fname)}, {"args", args},
                                       {"note", "Simulated: only a god-mode account can use this function and the sandbox owner has no god bit, so nothing happens (what Second Life does for a non-god owner was not measured)."}});
      return Value();
    }

    // -------------------------------------------- RSA signatures (rsa.h)
    case Fn::SignRSA: return Value::string(Rsa::sign(a[0].s, a[1].s.toUtf8(), a[2].s));
    case Fn::VerifyRSA: return Value::integer(Rsa::verify(a[0].s, a[1].s.toUtf8(), a[2].s, a[3].s) ? 1 : 0);

    default:
      break;
  }
  handled = false;
  return Value();
}

} // namespace lsl
