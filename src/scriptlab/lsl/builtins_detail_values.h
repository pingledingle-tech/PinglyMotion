/*
 * PinglyMotion Script Lab - LSL interpreter: helpers for rotations, JSON and text
 *
 * Part of builtins_internal.h, which includes it after its own helpers; include builtins_internal.h,
 * not this file. Only for the builtins_*.cpp files.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_BUILTINS_DETAIL_VALUES_H
#define LSL_BUILTINS_DETAIL_VALUES_H

namespace lsl
{

namespace builtin_detail
{

// ---- rotations (step 9b-1). Quaternions as x y z s, in float like the Second Life servers.
struct Quat { float x, y, z, s; };

inline Quat quatOf(const Value& v) { return Quat{v.f[0], v.f[1], v.f[2], v.f[3]}; }
inline Value rotationOf(const Quat& q) { return Value::rotation(q.x, q.y, q.z, q.s); }

inline Quat normalized(Quat q)
{
  const float m = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.s * q.s);
  if (!(m > 1.0e-7f) || !std::isfinite(m)) return Quat{0.0f, 0.0f, 0.0f, 1.0f};
  return Quat{q.x / m, q.y / m, q.z / m, q.s / m};
}

// llEuler2Rot: roll about x, pitch about y, yaw about z (the viewer's setEulerAngles)
inline Quat eulerToQuat(float roll, float pitch, float yaw)
{
  roll *= 0.5f; pitch *= 0.5f; yaw *= 0.5f;
  const float cx = std::cos(roll), cy = std::cos(pitch), cz = std::cos(yaw);
  const float sx = std::sin(roll), sy = std::sin(pitch), sz = std::sin(yaw);
  Quat q{sx * cy * cz - cx * sy * sz, cx * sy * cz + sx * cy * sz, cx * cy * sz - sx * sy * cz, cx * cy * cz + sx * sy * sz};
  return normalized(q);
}

// llRot2Euler: roll, pitch, yaw of a rotation (the viewer's getEulerAngles)
inline void quatToEuler(Quat q, float out[3])
{
  q = normalized(q);
  const float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
  const float xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
  const float sx = q.s * q.x, sy = q.s * q.y, sz = q.s * q.z;
  const float m00 = 1.0f - 2.0f * (yy + zz), m01 = 2.0f * (xy + sz), m02 = 2.0f * (xz - sy);
  const float m10 = 2.0f * (xy - sz), m11 = 1.0f - 2.0f * (xx + zz), m12 = 2.0f * (yz + sx);
  const float m22 = 1.0f - 2.0f * (xx + yy);
  const float cosY = std::sqrt(m00 * m00 + m01 * m01);
  if (cosY > 0.00001f)
  {
    out[0] = std::atan2(m12, m22);
    out[1] = std::atan2(-m02, cosY);
    out[2] = std::atan2(m01, m00);
  }
  else
  {
    out[0] = 0.0f;
    out[1] = std::atan2(-m02, cosY);
    out[2] = std::atan2(-m10, m11);
  }
}

// a unit vector turned by a rotation (v * q in LSL)
inline Value rotatedAxis(Quat q, float vx, float vy, float vz)
{
  q = normalized(q);
  // t = 2 * cross(q.xyz, v); v' = v + s * t + cross(q.xyz, t)
  const float tx = 2.0f * (q.y * vz - q.z * vy), ty = 2.0f * (q.z * vx - q.x * vz), tz = 2.0f * (q.x * vy - q.y * vx);
  float rx = vx + q.s * tx + (q.y * tz - q.z * ty);
  float ry = vy + q.s * ty + (q.z * tx - q.x * tz);
  float rz = vz + q.s * tz + (q.x * ty - q.y * tx);
  const float m = std::sqrt(rx * rx + ry * ry + rz * rz);
  if (m > 0.0f) { rx /= m; ry /= m; rz /= m; }
  return Value::vector(rx, ry, rz);
}

inline Quat axisAngleToQuat(const float axis[3], float angle)
{
  float ax = axis[0], ay = axis[1], az = axis[2];
  const float m = std::sqrt(ax * ax + ay * ay + az * az);
  if (m > 0.0f) { ax /= m; ay /= m; az /= m; }
  const float c = std::cos(angle * 0.5f), s = std::sin(angle * 0.5f);
  return normalized(Quat{ax * s, ay * s, az * s, c});
}

// llRotBetween: the shortest rotation that turns vector a onto vector b
inline Quat shortestArc(const float a[3], const float b[3])
{
  const float ab = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
  const float cx = a[1] * b[2] - a[2] * b[1], cy = a[2] * b[0] - a[0] * b[2], cz = a[0] * b[1] - a[1] * b[0];
  const float cc = cx * cx + cy * cy + cz * cz;
  if (ab * ab + cc > 0.0f)
  {
    if (cc > 0.0f)
    {
      const float s = std::sqrt(ab * ab + cc) + ab;
      const float m = 1.0f / std::sqrt(cc + s * s);
      return Quat{cx * m, cy * m, cz * m, s * m};
    }
    if (ab > 0.0f) return Quat{0.0f, 0.0f, 0.0f, 1.0f};
    // opposite vectors: a half turn about an axis perpendicular to a
    const float s = std::sqrt(a[0] * a[0] + a[1] * a[1]);
    if (s > 0.0f) return Quat{-a[1] / s, a[0] / s, 0.0f, 0.0f};
    return Quat{1.0f, 0.0f, 0.0f, 0.0f};
  }
  return Quat{0.0f, 0.0f, 0.0f, 1.0f};
}

// llAxes2Rot: the rotation whose rows are fwd, left and up (the viewer's LLMatrix3::quaternion)
inline Quat axesToQuat(const float f[3], const float l[3], const float u[3])
{
  const float* m[3] = {f, l, u};
  const float trace = m[0][0] + m[1][1] + m[2][2];
  Quat q{0.0f, 0.0f, 0.0f, 1.0f};
  if (trace > 0.0f)
  {
    float s = std::sqrt(trace + 1.0f);
    q.s = s * 0.5f;
    s = 0.5f / s;
    q.x = (m[1][2] - m[2][1]) * s;
    q.y = (m[2][0] - m[0][2]) * s;
    q.z = (m[0][1] - m[1][0]) * s;
  }
  else
  {
    static const int next[3] = {1, 2, 0};
    int i = 0;
    if (m[1][1] > m[0][0]) i = 1;
    if (m[2][2] > m[i][i]) i = 2;
    const int j = next[i], k = next[j];
    float v[3];
    float s = std::sqrt((m[i][i] - (m[j][j] + m[k][k])) + 1.0f);
    v[i] = s * 0.5f;
    if (s != 0.0f) s = 0.5f / s;
    q.s = (m[j][k] - m[k][j]) * s;
    v[j] = (m[i][j] + m[j][i]) * s;
    v[k] = (m[i][k] + m[k][i]) * s;
    q.x = v[0]; q.y = v[1]; q.z = v[2];
  }
  return normalized(q);
}

// ---- JSON (second round of pure functions). Written from the Second Life wiki pages
// "Json usage in LSL", llJsonGetValue, llJsonSetValue, llJson2List and llList2Json. Like Second
// Life the reader is lenient: an empty value ([ , ] or {"a":,}) is null, and a scalar keeps
// its text exactly as written (a number read back is the same text, "3.2" stays "3.2").
const QChar JSON_INVALID_C(0xFDD0), JSON_OBJECT_C(0xFDD1), JSON_ARRAY_C(0xFDD2), JSON_NUMBER_C(0xFDD3),
  JSON_STRING_C(0xFDD4), JSON_NULL_C(0xFDD5), JSON_TRUE_C(0xFDD6), JSON_FALSE_C(0xFDD7), JSON_DELETE_C(0xFDD8);
const int JSON_MAX_DEPTH = 100;   // deeper nesting counts as invalid JSON (sandbox choice: no stack overflow)

struct JsonNode
{
  enum Kind { Object, Array, String, Number, True, False, Null, Empty } kind = Null;
  QString raw;                    // a scalar's text as written; a container's text as written while unchanged
  std::vector<QString> keys;      // an object's keys, as written (with their quotes)
  std::vector<JsonNode> items;    // an object's values or an array's items
};

inline bool jsonSpace(QChar c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

inline bool jsonIsNumber(const QString& t)
{
  static const QRegularExpression number("^-?(0|[1-9][0-9]*)(\\.[0-9]+)?([eE][+-]?[0-9]+)?$");
  return number.match(t).hasMatch();
}

class JsonReader
{
  public:
    explicit JsonReader(const QString& text) : m_s(text) {}

    // the whole text as one value; false when it is not valid JSON
    bool document(JsonNode& out)
    {
      skip();
      if (!value(out, 0, true)) return false;
      skip();
      return m_p == m_s.size();
    }

  private:
    const QString& m_s;
    int m_p = 0;

    void skip() { while (m_p < m_s.size() && jsonSpace(m_s[m_p])) ++m_p; }

    bool string(QString& raw)
    {
      const int start = m_p++;
      while (m_p < m_s.size())
      {
        const QChar c = m_s[m_p];
        if (c == '\\') { m_p += 2; continue; }
        ++m_p;
        if (c == '"') { raw = m_s.mid(start, m_p - start); return true; }
      }
      return false;
    }

    // inside a container a value ends at , ] or }; topLevel: at the end of the text
    bool value(JsonNode& out, int depth, bool topLevel)
    {
      if (depth > JSON_MAX_DEPTH) return false;
      if (m_p >= m_s.size()) { out.kind = JsonNode::Empty; return true; }
      const QChar c = m_s[m_p];
      const int start = m_p;
      if (c == '{' || c == '[')
      {
        const bool object = c == '{';
        const QChar close = object ? '}' : ']';
        out.kind = object ? JsonNode::Object : JsonNode::Array;
        ++m_p;
        skip();
        if (m_p < m_s.size() && m_s[m_p] == close) { ++m_p; out.raw = m_s.mid(start, m_p - start); return true; }
        for (;;)
        {
          skip();
          if (object)
          {
            // {"a":1,} : a comma before the closing brace ends the object (Second Life reads it)
            if (m_p < m_s.size() && m_s[m_p] == close && !out.keys.empty()) { ++m_p; break; }
            QString key;
            if (m_p >= m_s.size() || m_s[m_p] != '"' || !string(key)) return false;
            skip();
            if (m_p >= m_s.size() || m_s[m_p] != ':') return false;
            ++m_p;
            out.keys.push_back(key);
          }
          skip();
          JsonNode item;
          if (!value(item, depth + 1, false)) return false;
          out.items.push_back(std::move(item));
          skip();
          if (m_p >= m_s.size()) return false;
          if (m_s[m_p] == ',') { ++m_p; continue; }
          if (m_s[m_p] == close) { ++m_p; break; }
          return false;
        }
        out.raw = m_s.mid(start, m_p - start);
        return true;
      }
      if (c == '"')
      {
        out.kind = JsonNode::String;
        return string(out.raw);
      }
      // a bare token: a number, true, false, null, or nothing (an empty value is null)
      while (m_p < m_s.size())
      {
        const QChar d = m_s[m_p];
        if (!topLevel && (d == ',' || d == ']' || d == '}')) break;
        ++m_p;
      }
      int end = m_p;
      while (end > start && jsonSpace(m_s[end - 1])) --end;
      out.raw = m_s.mid(start, end - start);
      if (out.raw.isEmpty()) out.kind = JsonNode::Empty;
      else if (out.raw == "true") out.kind = JsonNode::True;
      else if (out.raw == "false") out.kind = JsonNode::False;
      else if (out.raw == "null") out.kind = JsonNode::Null;
      else if (jsonIsNumber(out.raw)) out.kind = JsonNode::Number;
      else return false;
      return true;
    }
};

inline QString jsonUnescape(const QString& raw)
{
  QString out;
  const int end = raw.size() - 1;   // without the closing quote
  for (int i = 1; i < end; ++i)
  {
    const QChar c = raw[i];
    if (c != '\\' || i + 1 >= end) { out += c; continue; }
    const QChar e = raw[++i];
    switch (e.unicode())
    {
      case 'n': out += '\n'; break;
      case 't': out += '\t'; break;
      case 'r': out += '\r'; break;
      case 'b': out += QChar(8); break;
      case 'f': out += QChar(12); break;
      case 'u':
      {
        bool ok = false;
        const ushort code = i + 4 < end ? raw.mid(i + 1, 4).toUShort(&ok, 16) : 0;
        if (ok) { out += QChar(code); i += 4; }
        else out += e;
        break;
      }
      default: out += e;   // \" \\ \/ and any other character stand for themselves
    }
  }
  return out;
}

inline QString jsonEscape(const QString& s)
{
  QString out = "\"";
  for (QChar c : s)
  {
    switch (c.unicode())
    {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\t': out += "\\t"; break;
      case '\r': out += "\\r"; break;
      case 8: out += "\\b"; break;
      case 12: out += "\\f"; break;
      default:
        if (c.unicode() < 0x20) out += QString::asprintf("\\u%04x", unsigned(c.unicode()));
        else out += c;
    }
  }
  return out + "\"";
}

// a container is written again without spaces once something inside it changed
inline QString jsonWrite(const JsonNode& n)
{
  if (n.kind == JsonNode::Empty) return QString();
  if (!n.raw.isEmpty() || (n.kind != JsonNode::Object && n.kind != JsonNode::Array)) return n.raw;
  QString out = n.kind == JsonNode::Object ? "{" : "[";
  for (size_t i = 0; i < n.items.size(); ++i)
  {
    if (i > 0) out += ',';
    if (n.kind == JsonNode::Object) out += n.keys[i] + ':';
    out += jsonWrite(n.items[i]);
  }
  return out + (n.kind == JsonNode::Object ? "}" : "]");
}

// what llJsonGetValue gives for a node, and what llJsonValueType names it
inline QString jsonGetText(const JsonNode& n)
{
  switch (n.kind)
  {
    case JsonNode::String: return jsonUnescape(n.raw);
    case JsonNode::True: return QString(JSON_TRUE_C);
    case JsonNode::False: return QString(JSON_FALSE_C);
    case JsonNode::Null:
    case JsonNode::Empty: return QString(JSON_NULL_C);
    default: return jsonWrite(n);
  }
}

inline QChar jsonTypeOf(const JsonNode& n)
{
  switch (n.kind)
  {
    case JsonNode::Object: return JSON_OBJECT_C;
    case JsonNode::Array: return JSON_ARRAY_C;
    case JsonNode::String: return JSON_STRING_C;
    case JsonNode::Number: return JSON_NUMBER_C;
    case JsonNode::True: return JSON_TRUE_C;
    case JsonNode::False: return JSON_FALSE_C;
    default: return JSON_NULL_C;
  }
}

// the index of the member with this key; the last one wins when a key is there twice (as in Second Life)
inline int jsonFindKey(const JsonNode& object, const QString& key)
{
  for (int i = int(object.keys.size()) - 1; i >= 0; --i)
    if (jsonUnescape(object.keys[size_t(i)]) == key) return i;
  return -1;
}

// follows the specifiers; nullptr when the path is not there. An empty value on the way ends
// the walk as null, even when specifiers are left (the wiki's "empty node" rule).
inline const JsonNode* jsonFind(const JsonNode& root, const std::vector<Value>& specifiers, bool& emptyOnTheWay, bool* arraySlot = nullptr)
{
  emptyOnTheWay = false;
  if (arraySlot) *arraySlot = false;
  const JsonNode* n = &root;
  for (const Value& s : specifiers)
  {
    if (n->kind == JsonNode::Empty) { emptyOnTheWay = true; return n; }
    if (s.type == Type::String || s.type == Type::Key)
    {
      static const QRegularExpression digits("^[0-9]+$");
      if (n->kind == JsonNode::Array && digits.match(s.s).hasMatch())   // "0" reads item 0 of an array (rezless, Aditi)
      {
        bool ok = false;
        const qint64 index = s.s.toLongLong(&ok);
        if (!ok || index >= qint64(n->items.size())) return nullptr;
        n = &n->items[size_t(index)];
        if (arraySlot) *arraySlot = true;
        continue;
      }
      if (n->kind != JsonNode::Object) return nullptr;
      const int i = jsonFindKey(*n, s.s);
      if (i < 0) return nullptr;
      n = &n->items[size_t(i)];
      if (arraySlot) *arraySlot = false;
    }
    else if (s.type == Type::Integer)
    {
      if (n->kind != JsonNode::Array || s.i < 0 || s.i >= qint32(n->items.size())) return nullptr;
      n = &n->items[size_t(s.i)];
      if (arraySlot) *arraySlot = true;
    }
    else return nullptr;
  }
  return n;
}

// a string from a script as a JSON value: JSON_TRUE/"true", JSON_FALSE/"false", JSON_NULL/"null",
// a number, an object or array, or a text already in quotes go in as JSON; anything else becomes
// a JSON string
inline JsonNode jsonFromText(const QString& text)
{
  JsonNode n;
  if (text == QString(JSON_TRUE_C) || text == "true") { n.kind = JsonNode::True; n.raw = "true"; return n; }
  if (text == QString(JSON_FALSE_C) || text == "false") { n.kind = JsonNode::False; n.raw = "false"; return n; }
  if (text == QString(JSON_NULL_C) || text == "null") { n.kind = JsonNode::Null; n.raw = "null"; return n; }
  const QString t = trim(text, true, true);
  if (jsonIsNumber(t)) { n.kind = JsonNode::Number; n.raw = t; return n; }
  if (t.startsWith('{') || t.startsWith('[') || (t.size() >= 2 && t.startsWith('"') && t.endsWith('"')))
  {
    JsonNode parsed;
    JsonReader reader(t);
    if (reader.document(parsed) && parsed.kind != JsonNode::Empty) return parsed;
  }
  n.kind = JsonNode::String;
  n.raw = jsonEscape(text);
  return n;
}

// one list entry for llList2Json
inline JsonNode jsonFromValue(const Value& v)
{
  JsonNode n;
  switch (v.type)
  {
    case Type::Integer: n.kind = JsonNode::Number; n.raw = QString::number(v.i); return n;
    case Type::Float:
      // NaN and infinity have no JSON number; they go in as strings (sandbox choice, the wiki says convert them first)
      if (!std::isfinite(v.f[0])) { n.kind = JsonNode::String; n.raw = jsonEscape(floatToString(v.f[0])); return n; }
      n.kind = JsonNode::Number; n.raw = floatToString(v.f[0]); return n;
    case Type::String: return jsonFromText(v.s);
    default: n.kind = JsonNode::String; n.raw = jsonEscape(toLslString(v)); return n;   // key, vector, rotation
  }
}

enum class JsonSet { Ok, Invalid, Unchanged };

// an object that llJsonSetValue changed is written again with its keys sorted by their UTF-8 bytes and a key that
// was there twice kept once, with the last value (rezless, Aditi); an object nobody touched stays as written
inline void jsonNormalizeObject(JsonNode& n)
{
  if (n.kind != JsonNode::Object) return;
  std::vector<size_t> order(n.keys.size());
  for (size_t i = 0; i < order.size(); ++i) order[i] = i;
  std::vector<QByteArray> sortKey;
  for (const QString& k : n.keys) sortKey.push_back(jsonUnescape(k).toUtf8());
  std::stable_sort(order.begin(), order.end(), [&](size_t x, size_t y) { return sortKey[x] < sortKey[y]; });
  std::vector<QString> keys;
  std::vector<JsonNode> items;
  for (size_t j = 0; j < order.size(); ++j)
  {
    const bool lastOfKey = j + 1 == order.size() || sortKey[order[j + 1]] != sortKey[order[j]];
    if (!lastOfKey) continue;
    keys.push_back(n.keys[order[j]]);
    items.push_back(std::move(n.items[order[j]]));
  }
  n.keys = std::move(keys);
  n.items = std::move(items);
}

// llJsonSetValue's walk; node may be absent (Empty) and is made into what the path needs
inline JsonSet jsonSet(JsonNode& n, const std::vector<Value>& specifiers, size_t at, const QString& text)
{
  const bool remove = text == QString(JSON_DELETE_C);
  if (at == specifiers.size())
  {
    if (remove) return JsonSet::Invalid;   // handled one level up; deleting the whole text is not a path
    n = jsonFromText(text);
    return JsonSet::Ok;
  }
  const Value& s = specifiers[at];
  const bool last = at + 1 == specifiers.size();
  if (s.type == Type::String || s.type == Type::Key)
  {
    const int i = n.kind == JsonNode::Object ? jsonFindKey(n, s.s) : -1;
    if (i < 0)
    {
      if (remove) return JsonSet::Unchanged;
      if (n.kind != JsonNode::Object) { n = JsonNode(); n.kind = JsonNode::Object; }
      JsonNode child;
      child.kind = JsonNode::Empty;
      const JsonSet r = jsonSet(child, specifiers, at + 1, text);
      if (r != JsonSet::Ok) return r;
      n.keys.push_back(jsonEscape(s.s));
      n.items.push_back(std::move(child));
      n.raw.clear();
      jsonNormalizeObject(n);
      return JsonSet::Ok;
    }
    if (remove && last)
    {
      n.keys.erase(n.keys.begin() + i);
      n.items.erase(n.items.begin() + i);
      n.raw.clear();
      jsonNormalizeObject(n);
      return JsonSet::Ok;
    }
    const JsonSet r = jsonSet(n.items[size_t(i)], specifiers, at + 1, text);
    if (r == JsonSet::Ok) { n.raw.clear(); jsonNormalizeObject(n); }
    return r;
  }
  if (s.type == Type::Float) return JsonSet::Unchanged;   // a float specifier changes nothing (rezless, Aditi)
  if (s.type != Type::Integer) return JsonSet::Invalid;
  const qint32 size = n.kind == JsonNode::Array ? qint32(n.items.size()) : 0;
  const qint32 index = s.i == -1 ? size : s.i;   // JSON_APPEND is -1
  if (index < 0 || index > size) return JsonSet::Invalid;
  if (index == size)
  {
    if (remove) return JsonSet::Unchanged;
    if (n.kind != JsonNode::Array) { n = JsonNode(); n.kind = JsonNode::Array; }
    JsonNode child;
    child.kind = JsonNode::Empty;
    const JsonSet r = jsonSet(child, specifiers, at + 1, text);
    if (r != JsonSet::Ok) return r;
    n.items.push_back(std::move(child));
    n.raw.clear();
    return JsonSet::Ok;
  }
  if (remove && last)
  {
    n.items.erase(n.items.begin() + index);
    n.raw.clear();
    return JsonSet::Ok;
  }
  const JsonSet r = jsonSet(n.items[size_t(index)], specifiers, at + 1, text);
  if (r == JsonSet::Ok) n.raw.clear();
  return r;
}

// an entry of llJson2List: numbers as integer or float, true/false/null as the JSON_* strings,
// strings without quotes, objects and arrays as their JSON text
inline Value jsonToListEntry(const JsonNode& n)
{
  if (n.kind == JsonNode::Number)
  {
    if (n.raw.contains('.') || n.raw.contains('e') || n.raw.contains('E')) return Value::number(stringToFloat(n.raw));
    bool ok = false;
    const qint64 v = n.raw.toLongLong(&ok);
    if (ok && v >= std::numeric_limits<qint32>::min() && v <= std::numeric_limits<qint32>::max()) return Value::integer(qint32(v));
    // too large for an integer: the nearest integer limit (rezless, Aditi)
    if (ok) return Value::integer(v < 0 ? std::numeric_limits<qint32>::min() : std::numeric_limits<qint32>::max());
    return Value::number(stringToFloat(n.raw));
  }
  if (n.kind == JsonNode::Empty) return Value::string(QString());   // an empty slot reads as "" (rezless, Aditi)
  return Value::string(jsonGetText(n));
}

// ---- text (step 9b-1)
inline QByteArray utf8(const QString& s) { return s.toUtf8(); }

// bytes read as UTF-8; a byte that is no valid text, or a control character other than tab and
// line breaks, becomes "?" (Second Life says unprintable characters become question marks)
inline QString printableUtf8(const QByteArray& bytes)
{
  QString out;
  int i = 0;
  const int n = int(bytes.size());
  while (i < n)
  {
    const unsigned char c = static_cast<unsigned char>(bytes[i]);
    int len = 1;
    if (c >= 0xF0 && c <= 0xF4) len = 4;
    else if (c >= 0xE0) len = c < 0xF0 ? 3 : 0;
    else if (c >= 0xC2) len = c < 0xE0 ? 2 : 0;
    else if (c >= 0x80) len = 0;
    bool valid = len > 0 && i + len <= n;
    for (int k = 1; valid && k < len; ++k) valid = (static_cast<unsigned char>(bytes[i + k]) & 0xC0) == 0x80;
    if (valid && len > 1)
    {
      const QString piece = QString::fromUtf8(bytes.constData() + i, len);
      if (piece.contains(QChar::ReplacementCharacter)) valid = false;
      else out += piece;
    }
    else if (valid)
    {
      out += (c < 0x20 && c != '\t' && c != '\n' && c != '\r') || c == 0x7F ? QChar('?') : QChar(c);
    }
    if (!valid) { out += QChar('?'); len = 1; }
    i += len;
  }
  return out;
}

inline QString escapeUrl(const QString& s)
{
  static const char* HEX = "0123456789ABCDEF";
  QString out;
  for (char byte : utf8(s))
  {
    const unsigned char c = static_cast<unsigned char>(byte);
    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) out += QChar(c);
    else { out += '%'; out += QChar(HEX[c >> 4]); out += QChar(HEX[c & 15]); }
  }
  return out;
}

inline int hexValue(QChar c)
{
  const ushort u = c.unicode();
  if (u >= '0' && u <= '9') return u - '0';
  if (u >= 'a' && u <= 'f') return u - 'a' + 10;
  if (u >= 'A' && u <= 'F') return u - 'A' + 10;
  return -1;
}

// a %xx that is not valid hex stays as it is
inline QString unescapeUrl(const QString& s)
{
  QByteArray bytes;
  QString literal;
  auto flush = [&]() { bytes.append(utf8(literal)); literal.clear(); };
  for (int i = 0; i < s.size(); ++i)
  {
    if (s[i] == '%' && i + 2 < s.size() && hexValue(s[i + 1]) >= 0 && hexValue(s[i + 2]) >= 0)
    {
      flush();
      bytes.append(char(hexValue(s[i + 1]) * 16 + hexValue(s[i + 2])));
      i += 2;
    }
    else literal += s[i];
  }
  flush();
  return QString::fromUtf8(bytes);
}


// ---- prim state without effects (step 9b-3)
// LINK_* values and PRIM_* rule numbers of Second Life
enum { LINK_SET = -1, LINK_ALL_OTHERS = -2, LINK_ALL_CHILDREN = -3, LINK_THIS = -4, ALL_SIDES = -1 };
enum
{
  PRIM_PHYSICS = 3, PRIM_TEMP_ON_REZ = 4, PRIM_PHANTOM = 5, PRIM_POSITION = 6, PRIM_SIZE = 7, PRIM_ROTATION = 8, PRIM_TYPE = 9, PRIM_TEXTURE = 17,
  PRIM_COLOR = 18, PRIM_FULLBRIGHT = 20, PRIM_GLOW = 25, PRIM_TEXT = 26, PRIM_NAME = 27, PRIM_DESC = 28, PRIM_ROT_LOCAL = 29,
  PRIM_POS_LOCAL = 33, PRIM_LINK_TARGET = 34
};

// the arguments of a record-only call as plain data: numbers, clipped text, vectors and rotations as arrays, a list as its length
// the sandbox's one parcel covers the whole region: a vector with x and y from 0 up to (not including) 256 is on it
inline bool onParcel(const Value& position)
{
  return position.f[0] >= 0.0f && position.f[0] < RegionSettings::SIZE && position.f[1] >= 0.0f && position.f[1] < RegionSettings::SIZE;
}

inline QString parcelOwnerKey(const World& w)
{
  return w.region().parcelOwner.isEmpty() ? w.ownerKey() : w.region().parcelOwner;
}

inline QJsonArray recordArgs(const std::vector<Value>& a)
{
  QJsonArray out;
  for (const Value& v : a)
  {
    switch (v.type)
    {
      case Type::Integer: out.append(v.i); break;
      case Type::Float: out.append(std::round(double(v.f[0]) * 100000.0) / 100000.0); break;
      case Type::String:
      case Type::Key: out.append(World::clip(v.s)); break;
      case Type::Vector: out.append(QJsonArray{std::round(double(v.f[0]) * 100000.0) / 100000.0, std::round(double(v.f[1]) * 100000.0) / 100000.0, std::round(double(v.f[2]) * 100000.0) / 100000.0}); break;
      case Type::Rotation: out.append(QJsonArray{std::round(double(v.f[0]) * 100000.0) / 100000.0, std::round(double(v.f[1]) * 100000.0) / 100000.0, std::round(double(v.f[2]) * 100000.0) / 100000.0, std::round(double(v.f[3]) * 100000.0) / 100000.0}); break;
      case Type::List: out.append(int(v.list.size())); break;
      default: out.append(QJsonValue()); break;
    }
  }
  return out;
}

} // namespace builtin_detail

} // namespace lsl

#endif
