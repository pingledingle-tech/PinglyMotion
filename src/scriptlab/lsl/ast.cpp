/*
 * PinglyMotion Script Lab - LSL interpreter: values and conversions
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <limits>

#include <QRegularExpression>

#include "ast.h"

namespace lsl
{

QString typeName(Type type)
{
  switch (type)
  {
    case Type::Void: return QString();
    case Type::Integer: return "integer";
    case Type::Float: return "float";
    case Type::String: return "string";
    case Type::Key: return "key";
    case Type::Vector: return "vector";
    case Type::Rotation: return "rotation";
    case Type::List: return "list";
  }
  return QString();
}

bool typeFromName(const QString& name, Type& type)
{
  if (name == "integer") type = Type::Integer;
  else if (name == "float") type = Type::Float;
  else if (name == "string") type = Type::String;
  else if (name == "key") type = Type::Key;
  else if (name == "vector") type = Type::Vector;
  else if (name == "rotation" || name == "quaternion") type = Type::Rotation;
  else if (name == "list") type = Type::List;
  else if (name == "void" || name.isEmpty()) type = Type::Void;
  else return false;
  return true;
}

Value Value::defaultFor(Type type)
{
  Value v;
  v.type = type;
  if (type == Type::Rotation) v.f[3] = 1.0f;
  return v;
}

qint64 Value::bytes() const
{
  qint64 total = 16;
  if (type == Type::String || type == Type::Key) total += 2 * qint64(s.size());
  if (type == Type::List)
    for (const Value& item : list) total += item.bytes();
  return total;
}

QString monoFixed(float v, int decimals)
{
  // Second Life's Mono writes a float as .NET does: first rounded to 7 significant digits, then written with
  // the decimals asked for, padded with zeros. Measured in Firestorm on 4 Dec 2026: (string)1.0e20 is
  // "100000000000000000000.000000" (plain printf gives "100000002004087734272.000000").
  const double a = std::fabs(double(v));
  if (a == 0.0) return QString(decimals > 0 ? "0." + QString(decimals, '0') : "0");
  char buf[40];
  std::snprintf(buf, sizeof buf, "%.6e", a);   // "d.dddddde+XX": the 7 significant digits
  std::string digits;
  digits += buf[0];
  digits.append(buf + 2, 6);
  int point = std::atoi(std::strchr(buf, 'e') + 1) + 1;   // digits before the decimal point
  // round the digit string at the last decimal kept (half away from zero, as .NET does)
  const int keep = point + decimals;
  if (keep < 0) digits.clear();
  else if (keep < int(digits.size()))
  {
    const bool up = digits[size_t(keep)] >= '5';
    digits.resize(size_t(keep));
    if (up)
    {
      int i = keep - 1;
      for (; i >= 0; --i)
      {
        if (digits[size_t(i)] == '9') digits[size_t(i)] = '0';
        else { ++digits[size_t(i)]; break; }
      }
      if (i < 0) { digits.insert(digits.begin(), '1'); ++point; }
    }
  }
  std::string intPart, fracPart;
  for (int i = 0; i < point; ++i) intPart += i < int(digits.size()) ? digits[size_t(i)] : '0';
  if (intPart.empty()) intPart = "0";
  for (int i = 0; i < decimals; ++i)
  {
    const int at = point + i;
    fracPart += (at >= 0 && at < int(digits.size())) ? digits[size_t(at)] : '0';
  }
  bool zero = true;
  for (char c : intPart + fracPart) if (c != '0') zero = false;
  QString text = QString::fromStdString(decimals > 0 ? intPart + "." + fracPart : intPart);
  return (v < 0.0f && !zero) ? "-" + text : text;
}

QString floatToString(float v)
{
  if (std::isnan(v)) return "NaN";
  if (std::isinf(v)) return v > 0 ? "Infinity" : "-Infinity";
  // Second Life (measured by rezless, Aditi): a real negative zero prints "-0.000000", a tiny negative number that
  // rounds to zero prints "0.000000".
  const QString text = monoFixed(v, 6);
  if (text == "0.000000") return (v == 0.0f && std::signbit(v)) ? "-0.000000" : "0.000000";
  return text;
}

QString componentToString(float v, int decimals)
{
  if (std::isnan(v)) return "NaN";
  if (std::isinf(v)) return v > 0 ? "Infinity" : "-Infinity";
  return monoFixed(v, decimals);   // a tiny negative number shows no minus sign (rezless, Aditi)
}

namespace
{
  // skips leading white space; the index of the first other character
  int skipSpace(const QString& s, int i)
  {
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) ++i;
    return i;
  }

  // reads a float at i (C strtod-like, decimal only); false if there is no number
  bool readFloat(const QString& s, int& i, float& out)
  {
    const int start = i;
    int j = i;
    if (j < s.size() && (s[j] == '+' || s[j] == '-')) ++j;
    const int digitsStart = j;
    while (j < s.size() && s[j].isDigit() && s[j].unicode() < 128) ++j;
    if (j < s.size() && s[j] == '.')
    {
      ++j;
      while (j < s.size() && s[j].isDigit() && s[j].unicode() < 128) ++j;
    }
    if (j == digitsStart || (j == digitsStart + 1 && s[digitsStart] == '.'))
    {
      // "inf" and "nan" are what Mono accepts too, but scripts rarely use them: no number
      i = start;
      return false;
    }
    if (j < s.size() && (s[j] == 'e' || s[j] == 'E'))
    {
      int k = j + 1;
      if (k < s.size() && (s[k] == '+' || s[k] == '-')) ++k;
      if (k < s.size() && s[k].isDigit() && s[k].unicode() < 128)
      {
        while (k < s.size() && s[k].isDigit() && s[k].unicode() < 128) ++k;
        j = k;
      }
    }
    bool ok = false;
    const double d = s.mid(start, j - start).toDouble(&ok);
    if (!ok) { i = start; return false; }
    if (d > double(std::numeric_limits<float>::max())) out = std::numeric_limits<float>::infinity();
    else if (d < -double(std::numeric_limits<float>::max())) out = -std::numeric_limits<float>::infinity();
    else out = float(d);
    i = j;
    return true;
  }

  // "<1, 2, 3>" or "<1, 2, 3, 4>"; false if the text is not one
  bool parseComponents(const QString& s, int count, float* out)
  {
    int i = skipSpace(s, 0);
    if (i >= s.size() || s[i] != '<') return false;
    ++i;
    for (int n = 0; n < count; ++n)
    {
      i = skipSpace(s, i);
      if (!readFloat(s, i, out[n])) return false;
      i = skipSpace(s, i);
      if (n < count - 1)
      {
        if (i >= s.size() || s[i] != ',') return false;
        ++i;
      }
    }
    return true;   // Second Life ignores what follows the last number
  }
}

QString vectorToString(const Value& v, int decimals)
{
  QString out = "<";
  const int count = v.type == Type::Rotation ? 4 : 3;
  for (int i = 0; i < count; ++i) out += (i ? ", " : "") + componentToString(v.f[i], decimals);
  return out + ">";
}

QString toLslString(const Value& v)
{
  switch (v.type)
  {
    case Type::Void: return QString();
    case Type::Integer: return QString::number(v.i);
    case Type::Float: return floatToString(v.f[0]);
    case Type::String:
    case Type::Key: return v.s;
    case Type::Vector:
    case Type::Rotation:
      return vectorToString(v, 5);
    case Type::List:
    {
      QString out;
      for (const Value& item : v.list) out += toLslString(item);
      return out;
    }
  }
  return QString();
}

qint32 stringToInteger(const QString& s)
{
  int i = skipSpace(s, 0);
  bool negative = false;
  if (i < s.size() && (s[i] == '+' || s[i] == '-')) { negative = s[i] == '-'; ++i; }
  quint32 value = 0;
  bool overflow = false;   // a decimal magnitude over 4294967295 saturates (rezless, Aditi)
  if (i + 1 < s.size() && s[i] == '0' && (s[i + 1] == 'x' || s[i + 1] == 'X'))
  {
    i += 2;
    while (i < s.size())
    {
      const ushort c = s[i].unicode();
      int digit = -1;
      if (c >= '0' && c <= '9') digit = c - '0';
      else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10;
      else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10;
      if (digit < 0) break;
      value = value * 16u + quint32(digit);
      ++i;
    }
  }
  else
  {
    quint64 wide = 0;
    while (i < s.size() && s[i].unicode() >= '0' && s[i].unicode() <= '9')
    {
      wide = wide * 10u + quint64(s[i].unicode() - '0');
      if (wide > 4294967295ull) { overflow = true; wide = 4294967295ull; }
      ++i;
    }
    value = quint32(wide);
  }
  // rezless measured (integer)"-4294967296" = -1 but (integer)"-3000000000" = 1294967296: past the limit the
  // answer is the saturated value whatever the sign; inside it a '-' negates modulo 2^32
  if (negative && !overflow) value = 0u - value;
  return qint32(value);
}

float stringToFloat(const QString& s)
{
  int i = skipSpace(s, 0);
  float out = 0.0f;
  if (i + 1 < s.size() && s[i] == '0' && (s[i + 1] == 'x' || s[i + 1] == 'X')) return float(stringToInteger(s));
  if (!readFloat(s, i, out)) return 0.0f;
  return out;
}

qint32 floatToInteger(float v)
{
  if (std::isnan(v) || v >= 2147483648.0f || v < -2147483648.0f) return std::numeric_limits<qint32>::min();
  return qint32(v);
}

bool keyIsValid(const QString& s)
{
  static const QRegularExpression uuid("^[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}$");
  return s != "00000000-0000-0000-0000-000000000000" && uuid.match(s).hasMatch();
}

Value castValue(const Value& v, Type to)
{
  if (v.type == to) return v;
  switch (to)
  {
    case Type::Integer:
      if (v.type == Type::Float) return Value::integer(floatToInteger(v.f[0]));
      if (v.type == Type::String || v.type == Type::Key) return Value::integer(stringToInteger(v.s));
      break;
    case Type::Float:
      if (v.type == Type::Integer) return Value::number(float(v.i));
      if (v.type == Type::String || v.type == Type::Key) return Value::number(stringToFloat(v.s));
      break;
    case Type::String:
      return Value::string(toLslString(v));
    case Type::Key:
      return Value::key(toLslString(v));
    case Type::Vector:
      if (v.type == Type::String || v.type == Type::Key)
      {
        float c[3] = {0.0f, 0.0f, 0.0f};
        if (!parseComponents(v.s, 3, c)) return Value::vector(0.0f, 0.0f, 0.0f);
        return Value::vector(c[0], c[1], c[2]);
      }
      break;
    case Type::Rotation:
      if (v.type == Type::String || v.type == Type::Key)
      {
        float c[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        if (!parseComponents(v.s, 4, c)) return Value::rotation(0.0f, 0.0f, 0.0f, 1.0f);
        return Value::rotation(c[0], c[1], c[2], c[3]);
      }
      break;
    case Type::List:
      if (v.type != Type::Void) return Value::makeList({v});
      return Value::makeList({});
    case Type::Void:
      break;
  }
  return Value::defaultFor(to);
}

bool isTrue(const Value& v)
{
  switch (v.type)
  {
    case Type::Void: return false;
    case Type::Integer: return v.i != 0;
    case Type::Float: return v.f[0] != 0.0f;
    case Type::String: return !v.s.isEmpty();
    case Type::Key: return keyIsValid(v.s);
    case Type::Vector: return v.f[0] != 0.0f || v.f[1] != 0.0f || v.f[2] != 0.0f;
    case Type::Rotation: return v.f[0] != 0.0f || v.f[1] != 0.0f || v.f[2] != 0.0f || v.f[3] != 1.0f;
    case Type::List: return !v.list.empty();
  }
  return false;
}

Value listElement(const Value& v)
{
  if (v.type == Type::Void) return Value::integer(0);
  return v;
}

} // namespace lsl
