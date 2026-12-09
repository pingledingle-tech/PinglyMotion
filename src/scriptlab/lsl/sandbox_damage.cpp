/*
 * PinglyMotion Script Lab - LSL interpreter: llDamage between the objects and avatars of the world (WP-08, small gaps), and
 * one shared health (WP-08 task 29); healing, respawn and several hits in one on_damage (WP-08 task 33)
 *
 * Part of the class Sandbox (sandbox.h); sandbox.cpp has the set-up and the run loop.
 *
 * What Second Life does, from the wiki pages llDamage, llAdjustDamage, PRIM_HEALTH, OBJECT_HEALTH and the combat guide
 * "Damageable Objects" (read 8 Dec 2026): an avatar starts with 100 health and damage lowers it; an object's health is its
 * PRIM_HEALTH (0 unless a script sets it) and damage never changes it; no death for objects. The scripts of the object hit get
 * on_damage first (llAdjustDamage may change the damage there), then the damage is applied and final_damage follows. Damage to
 * a seated avatar goes to the seat. Guessed, not in the wiki: when several scripts of one hit change the damage, the last one
 * to finish its on_damage wins.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "rlvworld.h"
#include "sandbox.h"
#include "sandbox_internal.h"
#include "lsl_constants.h"

namespace lsl
{

QString Sandbox::knownKey(const QString& key) const
{
  auto same = [&](const QString& k) { return k.compare(key, Qt::CaseInsensitive) == 0; };
  if (same(OWNER_KEY)) return OWNER_KEY;
  for (const AvatarSpec& a : m_avatars)
    if (same(a.key)) return a.key;
  for (const Object& o : m_objects)
  {
    if (same(o.spec.key)) return o.spec.key;
    if (!o.spec.ownerKey.isEmpty() && same(o.spec.ownerKey)) return o.spec.ownerKey;
    for (const Sitter& s : o.sitters)
      if (same(s.key)) return s.key;
    for (int link = 2; link <= o.ownPrims; ++link)
    {
      const QString child = Inventory::derivedKey(o.spec.key, "link/" + QString::number(link));
      if (same(child)) return child;
    }
  }
  return key;
}

float Sandbox::objectHealth(int object)
{
  Object& root = m_objects[size_t(rootObject(object))];
  return root.prims.prim(linkOffset(object), root.spec.prims).health;
}

bool Sandbox::damageOther(int from, double time, const QString& target, double amount, int type)
{
  const Object& source = m_objects[size_t(m_slots[size_t(from)].object)];
  const QString sourceOwner = ownerOf(source);
  return startHit(from, time, source.spec.key, source.name, sourceOwner, true, target, amount, type);
}

bool Sandbox::startHit(int from, double time, const QString& sourceKey, const QString& sourceName, const QString& sourceOwner, bool sourceObject,
                       const QString& givenTarget, double amount, int type)
{
  const QString target = knownKey(givenTarget);
  std::vector<int> hit;
  QString avatar;
  // the wiki: damage to a seated avatar goes to the object it sits on
  for (size_t i = 0; i < m_objects.size() && hit.empty(); ++i)
    for (const Sitter& s : m_objects[i].sitters)
      if (!m_objects[i].gone() && s.key == target) hit.push_back(int(i));
  for (size_t i = 0; i < m_objects.size() && hit.empty(); ++i)
    if (!m_objects[i].gone() && hasPrimKey(m_objects[i], target)) hit.push_back(int(i));
  if (hit.empty())
  {
    ObjectDetails d;
    if (!details(from, target, d) || !d.avatar) return false;   // nothing in the world has that key
    // an avatar: every object it wears with scripts gets the events; its health is the avatar's, one for all of them
    avatar = target.toLower();
    for (size_t i = 0; i < m_objects.size(); ++i)
    {
      const Object& o = m_objects[i];
      const QString owner = ownerOf(o);
      if (!o.gone() && o.spec.attached > 0 && o.slotCount > 0 && owner.toLower() == avatar) hit.push_back(int(i));
    }
  }
  // the wiki: on_damage does not fire when the source is worn by the avatar it hits, or is the object the avatar sits on
  // (final_damage does)
  bool onDamage = true;
  if (sourceObject && !avatar.isEmpty() && from >= 0)
  {
    const Object& source = m_objects[size_t(m_slots[size_t(from)].object)];
    if (source.spec.attached > 0 && sourceOwner.toLower() == avatar) onDamage = false;
  }
  if (sourceObject && from >= 0)
    for (const Sitter& s : m_objects[size_t(m_slots[size_t(from)].object)].sitters)
      if (s.key.toLower() == target.toLower()) onDamage = false;
  if (!m_log.logFull())
  {
    QJsonObject entry{{"type", "damage"}, {"from", sourceName}, {"target", target}, {"damage", amount}, {"damage_type", type},
                      {"note", avatar.isEmpty() ? "Simulated: the scripts of the object get the damage events."
                                                : "Simulated: the scripts of what the avatar wears get the damage events; the avatar has one health."}};
    if (!onDamage) entry["on_damage"] = false;
    m_log.log(time, entry);
  }
  const int id = ++m_hitCounter;
  DamageHit& h = m_damageHits[id];
  h.sourceKey = sourceKey;
  h.sourceName = sourceName;
  h.sourceOwner = sourceOwner;
  h.amount = amount;
  h.type = type;
  h.objects = hit;
  h.avatar = avatar;
  h.damage = float(amount);
  if (onDamage)
  {
    Detected d;
    d.key = sourceKey;
    d.owner = sourceOwner.isEmpty() ? sourceKey : sourceOwner;
    d.name = sourceName;
    d.type = sourceObject ? lc::SCRIPTED : lc::AGENT;
    d.damageEvent = true;
    d.damage = d.originalDamage = float(amount);
    d.damageType = type;
    d.damageHit = id;
    for (int index : hit)
    {
      const Object& o = m_objects[size_t(index)];
      for (int i = 0; i < o.slotCount; ++i)
      {
        const int slotIndex = o.firstSlot + i;
        Interpreter& in = *m_slots[size_t(slotIndex)].interp;
        if (slotIndex != from) in.syncTo(time);
        if (in.queueDamage(d)) ++m_damageHits[id].waiting;
      }
    }
  }
  if (m_damageHits[id].waiting == 0) settleHit(from, time, id);
  return true;
}

bool Sandbox::damageDone(int from, double time, const Detected& d)
{
  auto it = m_damageHits.find(d.damageHit);
  if (it == m_damageHits.end()) return false;
  if (d.damageAdjusted)
  {
    it->second.adjusted = true;
    it->second.damage = d.damage;
  }
  if (--it->second.waiting <= 0) settleHit(from, time, d.damageHit);
  return true;
}

void Sandbox::settleHit(int from, double time, int id)
{
  auto it = m_damageHits.find(id);
  if (it == m_damageHits.end()) return;
  const DamageHit h = it->second;
  m_damageHits.erase(it);
  Detected d;
  d.key = h.sourceKey;
  d.owner = h.sourceOwner.isEmpty() ? h.sourceKey : h.sourceOwner;
  d.name = h.sourceName;
  d.type = h.sourceKey == h.sourceOwner ? lc::AGENT : lc::SCRIPTED;
  d.damageEvent = true;
  d.damage = h.damage;
  d.originalDamage = float(h.amount);
  d.damageType = h.type;
  d.damageAdjusted = h.adjusted;
  double before = 0.0, after = 0.0;
  bool died = false;
  if (!h.avatar.isEmpty())
  {
    died = m_shared.hitAvatar(h.avatar, double(h.damage), time, before, after);
  }
  if (!m_log.logFull())
  {
    QJsonObject entry{{"type", "damage"}, {"target", h.avatar.isEmpty() && !h.objects.empty() ? m_objects[size_t(h.objects.front())].spec.key : h.avatar},
                      {"applied", double(h.damage)}};
    if (!h.avatar.isEmpty())
    {
      entry["health"] = after;
      entry["note"] = died ? "Simulated: the avatar's health reached 0 (on_death); the region setting restore_health gives it 100 again (Second Life also sends the avatar home)."
                           : "Simulated: the avatar's health, one for everything it wears; real Second Life needs a damage-enabled parcel.";
    }
    else entry["note"] = "Simulated: an object's health is its PRIM_HEALTH, which damage does not change (Second Life wiki, PRIM_HEALTH).";
    m_log.log(time, entry);
  }
  for (int index : h.objects)
  {
    const Object& o = m_objects[size_t(index)];
    if (o.gone()) continue;
    for (int i = 0; i < o.slotCount; ++i)
    {
      const int slotIndex = o.firstSlot + i;
      Interpreter& in = *m_slots[size_t(slotIndex)].interp;
      if (slotIndex != from) in.syncTo(time);
      in.finalDamage({d});
      if (died) in.deathEvent();
    }
  }
}

bool Sandbox::healthOf(int from, const QString& givenKey, double& health)
{
  const QString key = knownKey(givenKey);
  for (size_t i = 0; i < m_objects.size(); ++i)
  {
    if (m_objects[i].gone() || !hasPrimKey(m_objects[i], key)) continue;
    health = objectHealth(int(i));
    return true;
  }
  ObjectDetails d;
  if (!details(from, key, d) || !d.avatar) return false;
  health = m_shared.healthOfAvatar(key, timeFor(from));
  return true;
}

} // namespace lsl
