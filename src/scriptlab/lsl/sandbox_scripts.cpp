/*
 * PinglyMotion Script Lab - LSL interpreter: what scripts do to the world (chat, relay, links, inventory, avatars, sensors)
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
#include "lsl_constants.h"
#include "scriptlab/rlvgate.h"
#include "scriptlab/rlvstate.h"

namespace lsl
{

// ---------------------------------------------------------------- what scripts do

void Sandbox::chat(int from, double time, const QString& kind, int channel, const QString& text)
{
  if (m_settling)
  {
    m_heldChat.push_back(HeldChat{from, time, kind, QString(), channel, text, false});
    return;
  }
  const double range = kind == "whisper" ? WHISPER_RANGE : (kind == "say" ? SAY_RANGE : (kind == "shout" ? SHOUT_RANGE : -1.0));
  const Slot& speakerSlot = m_slots[size_t(from)];
  const Object& speaker = m_objects[size_t(speakerSlot.object)];
  float here[3];
  where(speakerSlot.object, here);
  for (Slot& slot : m_slots)
  {
    // a prim never hears itself; the other prims of the same object do (Second Life wiki, llListen)
    if (slot.object == speakerSlot.object && slot.link == speakerSlot.link) continue;
    // OpenCollar test round 3: chat does not reach another region (an object left behind with "stays")
    if (m_objects[size_t(slot.object)].leftIn != speaker.leftIn) continue;
    float p[3];
    where(slot.object, p);
    if (range >= 0.0 && distance(here, p) > range) continue;
    slot.interp->syncTo(time);
    // the listen event gets the key of the prim that spoke (llGetKey there)
    slot.interp->receive(channel, speaker.name, primKey(from), text, speakerSlot.interp->id());
  }
  if (m_relay && channel == RlvRelay::CHANNEL) relayHears(from, time, kind, text, false);
}

void Sandbox::chatTo(int from, double time, const QString& target, int channel, const QString& text)
{
  if (m_settling)
  {
    m_heldChat.push_back(HeldChat{from, time, QString(), target, channel, text, true});
    return;
  }
  const Slot& speakerSlot = m_slots[size_t(from)];
  const Object& speaker = m_objects[size_t(speakerSlot.object)];
  const QString speakerKey = primKey(from);
  for (size_t i = 0; i < m_slots.size(); ++i)
  {
    // parked item 5 (7 Dec 2026): each prim has its own key (llGetKey, llGetLinkKey), and llRegionSayTo to a prim's
    // key reaches only the scripts of that prim: "Script in tasks other than target can neither listen for, nor
    // receive these text messages" (Second Life wiki, llRegionSayTo). The object's key is the root prim's key, so
    // it reaches the root only. A prim never hears itself.
    Slot& slot = m_slots[i];
    if (primKey(int(i)) != target) continue;
    if (slot.object == speakerSlot.object && slot.link == speakerSlot.link) continue;
    if (m_objects[size_t(slot.object)].leftIn != speaker.leftIn) continue;   // llRegionSayTo stays in its region
    slot.interp->syncTo(time);
    slot.interp->receive(channel, speaker.name, speakerKey, text, speakerSlot.interp->id());
  }
  // llRegionSayTo to the avatar reaches what she wears, the relay too; not from an object left in another region
  if (!speaker.leftIn.isEmpty()) return;
  if (m_relay && channel == RlvRelay::CHANNEL && (target == OWNER_KEY || target == RlvRelay::KEY)) relayHears(from, time, QString(), text, true);
  if (channel != 0) chatToWorn(from, time, target, channel, text);
}

void Sandbox::chatToWorn(int from, double time, const QString& avatar, int channel, const QString& text)
{
  // OpenCollar test round 2, gap 1: "If id is an avatar and channel is nonzero, the message can be heard by any
  // attachment on the avatar" (Second Life wiki, llRegionSayTo). Every prim of every object the avatar wears, HUDs
  // too, hears it; that is how RLV relays are spoken to. A prim never hears itself; channel 0 goes to the avatar only.
  const Slot& speakerSlot = m_slots[size_t(from)];
  const Object& speaker = m_objects[size_t(speakerSlot.object)];
  for (Slot& slot : m_slots)
  {
    const Object& o = m_objects[size_t(slot.object)];
    if (o.gone() || o.spec.attached <= 0) continue;
    if (ownerOf(o) != avatar) continue;
    if (slot.object == speakerSlot.object && slot.link == speakerSlot.link) continue;
    if (!speaker.leftIn.isEmpty()) return;   // the avatar is in another region
    slot.interp->syncTo(time);
    slot.interp->receive(channel, speaker.name, primKey(from), text, speakerSlot.interp->id());
  }
}

QString Sandbox::setRelay(const RlvRelay::Settings& settings)
{
  if (m_started) return "The world has started already.";
  m_relay.reset(new RlvRelay(m_rlv, OWNER_KEY, settings));
  return QString();
}

void Sandbox::relayHears(int from, double time, const QString& kind, const QString& text, bool targeted)
{
  const Slot& speakerSlot = m_slots[size_t(from)];
  const Object& speaker = m_objects[size_t(speakerSlot.object)];
  if (!speaker.leftIn.isEmpty()) return;   // left in another region: the relay the owner wears does not hear it
  if (!targeted)
  {
    // the relay is worn by the owner: it hears what is said within reach of the avatar
    const double range = kind == "whisper" ? WHISPER_RANGE : (kind == "say" ? SAY_RANGE : (kind == "shout" ? SHOUT_RANGE : -1.0));
    float here[3];
    where(speakerSlot.object, here);
    if (range >= 0.0 && distance(here, AVATAR_POSITION) > range) return;
  }
  const RlvRelay::Heard heard = m_relay->hear(speaker.spec.key, speaker.name, text);
  QJsonObject entry = heard.entry;
  if (m_tag) entry["speaker"] = speaker.spec.name;
  if (!m_log.logFull()) m_log.log(time, entry);
  relaySend(time, heard.messages);
}

void Sandbox::relaySend(double time, const QVector<RlvRelay::Message>& messages)
{
  for (const RlvRelay::Message& m : messages)
    for (Slot& slot : m_slots)
    {
      const Object& o = m_objects[size_t(slot.object)];
      if (o.gone() || o.spec.key != m.to) continue;
      slot.interp->syncTo(time);
      if (m.viewer) slot.interp->receive(m.channel, OWNER_NAME, OWNER_KEY, m.text);
      else slot.interp->receive(m.channel, RlvRelay::NAME, RlvRelay::KEY, m.text);
    }
}

void Sandbox::relayInput(const SandboxInput& input, double time)
{
  if (!m_relay)
  {
    m_log.log(time, QJsonObject{{"type", "input"}, {"input", input.type}, {"error", "No relay is worn: give lsl_run the relay option."}});
    return;
  }
  QJsonObject entry;
  QVector<RlvRelay::Message> messages;
  if (input.type == "relay_release") messages = m_relay->releaseAll(entry);
  else
  {
    // ORG core: reachable while in the world and within shout range of the avatar
    QStringList reachable;
    for (size_t i = 0; i < m_objects.size(); ++i)
    {
      float p[3];
      where(int(i), p);
      if (!m_objects[i].gone() && m_objects[i].leftIn.isEmpty() && distance(p, AVATAR_POSITION) <= SHOUT_RANGE) reachable << m_objects[i].spec.key;
    }
    messages = m_relay->ping(reachable, entry);
  }
  m_log.log(time, entry);
  relaySend(time, messages);
}

void Sandbox::dialog(int from, double time, const QString& avatar, const QString& message, const QStringList& buttons, int channel)
{
  Object& o = m_objects[size_t(m_slots[size_t(from)].object)];
  QJsonArray list;
  const bool textBox = World::isTextBox(buttons);
  if (!textBox)
    for (const QString& b : buttons) list.append(b);
  o.dialog = QJsonObject{{"t", std::round(time * 1000.0) / 1000.0}, {"object", o.spec.name}, {"to", avatar},
                         {"message", World::clip(message)}, {"buttons", list}, {"channel", channel}};
  if (textBox)
  {
    o.dialog["text_box"] = true;
    o.textBox = o.dialog;
    o.textBoxTo.insert(avatar.toLower(), o.dialog);
    m_lastTextBoxObject = m_slots[size_t(from)].object;
  }
  o.dialogTo.insert(avatar.toLower(), o.dialog);   // like o.dialog: the newest of either kind
  m_lastDialog = o.dialog;
}

int Sandbox::messageLinked(int from, double time, int link, int num, const QString& str, const QString& id)
{
  // LINK_* values of Second Life
  const int LINK_ROOT = 1, LINK_SET = -1, LINK_ALL_OTHERS = -2, LINK_ALL_CHILDREN = -3, LINK_THIS = -4;
  const Slot& sender = m_slots[size_t(from)];
  const Object& o = m_objects[size_t(sender.object)];
  const bool singlePrim = o.spec.prims == 1;
  const int senderLink = linkNumber(from);
  int reached = 0;
  for (int i = 0; i < o.slotCount; ++i)
  {
    Slot& slot = m_slots[size_t(o.firstSlot + i)];
    const int prim = slot.link;   // 1 to prims
    bool hit = false;
    switch (link)
    {
      case LINK_SET: hit = true; break;
      case LINK_THIS: hit = prim == sender.link; break;
      case LINK_ALL_OTHERS: hit = prim != sender.link; break;
      case LINK_ALL_CHILDREN: hit = !singlePrim && prim > 1; break;
      // a single prim is link 0; LINK_ROOT (1) reaches nothing there (Second Life wiki, llMessageLinked)
      default: hit = singlePrim ? link == 0 : (link == prim && link >= LINK_ROOT); break;
    }
    if (!hit) continue;
    slot.interp->syncTo(time);
    slot.interp->linkMessage(senderLink, num, str, id, sender.interp->id());
    ++reached;
  }
  return reached;
}

void Sandbox::linksetDataChanged(int from, double time, int action, const QString& name, const QString& value)
{
  // every script of the object, the writer too
  const Object& o = m_objects[size_t(m_slots[size_t(from)].object)];
  for (int i = 0; i < o.slotCount; ++i)
  {
    Slot& slot = m_slots[size_t(o.firstSlot + i)];
    slot.interp->syncTo(time);
    slot.interp->linksetDataEvent(action, name, value);
  }
}

void Sandbox::inventoryChanged(int from, double time)
{
  const Object& o = m_objects[size_t(m_slots[size_t(from)].object)];
  for (int i = 0; i < o.slotCount; ++i)
  {
    Slot& slot = m_slots[size_t(o.firstSlot + i)];
    slot.interp->syncTo(time);
    slot.interp->changedEvent(1);   // CHANGED_INVENTORY
  }
}

QString Sandbox::giveInventoryList(int, double time, const QString& to, const std::vector<InventoryItem>& items, QStringList& refused)
{
  refused.clear();
  for (Object& o : m_objects)
  {
    if (o.spec.key != to || o.gone()) continue;
    // an object: no folder is made (Second Life wiki); each item it does not have yet goes into its inventory
    int added = 0;
    for (const InventoryItem& item : items)
    {
      if (o.inventory.add(item, o.spec.key)) ++added;
      else refused << item.name;
    }
    if (added > 0)
      for (int i = 0; i < o.slotCount; ++i)
      {
        Slot& slot = m_slots[size_t(o.firstSlot + i)];
        slot.interp->syncTo(time);
        slot.interp->changedEvent(1);   // CHANGED_INVENTORY, once for the whole list
      }
    return "given";
  }
  if (to == OWNER_KEY) return "given";
  for (const Object& o : m_objects)
    if (!o.spec.ownerKey.isEmpty() && o.spec.ownerKey == to) return "given";
  return "unknown_target";
}

QString Sandbox::remoteLoadScript(int from, double time, const QString& target, const QString& name, int pin, bool running, int param)
{
  const Slot& caller = m_slots[size_t(from)];
  const Object& source = m_objects[size_t(caller.object)];
  int index = -1;
  for (size_t i = 0; i < m_objects.size(); ++i)
    if (m_objects[i].spec.key == target && !m_objects[i].gone()) index = int(i);
  if (index < 0) return "unknown_target";
  const Object& o = m_objects[size_t(index)];
  const QString sourceOwner = ownerOf(source);
  const QString targetOwner = ownerOf(o);
  // Second Life wiki: on an attachment of another owner the call fails without a word
  if (o.spec.attached > 0 && sourceOwner != targetOwner) return "other_owner_attachment";
  if (o.remotePin == 0 || o.remotePin != pin) return "wrong_pin";
  // the code: only the object's own scripts have code in the sandbox (an inventory item of type script has none)
  std::shared_ptr<const Script> code;
  for (int i = 0; i < source.slotCount; ++i)
  {
    const Slot& s = m_slots[size_t(source.firstSlot + i)];
    if (s.name == name) code = s.script;
  }
  if (!code) return "no_source";
  bool replace = false;
  for (int i = 0; i < o.slotCount; ++i)
    if (m_slots[size_t(o.firstSlot + i)].name == name) replace = true;
  for (const PendingLoad& load : m_loads)
    if (load.object == index && load.name == name) replace = true;
  if (!replace)
  {
    int waiting = 0, waitingHere = 0;
    for (const PendingLoad& load : m_loads)
    {
      ++waiting;
      if (load.object == index) ++waitingHere;
    }
    if (o.slotCount + waitingHere >= MAX_SCRIPTS_PER_OBJECT || int(m_slots.size()) + waiting >= MAX_SCRIPTS) return "too_many_scripts";
  }
  PendingLoad load;
  load.object = index;
  load.name = name;
  load.script = code;
  load.running = running;
  load.param = param;
  load.time = time;
  m_loads.push_back(load);
  return replace ? "replaced" : "loaded";
}

bool Sandbox::applyLoads()
{
  if (m_loads.empty()) return false;
  const std::vector<PendingLoad> loads = std::move(m_loads);
  m_loads.clear();
  for (const PendingLoad& load : loads)
  {
    Object& o = m_objects[size_t(load.object)];
    if (o.gone()) continue;
    int at = -1;
    for (int i = 0; i < o.slotCount; ++i)
      if (m_slots[size_t(o.firstSlot + i)].name == load.name) at = o.firstSlot + i;
    if (at >= 0)
    {
      // a script of that name is replaced: it loses its memory, events and place (Second Life wiki)
      Slot& slot = m_slots[size_t(at)];
      slot.interp->syncTo(load.time);
      slot.world->releaseAllUrls();
      slot.interp.reset();
      slot.script = load.script;
      slot.interp.reset(new Interpreter(*slot.script, *slot.world, o.limits));
      slot.interp->setRandomSeed(randomSeed(at));
      slot.world->attach(slot.interp.get());
    }
    else
    {
      // a new script in the root prim, after the object's other scripts; every later script moves one place on
      at = o.firstSlot + o.slotCount;
      for (size_t i = size_t(at); i < m_slots.size(); ++i) m_slots[i].world->setSlot(int(i) + 1);
      for (Object& other : m_objects)
        if (&other != &o && other.firstSlot >= at) ++other.firstSlot;
      for (UrlEntry& url : m_urls)
        if (url.slot >= at) ++url.slot;
      Slot slot;
      slot.object = load.object;
      slot.name = load.name;
      slot.link = 1;
      slot.script = load.script;
      m_slots.insert(m_slots.begin() + at, std::move(slot));
      ++o.slotCount;
      Slot& added = m_slots[size_t(at)];
      added.world.reset(new ObjectWorld(*this, at, m_rlv));
      added.world->forwardLog(&m_log, m_tag ? o.spec.name : QString(), o.tagScripts ? load.name : QString());
      added.interp.reset(new Interpreter(*added.script, *added.world, o.limits));
      added.interp->setRandomSeed(randomSeed(at));
      added.world->attach(added.interp.get());
      o.inventory.remove(load.name);   // an item of that name (a script without code) is replaced
      InventoryItem script;
      script.name = load.name;
      script.type = 10;
      script.perms = o.spec.perms;   // 8 Dec 2026: a loaded script has the permissions of the object it is loaded into
      o.inventory.add(script, o.spec.key);
    }
    Slot& slot = m_slots[size_t(at)];
    slot.ownStartParameter = true;
    slot.startParameter = load.param;
    slot.interp->syncTo(load.time);
    slot.interp->startLoaded(load.running);
    // the object's inventory changed: its other scripts get changed with CHANGED_INVENTORY
    for (int i = 0; i < o.slotCount; ++i)
    {
      if (o.firstSlot + i == at) continue;
      Slot& other = m_slots[size_t(o.firstSlot + i)];
      other.interp->syncTo(load.time);
      other.interp->changedEvent(1);
    }
  }
  return true;
}

void Sandbox::dropInventory(const SandboxInput& input, int target, QJsonObject& entry, double t)
{
  Object& o = m_objects[size_t(target)];
  QString name, key;
  avatar(input, name, key);
  const QString owner = ownerOf(o);
  const bool modify = key == owner;   // the owner may change the object; the sandbox gives no one else modify rights
  entry["item"] = World::clip(input.item);
  entry["item_type"] = input.itemType;
  if (!modify && !o.allowDrop)
  {
    entry["result"] = "refused";
    entry["error"] = "The object does not allow inventory drop (llAllowInventoryDrop), so only its owner can drop items into it.";
    m_log.log(t, entry);
    return;
  }
  if (!modify && input.itemType == 10)
  {
    // Second Life wiki, llAllowInventoryDrop: a script from someone without modify rights is refused
    entry["result"] = "refused";
    entry["error"] = "Not permitted to edit this!";
    m_log.log(t, entry);
    return;
  }
  InventoryItem item;
  item.name = input.item;
  item.type = input.itemType;
  item.creator = key;
  // an object from the dropping avatar's inventory (taken, given or derezzed there) goes in as it is, with the state of its
  // scripts: rezzed by the object later, it comes back with that state, as in Second Life (owner's run, 5 Dec 2026)
  if (Inventory* own = input.itemType == 6 ? avatarInventoryFor(key) : nullptr)
  {
    const InventoryItem* held = own->find(input.item);
    if (held && (held->storedObject >= 0 || held->contents))
    {
      const bool newOwner = key != owner;
      if (newOwner && !held->perms.transfer)
      {
        entry["result"] = "refused";
        entry["error"] = "The item is no-transfer: it cannot go into an object of another owner.";
        m_log.log(t, entry);
        return;
      }
      if (o.inventory.find(input.item))
      {
        entry["result"] = "name_exists";
        entry["error"] = "The object already has an item of that name (Second Life would rename the new one), or its inventory is full.";
        m_log.log(t, entry);
        return;
      }
      item = *held;
      if (newOwner)
      {
        item.perms.passToNextOwner();
        item.ownerChanged = true;
      }
      const bool keep = held->perms.copy;   // a copyable item stays in the avatar's inventory too, a no-copy item moves
      if (held->storedObject >= 0 && keep)
      {
        QString problem;
        item.storedObject = cloneObject(held->storedObject, t, true, problem);   // may move m_objects: o is read again below
        if (item.storedObject < 0)
        {
          entry["result"] = "sandbox_limit";
          entry["error"] = problem;
          m_log.log(t, entry);
          return;
        }
      }
      Object& into = m_objects[size_t(target)];
      if (!into.inventory.add(item, into.spec.key))
      {
        entry["result"] = "name_exists";
        entry["error"] = "The object's inventory is full.";
        m_log.log(t, entry);
        return;
      }
      if (!keep) own->remove(input.item);
      entry["from_inventory"] = true;
      if (item.storedObject >= 0) entry["stored"] = true;
      entry["result"] = "dropped";
      entry["change"] = newOwner ? 0x40 : 0x1;
      m_log.log(t, entry);
      for (int i = 0; i < into.slotCount; ++i)
      {
        Slot& slot = m_slots[size_t(into.firstSlot + i)];
        slot.interp->syncTo(t);
        slot.interp->changedEvent(newOwner ? 0x40 : 0x1);
      }
      return;
    }
  }
  if (!o.inventory.add(item, o.spec.key))
  {
    entry["result"] = "name_exists";
    entry["error"] = "The object already has an item of that name (Second Life would rename the new one), or its inventory is full.";
    m_log.log(t, entry);
    return;
  }
  // with modify rights changed says CHANGED_INVENTORY, without them CHANGED_ALLOWED_DROP (Second Life wiki)
  const int change = modify ? 0x1 : 0x40;
  entry["result"] = "dropped";
  entry["change"] = change;
  m_log.log(t, entry);
  for (int i = 0; i < o.slotCount; ++i)
  {
    Slot& slot = m_slots[size_t(o.firstSlot + i)];
    slot.interp->syncTo(t);
    slot.interp->changedEvent(change);
  }
}

QString Sandbox::addAvatar(const AvatarSpec& avatar)
{
  if (m_started) return "Avatars can only be added before the run starts.";
  if (int(m_avatars.size()) >= MAX_AVATARS) return QString("At most %1 avatars.").arg(MAX_AVATARS);
  if (avatar.name.isEmpty()) return "Every avatar needs a name.";
  AvatarSpec a = avatar;
  if (a.key.isEmpty()) a.key = QString("a0000000-0000-4000-8000-%1").arg(qint64(m_avatars.size()) + 1, 12, 10, QChar('0'));
  for (const AvatarSpec& other : m_avatars)
    if (other.key == a.key) return "Two avatars have the key " + a.key + ".";
  for (const Object& o : m_objects)
    if (o.spec.key == a.key) return "An avatar has the key of an object: " + a.key + ".";
  if (a.key == NULL_KEY) return "An avatar cannot have NULL_KEY.";
  if (a.key == OWNER_KEY && a.rlv) return "The owner wears the viewer already (the \"rlv\" state of the run); give \"rlv\" to other avatars.";
  if (a.rlv)
  {
    Rlv::Mode mode = m_rlv.mode();
    if (!a.rlvMode.isEmpty() && !Rlv::parseMode(a.rlvMode, mode)) return "The RLV mode of an avatar is \"rlv\" or \"rlva\".";
    Viewer viewer;
    viewer.key = a.key;
    viewer.view.reset(new SandboxAvatar(*this, a.key));
    viewer.rlv.reset(new RlvState);
    viewer.rlv->setMode(mode);
    viewer.rlv->setAvatar(viewer.view.get());   // the viewer belongs to this sandbox alone, so the view stays set
    m_viewers.push_back(std::move(viewer));
  }
  m_avatars.push_back(a);
  return QString();
}

RlvState* Sandbox::rlvFor(const QString& avatarKey) const
{
  if (avatarKey.isEmpty() || avatarKey == QLatin1String(OWNER_KEY)) return &m_rlv;
  for (const Viewer& v : m_viewers)
    if (v.key == avatarKey) return v.rlv.get();
  return nullptr;
}

void Sandbox::avatarPlace(const QString& key, float out[3]) const
{
  for (int k = 0; k < 3; ++k) out[k] = AVATAR_POSITION[k];
  for (const AvatarSpec& a : m_avatars)
    if (a.key == key)
      for (int k = 0; k < 3; ++k) out[k] = a.position[k];
}

RlvState* Sandbox::wearerRlv(const Object& o) const
{
  return o.spec.attached > 0 ? rlvFor(o.spec.ownerKey) : nullptr;
}

QJsonArray Sandbox::avatarRlvJson() const
{
  QJsonArray list;
  for (const Viewer& v : m_viewers)
  {
    QString name;
    for (const AvatarSpec& a : m_avatars)
      if (a.key == v.key) name = a.name;
    int lines = 0, refused = 0;
    for (const Slot& slot : m_slots)
      if (slot.world->rlvTarget() == v.rlv.get())
      {
        lines += slot.world->rlvLines();
        refused += slot.world->refusedLines();
      }
    list.append(QJsonObject{{"name", name}, {"key", v.key}, {"mode", Rlv::modeName(v.rlv->mode())}, {"lines", lines}, {"refused", refused},
                            {"state", RlvWorld::stateJson(*v.rlv)}});
  }
  return list;
}

bool Sandbox::avatarVelocity(const QString& key, float out[3]) const
{
  for (int k = 0; k < 3; ++k) out[k] = 0.0f;
  for (const AvatarSpec& a : m_avatars)
    if (a.key == key)
    {
      for (int k = 0; k < 3; ++k) out[k] = a.velocity[k];
      return true;
    }
  return false;
}

bool AvatarSpec::onlineAt(double t) const
{
  // the newest change at or before t decides; before any change, "online"
  double newest = -1.0;
  bool state = online;
  if (login >= 0.0 && login <= t && login > newest) { newest = login; state = true; }
  if (logout >= 0.0 && logout <= t && logout > newest) { newest = logout; state = false; }
  return state;
}

double Sandbox::timeFor(int slot) const
{
  if (slot >= 0 && slot < int(m_slots.size()) && m_slots[size_t(slot)].interp) return qMax(m_now, m_slots[size_t(slot)].interp->now());
  return m_now;
}

bool Sandbox::avatarOnlineAt(const QString& key, double t) const
{
  for (const AvatarSpec& a : m_avatars)
    if (a.key == key) return a.onlineAt(t);
  if (key == OWNER_KEY && ownerAwayAt(t)) return false;   // relog: logged out
  return true;
}

QString Sandbox::setAnswers(AnswerKind kind, const AnswerPlans& plans)
{
  if (m_started) return "The world has started already.";
  if (int(plans.list.size()) > AnswerPlan::MAX_PLANS) return QString("At most %1 answers of one kind.").arg(AnswerPlan::MAX_PLANS);
  m_answers[int(kind)] = plans;
  return QString();
}

QString Sandbox::setHttpReplies(const std::vector<HttpReply>& replies)
{
  if (m_started) return "The world has started already.";
  if (int(replies.size()) > MAX_HTTP_REPLIES) return QString("At most %1 canned HTTP replies.").arg(MAX_HTTP_REPLIES);
  m_http = replies;
  return QString();
}

QString Sandbox::setTransfers(const std::vector<TransferPlan>& plans)
{
  if (m_started) return "The world has started already.";
  if (int(plans.size()) > TransferPlan::MAX_PLANS) return QString("At most %1 transfer answers.").arg(TransferPlan::MAX_PLANS);
  m_transfers = plans;
  m_transferNext = 0;
  return QString();
}

QString Sandbox::setRegion(const RegionSettings& region)
{
  if (m_started) return "The world has started already.";
  if (!(region.dayLength > 0.0) || !std::isfinite(region.dayLength)) return "The length of a day must be more than 0 seconds.";
  m_region = region;
  return QString();
}

QString Sandbox::setExperience(const ExperienceState& experience)
{
  if (m_started) return "The world has started already.";
  m_experience = experience;
  return QString();
}

QString Sandbox::setEstate(const EstateState& estate)
{
  if (m_started) return "The world has started already.";
  m_estate = estate;
  return QString();
}

void Sandbox::deliverExperience(const SandboxInput& input)
{
  QString name, key;
  avatar(input, name, key);
  QJsonObject entry{{"type", "input"}, {"input", "experience"}, {"kind", input.kind}};
  const double t = m_slots.size() == 1 ? qMax(m_now, m_slots[0].interp->now()) : m_now;
  if (!m_experience.present)
  {
    entry["error"] = "No experience is set up; give \"experience\" to lsl_run.";
    m_log.log(t, entry);
    return;
  }
  if (input.kind == "set" || input.kind == "delete")
  {
    // a change of the store from outside, as another script of the experience (in another region) would make it
    entry["key"] = World::clip(input.storeKey);
    int error;
    QString old;
    if (input.kind == "set") error = m_experience.update(input.storeKey, input.storeValue, false, QString());
    else error = m_experience.remove(input.storeKey, old);
    if (error != ExperienceState::None) entry["error"] = ExperienceState::errorMessage(error);
    m_log.log(t, entry);
    return;
  }
  // allow or deny: what the avatar answers is kept (the wiki: the decision lasts), and every script that asked gets its event
  const bool allow = input.kind == "allow";
  entry["id"] = key;
  m_log.log(t, entry);
  m_experience.members.removeAll(key);
  m_experience.blocked.removeAll(key);
  (allow ? m_experience.members : m_experience.blocked).append(key);
  for (Slot& slot : m_slots)
  {
    slot.interp->syncTo(m_now);
    slot.interp->experienceAnswer(key, allow ? ExperienceState::None : ExperienceState::NotPermitted);
  }
}

void Sandbox::httpResponse(int from, double time, const QString& id, int status, int truncatedAt, const QString& body, double at)
{
  // every script in the prim that made the request gets the event (Second Life wiki, http_response)
  const Slot& sender = m_slots[size_t(from)];
  const Object& o = m_objects[size_t(sender.object)];
  for (int i = 0; i < o.slotCount; ++i)
  {
    Slot& slot = m_slots[size_t(o.firstSlot + i)];
    if (slot.link != sender.link) continue;
    slot.interp->syncTo(time);
    slot.interp->httpResponseEvent(id, status, truncatedAt, body, at);
  }
}

std::vector<Detected> Sandbox::sense(int from, const QString& name, const QString& id, int type, double range, double arc)
{
  std::vector<Detected> out;
  Object& self = m_objects[size_t(m_slots[size_t(from)].object)];
  const double reach = qMin(range, MAX_SENSOR_RANGE);
  if (!(reach > 0.0) || !std::isfinite(reach)) return out;
  const double cone = std::isfinite(arc) ? qMin(arc, 3.14159265358979) : 0.0;
  float origin[3];
  where(m_slots[size_t(from)].object, origin);
  // the direction the sensing object faces: its x axis turned by the root prim's rotation
  const PrimState& root = self.prims.prim(1, self.spec.prims);
  const double qx = root.rotation[0], qy = root.rotation[1], qz = root.rotation[2], qs = root.rotation[3];
  const double qn = std::sqrt(qx * qx + qy * qy + qz * qz + qs * qs);
  double fwd[3] = {1.0, 0.0, 0.0};
  if (qn > 1.0e-7)
  {
    const double x = qx / qn, y = qy / qn, z = qz / qn, s = qs / qn;
    fwd[0] = 1.0 - 2.0 * (y * y + z * z);
    fwd[1] = 2.0 * (x * y + s * z);
    fwd[2] = 2.0 * (x * z - s * y);
  }
  std::vector<std::pair<double, Detected>> hits;
  auto consider = [&](const Detected& d)
  {
    if (!(type & d.type)) return;
    if (!name.isEmpty() && d.name != name) return;
    if (!id.isEmpty() && id != NULL_KEY && d.key != id) return;
    const double dx = double(d.position[0]) - origin[0], dy = double(d.position[1]) - origin[1], dz = double(d.position[2]) - origin[2];
    const double dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (dist > reach) return;
    if (cone < 3.14159265358979 && dist > 0.0)
    {
      double c = (dx * fwd[0] + dy * fwd[1] + dz * fwd[2]) / dist;
      c = qBound(-1.0, c, 1.0);
      if (std::acos(c) > cone) return;
    }
    hits.push_back({dist, d});
  };
  bool ownerListed = false;
  const double now = timeFor(from);
  for (const AvatarSpec& a : m_avatars)
  {
    if (a.key == OWNER_KEY) ownerListed = true;
    if (!a.onlineAt(now)) continue;   // Anafin HUD test, gap 4: an offline avatar is not in the region
    Detected d;
    d.key = d.owner = a.key;
    d.name = a.name;
    d.type = lc::AGENT;
    d.group = a.inGroup ? 1 : 0;
    for (int i = 0; i < 3; ++i) { d.position[i] = a.position[i]; d.velocity[i] = a.velocity[i]; }
    for (int i = 0; i < 4; ++i) d.rotation[i] = a.rotation[i];
    consider(d);
  }
  if (!ownerListed)
  {
    Detected d;
    d.key = d.owner = OWNER_KEY;
    d.name = OWNER_NAME;
    for (int i = 0; i < 3; ++i) d.position[i] = AVATAR_POSITION[i];
    consider(d);
  }
  for (size_t i = 0; i < m_objects.size(); ++i)
  {
    Object& o = m_objects[i];
    if (&o == &self || o.gone()) continue;
    Detected d;
    d.key = o.spec.key;
    d.name = o.name;
    d.owner = ownerOf(o);
    d.type = lc::SCRIPTED;
    // A10 of the 8 Dec code review: DAMAGEABLE (0x20) is an object with a script that has on_damage or final_damage (the
    // lsl-definitions). Avatars are not marked: the sandbox region has damage off in its flags (llGetRegionFlags).
    for (int k = 0; k < o.slotCount; ++k)
    {
      const Interpreter& in = *m_slots[size_t(o.firstSlot + k)].interp;
      if (!in.stopped() && (in.handles("on_damage") || in.handles("final_damage"))) d.type |= lc::DAMAGEABLE;
    }
    float p[3];
    where(int(i), p);
    for (int k = 0; k < 3; ++k) d.position[k] = p[k];
    const PrimState& r = o.prims.prim(1, o.spec.prims);
    for (int k = 0; k < 4; ++k) d.rotation[k] = r.rotation[k];
    consider(d);
  }
  std::stable_sort(hits.begin(), hits.end(), [](const std::pair<double, Detected>& a, const std::pair<double, Detected>& b) { return a.first < b.first; });
  for (size_t i = 0; i < hits.size() && int(i) < MAX_DETECTED; ++i) out.push_back(hits[i].second);
  return out;
}

bool Sandbox::unSit(int from, double time, const QString& key)
{
  Object& o = m_objects[size_t(m_slots[size_t(from)].object)];
  for (size_t i = 0; i < o.sitters.size(); ++i)
  {
    if (o.sitters[i].key != key) continue;
    o.sitters.erase(o.sitters.begin() + std::ptrdiff_t(i));
    if (!m_log.logFull())
      m_slots[size_t(from)].world->log(time, QJsonObject{{"type", "unsit"}, {"avatar", key}, {"by", "llUnSit"}});
    for (int k = 0; k < o.slotCount; ++k)
    {
      Slot& slot = m_slots[size_t(o.firstSlot + k)];
      slot.interp->syncTo(time);
      slot.interp->changedEvent(lc::CHANGED_LINK);
    }
    return true;
  }
  return false;
}

bool Sandbox::isSitting(const QString& key) const
{
  for (const Object& o : m_objects)
    for (const Sitter& sitter : o.sitters)
      if (sitter.key == key) return true;
  return false;
}

bool Sandbox::hasAttachments() const
{
  for (const Object& o : m_objects)
    if (o.spec.attached > 0) return true;
  return false;
}

// WP-08 task 34: the objects the avatar wears, in the order they were attached (the wiki, llGetAttachedListFiltered): worn from
// the start first, in the order of the request, then each attach input in turn
std::vector<const Sandbox::Object*> Sandbox::wornBy(const QString& avatar) const
{
  std::vector<const Object*> out;
  for (const Object& o : m_objects)
    if (!o.gone() && o.spec.attached > 0 && ownerOf(o).compare(avatar, Qt::CaseInsensitive) == 0) out.push_back(&o);
  std::stable_sort(out.begin(), out.end(), [](const Object* a, const Object* b) { return a->attachOrder < b->attachOrder; });
  return out;
}

QStringList Sandbox::attachedKeys(const QString& avatar) const
{
  QStringList out;
  for (const Object* o : wornBy(avatar))
    if (o->spec.attached < 31 || o->spec.attached > 38) out << o->spec.key;   // HUDs are never listed
  return out;
}

std::vector<std::pair<QString, int>> Sandbox::attachmentsOf(const QString& avatar) const
{
  std::vector<std::pair<QString, int>> out;
  for (const Object* o : wornBy(avatar)) out.emplace_back(o->spec.key, o->spec.attached);
  return out;
}

QString Sandbox::nameOf(const QString& key, int from) const
{
  // an offline avatar of the avatars list is not in the region: llKey2Name answers "" (Anafin HUD test, gap 4)
  // relog (18 Dec 2026): a logged-out owner too, and every avatar for a moment after the owner's login (names not known
  // yet, the owner's third chat log: "focusing on " with no name)
  const double t = timeFor(from);
  const bool loading = namesLoadingAt(t);
  for (const AvatarSpec& a : m_avatars)
    if (a.key == key) return a.onlineAt(t) && !loading ? a.name : QString();
  if (key == OWNER_KEY) return ownerAwayAt(t) || loading ? QString() : QString(OWNER_NAME);
  for (const Object& o : m_objects)
    for (const Sitter& sitter : o.sitters)
      if (sitter.key == key) return loading ? QString() : sitter.name;
  for (const Object& o : m_objects)
  {
    if (hasPrimKey(o, key)) return o.gone() ? QString() : o.name;
    if (!o.spec.ownerKey.isEmpty() && o.spec.ownerKey == key && !o.spec.ownerName.isEmpty()) return o.spec.ownerName;
  }
  return QString();
}

QString Sandbox::ownerOf(const QString& key) const
{
  for (const Object& o : m_objects)
    if (!o.gone() && hasPrimKey(o, key)) return ownerOf(o);
  return QString();
}

} // namespace lsl
