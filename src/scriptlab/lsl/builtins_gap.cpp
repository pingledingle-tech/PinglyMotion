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

    default:
      break;
  }
  handled = false;
  return Value();
}

} // namespace lsl
