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
        for (int f : facesOf(face)) p.faces[f].renderMaterial = key;
        logPrim(m_world, m_now, "render_material", link, QJsonObject{{"face", face}, {"material", key.isEmpty() ? NULL_KEY : key}});
      }
      return Value();
    }
    case Fn::GetRenderMaterial:
    {
      const std::vector<int> faces = facesOf(a[0].i);
      if (faces.empty()) return Value::string(NULL_KEY);
      const QString key = primOf(m_world, qMax(1, m_world.linkNumber())).faces[faces.front()].renderMaterial;
      if (key.isEmpty()) return Value::string(NULL_KEY);
      const InventoryItem* item = itemByKey(m_world, key, 57);
      return Value::string(item ? item->name : key);
    }
    case Fn::IsLinkGLTFMaterial:
    {
      const std::vector<int> links = primLinks(m_world, a[0].i);
      for (int link : links)
        for (int f : facesOf(a[1].i))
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
      const GapState& g = m_world.gap();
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
      const GapState& g = m_world.gap();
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
      const GapState& g = m_world.gap();
      const int id = moon ? 9 : 14;
      Value rotation;
      bool set = false;
      for (const GapState::EnvLevel* level : {parcel ? &g.parcelEnv : nullptr, &g.regionEnv})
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
      const GapState& g = m_world.gap();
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
      GapState& g = m_world.gap();
      GapState::EnvLevel* level = nullptr;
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
        *level = GapState::EnvLevel();   // an empty list removes the overrides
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
      GapState& g = m_world.gap();
      GapState::EnvLevel* level = nullptr;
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
      for (auto it = parsed.constBegin(); it != parsed.constEnd(); ++it) m_world.gap().groundTextures.insert(it.key(), it.value());
      m_world.log(m_now, QJsonObject{{"type", "environment"}, {"op", "ground_texture"}, {"params", int(parsed.size())}});
      return Value::integer(ENV_OK);
    }

    default:
      break;
  }
  handled = false;
  return Value();
}

} // namespace lsl
