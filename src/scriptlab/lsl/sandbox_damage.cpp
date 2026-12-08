/*
 * PinglyMotion Script Lab - LSL interpreter: llDamage between the objects and avatars of the world (WP-08, small gaps)
 *
 * Part of the class Sandbox (sandbox.h); sandbox.cpp has the set-up and the run loop.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "rlvworld.h"
#include "sandbox.h"
#include "sandbox_internal.h"

namespace lsl
{

bool Sandbox::damageOther(int from, double time, const QString& target, double amount, int type)
{
  const Slot& caller = m_slots[size_t(from)];
  const Object& source = m_objects[size_t(caller.object)];
  const QString sourceOwner = source.spec.ownerKey.isEmpty() ? QString(OWNER_KEY) : source.spec.ownerKey;
  const QString t = target.toLower();
  std::vector<int> hit;
  QString avatar;
  // the wiki: damage to a seated avatar goes to the object it sits on
  for (size_t i = 0; i < m_objects.size() && hit.empty(); ++i)
    for (const Sitter& s : m_objects[i].sitters)
      if (!m_objects[i].gone() && s.key.toLower() == t) hit.push_back(int(i));
  for (size_t i = 0; i < m_objects.size() && hit.empty(); ++i)
    if (!m_objects[i].gone() && hasPrimKey(m_objects[i], target)) hit.push_back(int(i));
  if (hit.empty())
  {
    // an avatar: every object it wears with scripts gets the events (its health is the avatar's)
    for (size_t i = 0; i < m_objects.size(); ++i)
    {
      const Object& o = m_objects[i];
      const QString owner = o.spec.ownerKey.isEmpty() ? QString(OWNER_KEY) : o.spec.ownerKey;
      if (!o.gone() && o.spec.attached > 0 && owner.toLower() == t) hit.push_back(int(i));
    }
    if (!hit.empty()) avatar = target;
  }
  int scripts = 0;
  for (int index : hit) scripts += m_objects[size_t(index)].slotCount;
  if (scripts == 0) return false;
  // the wiki: on_damage does not fire when the source is worn by the avatar it hits (final_damage does)
  const bool onDamage = !(source.spec.attached > 0 && !avatar.isEmpty() && sourceOwner.toLower() == t);
  if (!m_log.logFull())
  {
    QJsonObject entry{{"type", "damage"}, {"from", source.spec.name}, {"target", target}, {"damage", amount}, {"damage_type", type},
                      {"note", "Simulated: the scripts of the object (or of what the avatar wears) get the damage events."}};
    if (!onDamage) entry["on_damage"] = false;
    m_log.log(time, entry);
  }
  for (int index : hit)
  {
    const Object& o = m_objects[size_t(index)];
    for (int i = 0; i < o.slotCount; ++i)
    {
      const int slotIndex = o.firstSlot + i;
      Slot& slot = m_slots[size_t(slotIndex)];
      if (slotIndex != from) slot.interp->syncTo(time);
      slot.interp->damageEvent(source.spec.key, source.name, amount, type, sourceOwner, onDamage);
    }
  }
  return true;
}

bool Sandbox::healthOf(const QString& key, double& health)
{
  const QString k = key.toLower();
  for (const Object& o : m_objects)
  {
    if (o.gone() || o.slotCount == 0) continue;
    const QString owner = o.spec.ownerKey.isEmpty() ? QString(OWNER_KEY) : o.spec.ownerKey;
    // an object keeps its own health; what an avatar wears keeps the avatar's
    const bool object = o.spec.attached <= 0 && hasPrimKey(o, key);
    const bool wearer = o.spec.attached > 0 && owner.toLower() == k;
    if (!object && !wearer) continue;
    health = m_slots[size_t(o.firstSlot)].world->gap().health.value(object ? o.spec.key : owner, 100.0);
    return true;
  }
  return false;
}

} // namespace lsl
