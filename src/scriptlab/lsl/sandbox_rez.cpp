/*
 * PinglyMotion Script Lab - LSL interpreter: rez, take, copy, give and a new owner (WP-09)
 *
 * Part of the class Sandbox (sandbox.h); sandbox.cpp has the set-up and the run loop.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <algorithm>
#include <cmath>
#include <limits>

#include "rlvworld.h"
#include "sandbox.h"
#include "sandbox_internal.h"
#include "scriptlab/rlvgate.h"
#include "scriptlab/rlvstate.h"

namespace lsl
{

// ---------------------------------------------------------------- rez, take and rez again (WP-09 parts 1 and 2)

QString Sandbox::newObjectKey()
{
  while (true)
  {
    const QString key = QString("c0ffee00-0000-4000-9000-%1").arg(++m_rezCounter, 12, 10, QChar('0'));
    bool used = false;
    for (const Object& o : m_objects)
      if (o.spec.key == key) used = true;
    for (const PendingRez& r : m_rezzes)
      if (r.key == key) used = true;
    if (!used) return key;
  }
}

QString Sandbox::newHandle(const QString& itemName) const
{
  auto taken = [this](const QString& name) {
    for (const Object& o : m_objects)
      if (o.spec.name == name) return true;
    return false;
  };
  if (!taken(itemName)) return itemName;
  for (int n = 2;; ++n)
  {
    const QString name = itemName + " " + QString::number(n);
    if (!taken(name)) return name;
  }
}

bool Sandbox::rezObject(int from, double time, const InventoryItem& item, const float pos[3], int param, const QString& startString,
                        QString& key, QString& problem)
{
  if (!item.contents && item.storedObject < 0)
  {
    problem = "not_simulated";   // an item without scripts: only the rez entry, as before
    return false;
  }
  const int rezzer = m_slots[size_t(from)].object;
  if (item.storedObject >= 0 && (item.storedObject >= int(m_objects.size()) || !m_objects[size_t(item.storedObject)].taken))
  {
    problem = "The object this item held is gone.";
    return false;
  }
  // a new object (an item with contents), or the copy a copyable stored object leaves behind in the inventory (WP-09 part 3)
  if (item.storedObject < 0 || item.perms.copy)
  {
    int scripts = int(m_slots.size()) + (item.storedObject < 0 ? int(item.contents->scripts.size()) : m_objects[size_t(item.storedObject)].slotCount);
    int objects = int(m_objects.size()) + 1;
    for (const PendingRez& r : m_rezzes)
    {
      if (r.item.storedObject >= 0 && !r.item.perms.copy) continue;
      ++objects;
      scripts += r.item.storedObject < 0 ? int(r.item.contents->scripts.size()) : m_objects[size_t(r.item.storedObject)].slotCount;
    }
    if (objects > MAX_WORLD_OBJECTS || scripts > MAX_WORLD_SCRIPTS)
    {
      problem = QString("The sandbox holds at most %1 objects and %2 scripts in all, the deleted and taken ones too; Second Life would "
                        "have rezzed it.").arg(MAX_WORLD_OBJECTS).arg(MAX_WORLD_SCRIPTS);
      return false;
    }
  }
  for (const PendingRez& r : m_rezzes)
    if (item.storedObject >= 0 && r.item.storedObject == item.storedObject)
    {
      problem = "The object this item held is being rezzed already.";
      return false;
    }
  PendingRez r;
  r.from = rezzer;   // the object's place: places in m_objects never move
  r.slot = from;
  r.time = time;
  r.item = item;
  r.key = newObjectKey();
  for (int k = 0; k < 3; ++k) r.position[k] = pos[k];
  r.param = param;
  r.startString = startString;
  key = r.key;
  m_rezzes.push_back(r);
  // a no-copy item leaves the inventory; the rezzer's scripts get changed with CHANGED_INVENTORY. A copyable item stays (for a
  // stored object the copy left behind is made when the object is rezzed, applyRezzes).
  if (!item.perms.copy)
  {
    const QString name = item.name;   // item lives in that inventory: copy the name before removing it
    m_objects[size_t(rezzer)].inventory.remove(name);
    inventoryChanged(from, time);
  }
  return true;
}

// limits is a copy: the object it came from lives in m_objects, which createObject can move
int Sandbox::makeObject(const InventoryItem& item, double time, const QString& key, const float pos[3], int param, const QString& startString,
                        const QString& rezzerKey, const QString& by, const QString& ownerKey, Limits limits)
{
  const ObjectContents& c = *item.contents;
  ObjectSpec spec;
  spec.name = newHandle(item.name);
  spec.key = key;
  spec.ownerKey = ownerKey == OWNER_KEY ? QString() : ownerKey;
  spec.ownerName = ownerKey == OWNER_KEY ? QString() : nameOf(ownerKey);
  spec.creatorKey = item.creator;   // the item's "creator" made the object it holds (empty: its owner, as before)
  for (int k = 0; k < 3; ++k) spec.position[k] = pos[k];
  spec.prims = c.prims;
  spec.description = c.description.isEmpty() ? item.description : c.description;
  spec.startParameter = param;
  spec.perms = item.perms;
  const int index = createObject(spec, c.scripts, limits, true);
  Object& o = m_objects[size_t(index)];
  o.name = item.name;   // llGetObjectName: the item's name; spec.name is only the handle in logs and inputs
  o.rezzer = rezzerKey;
  o.startString = startString;
  for (const QPair<QString, QString>& pair : c.linksetData) o.data.write(pair.first, pair.second);
  if (!m_log.logFull())
    m_log.log(time, QJsonObject{{"type", "rezzed"}, {"object", spec.name}, {"key", key}, {"item", World::clip(item.name)},
                                {"by", by}, {"param", param}, {"scripts", int(c.scripts.size())},
                                {"state", c.stateEntry ? "new" : "ran_before"}});
  for (int i = 0; i < o.slotCount; ++i)
  {
    Slot& slot = m_slots[size_t(o.firstSlot + i)];
    slot.interp->syncTo(time);
    if (!slot.startRunning) slot.interp->startLoaded(false);   // a script that does not run: nothing happens until it is set running
    else if (c.stateEntry) slot.interp->start(false);   // made now: state_entry, then on_rez
    else slot.interp->startRezzed();               // ran before it was taken: on_rez only
  }
  if (item.ownerChanged) ownerChangedEvent(index, time);
  return index;
}

int Sandbox::rezStored(const InventoryItem& item, const std::function<void(int)>& keepOrRemove, double time, const QString& key,
                       const float pos[3], int param, const QString& startString, const QString& rezzerKey, const QString& by,
                       const QString& ownerKey)
{
  const int index = item.storedObject;
  if (item.perms.copy)
  {
    // WP-09 part 3: a copyable object stays in the inventory: the item now holds a copy of it in the same state, and the object
    // itself goes out (it keeps its handle, so inputs and logs name it as before). No room for the copy: the item goes out with
    // the object (the callers checked the room first).
    QString problem;
    keepOrRemove(cloneObject(index, time, true, problem));
  }
  else keepOrRemove(-1);
  Object& o = m_objects[size_t(index)];
  o.name = item.name;   // a rezzed object has its item's name ("Carrot 1")
  o.spec.perms = item.perms;
  const QString oldOwner = o.spec.ownerKey.isEmpty() ? QString(OWNER_KEY) : o.spec.ownerKey;
  if (o.spec.creatorKey.isEmpty()) o.spec.creatorKey = item.creator.isEmpty() ? oldOwner : item.creator;   // a new owner did not make it
  o.spec.ownerKey = ownerKey == OWNER_KEY ? QString() : ownerKey;
  o.spec.ownerName = ownerKey == OWNER_KEY ? QString() : nameOf(ownerKey);
  reviveObject(index, time, key, pos, param, startString, rezzerKey, by);
  if (item.ownerChanged || oldOwner != ownerKey) ownerChangedEvent(index, time);
  return index;
}

bool Sandbox::applyRezzes()
{
  if (m_rezzes.empty()) return false;
  const std::vector<PendingRez> rezzes = std::move(m_rezzes);
  m_rezzes.clear();
  for (const PendingRez& r : rezzes)
  {
    const QString rezzerKey = m_objects[size_t(r.from)].spec.key, rezzerHandle = m_objects[size_t(r.from)].spec.name;
    const QString owner = m_objects[size_t(r.from)].spec.ownerKey.isEmpty() ? QString(OWNER_KEY) : m_objects[size_t(r.from)].spec.ownerKey;
    if (r.item.storedObject >= 0)
    {
      if (!m_objects[size_t(r.item.storedObject)].taken) continue;   // gone meanwhile
      // the item may have left the inventory (a no-copy item, or removed by a script meanwhile): the object it held comes out
      // anyway, and nothing stays behind. m_objects can grow while the copy is made, so the holder is looked up each time.
      const int from = r.from, stored = r.item.storedObject;
      const QString itemName = r.item.name;
      auto held = [this, from, stored, itemName]() -> InventoryItem* {
        InventoryItem* it = m_objects[size_t(from)].inventory.find(itemName);
        return it && it->storedObject == stored ? it : nullptr;
      };
      InventoryItem item = r.item;
      if (!held()) item.perms.copy = false;
      rezStored(item, [this, from, itemName, held](int kept) {
        if (!held()) return;
        if (kept >= 0) held()->storedObject = kept;
        else m_objects[size_t(from)].inventory.remove(itemName);
      }, r.time, r.key, r.position, r.param, r.startString, rezzerKey, rezzerHandle, owner);
      m_slots[size_t(r.slot)].interp->objectRezEvent(r.key);
      continue;
    }
    makeObject(r.item, r.time, r.key, r.position, r.param, r.startString, rezzerKey, rezzerHandle, owner, m_objects[size_t(r.from)].limits);
    // the rezzer hears object_rez once the object is there (Second Life raises it after the object is made)
    m_slots[size_t(r.slot)].interp->syncTo(r.time);
    m_slots[size_t(r.slot)].interp->objectRezEvent(r.key);
  }
  return true;
}

bool Sandbox::derezObject(int from, double time, const QString& key, int flag)
{
  const int rezzer = m_slots[size_t(from)].object;
  int index = -1;
  for (size_t i = 0; i < m_objects.size(); ++i)
    if (m_objects[i].spec.key == key && !m_objects[i].gone() && m_objects[i].rezzer == m_objects[size_t(rezzer)].spec.key) index = int(i);
  if (index < 0) return false;
  if (flag == 0)
  {
    killObject(index, time, -1, "The object that rezzed it deleted it with llDerezObject (DEREZ_DIE).");
    return true;
  }
  if (flag != 2) return false;
  const Object& o = m_objects[size_t(index)];
  if (o.linkedTo >= 0 || !o.linkChildren.empty()) return false;   // linked objects are not taken in the sandbox
  takeObject(index, time, rezzer, m_objects[size_t(rezzer)].spec.name);
  return true;
}

QString Sandbox::takeObject(int index, double time, int into, const QString& by, const QString& avatarKey)
{
  Object& o = m_objects[size_t(index)];
  o.taken = true;
  releaseObjectUrls(index);   // Second Life frees an object's URLs when it leaves the region
  o.sitters.clear();
  for (int i = 0; i < o.slotCount; ++i)
  {
    Interpreter& in = *m_slots[size_t(o.firstSlot + i)].interp;
    in.syncTo(time);
    in.setAway(true);
  }
  Inventory* avatarTarget = into < 0 ? avatarInventoryFor(avatarKey) : nullptr;
  Inventory& target = into < 0 ? (avatarTarget ? *avatarTarget : m_ownerInventory) : m_objects[size_t(into)].inventory;
  // a name the inventory has already gets a number, as Second Life does ("Box 1", "Box 2")
  QString name = o.name.isEmpty() ? QString("Object") : o.name;
  for (int n = 1; target.find(name); ++n) name = (o.name.isEmpty() ? QString("Object") : o.name) + " " + QString::number(n);
  InventoryItem item;
  item.name = name;
  item.type = 6;
  item.description = o.description;
  item.storedObject = index;
  item.perms = o.spec.perms;
  // the item names who made the object (llGetInventoryCreator), also after it changes hands
  item.creator = !o.spec.creatorKey.isEmpty() ? o.spec.creatorKey : (o.spec.ownerKey.isEmpty() ? QString(OWNER_KEY) : o.spec.ownerKey);
  const bool added = target.add(item, into < 0 ? avatarKey : m_objects[size_t(into)].spec.key);
  const QString to = into < 0 ? (avatarKey == OWNER_KEY ? QString("owner") : nameOf(avatarKey)) : by;
  QJsonObject entry{{"type", "take"}, {"object", o.spec.name}, {"key", o.spec.key}, {"item", World::clip(name)}, {"to", to}};
  if (!added)
  {
    // the inventory is full (Inventory::MAX_ITEMS): the object is lost
    o.taken = false;
    killObject(index, time, -1, "The inventory it was taken into is full, so the object was lost.");
    entry["error"] = QString("The inventory holds at most %1 items; the object was lost.").arg(Inventory::MAX_ITEMS);
  }
  if (!m_log.logFull()) m_log.log(time, entry);
  if (added && into >= 0)
  {
    Object& holder = m_objects[size_t(into)];
    for (int i = 0; i < holder.slotCount; ++i)
    {
      Slot& slot = m_slots[size_t(holder.firstSlot + i)];
      slot.interp->syncTo(time);
      slot.interp->changedEvent(1);   // CHANGED_INVENTORY
    }
  }
  return added ? name : QString();
}

void Sandbox::reviveObject(int index, double time, const QString& key, const float pos[3], int param, const QString& startString,
                           const QString& rezzer, const QString& by)
{
  Object& o = m_objects[size_t(index)];
  o.taken = false;
  o.spec.key = key;   // Second Life gives a rezzed object a new key every time
  for (int k = 0; k < 3; ++k)
  {
    o.spec.position[k] = pos[k];
    o.velocity[k] = 0.0f;
  }
  o.spec.startParameter = param;
  o.startString = startString;
  o.rezzer = rezzer;
  o.moving = false;
  if (!m_log.logFull())
    m_log.log(time, QJsonObject{{"type", "rezzed"}, {"object", o.spec.name}, {"key", key}, {"item", World::clip(o.name)}, {"by", by},
                                {"param", param}, {"scripts", o.slotCount}, {"state", "kept"}});
  for (int i = 0; i < o.slotCount; ++i)
  {
    Slot& slot = m_slots[size_t(o.firstSlot + i)];
    slot.ownStartParameter = false;   // llGetStartParameter gives the new rez's parameter to every script
    slot.interp->setAway(false, time);
  }
}

void Sandbox::deliverTake(const SandboxInput& input)
{
  QString name, key;
  avatar(input, name, key);
  const int target = input.object.isEmpty() ? 0 : indexOf(input.object);
  QJsonObject entry{{"type", "input"}, {"input", "take"}, {"name", name}};
  if (target < 0)
  {
    entry["error"] = "There is no object named \"" + World::clip(input.object) + "\".";
    m_log.log(m_now, entry);
    return;
  }
  Object& o = m_objects[size_t(target)];
  entry["object"] = o.spec.name;
  const QString owner = o.spec.ownerKey.isEmpty() ? QString(OWNER_KEY) : o.spec.ownerKey;
  QString problem;
  if (o.dead) problem = "The object was deleted.";
  else if (o.taken) problem = "The object is in an inventory already.";
  else if (o.spec.attached > 0) problem = "The object is worn; a detach input takes a worn object off.";
  else if (o.linkedTo >= 0 || !o.linkChildren.empty()) problem = "The object is linked to another; the sandbox takes only objects that are not linked.";
  else if (key != owner) problem = "Only the object's owner can take it in the sandbox.";
  else if (!avatarInventoryFor(key)) problem = "Only the owner and the avatars of the avatars list have an inventory in the sandbox.";
  if (!problem.isEmpty())
  {
    entry["error"] = problem;
    m_log.log(m_now, entry);
    return;
  }
  m_log.log(m_now, entry);
  takeObject(target, m_now, -1, QString(), key);
}

void Sandbox::deliverRez(const SandboxInput& input)
{
  QString name, key;
  avatar(input, name, key);
  QJsonObject entry{{"type", "input"}, {"input", "rez"}, {"name", name}, {"item", World::clip(input.item)}};
  Inventory* inventory = avatarInventoryFor(key);
  const InventoryItem* item = inventory ? inventory->find(input.item) : nullptr;
  QString problem;
  if (!inventory) problem = "Only the owner and the avatars of the avatars list have an inventory in the sandbox.";
  else if (!item) problem = "The inventory of " + name + " has no item named \"" + World::clip(input.item) + "\" (only objects taken or given there are in it).";
  else if (item->storedObject < 0 && !item->contents) problem = "The item \"" + World::clip(input.item) + "\" holds no scripts, so the sandbox cannot rez it.";
  else if (item->storedObject >= int(m_objects.size()) || (item->storedObject >= 0 && !m_objects[size_t(item->storedObject)].taken))
    problem = "The object this item held is gone.";
  else
  {
    // the room for a new object, or for the copy a copyable object leaves behind
    const int scripts = item->storedObject < 0 ? int(item->contents->scripts.size()) : m_objects[size_t(item->storedObject)].slotCount;
    if ((item->storedObject < 0 || item->perms.copy) &&
        (int(m_objects.size()) + 1 > MAX_WORLD_OBJECTS || int(m_slots.size()) + scripts > MAX_WORLD_SCRIPTS))
      problem = QString("The sandbox holds at most %1 objects and %2 scripts in all, the deleted and taken ones too; Second Life would "
                        "have rezzed it.").arg(MAX_WORLD_OBJECTS).arg(MAX_WORLD_SCRIPTS);
  }
  if (!problem.isEmpty())
  {
    entry["error"] = problem;
    m_log.log(m_now, entry);
    return;
  }
  const QString by = key == OWNER_KEY ? QString("owner") : name;
  if (item->storedObject < 0)
  {
    // an object item given to this avatar (WP-09 part 4): a new object owned by the avatar; a no-copy item leaves the inventory
    const InventoryItem copy = *item;
    if (!copy.perms.copy) inventory->remove(input.item);
    float pos[3];
    for (int k = 0; k < 3; ++k) pos[k] = input.hasPosition ? input.position[k] : AVATAR_POSITION[k];
    m_log.log(m_now, entry);
    makeObject(copy, m_now, newObjectKey(), pos, 0, QString(), QString(), by, key, m_objects.empty() ? Limits() : m_objects[0].limits);
    return;
  }
  const int index = item->storedObject;
  entry["object"] = m_objects[size_t(index)].spec.name;
  m_log.log(m_now, entry);
  float pos[3];
  for (int k = 0; k < 3; ++k) pos[k] = input.hasPosition ? input.position[k] : m_objects[size_t(index)].spec.position[k];
  const InventoryItem copy = *item;
  const QString itemName = input.item;
  rezStored(copy, [inventory, itemName](int kept) {
    if (kept >= 0) inventory->find(itemName)->storedObject = kept;
    else inventory->remove(itemName);
  }, m_now, newObjectKey(), pos, 0, QString(), QString(), by, key);
}

// ---------------------------------------------------------------- copy, give and a new owner (WP-09 parts 3 and 4)

int Sandbox::cloneObject(int index, double time, bool taken, QString& problem)
{
  const Object& src = m_objects[size_t(index)];
  if (int(m_objects.size()) + 1 > MAX_WORLD_OBJECTS || int(m_slots.size()) + src.slotCount > MAX_WORLD_SCRIPTS)
  {
    problem = QString("The sandbox holds at most %1 objects and %2 scripts in all, the deleted and taken ones too%3").arg(MAX_WORLD_OBJECTS).arg(MAX_WORLD_SCRIPTS).arg(GUARD_NOTE);
    return -1;
  }
  // objects held inside its inventory are copied too (each item needs its own object); they count against the limits
  int nested = 0;
  for (const InventoryItem& item : src.inventory.items())
    if (item.storedObject >= 0) ++nested;
  if (int(m_objects.size()) + 1 + nested > MAX_WORLD_OBJECTS)
  {
    problem = QString("The sandbox holds at most %1 objects in all, the deleted and taken ones too%2").arg(MAX_WORLD_OBJECTS).arg(GUARD_NOTE);
    return -1;
  }
  std::vector<ScriptEntry> scripts;
  for (int i = 0; i < src.slotCount; ++i)
  {
    const Slot& slot = m_slots[size_t(src.firstSlot + i)];
    ScriptEntry entry;
    entry.name = slot.name;
    entry.link = slot.link;
    entry.script = slot.script;
    entry.running = slot.startRunning;
    if (const InventoryItem* item = src.inventory.find(slot.name))   // the copy's script has the original's permissions
    {
      entry.hasPerms = true;
      entry.perms = item->perms;
    }
    scripts.push_back(entry);
  }
  ObjectSpec spec = src.spec;
  spec.name = newHandle(src.name.isEmpty() ? src.spec.name : src.name);
  spec.key = newObjectKey();
  spec.inventory.clear();   // the inventory is copied below, as it is now
  spec.linksetData.clear();
  spec.meshes.clear();      // the prims are copied below
  spec.prims = src.ownPrims;
  const Limits limits = src.limits;
  const bool tag = src.tagScripts;
  const int copyIndex = createObject(spec, scripts, limits, tag);
  // createObject may have moved m_objects: read the original again
  {
    const Object& from = m_objects[size_t(index)];
    Object& o = m_objects[size_t(copyIndex)];
    o.name = from.name;
    o.description = from.description;
    o.data = from.data;
    o.prims = from.prims;
    o.inventory = from.inventory;
    o.rezzer = from.rezzer;
    o.startString = from.startString;
    o.buoyancy = from.buoyancy;
    o.remotePin = from.remotePin;
    o.allowDrop = from.allowDrop;
    o.spec.perms = from.spec.perms;
    o.taken = taken;
    for (int i = 0; i < o.slotCount; ++i)
    {
      Slot& to = m_slots[size_t(o.firstSlot + i)];
      const Slot& orig = m_slots[size_t(from.firstSlot + i)];
      to.ownStartParameter = orig.ownStartParameter;
      to.startParameter = orig.startParameter;
      to.startDelay = orig.startDelay;
      to.interp->copyStateFrom(*orig.interp);
      to.interp->syncTo(time);
      to.interp->setAway(taken);
    }
  }
  // each object held in the copy's inventory gets its own copy
  std::vector<QString> held;
  for (const InventoryItem& item : m_objects[size_t(copyIndex)].inventory.items())
    if (item.storedObject >= 0) held.push_back(item.name);
  for (const QString& name : held)
  {
    const int stored = m_objects[size_t(copyIndex)].inventory.find(name)->storedObject;
    QString inner;
    const int innerCopy = cloneObject(stored, time, true, inner);
    if (innerCopy >= 0) m_objects[size_t(copyIndex)].inventory.find(name)->storedObject = innerCopy;
    else m_objects[size_t(copyIndex)].inventory.remove(name);
  }
  return copyIndex;
}

void Sandbox::deliverCopy(const SandboxInput& input)
{
  QString name, key;
  avatar(input, name, key);
  const int target = input.object.isEmpty() ? 0 : indexOf(input.object);
  QJsonObject entry{{"type", "input"}, {"input", "copy"}, {"name", name}};
  if (target < 0)
  {
    entry["error"] = "There is no object named \"" + World::clip(input.object) + "\".";
    m_log.log(m_now, entry);
    return;
  }
  const Object& o = m_objects[size_t(target)];
  entry["object"] = o.spec.name;
  const QString owner = o.spec.ownerKey.isEmpty() ? QString(OWNER_KEY) : o.spec.ownerKey;
  QString problem;
  if (o.dead) problem = "The object was deleted.";
  else if (o.taken) problem = "The object is in an inventory.";
  else if (o.spec.attached > 0) problem = "The object is worn; Second Life copies only objects in the world.";
  else if (o.linkedTo >= 0 || !o.linkChildren.empty()) problem = "The object is linked to another; the sandbox copies only objects that are not linked.";
  else if (key != owner) problem = "Only the object's owner can copy it in the sandbox.";
  else if (!o.spec.perms.copy) problem = "The object is no-copy: its owner has no copy permission.";
  int copyIndex = -1;
  if (problem.isEmpty()) copyIndex = cloneObject(target, m_now, false, problem);
  if (!problem.isEmpty())
  {
    entry["error"] = problem;
    m_log.log(m_now, entry);
    return;
  }
  m_log.log(m_now, entry);
  const Object& c = m_objects[size_t(copyIndex)];
  // Second Life (the owner's run, 5 Dec 2026): the copy stays where the object was and gets a new key, and its scripts start
  // again at once: state_entry, globals back to their starting values, no listens, timer or permissions, no on_rez. The
  // Linkset Data, prims and inventory are copied as they are. The object the owner drags on keeps its key and its state.
  if (!m_log.logFull())
    m_log.log(m_now, QJsonObject{{"type", "copied"}, {"object", c.spec.name}, {"key", c.spec.key}, {"from", m_objects[size_t(target)].spec.name},
                                 {"scripts", c.slotCount}, {"state", "restarted"}});
  for (int i = 0; i < c.slotCount; ++i)
  {
    Slot& slot = m_slots[size_t(c.firstSlot + i)];
    slot.interp->syncTo(m_now);
    slot.interp->resetFromOtherScript();
  }
}

Inventory* Sandbox::avatarInventoryFor(const QString& key)
{
  if (key == OWNER_KEY) return &m_ownerInventory;
  for (const AvatarSpec& a : m_avatars)
    if (a.key == key) return &m_avatarInventories[key];
  return nullptr;
}

const Inventory* Sandbox::avatarInventory(const QString& key) const
{
  if (key == OWNER_KEY) return &m_ownerInventory;
  const auto it = m_avatarInventories.find(key);
  return it == m_avatarInventories.end() ? nullptr : &it->second;
}

QJsonArray Sandbox::inventoriesJson() const
{
  QJsonArray out;
  auto add = [&out](const QString& name, const QString& key, const Inventory& inventory) {
    if (inventory.items().empty()) return;
    QJsonArray items;
    for (const InventoryItem& item : inventory.items())
    {
      QJsonObject i{{"name", item.name}, {"type", item.type}};
      if (item.storedObject >= 0) i["stored"] = true;
      if (!item.perms.copy) i["copy"] = false;
      if (!item.perms.transfer) i["transfer"] = false;
      items.append(i);
    }
    out.append(QJsonObject{{"name", name}, {"key", key}, {"items", items}});
  };
  add(OWNER_NAME, OWNER_KEY, m_ownerInventory);
  for (const AvatarSpec& a : m_avatars)
  {
    const auto it = m_avatarInventories.find(a.key);
    if (it != m_avatarInventories.end()) add(a.name, a.key, it->second);
  }
  return out;
}

bool Sandbox::addToAvatar(Inventory& target, InventoryItem item, const QString& key)
{
  const QString base = item.name;
  for (int n = 1; target.find(item.name); ++n) item.name = base + " " + QString::number(n);
  return target.add(item, key);
}

void Sandbox::ownerChangedEvent(int index, double time)
{
  const Object& o = m_objects[size_t(index)];
  for (int i = 0; i < o.slotCount; ++i)
  {
    Slot& slot = m_slots[size_t(o.firstSlot + i)];
    slot.interp->syncTo(time);
    slot.interp->changedEvent(128);   // CHANGED_OWNER
  }
}

void Sandbox::changeOwner(int index, double time, const QString& key, const QString& how)
{
  Object& o = m_objects[size_t(index)];
  if (o.spec.creatorKey.isEmpty()) o.spec.creatorKey = o.spec.ownerKey.isEmpty() ? QString(OWNER_KEY) : o.spec.ownerKey;   // still its maker
  o.spec.ownerKey = key == OWNER_KEY ? QString() : key;
  o.spec.ownerName = key == OWNER_KEY ? QString() : nameOf(key);
  o.spec.perms.passToNextOwner();
  if (!m_log.logFull())
    m_log.log(time, QJsonObject{{"type", "owner_changed"}, {"object", o.spec.name}, {"key", o.spec.key}, {"owner", key},
                                {"owner_name", key == OWNER_KEY ? QString(OWNER_NAME) : nameOf(key)}, {"how", how}});
  if (!o.gone()) ownerChangedEvent(index, time);
}

QString Sandbox::giveInventory(int from, double time, const QString& to, const InventoryItem& given)
{
  const int giver = m_slots[size_t(from)].object;
  const QString giverOwner = m_objects[size_t(giver)].spec.ownerKey.isEmpty() ? QString(OWNER_KEY) : m_objects[size_t(giver)].spec.ownerKey;
  int targetObject = -1;
  for (size_t i = 0; i < m_objects.size(); ++i)
    if (m_objects[i].spec.key == to && !m_objects[i].gone()) targetObject = int(i);
  Inventory* avatarTarget = targetObject < 0 ? avatarInventoryFor(to) : nullptr;
  QString receiverOwner;
  if (targetObject >= 0) receiverOwner = m_objects[size_t(targetObject)].spec.ownerKey.isEmpty() ? QString(OWNER_KEY) : m_objects[size_t(targetObject)].spec.ownerKey;
  else if (avatarTarget) receiverOwner = to;
  else
  {
    bool known = to == OWNER_KEY;
    for (const Object& o : m_objects)
      if (!o.spec.ownerKey.isEmpty() && o.spec.ownerKey == to) known = true;
    if (!known) return "unknown_target";
    receiverOwner = to;
  }
  // WP-09 part 4: a new owner needs transfer permission, and gets the next owner's permissions
  const bool newOwner = receiverOwner != giverOwner;
  if (newOwner && !given.perms.transfer) return "no_transfer";
  InventoryItem item = given;
  if (newOwner)
  {
    item.perms.passToNextOwner();
    item.ownerChanged = true;
  }
  // an avatar keeps only objects in the sandbox (other items are logged as given, as before)
  const bool keep = targetObject >= 0 || (avatarTarget && item.type == 6);
  if (targetObject >= 0 && m_objects[size_t(targetObject)].inventory.find(item.name)) return "name_exists";   // Second Life would rename
  if (keep && given.storedObject >= 0 && given.perms.copy)
  {
    // a copyable object: the giver keeps it, the receiver gets a copy in the same state
    QString problem;
    item.storedObject = cloneObject(given.storedObject, time, true, problem);
    if (item.storedObject < 0) return "sandbox_limit";
  }
  if (keep)
  {
    const bool added = targetObject >= 0 ? m_objects[size_t(targetObject)].inventory.add(item, m_objects[size_t(targetObject)].spec.key)
                                         : addToAvatar(*avatarTarget, item, to);
    if (!added) return "inventory_full";
  }
  // a no-copy item leaves the giver (Second Life moves it)
  if (!given.perms.copy)
  {
    const QString name = given.name;
    m_objects[size_t(giver)].inventory.remove(name);
    inventoryChanged(from, time);
  }
  if (targetObject >= 0)
  {
    Object& o = m_objects[size_t(targetObject)];
    for (int i = 0; i < o.slotCount; ++i)
    {
      Slot& slot = m_slots[size_t(o.firstSlot + i)];
      slot.interp->syncTo(time);
      slot.interp->changedEvent(1);
    }
  }
  return "given";
}

void Sandbox::deliverGive(const SandboxInput& input)
{
  QString name, key;
  avatar(input, name, key);
  QJsonObject entry{{"type", "input"}, {"input", "give"}, {"name", name}, {"item", World::clip(input.item)}};
  // the receiver: an avatar of the list or the owner, by name or key
  QString toKey, toName;
  if (input.to == OWNER_KEY || input.to == OWNER_NAME) { toKey = OWNER_KEY; toName = OWNER_NAME; }
  for (const AvatarSpec& a : m_avatars)
    if (a.key == input.to || a.name == input.to) { toKey = a.key; toName = a.name; }
  Inventory* source = avatarInventoryFor(key);
  Inventory* target = toKey.isEmpty() ? nullptr : avatarInventoryFor(toKey);
  InventoryItem* item = source ? source->find(input.item) : nullptr;
  QString problem;
  if (!source) problem = "Only the owner and the avatars of the avatars list have an inventory in the sandbox.";
  else if (!target) problem = "There is no avatar \"" + World::clip(input.to) + "\" to give to (the owner, or an avatar of the avatars list).";
  else if (toKey == key) problem = "An avatar cannot give an item to themselves.";
  else if (!item) problem = "The inventory of " + name + " has no item named \"" + World::clip(input.item) + "\".";
  else if (!item->perms.transfer) problem = "The item is no-transfer: it cannot be given to another avatar.";
  else if (!avatarOnlineAt(toKey, m_now)) problem = toName + " is offline; the sandbox gives only to avatars who are online.";
  if (!problem.isEmpty())
  {
    entry["error"] = problem;
    m_log.log(m_now, entry);
    return;
  }
  entry["to"] = toName;
  InventoryItem gift = *item;
  gift.perms.passToNextOwner();
  gift.ownerChanged = true;
  if (item->storedObject >= 0 && item->perms.copy)
  {
    gift.storedObject = cloneObject(item->storedObject, m_now, true, problem);
    if (gift.storedObject < 0)
    {
      entry["error"] = problem;
      m_log.log(m_now, entry);
      return;
    }
  }
  if (!addToAvatar(*target, gift, toKey))
  {
    entry["error"] = QString("The inventory of %1 holds at most %2 items.").arg(toName).arg(Inventory::MAX_ITEMS);
    m_log.log(m_now, entry);
    return;
  }
  if (!item->perms.copy) source->remove(input.item);
  m_log.log(m_now, entry);
}

int Sandbox::transferOwnership(int from, double time, const QString& agent, int flags)
{
  // TRANSFER_BAD_OPTS -1, _NO_TARGET -2, _NO_PERMS -6, _NO_ATTACHMENT -7 (Second Life wiki, llTransferOwnership)
  if (flags & ~0x6) return -1;
  const int index = m_slots[size_t(from)].object;
  const Object& o = m_objects[size_t(index)];
  bool here = agent == OWNER_KEY;
  for (const AvatarSpec& a : m_avatars)
    if (a.key == agent) here = a.onlineAt(time);
  if (!here) return -2;
  if (o.spec.attached > 0) return -7;
  if (!o.spec.perms.transfer || ((flags & 0x4) && !o.spec.perms.copy)) return -6;
  for (const PendingTransfer& t : m_ownerTransfers)
    if (t.object == index) return -3;   // TRANSFER_THROTTLE: one transfer of an object waits already (sandbox choice)
  m_ownerTransfers.push_back(PendingTransfer{index, time, agent, flags});
  return 0;
}

bool Sandbox::applyTransfers()
{
  if (m_ownerTransfers.empty()) return false;
  const std::vector<PendingTransfer> transfers = std::move(m_ownerTransfers);
  m_ownerTransfers.clear();
  for (const PendingTransfer& t : transfers)
  {
    Object& o = m_objects[size_t(t.object)];
    if (o.gone()) continue;
    bool accepts = true;
    for (const AvatarSpec& a : m_avatars)
      if (a.key == t.agent) accepts = a.acceptsObjects;
    const QString agentName = t.agent == OWNER_KEY ? QString(OWNER_NAME) : nameOf(t.agent);
    if (!accepts)
    {
      if (!m_log.logFull())
        m_log.log(t.time, QJsonObject{{"type", "ownership"}, {"op", "refused"}, {"object", o.spec.name}, {"agent", t.agent}, {"name", agentName},
                                      {"note", "The avatar refused the object (accepts_objects false): the owner stays, and no changed event comes."}});
      continue;
    }
    const QString owner = o.spec.ownerKey.isEmpty() ? QString(OWNER_KEY) : o.spec.ownerKey;
    if (t.flags & 0x4)
    {
      // TRANSFER_FLAG_COPY: a copy goes to the avatar's inventory; the object stays with its owner
      Inventory* target = avatarInventoryFor(t.agent);
      if (!target) continue;   // an avatar without an inventory in the sandbox (cannot happen: transferOwnership checked)
      QString problem;
      const int c = cloneObject(t.object, t.time, true, problem);
      if (c < 0)
      {
        if (!m_log.logFull()) m_log.log(t.time, QJsonObject{{"type", "ownership"}, {"op", "copy"}, {"object", o.spec.name}, {"error", problem}});
        continue;
      }
      InventoryItem item;
      item.name = m_objects[size_t(t.object)].name.isEmpty() ? QString("Object") : m_objects[size_t(t.object)].name;
      item.type = 6;
      item.description = m_objects[size_t(t.object)].description;
      item.storedObject = c;
      item.perms = m_objects[size_t(t.object)].spec.perms;
      if (t.agent != owner)
      {
        item.perms.passToNextOwner();
        item.ownerChanged = true;
      }
      m_objects[size_t(c)].spec.perms = item.perms;
      addToAvatar(*target, item, t.agent);
      if (!m_log.logFull())
        m_log.log(t.time, QJsonObject{{"type", "ownership"}, {"op", "copy"}, {"object", m_objects[size_t(t.object)].spec.name}, {"agent", t.agent},
                                      {"name", agentName}, {"item", World::clip(item.name)}});
      continue;
    }
    if (t.agent == owner) continue;   // the owner already: nothing changes
    if (t.flags & 0x2)
    {
      // TRANSFER_FLAG_TAKE: the object goes into the new owner's inventory; its scripts get changed(CHANGED_OWNER) when rezzed
      ObjectSpec& moved = m_objects[size_t(t.object)].spec;
      if (moved.creatorKey.isEmpty()) moved.creatorKey = moved.ownerKey.isEmpty() ? QString(OWNER_KEY) : moved.ownerKey;   // still its maker
      moved.ownerKey = t.agent == OWNER_KEY ? QString() : t.agent;
      m_objects[size_t(t.object)].spec.ownerName = t.agent == OWNER_KEY ? QString() : agentName;
      m_objects[size_t(t.object)].spec.perms.passToNextOwner();
      if (!m_log.logFull())
        m_log.log(t.time, QJsonObject{{"type", "owner_changed"}, {"object", o.spec.name}, {"key", o.spec.key}, {"owner", t.agent},
                                      {"owner_name", agentName}, {"how", "transfer_take"}});
      const QString itemName = takeObject(t.object, t.time, -1, QString(), t.agent);
      Inventory* target = avatarInventoryFor(t.agent);
      if (target && !itemName.isEmpty())
        if (InventoryItem* item = target->find(itemName)) item->ownerChanged = true;
      continue;
    }
    changeOwner(t.object, t.time, t.agent, "transfer");   // in place
  }
  return true;
}

} // namespace lsl
