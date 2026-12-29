/*
 * PinglyMotion Script Lab - LSL interpreter: several objects in one world (step 5)
 *
 * Chat ranges and the rule that an object does not hear itself follow the
 * Second Life wiki (llWhisper, llSay, llShout, llRegionSay, llRegionSayTo);
 * written from that description, no code copied.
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

const char* const Sandbox::OWNER_KEY = "a2e76fcd-9360-4f6d-a924-000000000001";
const char* const Sandbox::OWNER_NAME = "Owner";
const char* const Sandbox::NULL_KEY = "00000000-0000-0000-0000-000000000000";
const char* const Sandbox::REMOTE_IP = "192.0.2.10";
const char* const Sandbox::DEFAULT_EMAIL_SENDER = "sender@sandbox";
const char* const Sandbox::GUARD_NOTE = "; the sandbox's own guard for its memory, not a Second Life limit.";

// ---------------------------------------------------------------- set up

namespace
{
  // gives the RLV state the sandbox's avatar while scripts run, and puts back what was there before
  class AvatarScope
  {
    public:
      AvatarScope(RlvState& rlv, const RlvState::Avatar* avatar) : m_rlv(rlv), m_before(rlv.setAvatar(avatar)) {}
      ~AvatarScope() { m_rlv.setAvatar(m_before); }
      AvatarScope(const AvatarScope&) = delete;
      AvatarScope& operator=(const AvatarScope&) = delete;

    private:
      RlvState& m_rlv;
      const RlvState::Avatar* m_before;
  };
}

Sandbox::Sandbox(RlvState& rlv, bool tagEntries) : m_rlv(rlv), m_avatarView(new SandboxAvatar(*this)), m_tag(tagEntries) {}

Sandbox::~Sandbox()
{
  // the interpreters refer to the worlds and scripts: remove them first
  for (Slot& slot : m_slots) slot.interp.reset();
}

QString Sandbox::addObject(const ObjectSpec& spec, std::shared_ptr<const Script> script, const Limits& limits)
{
  if (!script) return "The object has no script.";
  ScriptEntry entry;
  entry.script = std::move(script);
  return add(spec, std::vector<ScriptEntry>{entry}, limits, false);
}

QString Sandbox::addObject(const ObjectSpec& spec, const std::vector<ScriptEntry>& scripts, const Limits& limits)
{
  return add(spec, scripts, limits, true);
}

QString Sandbox::add(const ObjectSpec& spec, const std::vector<ScriptEntry>& scripts, const Limits& limits, bool tagScripts)
{
  if (m_started) return "Objects can only be added before the run starts.";
  if (int(m_objects.size()) >= MAX_OBJECTS) return QString("At most %1 objects%2").arg(MAX_OBJECTS).arg(GUARD_NOTE);
  if (spec.attached < 0 || spec.attached > MAX_ATTACH_POINT) return QString("The attachment point must be 0 to %1.").arg(MAX_ATTACH_POINT);
  if (spec.prims < 1 || spec.prims > MAX_PRIMS) return QString("An object has 1 to %1 prims.").arg(MAX_PRIMS);
  if (scripts.empty()) return "The object has no script.";
  if (int(scripts.size()) > MAX_SCRIPTS_PER_OBJECT) return QString("At most %1 scripts in one object%2").arg(MAX_SCRIPTS_PER_OBJECT).arg(GUARD_NOTE);
  if (int(m_slots.size() + scripts.size()) > MAX_SCRIPTS) return QString("At most %1 scripts in all objects together%2").arg(MAX_SCRIPTS).arg(GUARD_NOTE);
  for (size_t i = 0; i < scripts.size(); ++i)
  {
    if (!scripts[i].script) return "The object has a script without code.";
    if (scripts[i].name.isEmpty()) return "Every script needs a name.";
    if (scripts[i].link < 1 || scripts[i].link > spec.prims)
      return QString("The script \"%1\" is in link %2, but the object has %3 prim(s) (links 1 to %3).").arg(scripts[i].name).arg(scripts[i].link).arg(spec.prims);
    for (size_t j = 0; j < i; ++j)
      if (scripts[j].name == scripts[i].name) return "Two scripts are named \"" + scripts[i].name + "\"; each script of an object needs its own name.";
  }
  ObjectSpec s = spec;
  if (s.key.isEmpty())
    s.key = QString("c0ffee00-0000-4000-8000-%1").arg(qint64(m_objects.size()) + 2, 12, 10, QChar('0'));
  for (const Object& o : m_objects)
  {
    if (o.spec.name == s.name) return "Two objects are named \"" + s.name + "\"; each needs its own name.";
    if (o.spec.key == s.key) return "Two objects have the key " + s.key + "; each needs its own key.";
  }
  for (const InventoryItem& item : s.inventory)
    for (const ScriptEntry& entry : scripts)
      if (item.name == entry.name) return "The inventory item \"" + item.name + "\" has the name of a script of the object; the scripts are in the inventory already.";
  if (s.key == OWNER_KEY || s.key == NULL_KEY) return "An object cannot have the owner's key or NULL_KEY.";
  for (const ObjectSpec::Mesh& mesh : s.meshes)
    if (mesh.link < 1 || mesh.link > s.prims || mesh.faces < 1 || mesh.faces > PrimState::MAX_FACES)
      return QString("A mesh prim is in link 1 to %1 and has 1 to %2 faces.").arg(s.prims).arg(PrimState::MAX_FACES);
  createObject(s, scripts, limits, tagScripts);
  return QString();
}

int Sandbox::createObject(const ObjectSpec& s, const std::vector<ScriptEntry>& scripts, const Limits& limits, bool tagScripts)
{
  // an object rezzed while the world runs always names itself in the log (a single-script run logs untagged until then)
  const bool tagObject = m_tag || m_started;
  Object o;
  o.spec = s;
  o.name = s.called.isEmpty() ? s.name : s.called;
  o.description = s.description.left(127);
  o.tagScripts = tagScripts;
  o.limits = limits;
  for (const InventoryItem& item : s.inventory) o.inventory.add(item, s.key);
  for (const ScriptEntry& entry : scripts)
  {
    InventoryItem script;
    script.name = entry.name;
    script.type = 10;
    script.perms = entry.hasPerms ? entry.perms : s.perms;   // 8 Dec 2026: the object's permissions unless the script has its own
    o.inventory.add(script, s.key);   // a script with the name of a listed item is not added twice
  }
  for (const ObjectSpec::Mesh& mesh : s.meshes)
  {
    PrimState& p = o.prims.prim(mesh.link, s.prims);
    p.mesh = true;
    p.faceCount = mesh.faces;
  }
  for (const QPair<QString, QString>& pair : s.linksetData) o.data.write(pair.first, pair.second);
  o.ownPrims = s.prims;
  o.firstSlot = int(m_slots.size());
  o.slotCount = int(scripts.size());
  m_objects.push_back(std::move(o));
  const int objectIndex = int(m_objects.size()) - 1;
  for (const ScriptEntry& entry : scripts)
  {
    Slot slot;
    slot.object = objectIndex;
    slot.name = entry.name;
    slot.link = entry.link;
    slot.script = entry.script;
    slot.startRunning = entry.running;
    m_slots.push_back(std::move(slot));
    Slot& added = m_slots.back();
    const int index = int(m_slots.size()) - 1;
    added.world.reset(new ObjectWorld(*this, index, m_rlv));
    added.world->forwardLog(&m_log, tagObject ? s.name : QString(), tagScripts ? entry.name : QString());
    added.interp.reset(new Interpreter(*added.script, *added.world, limits));
    added.interp->setRandomSeed(randomSeed(index));
    added.world->attach(added.interp.get());
  }
  return objectIndex;
}

// F5 of the Script Lab test report: every script gets its own llFrand sequence, so two scripts of one object
// that pick a random channel get different channels, as in Second Life. The first script keeps the seed every
// script had before (12345), so a run with one script gives the same numbers as before; the same world always
// gives the same numbers. Not yet compared with Second Life's numbers, which are not repeatable.
quint32 Sandbox::randomSeed(int slot)
{
  return 12345u + quint32(slot) * 2654435761u;
}

int Sandbox::indexOf(const QString& name) const
{
  for (size_t i = 0; i < m_objects.size(); ++i)
    if (m_objects[i].spec.name == name) return int(i);
  return -1;
}

Interpreter& Sandbox::interpreter(int index) { return *m_slots[size_t(m_objects[size_t(index)].firstSlot)].interp; }
const Interpreter& Sandbox::interpreter(int index) const { return *m_slots[size_t(m_objects[size_t(index)].firstSlot)].interp; }

bool Sandbox::allStopped() const
{
  for (const Slot& slot : m_slots)
    if (!slot.interp->stopped()) return false;
  return true;
}

int Sandbox::rlvLines() const
{
  int n = 0;
  for (const Slot& slot : m_slots) n += slot.world->rlvLines();
  return n;
}

int Sandbox::refusedLines() const
{
  int n = 0;
  for (const Slot& slot : m_slots) n += slot.world->refusedLines();
  return n;
}

void Sandbox::pathUpdateToRoot(int object, int type)
{
  // only the scripts of the root prim hear path_update, whichever prim drives the character (rezless measured on the beta grid)
  const Object& o = m_objects[size_t(object)];
  for (int i = 0; i < o.slotCount; ++i)
  {
    const int slot = o.firstSlot + i;
    if (linkNumber(slot) <= 1) m_slots[size_t(slot)].interp->pathUpdateEvent(type);
  }
}

int Sandbox::linkNumber(int slot) const
{
  const Slot& s = m_slots[size_t(slot)];
  const Object& o = m_objects[size_t(s.object)];
  if (o.spec.prims == 1) return 0;
  if (o.linkedTo >= 0) return linkOffset(s.object) + s.link - 1;
  // a root: its own prims after the first come after the prims of the objects linked to it
  int children = 0;
  for (int c : o.linkChildren) children += m_objects[size_t(c)].ownPrims;
  return s.link <= 1 ? s.link : s.link + children;
}

QString Sandbox::primKey(int slot) const
{
  const Slot& s = m_slots[size_t(slot)];
  const Object& o = m_objects[size_t(s.object)];
  return s.link <= 1 ? o.spec.key : Inventory::derivedKey(o.spec.key, "link/" + QString::number(s.link));
}

bool Sandbox::hasPrimKey(const Object& o, const QString& key) const
{
  if (o.spec.key == key) return true;
  for (int link = 2; link <= o.ownPrims; ++link)
    if (Inventory::derivedKey(o.spec.key, "link/" + QString::number(link)) == key) return true;
  return false;
}

int Sandbox::linkOffset(int object) const
{
  const Object& o = m_objects[size_t(object)];
  if (o.linkedTo < 0) return 1;
  int number = 2;
  for (int c : m_objects[size_t(o.linkedTo)].linkChildren)
  {
    if (c == object) break;
    number += m_objects[size_t(c)].ownPrims;
  }
  return number;
}

// ---------------------------------------------------------------- llCreateLink and llBreakAllLinks (third gap list run, step 9)

bool Sandbox::createLink(int from, double time, const QString& targetKey, bool parent)
{
  static const qint32 DEBUG = 0x7FFFFFFF;
  World& w = *m_slots[size_t(from)].world;
  const int callerObject = m_slots[size_t(from)].object;
  Object& caller = m_objects[size_t(callerObject)];
  auto entry = [&](bool linked, const QString& note, const QString& shout) {
    if (w.logFull()) return;
    if (!shout.isEmpty()) w.log(time, QJsonObject{{"type", "debug"}, {"channel", DEBUG}, {"text", shout}});
    QJsonObject e{{"type", "link"}, {"op", "create"}, {"target", targetKey}, {"parent", parent}, {"linked", linked}};
    if (!note.isEmpty()) e["note"] = note;
    w.log(time, e);
  };
  if (caller.spec.attached > 0)
  {
    entry(false, "Worn: llCreateLink from a script in an attachment fails silently.", QString());
    return false;
  }
  int target = -1;
  for (size_t i = 0; i < m_objects.size(); ++i)
    if (m_objects[i].spec.key == targetKey && !m_objects[i].gone()) target = int(i);
  if (target < 0)
  {
    entry(false, "The target is not a prim of the sandbox's region.", "llCreateLink: the target must be a prim in this region.");
    return false;
  }
  const Object& t = m_objects[size_t(target)];
  if (t.spec.attached > 0)
  {
    entry(false, "The target is attached to an avatar.", "llCreateLink: the target must not be attached to an avatar.");
    return false;
  }
  const QString callerOwner = ownerOf(caller);
  const QString targetOwner = ownerOf(t);
  if (callerOwner != targetOwner)
  {
    entry(false, "The two objects have different owners.", "llCreateLink: both objects must have the same owner.");
    return false;
  }
  if (rootObject(target) == rootObject(callerObject))
  {
    entry(false, "The target is in the same linkset already.", QString());
    return false;
  }
  // the sandbox joins whole objects: the new root may have objects linked to it already, the other one must not
  const int root = parent ? callerObject : target;
  const int other = parent ? target : callerObject;
  if (m_objects[size_t(root)].linkedTo >= 0 || m_objects[size_t(other)].linkedTo >= 0 || !m_objects[size_t(other)].linkChildren.empty())
  {
    entry(false, "The sandbox links an object that is not linked yet to the root of a linkset (or to an object that is not linked): "
                 "joining two linksets, or a child to another root, is not modelled.", QString());
    return false;
  }
  Object& r = m_objects[size_t(root)];
  Object& x = m_objects[size_t(other)];
  int total = r.ownPrims;
  for (int c : r.linkChildren) total += m_objects[size_t(c)].ownPrims;
  const int before = total;
  total += x.ownPrims;
  if (total > MAX_PRIMS)
  {
    entry(false, QString("A linkset has at most %1 prims.").arg(MAX_PRIMS), QString());
    return false;
  }
  // Second Life: the prim centres must fit in a sphere of 54 m (64 m since 27 June 2023, the wiki's banner); the sandbox
  // takes the largest distance between two objects of the set, which is a little less strict
  std::vector<int> members{root};
  for (int c : r.linkChildren) members.push_back(c);
  float pa[3], pb[3];
  where(other, pa);
  for (int m : members)
  {
    where(m, pb);
    if (distance(pa, pb) >= MAX_LINK_DISTANCE)
    {
      entry(false, QString("The objects are too far apart: the prims of a linkset must fit in %1 m.").arg(MAX_LINK_DISTANCE), QString());
      return false;
    }
  }
  r.prims.insertPrims(1, x.prims.copyPrims(0, x.ownPrims, x.ownPrims), before);
  r.linkChildren.insert(r.linkChildren.begin(), other);
  x.linkedTo = root;
  r.spec.prims = total;
  for (int c : r.linkChildren) m_objects[size_t(c)].spec.prims = total;
  if (!w.logFull())
  {
    QJsonObject e{{"type", "link"}, {"op", "create"}, {"target", targetKey}, {"parent", parent}, {"linked", true},
                  {"root", r.spec.key}, {"prims", total}};
    w.log(time, e);
  }
  members.push_back(other);
  for (int m : members)
  {
    const Object& o = m_objects[size_t(m)];
    for (int i = 0; i < o.slotCount; ++i)
    {
      Slot& slot = m_slots[size_t(o.firstSlot + i)];
      slot.interp->syncTo(time);
      slot.interp->changedEvent(lc::CHANGED_LINK);
    }
  }
  return true;
}

int Sandbox::breakAllLinks(int from, double time)
{
  World& w = *m_slots[size_t(from)].world;
  const int root = rootObject(m_slots[size_t(from)].object);
  Object& r = m_objects[size_t(root)];
  if (r.linkChildren.empty())
  {
    if (!w.logFull())
      w.log(time, QJsonObject{{"type", "link"}, {"op", "break_all"}, {"released", 0},
                              {"note", "Nothing was linked with llCreateLink; the prims an object has from the start stay together in the sandbox."}});
    return 0;
  }
  int total = r.spec.prims;
  // the blocks of the children sit after the root prim, the newest first: take them out from the back
  std::vector<int> start;
  int at = 1;
  for (int c : r.linkChildren)
  {
    start.push_back(at);
    at += m_objects[size_t(c)].ownPrims;
  }
  QJsonArray names;
  std::vector<int> members{root};
  for (size_t j = r.linkChildren.size(); j-- > 0;)
  {
    Object& c = m_objects[size_t(r.linkChildren[j])];
    std::vector<PrimState> block = r.prims.removePrims(start[j], c.ownPrims, total);
    total -= c.ownPrims;
    c.prims.removePrims(0, c.ownPrims, c.ownPrims);
    c.prims.insertPrims(0, block, 0);
    c.linkedTo = -1;
    c.spec.prims = c.ownPrims;
    members.push_back(r.linkChildren[j]);
    names.prepend(c.spec.key);
  }
  const int released = int(r.linkChildren.size());
  r.linkChildren.clear();
  r.spec.prims = r.ownPrims;
  if (!w.logFull())
    w.log(time, QJsonObject{{"type", "link"}, {"op", "break_all"}, {"released", released}, {"root", r.spec.key}, {"objects", names}});
  for (int m : members)
  {
    const Object& o = m_objects[size_t(m)];
    for (int i = 0; i < o.slotCount; ++i)
    {
      Slot& slot = m_slots[size_t(o.firstSlot + i)];
      slot.interp->syncTo(time);
      slot.interp->changedEvent(lc::CHANGED_LINK);
    }
  }
  return released;
}

// llBreakLink: the sandbox joins and separates whole objects, so the link number of any prim of an object that llCreateLink
// joined separates that whole object; a prim an object had from the start (the root's own prims) cannot be taken out
bool Sandbox::breakLink(int from, double time, int link)
{
  World& w = *m_slots[size_t(from)].world;
  const int root = rootObject(m_slots[size_t(from)].object);
  Object& r = m_objects[size_t(root)];
  auto note = [&](const QString& text) {
    if (!w.logFull()) w.log(time, QJsonObject{{"type", "link"}, {"op", "break"}, {"link", link}, {"released", false}, {"note", text}});
    return false;
  };
  if (r.linkChildren.empty()) return note("Nothing was linked with llCreateLink; the prims an object has from the start stay together in the sandbox.");
  int at = 1;
  size_t found = r.linkChildren.size();
  int start = 0;
  for (size_t j = 0; j < r.linkChildren.size(); ++j)
  {
    const int n = m_objects[size_t(r.linkChildren[j])].ownPrims;
    if (link >= at + 1 && link <= at + n) { found = j; start = at; break; }
    at += n;
  }
  if (found == r.linkChildren.size()) return note("That link number is not a prim of an object that llCreateLink joined.");
  const int childIndex = r.linkChildren[found];
  Object& c = m_objects[size_t(childIndex)];
  const int total = r.spec.prims;
  std::vector<PrimState> block = r.prims.removePrims(start, c.ownPrims, total);
  c.prims.removePrims(0, c.ownPrims, c.ownPrims);
  c.prims.insertPrims(0, block, 0);
  c.linkedTo = -1;
  c.spec.prims = c.ownPrims;
  r.linkChildren.erase(r.linkChildren.begin() + long(found));
  r.spec.prims = total - c.ownPrims;
  for (int other : r.linkChildren) m_objects[size_t(other)].spec.prims = r.spec.prims;
  if (!w.logFull())
    w.log(time, QJsonObject{{"type", "link"}, {"op", "break"}, {"link", link}, {"released", true}, {"root", r.spec.key},
                            {"separated", c.spec.key}, {"prims", r.spec.prims}});
  std::vector<int> members{root, childIndex};
  for (int other : r.linkChildren) members.push_back(other);
  for (int m : members)
  {
    const Object& o = m_objects[size_t(m)];
    for (int i = 0; i < o.slotCount; ++i)
    {
      Slot& slot = m_slots[size_t(o.firstSlot + i)];
      slot.interp->syncTo(time);
      slot.interp->changedEvent(lc::CHANGED_LINK);
    }
  }
  return true;
}

// ---------------------------------------------------------------- running

void Sandbox::start()
{
  if (m_started) return;
  m_started = true;
  const AvatarScope scope(m_rlv, m_avatarView.get());
  // every script enters its default state first; then the events run, in run order (list order unless setRunOrder changed it)
  const std::vector<int> order = orderedSlots();
  for (int i : order)
  {
    Slot& slot = m_slots[size_t(i)];
    if (slot.startRunning && slot.startDelay > 0.0)
    {
      // start_delay: loaded but not running; its state_entry waits until the script_start input comes
      slot.interp->startLoaded(false);
      SandboxInput later;
      later.type = "script_start";
      later.at = slot.startDelay;
      later.slot = i;
      schedule(later);
    }
    else if (slot.startRunning) slot.interp->start(false);
    else slot.interp->startLoaded(false);   // sits in the object without running, as after llSetScriptState(name, FALSE)
  }
  if (m_settleStartup)
  {
    // F7: every state_entry runs first with the chat held, then the chat said in them is delivered in the order said
    m_settling = true;
    runQueues();
    m_settling = false;
    std::vector<HeldChat> held;
    held.swap(m_heldChat);
    for (const HeldChat& c : held)
    {
      if (c.to) chatTo(c.from, c.time, c.target, c.channel, c.text);
      else chat(c.from, c.time, c.kind, c.channel, c.text);
    }
    if (!held.empty())
      m_log.log(0.0, QJsonObject{{"type", "startup"}, {"held_chat", int(held.size())},
                                 {"note", "startup settle: the chat said in state_entry was delivered after every script's state_entry."}});
  }
  // an object worn at the start gets attach after its state_entry, as when it is attached in Second Life
  for (int i : order)
  {
    Slot& slot = m_slots[size_t(i)];
    if (m_objects[size_t(slot.object)].spec.attached > 0) slot.interp->attachEvent(slot.world->ownerKey());
  }
  // Anafin HUD test, gap 4: an avatar that logs in or out writes an avatar entry at that time (no event: Second Life
  // tells scripts nothing when an avatar logs in or out)
  for (const AvatarSpec& a : m_avatars)
    for (int change = 0; change < 2; ++change)
    {
      const double at = change == 0 ? a.login : a.logout;
      if (at < 0.0) continue;
      SandboxInput in;
      in.type = "presence";
      in.at = at;
      in.id = a.key;
      in.name = a.name;
      in.kind = change == 0 ? "login" : "logout";
      schedule(in);
    }
  runQueues();
}

void Sandbox::setRunOrder(RunOrder mode, quint32 seed)
{
  if (m_started) return;
  m_orderMode = mode;
  m_orderSeed = mode == RunOrder::Shuffle ? seed : 0;
  m_order.clear();
}

std::vector<int> Sandbox::orderedSlots()
{
  const size_t n = m_slots.size();
  if (m_order.size() == n && m_orderFor == n) return m_order;
  m_order.resize(n);
  for (size_t i = 0; i < n; ++i) m_order[i] = int(i);
  if (m_orderMode == RunOrder::Reverse)
    std::reverse(m_order.begin(), m_order.end());
  else if (m_orderMode == RunOrder::Shuffle && n > 1)
  {
    // our own generator (SplitMix64) and Fisher-Yates, not std::shuffle, whose result differs between standard libraries:
    // the same seed must give the same order on Windows, Linux and the web build
    quint64 state = quint64(m_orderSeed);
    auto next = [&state]() {
      quint64 z = (state += 0x9E3779B97F4A7C15ULL);
      z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
      z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
      return z ^ (z >> 31);
    };
    for (size_t i = n - 1; i > 0; --i)
    {
      const size_t j = size_t(next() % quint64(i + 1));
      std::swap(m_order[i], m_order[j]);
    }
  }
  m_orderFor = n;
  return m_order;
}

QStringList Sandbox::runOrderNames()
{
  QStringList names;
  for (int i : orderedSlots())
  {
    const Slot& slot = m_slots[size_t(i)];
    names.append(m_objects[size_t(slot.object)].spec.name + "/" + slot.name);
  }
  return names;
}

void Sandbox::runQueues()
{
  // round after round until nothing waits: what one object says is heard by the others at the same moment
  bool again = true;
  while (again)
  {
    again = false;
    for (Slot& slot : m_slots) slot.interp->setEnd(m_end);   // a script rezzed or loaded in the last round too
    for (int i : orderedSlots())
    {
      // the slot list only changes in applyLoads, after this loop
      Slot& slot = m_slots[size_t(i)];
      if (slot.interp->hasQueued()) slot.interp->runQueue();
    }
    if (applyRezzes()) again = true;   // before applyLoads, which can move the slots a pending rez names
    if (applyTransfers()) again = true;   // WP-09 part 4: llTransferOwnership
    if (applyLoads()) again = true;
    for (Slot& slot : m_slots)
    {
      slot.interp->checkRealTime();
      if (slot.interp->hasQueued()) again = true;
    }
  }
}

bool Sandbox::addInput(const SandboxInput& input)
{
  if (int(m_inputs.size()) >= MAX_PENDING_INPUTS) return false;
  SandboxInput in = input;
  if (!std::isfinite(in.at) || in.at < 0.0) in.at = 0.0;
  in.at = qMin(in.at, MAX_TIME);
  auto it = m_inputs.begin();
  while (it != m_inputs.end() && it->at <= in.at) ++it;
  m_inputs.insert(it, in);
  return true;
}

void Sandbox::newCommand()
{
  m_log.clear();
  for (Slot& slot : m_slots) slot.interp->newBudget();
}

void Sandbox::setEnd(double seconds)
{
  m_end = std::isfinite(seconds) ? qBound(0.0, seconds, MAX_TIME) : 0.0;
}

int Sandbox::waitingEvents() const
{
  int n = 0;
  for (const Slot& slot : m_slots) n += slot.interp->waitingEvents();
  return n;
}

void Sandbox::runUntil(double seconds, bool syncClocks)
{
  // without syncClocks the queues have no end, as in a longer run: only the clock stops at seconds
  setEnd(syncClocks ? seconds : MAX_TIME);
  const double end = std::isfinite(seconds) ? qBound(0.0, seconds, MAX_TIME) : 0.0;
  if (!m_started) start();
  const AvatarScope scope(m_rlv, m_avatarView.get());
  while (true)
  {
    runQueues();
    if (allStopped()) break;

    double next = std::numeric_limits<double>::infinity();
    for (const Slot& slot : m_slots) next = qMin(next, slot.interp->nextWake());
    if (!m_inputs.empty()) next = qMin(next, m_inputs.front().at);
    if (!(next <= end))
    {
      if (!syncClocks) break;
      for (Slot& slot : m_slots)
        if (!slot.interp->stopped()) slot.interp->syncTo(end);
      m_now = qMax(m_now, end);
      break;
    }
    m_now = qMax(m_now, next);
    // timers first, in run order, then the inputs that are due, in the order given
    for (int i : orderedSlots()) m_slots[size_t(i)].interp->advanceTo(m_now);
    while (!m_inputs.empty() && m_inputs.front().at <= m_now)
    {
      const SandboxInput in = m_inputs.front();
      m_inputs.erase(m_inputs.begin());
      deliver(in);
    }
  }
  for (const Slot& slot : m_slots) m_now = qMax(m_now, slot.interp->now());
}

double Sandbox::skipTime(double seconds)
{
  if (!m_started) start();
  double from = m_now;
  for (const Slot& slot : m_slots) from = qMax(from, slot.interp->now());
  const double skip = std::isfinite(seconds) ? qBound(0.0, qMin(seconds, MAX_TIME - from), MAX_TIME) : 0.0;
  const double to = from + skip;
  QJsonObject entry{{"type", "time_jump"}, {"skipped", skip}, {"from", from}, {"to", to},
                    {"unix_time", double(m_region.unixStart) + to}};
  if (skip < seconds) entry["note"] = "The sandbox's clock stops at 10 million seconds, so the jump was shortened.";
  m_log.log(from, entry);
  m_now = to;
  // timers and sensors fire once each, in run order
  for (int i : orderedSlots()) m_slots[size_t(i)].interp->skipTo(to);
  return skip;
}

void Sandbox::avatar(const SandboxInput& input, QString& name, QString& key) const
{
  name = input.name.isEmpty() ? QString(OWNER_NAME) : input.name;
  key = input.id.isEmpty() ? QString(OWNER_KEY) : input.id;
  // job 23 (leftover of the Anafin HUD test): an input with only the id of an avatar of the avatars list has that
  // avatar's name (llDetectedName), not the owner's
  if (input.name.isEmpty() && !input.id.isEmpty())
    for (const AvatarSpec& a : m_avatars)
      if (a.key == input.id) { name = a.name; break; }
  // and the other way round: only the name of an avatar of the list gives that avatar's key, not the owner's
  // (OpenCollar stress test, 6 Dec 2026: a guest's touch and press came with the owner's key)
  if (!input.name.isEmpty() && input.id.isEmpty())
    for (const AvatarSpec& a : m_avatars)
      if (a.name == input.name) { key = a.key; break; }
}

double Sandbox::distance(const float a[3], const float b[3])
{
  const double x = double(a[0]) - b[0], y = double(a[1]) - b[1], z = double(a[2]) - b[2];
  return std::sqrt(x * x + y * y + z * z);
}

void Sandbox::where(int index, float out[3]) const
{
  const ObjectSpec& s = m_objects[size_t(index)].spec;
  const float* p = s.attached > 0 ? AVATAR_POSITION : s.position;
  out[0] = p[0];
  out[1] = p[1];
  out[2] = p[2];
}

} // namespace lsl
