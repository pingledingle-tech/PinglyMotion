/*
 * PinglyMotion Script Lab - LSL interpreter: reads of an object, the answer and the web server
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

// ---------------------------------------------------------------- reads and state of the object itself (gap list 2, step 2)

void Sandbox::die(int from, double time)
{
  killObject(m_slots[size_t(from)].object, time, from, "Another script of the object called llDie, so the object was deleted.");
}

void Sandbox::killObject(int index, double time, int except, const QString& message)
{
  Object& o = m_objects[size_t(index)];
  o.dead = true;
  releaseObjectUrls(index);
  o.sitters.clear();   // the avatars sitting on it stand up (no changed event: no script of the object is left)
  for (int i = 0; i < o.slotCount; ++i)
  {
    const int slot = o.firstSlot + i;
    if (slot == except) continue;
    m_slots[size_t(slot)].interp->syncTo(time);
    m_slots[size_t(slot)].interp->halt("die", message);
  }
}

int Sandbox::scriptInPrim(int from, const QString& name) const
{
  const Slot& caller = m_slots[size_t(from)];
  const Object& o = m_objects[size_t(caller.object)];
  for (int i = 0; i < o.slotCount; ++i)
  {
    const int slot = o.firstSlot + i;
    const Slot& s = m_slots[size_t(slot)];
    if (slot != from && s.link == caller.link && s.name == name) return slot;
  }
  return -1;
}

namespace
{
// 19 Dec 2026: what one running script adds to OBJECT_SCRIPT_MEMORY, as the wiki's page OBJECT_SCRIPT_MEMORY says: a Mono
// script its limit (llSetMemoryLimit, 64 KB by default), an SLua script the memory it uses rounded up to 4 KB. The sandbox
// runs no LSO scripts (the wiki's fixed 16 KB). Whether stopped scripts count is not known: they do not count here, as before.
qint64 scriptMemoryOf(const Interpreter& in)
{
  if (in.isSlua()) return (in.usedMemory() + 4095) / 4096 * 4096;
  return in.memoryLimit();
}
}

bool Sandbox::details(int from, const QString& givenKey, ObjectDetails& out) const
{
  const QString key = knownKey(givenKey);   // A8 of the 8 Dec code review: a key in capital letters is the same one
  out = ObjectDetails();
  out.key = givenKey;
  for (size_t i = 0; i < m_objects.size(); ++i)
  {
    const Object& o = m_objects[i];
    if (o.gone() || !hasPrimKey(o, key)) continue;   // parked item 5: a child prim's key finds its object too
    // OpenCollar test round 3: llGetObjectDetails finds only objects in the asker's region ("stays" objects left behind)
    if (o.leftIn != (from >= 0 ? m_objects[size_t(m_slots[size_t(from)].object)].leftIn : QString())) continue;
    Object& w = const_cast<Object&>(o);   // PrimStore makes its prims on first use
    out.name = o.name;
    out.description = o.description;
    out.owner = ownerOf(o);
    out.creator = o.spec.creatorKey;
    out.rezzer = o.rezzer;
    out.perms = o.spec.perms;   // WP-09 parts 3 and 4
    where(int(i), out.position);
    for (int k = 0; k < 3; ++k) out.scale[k] = o.spec.scale[k];
    const PrimState& root = w.prims.prim(1, o.spec.prims);
    for (int k = 0; k < 4; ++k) out.rotation[k] = root.rotation[k];
    out.prims = o.spec.prims;
    out.sitters = int(o.sitters.size());
    out.attached = o.spec.attached;
    out.totalScripts = o.slotCount;
    for (int k = 0; k < o.slotCount; ++k)
    {
      const Interpreter& in = *m_slots[size_t(o.firstSlot + k)].interp;
      if (!in.stopped() && in.running()) { ++out.runningScripts; out.scriptMemory += scriptMemoryOf(in); }
      out.scriptTime += in.scriptTimeAt(timeFor(from));   // 15 Dec 2026: OBJECT_SCRIPT_TIME (sltiming.h)
    }
    out.inventoryItems = int(o.inventory.items().size());
    out.physics = (o.prims.status & 0x1) ? 1 : 0;
    out.phantom = (o.prims.status & 0x10) ? 1 : 0;
    out.tempOnRez = root.tempOnRez;
    out.mass = w.prims.mass(o.spec.scale, o.spec.prims);
    w.prims.boundingBox(o.spec.scale, o.spec.prims, out.boundMin, out.boundMax);
    out.text = root.text;
    for (int k = 0; k < 3; ++k) out.textColor[k] = root.textColor[k];
    out.textAlpha = root.textAlpha;
    out.character = o.character.exists;
    out.health = const_cast<Sandbox*>(this)->objectHealth(int(i));   // WP-08 task 29: OBJECT_HEALTH is PRIM_HEALTH
    return true;
  }
  // an avatar: one given for the sensors, someone sitting on an object, or the owner
  auto asAvatar = [&](const QString& name, const float* position, const float* velocity, const float* rotation, bool inGroup,
                      float height = RegionSettings::DEFAULT_AVATAR_HEIGHT)
  {
    out.avatar = true;
    out.height = height;
    out.health = float(m_shared.healthOfAvatar(key, timeFor(from)));   // WP-08 task 29: OBJECT_HEALTH of an avatar (the sandbox's choice: its health)
    out.name = name;
    out.owner = key;
    out.inGroup = inGroup;
    for (int k = 0; k < 3; ++k) { out.position[k] = position[k]; out.velocity[k] = velocity ? velocity[k] : 0.0f; out.scale[k] = 0.0f; }
    if (rotation) for (int k = 0; k < 4; ++k) out.rotation[k] = rotation[k];
    // the scripts in the objects the avatar wears
    for (const Object& o : m_objects)
    {
      const QString owner = ownerOf(o);
      if (o.gone() || o.spec.attached <= 0 || owner != key) continue;
      ++out.attached;
      out.totalScripts += o.slotCount;
      for (int k = 0; k < o.slotCount; ++k)
      {
        const Interpreter& in = *m_slots[size_t(o.firstSlot + k)].interp;
        if (!in.stopped() && in.running()) { ++out.runningScripts; out.scriptMemory += scriptMemoryOf(in); }
        out.scriptTime += in.scriptTimeAt(timeFor(from));   // an avatar's OBJECT_SCRIPT_TIME: the scripts it wears
      }
    }
    for (const Object& o : m_objects)
      for (const Sitter& sitter : o.sitters)
        if (sitter.key == key) out.sitRoot = o.spec.key;
    return true;
  };
  for (const AvatarSpec& a : m_avatars)
    if (a.key == key)
    {
      if (!a.onlineAt(timeFor(from))) return false;   // Anafin HUD test, gap 4: an offline avatar is not in the region
      return asAvatar(a.name, a.position, a.velocity, a.rotation, a.inGroup, a.height);
    }
  if (key == OWNER_KEY)
  {
    if (ownerAwayAt(timeFor(from))) return false;   // relog: logged out, not in the region
    return asAvatar(OWNER_NAME, AVATAR_POSITION, nullptr, nullptr, false);
  }
  for (const Object& o : m_objects)
    for (const Sitter& sitter : o.sitters)
      if (sitter.key == key) return asAvatar(sitter.name, AVATAR_POSITION, nullptr, nullptr, false);
  return false;
}

QStringList Sandbox::objectKeys() const
{
  QStringList out;
  for (const Object& o : m_objects)
    if (!o.gone()) out << o.spec.key;
  return out;
}

QStringList Sandbox::agents(int from) const
{
  QStringList out;
  bool ownerListed = false;
  for (const AvatarSpec& a : m_avatars) if (a.key == OWNER_KEY) ownerListed = true;
  // Anafin HUD test, gap 4: an offline avatar is not in the region (a listed owner too); relog: nor a logged-out owner
  const double t = timeFor(from);
  if (!ownerListed && !ownerAwayAt(t)) out << OWNER_KEY;
  for (const AvatarSpec& a : m_avatars) if (a.onlineAt(t) && !out.contains(a.key)) out << a.key;
  for (const Object& o : m_objects)
    for (const Sitter& sitter : o.sitters)
      if (!out.contains(sitter.key)) out << sitter.key;
  return out;
}

// ---------------------------------------------------------------- the answer

namespace
{
  // the peak fields of one script: shared by the objects of the answer and the memory report, so every view says the same
  QJsonObject memoryPeakFields(const Interpreter& in)
  {
    const qint64 limit = qMax(1, in.memoryLimit());
    const qint64 peak = in.memoryPeakEstimate();
    const int percent = int(std::lround(100.0 * double(peak) / double(limit)));
    QJsonObject f{{"memory_peak", double(peak)}, {"memory_peak_values", double(in.memoryPeak())}, {"memory_percent", percent}};
    // OpenCollar test round 2, gap 3: over the limit is not "close"; without "script_memory" nothing stopped the
    // script, so the run may look fine although Second Life would have stopped it
    if (percent > 100)
      f["memory_warning"] = in.memoryLimitEnforced()
        ? QString("about %1 of %2 bytes (%3 percent) at its highest: over the limit, so Second Life stops it with a Stack-Heap Collision (a rough estimate, within 5 percentage points in the eight scripts measured in Second Life)")
            .arg(peak).arg(limit).arg(percent)
        : QString("about %1 of %2 bytes (%3 percent) at its highest: over the limit, so Second Life would stop it with a Stack-Heap Collision; "
                  "this run did not stop it, so what came after may not happen in Second Life. Add \"script_memory\": 65536 to the test to stop it as Second Life does "
                  "(a rough estimate, within 5 percentage points in the eight scripts measured in Second Life)")
            .arg(peak).arg(limit).arg(percent);
    else if (percent >= Limits::MEMORY_WARN_PERCENT)
      f["memory_warning"] = QString("about %1 of %2 bytes (%3 percent) at its highest: close to the limit, so a little more in Second Life (a rough estimate, within 5 percentage points in the eight scripts measured in Second Life) can stop it with a Stack-Heap Collision")
                              .arg(peak).arg(limit).arg(percent);
    return f;
  }
}

QJsonArray Sandbox::memoryReport() const
{
  QJsonArray out;
  for (size_t i = 0; i < m_slots.size(); ++i)
  {
    const Slot& slot = m_slots[i];
    if (!slot.interp) continue;
    const Interpreter& in = *slot.interp;
    QJsonObject e = memoryPeakFields(in);
    e["object"] = m_objects[size_t(slot.object)].spec.name;
    e["script"] = slot.name;
    e["limit"] = in.memoryLimit();
    e["code"] = double(in.codeBytes());
    out.append(e);
  }
  return out;
}

QJsonArray Sandbox::listenGrowth() const
{
  QJsonArray out;
  for (const Slot& slot : m_slots)
    if (slot.interp && slot.interp->listensOnlyGrew())
      out.append(QJsonObject{{"object", m_objects[size_t(slot.object)].spec.name}, {"script", slot.name}, {"open_listens", slot.interp->openListens()}});
  return out;
}

void Sandbox::setStartDelay(int slot, double seconds)
{
  if (m_started || slot < 0 || slot >= int(m_slots.size())) return;
  m_slots[size_t(slot)].startDelay = qBound(0.0, seconds, MAX_START_DELAY);
}

void Sandbox::setMoney(const MoneyBook& book)
{
  m_money = book;
  for (const AvatarSpec& a : m_avatars)
    if (a.balance >= 0) m_money.balances.insert(a.key, a.balance);
  m_money.on = !m_money.balances.isEmpty();
}

QJsonArray Sandbox::balancesJson() const
{
  QJsonArray out;
  if (!m_money.on) return out;
  auto add = [&](const QString& name, const QString& key) {
    if (m_money.balances.contains(key)) out.append(QJsonObject{{"name", name}, {"key", key}, {"balance", double(m_money.balances.value(key))}});
  };
  add(OWNER_NAME, OWNER_KEY);
  for (const AvatarSpec& a : m_avatars)
    if (a.key != OWNER_KEY) add(a.name, a.key);
  return out;
}

QJsonArray Sandbox::objectsJson() const
{
  // 29 Dec 2026: 200 before, so a test could not see the last keys of a script that keeps one per parcel or resident
  static const int MAX_PAIRS_SHOWN = 5000;
  QJsonArray out;
  for (size_t i = 0; i < m_objects.size(); ++i)
  {
    const Object& o = m_objects[i];
    const Slot& first = m_slots[size_t(o.firstSlot)];
    float p[3];
    where(int(i), p);
    bool stopped = true;
    int listens = 0;
    double steps = 0.0;
    QStringList reasons;
    QJsonArray scripts;
    for (int k = 0; k < o.slotCount; ++k)
    {
      const Slot& slot = m_slots[size_t(o.firstSlot + k)];
      const Interpreter& in = *slot.interp;
      stopped = stopped && in.stopped();
      listens += in.openListens();
      steps += double(in.steps());
      if (in.stopped()) reasons << (o.tagScripts ? slot.name + ": " + in.stopReason() : in.stopReason());
      QJsonObject s{{"name", slot.name}, {"link", linkNumber(o.firstSlot + k)}, {"state", in.currentState()},
                    {"stopped", in.stopped()}, {"open_listens", in.openListens()}, {"timer", in.timerInterval()},
                    {"steps", double(in.steps())}, {"memory", double(in.memoryBytes())}, {"memory_limit", in.memoryLimit()}, {"memory_code", double(in.codeBytes())}, {"memory_estimate", double(in.memoryEstimate())},
                    {"messages", QJsonObject{{"sent", double(in.messageCounts().sent)}, {"received", double(in.messageCounts().received)},
                                             {"unused", double(in.messageCounts().unused)}, {"ignored", double(in.messageCounts().ignored)}}}};
      const QJsonObject peakFields = memoryPeakFields(in);
      for (auto it = peakFields.begin(); it != peakFields.end(); ++it) s[it.key()] = it.value();
      if (in.stopped()) s["stop_reason"] = in.stopReason();
      else if (!in.running()) s["running"] = false;   // llSetScriptState
      scripts.append(s);
    }
    QJsonObject entry{{"name", o.spec.name}, {"key", o.spec.key}, {"owner", first.world->ownerKey()}, {"owner_name", first.world->ownerName()},
                      {"attached", o.spec.attached},
                      {"position", QJsonArray{std::round(p[0] * 1000.0) / 1000.0, std::round(p[1] * 1000.0) / 1000.0, std::round(p[2] * 1000.0) / 1000.0}},
                      {"state", first.interp->currentState()}, {"stopped", stopped},
                      {"open_listens", listens}, {"timer", first.interp->timerInterval()},
                      {"steps", steps}};
    if (stopped) entry["stop_reason"] = reasons.join(" ");
    if (o.dead) entry["deleted"] = true;
    else if (o.taken) entry["taken"] = true;   // WP-09: in an inventory   // gap list 2, step 2: llDie
    else if (!o.tagScripts && !first.interp->stopped() && !first.interp->running()) entry["running"] = false;   // llSetScriptState
    {
      const RlvState* holder = rlvFor(o.spec.ownerKey);
      entry["restrictions"] = QJsonArray::fromStringList(holder ? holder->objects().value(o.spec.key) : QStringList());
    }
    if (!o.sitters.empty())
    {
      QJsonArray sitters;   // step 9b-5
      for (const Sitter& sitter : o.sitters)
        sitters.append(QJsonObject{{"key", sitter.key}, {"name", sitter.name}, {"link", sitter.link}, {"on_target", sitter.onTarget}});
      entry["sitters"] = sitters;
    }
    {
      // step 9b-4: what the inventory holds now (the scripts too), in the order they were added
      QJsonArray items;
      for (const InventoryItem& item : o.inventory.items()) items.append(QJsonObject{{"name", item.name}, {"type", item.type}});
      entry["inventory"] = items;
    }
    if (!o.dialog.isEmpty()) entry["dialog"] = o.dialog;
    if (o.tagScripts)
    {
      entry["prims"] = o.spec.prims;
      entry["scripts"] = scripts;
    }
    if (o.data.count() > 0 || o.tagScripts)
    {
      QJsonObject pairs;
      int shown = 0;
      for (auto it = o.data.pairs().constBegin(); it != o.data.pairs().constEnd() && shown < MAX_PAIRS_SHOWN; ++it, ++shown)
        pairs[World::clip(it.key())] = World::clip(it.value());
      QJsonObject data{{"count", o.data.count()}, {"used", o.data.used()}, {"available", o.data.available()}, {"pairs", pairs}};
      if (o.data.count() > MAX_PAIRS_SHOWN) data["pairs_truncated"] = true;
      entry["linkset_data"] = data;
    }
    out.append(entry);
  }
  return out;
}

// ---------------------------------------------------------------- web server and mail (gap list 2, step 4)

int Sandbox::releaseObjectUrls(int object)
{
  const size_t before = m_urls.size();
  m_urls.erase(std::remove_if(m_urls.begin(), m_urls.end(), [&](const UrlEntry& u) { return m_slots[size_t(u.slot)].object == object; }),
               m_urls.end());
  return int(before - m_urls.size());
}

namespace
{
  // at most max UTF-8 bytes of text, never cut inside a character
  QString utf8Cut(const QString& text, int max)
  {
    QByteArray bytes = text.toUtf8();
    if (bytes.size() <= max) return text;
    bytes.truncate(max);
    QString out = QString::fromUtf8(bytes);
    while (out.endsWith(QChar(0xFFFD))) out.chop(1);
    return out;
  }
}

void Sandbox::deliverHttp(const SandboxInput& input)
{
  // a request from outside to the sandbox's fake web server: it goes to the script that holds the URL. Nothing is sent
  // over the network; the request comes from the input and the script's answer (llHTTPResponse) is only logged.
  QJsonObject entry{{"type", "input"}, {"input", "http_request"}, {"method", input.method}};
  const UrlEntry* holder = nullptr;
  QString full = input.url;
  if (input.url.isEmpty())
  {
    const int target = input.object.isEmpty() ? 0 : indexOf(input.object);
    for (auto it = m_urls.rbegin(); it != m_urls.rend() && target >= 0; ++it)
      if (m_slots[size_t(it->slot)].object == target)
      {
        holder = &*it;
        break;
      }
    if (holder) full = holder->url;
  }
  else
    for (const UrlEntry& u : m_urls)
      if (input.url == u.url || input.url.startsWith(u.url + "/") || input.url.startsWith(u.url + "?")) holder = &u;
  entry["url"] = World::clip(full);
  double t = m_now;
  if (!holder)
  {
    entry["status"] = 404;
    entry["error"] = input.url.isEmpty() ? QString("No script of the object holds a URL; a script gets one with llRequestURL or llRequestSecureURL.")
                                         : QString("No script holds this URL: it was never granted, or it was released.");
    m_log.log(t, entry);
    return;
  }
  const Slot& slot = m_slots[size_t(holder->slot)];
  if (m_tag) entry["object"] = m_objects[size_t(slot.object)].spec.name;
  if (m_objects[size_t(slot.object)].tagScripts) entry["script"] = slot.name;
  slot.interp->syncTo(m_now);
  if (m_slots.size() == 1) t = slot.interp->now();
  const QString base = holder->url;
  const QString rest = full.mid(base.size());
  if (rest.startsWith("?"))
  {
    entry["status"] = 500;
    entry["error"] = "A query needs a slash after the URL (" + base + "/?a=1), as in Second Life.";
    m_log.log(t, entry);
    return;
  }
  const int mark = rest.indexOf('?');
  IncomingRequest request;
  request.id = QString("c0de0000-0000-4000-8000-%1").arg(++m_requestCounter, 12, 10, QChar('0'));
  request.method = input.method;
  request.url = base;
  request.path = mark < 0 ? rest : rest.left(mark);
  request.query = mark < 0 ? QString() : rest.mid(mark + 1);
  request.body = utf8Cut(input.body, MAX_HTTP_IN_BODY_BYTES);
  request.at = t;
  for (auto it = input.headers.begin(); it != input.headers.end(); ++it)
    request.headers.insert(it.key().toLower(), utf8Cut(it.value(), MAX_HTTP_HEADER_BYTES));
  request.headers.insert("x-script-url", utf8Cut(base, MAX_HTTP_HEADER_BYTES));
  request.headers.insert("x-path-info", utf8Cut(request.path, MAX_HTTP_HEADER_BYTES));
  request.headers.insert("x-query-string", utf8Cut(request.query, MAX_HTTP_HEADER_BYTES));
  request.headers.insert("x-remote-ip", REMOTE_IP);
  if (!input.body.isEmpty()) entry["body"] = World::clip(request.body);
  if (request.body.size() < input.body.size()) entry["body_truncated_at"] = MAX_HTTP_IN_BODY_BYTES;
  if (!slot.interp->httpRequestEvent(request))
  {
    entry["status"] = 503;
    entry["error"] = QString("The script already has %1 requests waiting for llHTTPResponse.").arg(Interpreter::MAX_PENDING_HTTP);
    m_log.log(t, entry);
    return;
  }
  entry["request"] = request.id;
  m_log.log(t, entry);
}

} // namespace lsl
