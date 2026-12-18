// The crawl's world snapshot (WP-08 task 39): a sandbox takes over the state of another that ran its start, so the
// crawler starts the world once instead of once per run. See Sandbox::restoreFrom in sandbox.h.
// Licensed under the GNU General Public License version 2 or later.
#include "relay.h"
#include "rlvworld.h"
#include "sandbox.h"
#include "sandbox_internal.h"

namespace lsl
{

bool Sandbox::canBeSnapshot(QString& why) const
{
  if (!m_loads.empty() || !m_rezzes.empty() || !m_ownerTransfers.empty()) return why = "a rez, a script load or an owner change was still waiting", false;
  if (m_settling) return why = "the start was still settling", false;
  for (const Slot& slot : m_slots)
    if (!slot.interp || slot.interp->isSlua()) return why = "an SLua script cannot be copied", false;
  return true;
}

bool Sandbox::restoreFrom(const Sandbox& o, QString& why)
{
  // kept: m_rlv m_avatarView m_tag m_viewers m_slots
  // (this sandbox's own; m_rlv, each viewer's RLV state and each slot's world and interpreter take over o's state below)
  if (m_started) return why = "the sandbox has started already", false;
  if (!o.m_started) return why = "the snapshot has not started", false;
  if (m_objects.size() != o.m_objects.size() || m_slots.size() != o.m_slots.size())
    return why = "an object was rezzed, copied or linked, or a script loaded, before the menu opened", false;
  if (!o.canBeSnapshot(why)) return false;
  if (m_viewers.size() != o.m_viewers.size() || bool(m_relay) != bool(o.m_relay)) return why = "the two worlds were not built alike", false;
  for (size_t i = 0; i < m_slots.size(); ++i)
  {
    const Slot& a = m_slots[i];
    const Slot& b = o.m_slots[i];
    if (a.script.get() != b.script.get() || !a.interp || !b.interp || !a.world || !b.world) return why = "the two worlds were not built alike", false;
    if (a.interp->isSlua() || b.interp->isSlua()) return why = "an SLua script cannot be copied", false;
  }
  for (size_t i = 0; i < m_viewers.size(); ++i)
    if (m_viewers[i].key != o.m_viewers[i].key || !m_viewers[i].rlv || !o.m_viewers[i].rlv) return why = "the two worlds were not built alike", false;

  m_rlv.copyStateFrom(o.m_rlv);
  for (size_t i = 0; i < m_viewers.size(); ++i) m_viewers[i].rlv->copyStateFrom(*o.m_viewers[i].rlv);
  if (m_relay) m_relay->restoreFrom(*o.m_relay);
  m_started = o.m_started;
  m_log.restoreFrom(o.m_log);
  m_objects = o.m_objects;
  for (size_t i = 0; i < m_slots.size(); ++i)
  {
    Slot& a = m_slots[i];
    const Slot& b = o.m_slots[i];
    // kept: script world interp (the same script; this sandbox's own world and interpreter take over the state)
    a.object = b.object;
    a.name = b.name;
    a.link = b.link;
    a.ownStartParameter = b.ownStartParameter;
    a.startParameter = b.startParameter;
    a.startRunning = b.startRunning;
    a.startDelay = b.startDelay;
    a.world->restoreFrom(*b.world);
    a.interp->restoreFrom(*b.interp);
  }
  m_avatars = o.m_avatars;
  m_ownerAwayFrom = o.m_ownerAwayFrom;
  m_ownerAwayUntil = o.m_ownerAwayUntil;
  m_namesFrom = o.m_namesFrom;
  m_namesUntil = o.m_namesUntil;
  m_relogObjects = o.m_relogObjects;
  m_http = o.m_http;
  m_money = o.m_money;
  m_transfers = o.m_transfers;
  m_transferNext = o.m_transferNext;
  for (int i = 0; i < 3; ++i) m_answers[i] = o.m_answers[i];
  m_region = o.m_region;
  m_experience = o.m_experience;
  m_estate = o.m_estate;
  m_urls = o.m_urls;
  m_requestCounter = o.m_requestCounter;
  m_inputs = o.m_inputs;
  m_now = o.m_now;
  m_end = o.m_end;
  m_lastDialog = o.m_lastDialog;
  m_lastTextBoxObject = o.m_lastTextBoxObject;
  m_settleStartup = o.m_settleStartup;
  m_settling = o.m_settling;
  m_heldChat = o.m_heldChat;
  m_shared = o.m_shared;
  m_damageHits = o.m_damageHits;
  m_hitCounter = o.m_hitCounter;
  m_attachCounter = o.m_attachCounter;
  m_chatThrottles = o.m_chatThrottles;
  m_loads = o.m_loads;
  m_rezzes = o.m_rezzes;
  m_ownerInventory = o.m_ownerInventory;
  m_avatarInventories = o.m_avatarInventories;
  m_ownerTransfers = o.m_ownerTransfers;
  m_rezCounter = o.m_rezCounter;
  m_orderMode = o.m_orderMode;
  m_orderSeed = o.m_orderSeed;
  m_order = o.m_order;
  m_orderFor = o.m_orderFor;
  return true;
}

} // namespace lsl
