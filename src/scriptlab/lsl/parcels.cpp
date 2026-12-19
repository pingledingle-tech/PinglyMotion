/*
 * PinglyMotion Script Lab - the parcels of the sandbox's region (19 Dec 2026); the facts used are listed in parcels.h
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "parcels.h"

#include <algorithm>
#include <cmath>
#include <map>

#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>

#include "world.h"

namespace lsl
{

int ParcelSpec::area() const
{
  int out = 0;
  for (const Rect& r : areas) out += (r.x1 - r.x0) * (r.y1 - r.y0);
  return out;
}

bool ParcelSpec::contains(float x, float y) const
{
  for (const Rect& r : areas)
    if (x >= float(r.x0) && x < float(r.x1) && y >= float(r.y0) && y < float(r.y1)) return true;
  return false;
}

namespace Parcels
{
namespace
{
QString ownerOf(const World& w, const QString& owner) { return owner.isEmpty() ? w.ownerKey() : owner; }

bool onRegion(float x, float y)
{
  return x >= 0.0f && x < RegionSettings::SIZE && y >= 0.0f && y < RegionSettings::SIZE;
}

// the parcel of the layout an object stands on (attachments and avatars stand on none)
struct Standing { bool onLand = false; ParcelView parcel; QString owner; int prims = 0; bool temp = false; };

Standing standing(World& w, const QString& key)
{
  Standing out;
  ObjectDetails d;
  if (!w.details(key, d) || d.avatar || d.attached > 0) return out;
  out.onLand = true;
  out.parcel = w.region().parcels.empty() ? canned(w) : at(w, d.position[0], d.position[1]);
  out.owner = d.owner;
  out.prims = qMax(1, d.prims);
  out.temp = d.tempOnRez != 0;
  return out;
}

// true when an object on parcel `on` belongs to the selection of p (p itself, or with simWide every parcel of p's owner)
bool selected(const ParcelView& p, const ParcelView& on, bool simWide)
{
  if (!on.found) return false;
  if (p.index < 0) return true;   // the canned parcel is the whole region
  return simWide ? on.owner == p.owner : on.index == p.index;
}
}

ParcelView canned(const World& w)
{
  const RegionSettings& r = w.region();
  ParcelView v;
  v.found = true;
  v.owner = ownerOf(w, r.parcelOwner);
  v.name = r.parcelName;
  v.description = r.parcelDescription;
  v.id = r.parcelId;
  v.area = r.parcelArea;
  v.flags = r.parcelFlags;
  v.capacity = r.parcelMaxPrims;
  return v;
}

ParcelView at(const World& w, float x, float y)
{
  const RegionSettings& r = w.region();
  if (!onRegion(x, y)) return ParcelView();
  if (r.parcels.empty()) return canned(w);
  for (size_t i = 0; i < r.parcels.size(); ++i)
  {
    const ParcelSpec& s = r.parcels[i];
    if (!s.contains(x, y)) continue;
    ParcelView v;
    v.found = true;
    v.index = int(i);
    v.owner = ownerOf(w, s.owner);
    v.name = s.name;
    v.description = s.description;
    v.id = s.id;
    v.area = s.area();
    v.flags = s.flags;
    v.capacity = capacityFor(r, v.area);
    return v;
  }
  return ParcelView();
}

int capacityFor(const RegionSettings& r, qint64 area)
{
  return int(qint64(r.maxPrims) * area / 65536);
}

int simWideCapacity(const World& w, const ParcelView& p)
{
  const RegionSettings& r = w.region();
  if (p.index < 0) return r.parcelMaxPrims;
  qint64 area = 0;
  for (const ParcelSpec& s : r.parcels)
    if (ownerOf(w, s.owner) == p.owner) area += s.area();
  return capacityFor(r, area);
}

int primCount(World& w, const ParcelView& p, int category, bool simWide)
{
  int out = 0;
  for (const QString& key : w.objectKeys())
  {
    const Standing s = standing(w, key);
    if (!s.onLand || !selected(p, s.parcel, simWide)) continue;
    switch (category)
    {
      case 0: if (!s.temp) out += s.prims; break;                       // PARCEL_COUNT_TOTAL: no temp-on-rez (wiki)
      case 1: if (!s.temp && s.owner == p.owner) out += s.prims; break; // PARCEL_COUNT_OWNER
      case 3: if (!s.temp && s.owner != p.owner) out += s.prims; break; // PARCEL_COUNT_OTHER
      case 5: if (s.temp) out += s.prims; break;                        // PARCEL_COUNT_TEMP
      default: break;                                                   // GROUP, SELECTED: nothing is group owned or selected
    }
  }
  return out;
}

std::vector<std::pair<QString, int>> primOwners(World& w, const ParcelView& p)
{
  std::map<QString, int> byOwner;   // sorted by key, as the wiki says
  for (const QString& key : w.objectKeys())
  {
    const Standing s = standing(w, key);
    if (s.onLand && !s.temp && selected(p, s.parcel, false)) byOwner[s.owner] += s.prims;
  }
  std::vector<std::pair<QString, int>> out(byOwner.begin(), byOwner.end());
  if (out.size() > 100) out.resize(100);
  return out;
}

QString read(const QJsonValue& v, std::vector<ParcelSpec>& out)
{
  const QString shape = QString("Region: \"parcels\" must be a list of 1 to %1 parcels, each {\"areas\": [[x0, y0, x1, y1], ...], "
                                "\"name\", \"description\", \"owner\", \"flags\"}.").arg(MAX_PARCELS);
  if (!v.isArray() || v.toArray().isEmpty() || v.toArray().size() > MAX_PARCELS) return shape;
  static const QStringList fields = {"areas", "name", "description", "owner", "flags"};
  const int cells = int(RegionSettings::SIZE) / BLOCK;
  std::vector<int> taken(size_t(cells * cells), -1);   // which parcel holds each 4 m block
  out.clear();
  const QJsonArray list = v.toArray();
  for (int i = 0; i < list.size(); ++i)
  {
    const QString where = QString("Region: parcel %1: ").arg(i + 1);
    if (!list[i].isObject()) return shape;
    const QJsonObject o = list[i].toObject();
    for (auto it = o.begin(); it != o.end(); ++it)
      if (!fields.contains(it.key())) return where + "unknown field \"" + it.key().left(40) + "\". Fields: " + fields.join(", ") + ".";
    ParcelSpec s;
    s.name = QString("Parcel %1").arg(i + 1);
    s.id = QString("5a7d0000-0000-4000-8000-%1").arg(i + 1, 12, 10, QChar('0'));   // the first is the canned parcel's id
    if (o.contains("name"))
    {
      if (!o.value("name").isString() || o.value("name").toString().isEmpty() || o.value("name").toString().size() > 63)
        return where + "\"name\" must be text of 1 to 63 characters.";
      s.name = o.value("name").toString();
    }
    if (o.contains("description"))
    {
      if (!o.value("description").isString() || o.value("description").toString().size() > 255)
        return where + "\"description\" must be text of at most 255 characters.";
      s.description = o.value("description").toString();
    }
    if (o.contains("owner"))
    {
      const QString k = o.value("owner").toString();
      bool ok = o.value("owner").isString() && !k.isEmpty() && k.size() <= 36;
      for (const QChar c : k) ok = ok && (c.isLetterOrNumber() || c == '-') && c.unicode() < 128;
      if (!ok) return where + "\"owner\" must be a key of 1 to 36 letters, digits or \"-\".";
      s.owner = k;
    }
    if (o.contains("flags"))
    {
      const double d = o.value("flags").toDouble(std::nan(""));
      if (!o.value("flags").isDouble() || !std::isfinite(d) || d != std::floor(d) || d < 0.0 || d > 2147483647.0)
        return where + "\"flags\" must be the PARCEL_FLAG_* bits as a whole number, 0 to 2147483647.";
      s.flags = int(d);
    }
    const QString areaShape = where + QString("\"areas\" must be a list of 1 to %1 rectangles [x0, y0, x1, y1] in whole metres, "
                                              "multiples of 4 from 0 to 256, x0 < x1 and y0 < y1 (land is made of 4 by 4 metre blocks).").arg(MAX_AREAS);
    const QJsonArray areas = o.value("areas").toArray();
    if (!o.value("areas").isArray() || areas.isEmpty() || areas.size() > MAX_AREAS) return areaShape;
    for (const QJsonValue& a : areas)
    {
      const QJsonArray c = a.toArray();
      if (!a.isArray() || c.size() != 4) return areaShape;
      int n[4];
      for (int k = 0; k < 4; ++k)
      {
        const double d = c[k].toDouble(std::nan(""));
        if (!c[k].isDouble() || !std::isfinite(d) || d != std::floor(d) || d < 0.0 || d > RegionSettings::SIZE || int(d) % BLOCK != 0)
          return areaShape;
        n[k] = int(d);
      }
      if (n[0] >= n[2] || n[1] >= n[3]) return areaShape;
      ParcelSpec::Rect r{n[0], n[1], n[2], n[3]};
      for (int x = r.x0 / BLOCK; x < r.x1 / BLOCK; ++x)
        for (int y = r.y0 / BLOCK; y < r.y1 / BLOCK; ++y)
        {
          int& cell = taken[size_t(y * cells + x)];
          if (cell == i) return where + QString("two of its rectangles share the block at <%1, %2>.").arg(x * BLOCK).arg(y * BLOCK);
          if (cell >= 0) return where + QString("the block at <%1, %2> already belongs to parcel %3.").arg(x * BLOCK).arg(y * BLOCK).arg(cell + 1);
          cell = i;
        }
      s.areas.push_back(r);
    }
    out.push_back(s);
  }
  return QString();
}
}

}
