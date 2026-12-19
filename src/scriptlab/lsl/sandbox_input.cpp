/*
 * PinglyMotion Script Lab - LSL interpreter: inputs from the test (touch, sit, chat, time and the other inputs)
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

void Sandbox::schedule(const SandboxInput& input)
{
  // the Sandbox's own inputs (the phases of a held touch) are not counted against MAX_PENDING_INPUTS
  auto it = m_inputs.begin();
  while (it != m_inputs.end() && it->at <= input.at) ++it;
  m_inputs.insert(it, input);
}

// the name of an extra toucher: the one given, else the name of the avatar of the avatars list with that key, else the key
QString Sandbox::toucherName(const std::pair<QString, QString>& other) const
{
  if (!other.second.isEmpty()) return other.second;
  for (const AvatarSpec& a : m_avatars)
    if (a.key == other.first) return a.name;
  return other.first;
}

void Sandbox::touchPhase(const SandboxInput& input, double t)
{
  // Second Life: touch_start, then touch while the mouse button is held (also once for a click), then touch_end.
  // The scripts of the touched prim that handle a touch event (touch_start, touch or touch_end) get it; when none
  // does, the root's scripts get it (Second Life passes touches on to the root prim). Each script gets only the
  // events it has a handler for.
  const int index = indexOf(input.object);
  if (index < 0) return;
  const Object& o = m_objects[size_t(index)];
  if (o.gone()) return;
  QString name, key;
  avatar(input, name, key);
  // several avatars touching in the same frame come in one event: num_detected is their count, the first is the input's own
  std::vector<std::pair<QString, QString>> touchers{{key, name}};
  for (const auto& other : input.alsoTouching)
  {
    // the name of an avatar of the avatars list when the input gives none (else its key stands in)
    touchers.emplace_back(other.first, toucherName(other));
  }
  std::vector<int> hit;
  for (int i = 0; i < o.slotCount; ++i)
  {
    const Slot& slot = m_slots[size_t(o.firstSlot + i)];
    if (slot.link == input.link && (slot.interp->handles("touch_start") || slot.interp->handles("touch") || slot.interp->handles("touch_end")))
      hit.push_back(o.firstSlot + i);
  }
  if (hit.empty())
    for (int i = 0; i < o.slotCount; ++i)
      if (m_slots[size_t(o.firstSlot + i)].link == 1) hit.push_back(o.firstSlot + i);
  const int link = o.spec.prims == 1 ? 0 : input.link;
  for (int i : hit)
  {
    Interpreter& interp = *m_slots[size_t(i)].interp;
    interp.syncTo(t);
    if (input.phase == 0) interp.touch(touchers, link, Interpreter::TouchPhase::Start, input.touchHit);
    if (input.phase <= 1) interp.touch(touchers, link, Interpreter::TouchPhase::Held, input.touchHit);
    if (input.phase == 2 || (input.phase == 0 && input.hold <= 0.0)) interp.touch(touchers, link, Interpreter::TouchPhase::End, input.touchHit);
  }
  if (input.phase == 2 || (input.phase == 0 && input.hold <= 0.0)) return;
  // the next phase: another touch while still held, else touch_end when the touch is let go
  SandboxInput next = input;
  next.step = input.step + 1;
  const double release = input.start + input.hold;
  const double repeat = input.start + next.step * TOUCH_REPEAT;
  if (repeat < release - 1e-9)
  {
    next.phase = 1;
    next.at = repeat;
  }
  else
  {
    next.phase = 2;
    next.at = release;
  }
  schedule(next);
}

void Sandbox::deliver(const SandboxInput& input)
{
  if (input.type == "time_jump")
  {
    skipTime(input.skip);
    return;
  }
  if (input.type == "script_start")
  {
    // start_delay: the script starts now (its state_entry runs); a script that was set running earlier is left alone
    if (input.slot < 0 || input.slot >= int(m_slots.size())) return;
    Slot& slot = m_slots[size_t(input.slot)];
    QJsonObject entry{{"type", "script_start"}, {"delay", input.at},
                      {"note", "start_delay: the script starts now; until now it got no events."}};
    if (m_tag) entry["object"] = m_objects[size_t(slot.object)].spec.name;
    if (m_objects[size_t(slot.object)].slotCount > 1) entry["script"] = slot.name;
    m_log.log(m_now, entry);
    slot.interp->setRunning(true);
    return;
  }
  QString name, key;
  avatar(input, name, key);
  if (input.type == "touch" && input.phase > 0)
  {
    // a later phase of a touch: no input entry in the log, the event entries show it
    const double t = m_slots.size() == 1 ? qMax(m_now, m_slots[0].interp->now()) : m_now;
    touchPhase(input, t);
    return;
  }
  int target = input.object.isEmpty() ? 0 : indexOf(input.object);
  // a text box answer without an object goes to the object whose text box came last
  if (input.type == "textbox" && input.object.isEmpty() && m_lastTextBoxObject >= 0) target = m_lastTextBoxObject;
  if (m_objects.empty()) return;
  const bool single = m_slots.size() == 1;
  if (input.type == "http_request")
  {
    deliverHttp(input);
    return;
  }
  if (input.type == "experience")
  {
    deliverExperience(input);
    return;
  }
  if (input.type == "relay_release" || input.type == "relay_ping")
  {
    for (Slot& slot : m_slots) slot.interp->syncTo(m_now);
    relayInput(input, single ? m_slots[0].interp->now() : m_now);
    return;
  }
  if (input.type == "reset")
  {
    // WP-08 task 36: the owner resets every script of the object in the viewer (Reset Scripts), also scripts an error
    // stopped; the chaos option uses it too
    QJsonObject entry{{"type", "input"}, {"input", "reset"}, {"name", name}};
    if (target >= 0 && m_tag) entry["object"] = m_objects[size_t(target)].spec.name;
    if (target < 0 || m_objects[size_t(target)].dead || m_objects[size_t(target)].taken)
    {
      entry["error"] = target < 0 ? "There is no object named \"" + World::clip(input.object) + "\"."
                                  : QStringLiteral("The object is not in the region any more, so there is nothing to reset.");
      m_log.log(m_now, entry);
      return;
    }
    m_log.log(m_now, entry);
    const Object& o = m_objects[size_t(target)];
    for (int i = 0; i < o.slotCount; ++i)
    {
      Interpreter& interp = *m_slots[size_t(o.firstSlot + i)].interp;
      interp.syncTo(m_now);
      interp.resetFromViewer();
    }
    return;
  }
  if (input.type == "cross")
  {
    deliverCross(input);
    return;
  }
  if (input.type == "relog")
  {
    deliverRelog(input);
    return;
  }
  if (input.type == "relog_login")
  {
    deliverLogin(input);
    return;
  }
  if (input.type == "take")
  {
    deliverTake(input);
    return;
  }
  if (input.type == "rez")
  {
    deliverRez(input);
    return;
  }
  if (input.type == "copy")
  {
    deliverCopy(input);
    return;
  }
  if (input.type == "give")
  {
    deliverGive(input);
    return;
  }
  if (input.type == "presence")
  {
    m_log.log(m_now, QJsonObject{{"type", "avatar"}, {"avatar", input.id}, {"name", input.name}, {"online", input.kind == "login"},
                                 {"note", input.kind == "login" ? "The avatar logged in (the avatars option)." : "The avatar logged out (the avatars option)."}});
    return;
  }

  if (input.type == "touch" || input.type == "attach" || input.type == "detach" || input.type == "dialog" || input.type == "textbox" || input.type == "changed" ||
      input.type == "sit" || input.type == "stand" || input.type == "control" || input.type == "money" || input.type == "email" || input.type == "remote_data" ||
      input.type == "collision" || input.type == "land_collision" || input.type == "moving" || input.type == "at_target" || input.type == "not_at_target" ||
      input.type == "step" || input.type == "drop" || input.type == "damage" || input.type == "game_control")
  {
    deliverToObject(input, target, name, key, single);
    return;
  }

  // chat from an avatar, heard by the objects in range of the avatar
  const QString text = World::clip(input.text);
  QJsonObject entry{{"type", "input"}, {"input", "chat"}, {"channel", input.channel}, {"name", name}, {"text", text}};
  if (input.kind != "say") entry["kind"] = input.kind;
  // the RLV restrictions of the avatar who wears the viewer can block the line, send it on another channel or
  // change its volume
  QString kind = input.kind;
  QString sent = text;   // what the others hear: "..." or a shortened emote under @sendchat
  QVector<int> channels{input.channel};
  if (RlvState* viewer = rlvFor(key))
  {
    const RlvGate::ChatVerdict v = RlvGate::chat(*viewer, input.channel, input.kind, text);
    if (!v.allowed)
    {
      entry["blocked"] = v.reason;
      m_log.log(m_now, entry);
      return;
    }
    if (!v.reason.isEmpty()) entry["changed"] = v.reason;
    if (!v.text.isEmpty())
    {
      sent = v.text;
      entry["sent_text"] = sent;
    }
    kind = v.kind;
    if (!v.redirected.isEmpty())
    {
      channels = v.redirected;
      QJsonArray list;
      for (int c : channels) list << c;
      entry["sent_on"] = list;
    }
    if (kind != input.kind) entry["sent_as"] = kind;
  }
  const double range = kind == "whisper" ? WHISPER_RANGE : (kind == "shout" ? SHOUT_RANGE : SAY_RANGE);
  double t = m_now;
  std::vector<size_t> hearers;
  for (size_t i = 0; i < m_slots.size(); ++i)
  {
    if (!m_objects[size_t(m_slots[i].object)].leftIn.isEmpty()) continue;   // left in another region ("stays")
    float p[3];
    where(m_slots[i].object, p);
    if (distance(p, AVATAR_POSITION) > range) continue;
    m_slots[i].interp->syncTo(m_now);
    if (single) t = m_slots[i].interp->now();
    hearers.push_back(i);
  }
  m_log.log(t, entry);
  for (int channel : channels)
    for (size_t i : hearers) m_slots[i].interp->receive(channel, name, key, sent);
}

// the inputs that go to one object (touch, sit, money, collision, dialog, ...): the checks every one of them
// shares, then the input's own step
void Sandbox::deliverToObject(const SandboxInput& input, int target, const QString& name, const QString& key, bool single)
{
  // a stand input without an object finds the object the avatar sits on
  if (input.type == "stand" && input.object.isEmpty())
  {
    target = -1;
    for (size_t i = 0; i < m_objects.size() && target < 0; ++i)
      for (const Sitter& sitter : m_objects[i].sitters)
        if (sitter.key == key) target = int(i);
    if (target < 0) target = 0;   // not sitting anywhere: the first object says so
  }
  QJsonObject entry{{"type", "input"}, {"input", input.type}, {"name", name}};
  if (target < 0)
  {
    entry["error"] = "There is no object named \"" + World::clip(input.object) + "\".";
    m_log.log(m_now, entry);
    return;
  }
  Object& o = m_objects[size_t(target)];
  for (int i = 0; i < o.slotCount; ++i) m_slots[size_t(o.firstSlot + i)].interp->syncTo(m_now);
  const double t = single ? m_slots[0].interp->now() : m_now;
  if (m_tag) entry["object"] = o.spec.name;
  if (o.taken)
  {
    entry["error"] = "The object is in an inventory (taken); rez it first.";
    m_log.log(t, entry);
    return;
  }
  if (o.dead)
  {
    entry["error"] = "The object was deleted with llDie.";
    m_log.log(t, entry);
    return;
  }
  ObjectInput in{input, o, target, entry, t, name, key};
  if (input.type == "touch") return inputTouch(in);
  if (input.type == "control") return inputControl(in);
  if (input.type == "damage") return inputDamage(in);
  if (input.type == "game_control") return inputGameControl(in);
  if (input.type == "drop") return inputDrop(in);
  if (input.type == "sit") return inputSit(in);
  if (input.type == "stand") return inputStand(in);
  if (input.type == "money") return inputMoney(in);
  if (input.type == "collision") return inputCollision(in);
  if (input.type == "land_collision") return inputLandCollision(in);
  if (input.type == "moving") return inputMoving(in);
  if (input.type == "at_target") return inputAtTarget(in);
  if (input.type == "not_at_target") return inputNotAtTarget(in);
  if (input.type == "step") return inputStep(in);
  if (input.type == "email") return inputEmail(in);
  if (input.type == "remote_data") return inputRemoteData(in);
  if (input.type == "changed") return inputChanged(in);
  if (input.type == "attach") return inputAttach(in);
  if (input.type == "detach") return inputDetach(in);
  inputDialogAnswer(in);
}

// the "touch" input on one object (deliverToObject)
void Sandbox::inputTouch(ObjectInput& in)
{
  const SandboxInput& input = in.input;
  Object& o = in.o;
  const int target = in.target;
  QJsonObject& entry = in.entry;
  const double t = in.t;
  const QString& name = in.name;
  const QString& key = in.key;
  // the scripts of the touched prim that handle touch_start get it; when none does, the root's
  // scripts get it (Second Life passes touches on to the root prim)
  const int link = input.link > 0 ? input.link : 1;
  if (input.link > 0) entry["link"] = input.link;
  if (link > o.spec.prims)
  {
    entry["error"] = QString("The object has %1 prim(s); there is no link %2.").arg(o.spec.prims).arg(link);
    m_log.log(t, entry);
    return;
  }
  if (input.hold > 0.0) entry["hold"] = input.hold;
  if (input.hasTouchHit)
  {
    const TouchHit& h = input.touchHit;
    entry["face"] = h.face;
    entry["st"] = QJsonArray{rnd5(h.st[0]), rnd5(h.st[1])};
  }
  // the RLV restrictions of the avatar who wears the viewer can stop the touch
  const QString blocked = rlvBlocksTouch(key, target);
  if (!blocked.isEmpty())
  {
    entry["blocked"] = blocked;
    m_log.log(t, entry);
    return;
  }
  if (!input.alsoTouching.empty())
  {
    QStringList names{name};
    for (const auto& other : input.alsoTouching) names << toucherName(other);
    entry["touchers"] = names.join(", ");
  }
  m_log.log(t, entry);
  SandboxInput first = input;
  first.object = o.spec.name;
  first.link = link;
  first.start = t;
  touchPhase(first, t);
  return;
}

// the "control" input on one object (deliverToObject)
void Sandbox::inputControl(ObjectInput& in)
{
  const SandboxInput& input = in.input;
  Object& o = in.o;
  QJsonObject& entry = in.entry;
  const double t = in.t;
  const QString& key = in.key;
  // the avatar presses or lets go of controls: scripts that took them with permission from this avatar get control()
  entry["id"] = key;
  entry["levels"] = input.levels;
  entry["edges"] = input.edges;
  m_log.log(t, entry);
  for (int i = 0; i < o.slotCount; ++i) m_slots[size_t(o.firstSlot + i)].interp->controlEvent(key, input.levels, input.edges);
  return;
}

// the "damage" input on one object (deliverToObject)
void Sandbox::inputDamage(ObjectInput& in)
{
  const SandboxInput& input = in.input;
  Object& o = in.o;
  QJsonObject& entry = in.entry;
  const double t = in.t;
  const QString& name = in.name;
  const QString& key = in.key;
  // group 4: damage hits the object (every script of it shares the hit, WP-08 task 29); for an attachment the damage hits
  // its wearer, so everything the wearer has on with scripts gets it and the wearer has one health
  entry["id"] = key;
  entry["damage"] = input.damage;
  entry["damage_type"] = input.damageType;
  m_log.log(t, entry);
  const QString wearer = ownerOf(o);
  startHit(-1, t, key, name, key, false, o.spec.attached > 0 ? wearer : o.spec.key, input.damage, input.damageType);
  return;
}

// the "game_control" input on one object (deliverToObject)
void Sandbox::inputGameControl(ObjectInput& in)
{
  const SandboxInput& input = in.input;
  Object& o = in.o;
  QJsonObject& entry = in.entry;
  const double t = in.t;
  const QString& key = in.key;
  // group 4: only scripts in attachments or seats get game_control (the lsl-definitions); the state is kept for llGetGameControlMode*
  entry["id"] = key;
  entry["buttons"] = input.buttons;
  const bool seated = [&]() { for (const Sitter& s : o.sitters) if (s.key == key) return true; return false; }();
  const bool worn = o.spec.attached > 0;
  if (!worn && !seated) entry["note"] = "Not an attachment and nobody sits on it: the lsl-definitions say it gets no game_control; the state is kept.";
  m_log.log(t, entry);
  for (int i = 0; i < o.slotCount; ++i)
    m_slots[size_t(o.firstSlot + i)].interp->gameControlEvent(key, input.mode, input.buttons, input.axes, worn || seated);
  return;
}

// the "drop" input on one object (deliverToObject)
void Sandbox::inputDrop(ObjectInput& in)
{
  const SandboxInput& input = in.input;
  const int target = in.target;
  QJsonObject& entry = in.entry;
  const double t = in.t;
  const QString& key = in.key;
  entry["id"] = key;
  dropInventory(input, target, entry, t);
  return;
}

// the "sit" input on one object (deliverToObject)
void Sandbox::inputSit(ObjectInput& in)
{
  const SandboxInput& input = in.input;
  Object& o = in.o;
  const int target = in.target;
  QJsonObject& entry = in.entry;
  const double t = in.t;
  const QString& name = in.name;
  const QString& key = in.key;
  // an avatar sits on a prim: on its sit target when the prim has one that is free, else just on the prim
  const int link = input.link > 0 ? input.link : 1;
  entry["id"] = key;
  if (input.link > 0) entry["link"] = input.link;
  if (link > o.spec.prims)
  {
    entry["error"] = QString("The object has %1 prim(s); there is no link %2.").arg(o.spec.prims).arg(link);
    m_log.log(t, entry);
    return;
  }
  if (isSitting(key))
  {
    entry["error"] = "The avatar is already sitting.";
    m_log.log(t, entry);
    return;
  }
  if (int(o.sitters.size()) >= MAX_SITTERS)
  {
    entry["error"] = QString("At most %1 avatars sit on one object.").arg(MAX_SITTERS);
    m_log.log(t, entry);
    return;
  }
  if (RlvState* viewer = rlvFor(key))
  {
    float p[3], at[3];
    where(target, p);
    avatarPlace(key, at);
    const RlvGate::Verdict v = RlvGate::sit(*viewer, distance(p, at));
    if (!v.allowed)
    {
      entry["blocked"] = v.reason;
      m_log.log(t, entry);
      return;
    }
  }
  Sitter sitter;
  sitter.key = key;
  sitter.name = name;
  sitter.link = link;
  bool taken = false;
  for (const Sitter& other : o.sitters)
    if (other.onTarget && other.link == link) taken = true;
  sitter.onTarget = o.prims.prim(link, o.spec.prims).sitTargetSet && !taken;
  entry["on_target"] = sitter.onTarget;
  m_log.log(t, entry);
  o.sitters.push_back(sitter);
  for (int i = 0; i < o.slotCount; ++i) m_slots[size_t(o.firstSlot + i)].interp->changedEvent(lc::CHANGED_LINK);
  return;
}

// the "stand" input on one object (deliverToObject)
void Sandbox::inputStand(ObjectInput& in)
{
  const SandboxInput& input = in.input;
  Object& o = in.o;
  QJsonObject& entry = in.entry;
  const double t = in.t;
  const QString& key = in.key;
  entry["id"] = key;
  size_t found = o.sitters.size();
  for (size_t i = 0; i < o.sitters.size(); ++i)
    if (o.sitters[i].key == key) found = i;
  if (found == o.sitters.size())
  {
    entry["error"] = "The avatar is not sitting on the object.";
    m_log.log(t, entry);
    return;
  }
  if (input.name.isEmpty()) entry["name"] = o.sitters[found].name;   // the avatar's name from when it sat down
  if (RlvState* viewer = rlvFor(key))
  {
    const RlvGate::Verdict v = RlvGate::stand(*viewer);
    if (!v.allowed)
    {
      entry["blocked"] = v.reason;
      m_log.log(t, entry);
      return;
    }
  }
  o.sitters.erase(o.sitters.begin() + std::ptrdiff_t(found));
  m_log.log(t, entry);
  for (int i = 0; i < o.slotCount; ++i) m_slots[size_t(o.firstSlot + i)].interp->changedEvent(lc::CHANGED_LINK);
  return;
}

// the "money" input on one object (deliverToObject)
void Sandbox::inputMoney(ObjectInput& in)
{
  const SandboxInput& input = in.input;
  Object& o = in.o;
  QJsonObject& entry = in.entry;
  const double t = in.t;
  const QString& key = in.key;
  // an avatar pays the object: the scripts of the prim paid that have a money event get it; when none has, the
  // root's scripts with one (as touches are passed on); when no script has one, the object cannot be paid
  const int link = input.link > 0 ? input.link : 1;
  entry["id"] = key;
  entry["amount"] = input.amount;
  if (input.link > 0) entry["link"] = input.link;
  if (link > o.spec.prims)
  {
    entry["error"] = QString("The object has %1 prim(s); there is no link %2.").arg(o.spec.prims).arg(link);
    m_log.log(t, entry);
    return;
  }
  std::vector<int> hit;
  for (int pass = 0; pass < 2 && hit.empty(); ++pass)
    for (int i = 0; i < o.slotCount; ++i)
    {
      const Slot& slot = m_slots[size_t(o.firstSlot + i)];
      if (slot.link == (pass == 0 ? link : 1) && slot.interp->handles("money")) hit.push_back(o.firstSlot + i);
    }
  if (hit.empty())
  {
    entry["error"] = "No script of the object has a money event, so it cannot be paid.";
    m_log.log(t, entry);
    return;
  }
  // with balances (the "balance" options) the payer must have the L$; they go to the object's owner
  const QString ownerKey = ownerOf(o);
  if (!m_money.pay(key, ownerKey, input.amount))
  {
    entry["error"] = QString("The avatar has only L$%1, so it cannot pay L$%2.").arg(m_money.balances.value(key)).arg(input.amount);
    m_log.log(t, entry);
    return;
  }
  entry["note"] = m_money.on ? "Simulated L$: the balances changed (see balances); no real L$ moved." : "Simulated: no L$ moved.";
  m_log.log(t, entry);
  for (int i : hit) m_slots[size_t(i)].interp->moneyEvent(key, input.amount);
  return;
}

// the "collision" input on one object (deliverToObject)
void Sandbox::inputCollision(ObjectInput& in)
{
  const SandboxInput& input = in.input;
  Object& o = in.o;
  QJsonObject& entry = in.entry;
  const double t = in.t;
  const QString& name = in.name;
  const QString& key = in.key;
  // second gap list, step 6, part 2: a synthetic collision, the other object/avatar given by name/id (as a
  // touch); no motion model, so this never happens on its own. The scripts of the prim hit that have a
  // collision_start or collision_end handler get it; when none does, the root's (as touches are passed on).
  const int link = input.link > 0 ? input.link : 1;
  entry["id"] = key;
  if (!input.stage.isEmpty()) entry["phase"] = input.stage;
  if (input.link > 0) entry["link"] = input.link;
  if (link > o.spec.prims)
  {
    entry["error"] = QString("The object has %1 prim(s); there is no link %2.").arg(o.spec.prims).arg(link);
    m_log.log(t, entry);
    return;
  }
  // steps 10-12 of the third gap-list run: no "phase" is the continuous collision event (while colliding)
  const QString eventName = input.stage == "start" ? "collision_start" : (input.stage == "end" ? "collision_end" : "collision");
  std::vector<int> hit;
  for (int pass = 0; pass < 2 && hit.empty(); ++pass)
    for (int i = 0; i < o.slotCount; ++i)
    {
      const Slot& slot = m_slots[size_t(o.firstSlot + i)];
      if (slot.link == (pass == 0 ? link : 1) && slot.interp->handles(eventName)) hit.push_back(o.firstSlot + i);
    }
  m_log.log(t, entry);
  const int hitLink = o.spec.prims == 1 ? 0 : link;
  // an avatar of the avatars list collides at its "velocity" (llDetectedVel); anything else at zero
  float velocity[3];
  avatarVelocity(key, velocity);
  for (int i : hit) m_slots[size_t(i)].interp->collisionEvent(key, name, hitLink, eventName, velocity);
  return;
}

// the "land_collision" input on one object (deliverToObject)
void Sandbox::inputLandCollision(ObjectInput& in)
{
  const SandboxInput& input = in.input;
  Object& o = in.o;
  QJsonObject& entry = in.entry;
  const double t = in.t;
  // every script of the object (ground collisions are not tied to one prim); the event name follows "phase"
  const QString eventName = input.stage == "start" ? "land_collision_start" : (input.stage == "end" ? "land_collision_end" : "land_collision");
  entry.remove("name");
  entry["event"] = eventName;
  entry["pos"] = QJsonArray{input.pos[0], input.pos[1], input.pos[2]};
  m_log.log(t, entry);
  for (int i = 0; i < o.slotCount; ++i) m_slots[size_t(o.firstSlot + i)].interp->landCollisionEvent(eventName, input.pos);
  return;
}

// the "moving" input on one object (deliverToObject)
void Sandbox::inputMoving(ObjectInput& in)
{
  const SandboxInput& input = in.input;
  Object& o = in.o;
  QJsonObject& entry = in.entry;
  const double t = in.t;
  const bool end = input.stage == "end";
  entry.remove("name");
  entry["phase"] = input.stage;
  m_log.log(t, entry);
  for (int i = 0; i < o.slotCount; ++i) m_slots[size_t(o.firstSlot + i)].interp->movingEvent(end);
  return;
}

// the "at_target" input on one object (deliverToObject)
void Sandbox::inputAtTarget(ObjectInput& in)
{
  const SandboxInput& input = in.input;
  Object& o = in.o;
  QJsonObject& entry = in.entry;
  const double t = in.t;
  entry.remove("name");
  entry["tnum"] = input.tnum;
  entry["targetpos"] = QJsonArray{input.targetpos[0], input.targetpos[1], input.targetpos[2]};
  entry["ourpos"] = QJsonArray{input.ourpos[0], input.ourpos[1], input.ourpos[2]};
  m_log.log(t, entry);
  for (int i = 0; i < o.slotCount; ++i) m_slots[size_t(o.firstSlot + i)].interp->atTargetEvent(input.tnum, input.targetpos, input.ourpos);
  return;
}

// the "not_at_target" input on one object (deliverToObject)
void Sandbox::inputNotAtTarget(ObjectInput& in)
{
  Object& o = in.o;
  QJsonObject& entry = in.entry;
  const double t = in.t;
  entry.remove("name");
  m_log.log(t, entry);
  for (int i = 0; i < o.slotCount; ++i) m_slots[size_t(o.firstSlot + i)].interp->notAtTargetEvent();
  return;
}

// the "step" input on one object (deliverToObject)
void Sandbox::inputStep(ObjectInput& in)
{
  const SandboxInput& input = in.input;
  Object& o = in.o;
  const int target = in.target;
  QJsonObject& entry = in.entry;
  const double t = in.t;
  // second gap list, step 6, part 3: a simple, deterministic, non-realtime step of the motion model. Not a
  // physics engine: gravity (scaled by llSetBuoyancy) changes velocity, velocity changes position; llApplyImpulse
  // already changed velocity at once, before this step runs. No model yet for llMoveToTarget (a later job), so
  // it fires moving_start/moving_end and checks the scripts' llTarget targets (at_target/not_at_target).
  entry.remove("name");
  entry["dt"] = input.dt;
  if (o.spec.attached > 0)
  {
    entry["note"] = "Worn: the motion model does not apply to an attachment.";
    m_log.log(t, entry);
    return;
  }
  float velocityBefore[3] = {o.velocity[0], o.velocity[1], o.velocity[2]};
  std::vector<int> pathEvents;
  if (o.keyframes.active())
  {
    // third gap list run, step 8: llSetKeyframedMotion moves the object by its frames (linear in place, the turn
    // spread over the frame); a keyframed object does not fall, and its velocity is the frame's speed
    PrimState& rootPrim = m_objects[size_t(rootObject(target))].prims.prim(1, o.spec.prims);
    o.keyframes.advance(input.dt, o.spec.position, rootPrim.rotation, o.velocity);
    entry["keyframed"] = o.keyframes.playing ? "playing" : "paused_or_ended";
    entry["rotation"] = QJsonArray{rnd5(rootPrim.rotation[0]), rnd5(rootPrim.rotation[1]), rnd5(rootPrim.rotation[2]), rnd5(rootPrim.rotation[3])};
  }
  else if (o.character.exists)
  {
    // WP-08: a pathfinding character (llCreateCharacter) is moved by the character model on flat open ground, not by
    // gravity; path_update is raised after this step is logged
    const Pathfinding::Outcome moved = Pathfinding::step(o.character, o.spec.position, input.dt,
      [this](const QString& key, float p[3]) { ObjectDetails d; if (!details(-1, key, d)) return false; for (int i = 0; i < 3; ++i) p[i] = d.position[i]; return true; });
    for (int i = 0; i < 3; ++i) o.velocity[i] = moved.velocity[i];
    if (!moved.note.isEmpty()) entry["character"] = moved.note;
    if (!moved.events.empty())
    {
      QJsonArray raised;
      for (int type : moved.events) raised.append(type);
      entry["path_update"] = raised;
    }
    pathEvents = moved.events;
  }
  else
  {
    const float g = GRAVITY_Z * (1.0f - o.buoyancy);
    o.velocity[2] += g * float(input.dt);
    for (int i = 0; i < 3; ++i) o.spec.position[i] += o.velocity[i] * float(input.dt);
  }
  // step 18: llGetAccel is how much this step changed the velocity, per second (a step of no time keeps the last answer)
  if (input.dt > 0.0)
    for (int i = 0; i < 3; ++i) o.physics.accel[i] = float(double(o.velocity[i] - velocityBefore[i]) / input.dt);
  entry["velocity"] = QJsonArray{rnd5(o.velocity[0]), rnd5(o.velocity[1]), rnd5(o.velocity[2])};
  entry["position"] = QJsonArray{rnd5(o.spec.position[0]), rnd5(o.spec.position[1]), rnd5(o.spec.position[2])};
  m_log.log(t, entry);
  const double speed = std::sqrt(double(o.velocity[0]) * o.velocity[0] + double(o.velocity[1]) * o.velocity[1] +
                                  double(o.velocity[2]) * o.velocity[2]);
  const bool moving = speed > MOVING_SPEED_THRESHOLD;
  if (moving != o.moving)
  {
    o.moving = moving;
    QJsonObject mv{{"type", "moving"}, {"phase", moving ? "start" : "end"},
                   {"note", "Fired by the motion model (second gap list, step 6, part 3), not a manual input."}};
    if (m_tag) mv["object"] = o.spec.name;
    m_log.log(t, mv);
    for (int i = 0; i < o.slotCount; ++i) m_slots[size_t(o.firstSlot + i)].interp->movingEvent(!moving);
  }
  for (int type : pathEvents) pathUpdateToRoot(target, type);
  // third gap list run, step 2: the scripts' llTarget targets are checked against the new position (the events show
  // in the scripts' own log entries, as for a manual at_target input)
  for (int i = 0; i < o.slotCount; ++i) m_slots[size_t(o.firstSlot + i)].interp->checkTargets(o.spec.position);
  // step 18: the same for the rotation targets of llRotTarget, against the root prim's rotation
  {
    const PrimState& rootRot = m_objects[size_t(rootObject(target))].prims.prim(1, o.spec.prims);
    for (int i = 0; i < o.slotCount; ++i) m_slots[size_t(o.firstSlot + i)].interp->checkRotTargets(rootRot.rotation);
  }
  return;
}

// the "email" input on one object (deliverToObject)
void Sandbox::inputEmail(ObjectInput& in)
{
  const SandboxInput& input = in.input;
  Object& o = in.o;
  QJsonObject& entry = in.entry;
  const double t = in.t;
  // an email arrives in the object's mailbox; a script takes it out with llGetNextEmail
  entry.remove("name");
  Email mail;
  mail.time = QString::number(m_region.unixStart + qint64(std::floor(t)));
  mail.address = input.address.isEmpty() ? QString(DEFAULT_EMAIL_SENDER) : input.address;
  mail.subject = input.subject;
  mail.message = input.body;
  entry["address"] = World::clip(mail.address);
  entry["subject"] = World::clip(mail.subject);
  if (int(o.mail.size()) >= World::MAX_MAILBOX)
  {
    entry["error"] = QString("The object's mailbox is full (%1 emails); a script takes them out with llGetNextEmail.").arg(World::MAX_MAILBOX);
    m_log.log(t, entry);
    return;
  }
  o.mail.push_back(mail);
  entry["waiting"] = int(o.mail.size());
  m_log.log(t, entry);
  return;
}

// the "remote_data" input on one object (deliverToObject)
void Sandbox::inputRemoteData(ObjectInput& in)
{
  const SandboxInput& input = in.input;
  Object& o = in.o;
  QJsonObject& entry = in.entry;
  const double t = in.t;
  // remote data (XML-RPC, deprecated): nothing comes over the network. A request goes to the script of the object that
  // has an open channel (llOpenRemoteDataChannel); a reply answers a message that a script sent with llSendRemoteData.
  entry.remove("name");
  const bool reply = input.kind == "reply";
  entry["kind"] = input.kind;
  const QString sender = input.address.isEmpty() ? QString(REMOTE_IP) : input.address;
  entry["sender"] = World::clip(sender);
  entry["idata"] = input.idata;
  entry["sdata"] = World::clip(input.text);
  QString message = input.id;
  if (!reply && message.isEmpty()) message = QString("c0de0000-0000-4000-8000-%1").arg(++m_requestCounter, 12, 10, QChar('0'));
  bool delivered = false;
  if (reply)
  {
    for (int i = o.slotCount - 1; i >= 0 && !delivered; --i)
    {
      Interpreter* interp = m_slots[size_t(o.firstSlot + i)].interp.get();
      const QString id = message.isEmpty() ? interp->newestRemoteSent() : message;
      if (id.isEmpty() || !interp->hasRemoteSent(id)) continue;
      message = id;
      delivered = interp->remoteDataReply(id, sender, input.idata, input.text);
    }
    if (!delivered) entry["error"] = message.isEmpty() ? QString("No script of the object has sent a message with llSendRemoteData.")
                                                       : QString("No script of the object sent this message with llSendRemoteData.");
  }
  else
  {
    for (int i = 0; i < o.slotCount && !delivered; ++i)
      delivered = m_slots[size_t(o.firstSlot + i)].interp->remoteDataRequest(input.channelKey, message, sender, input.idata, input.text);
    if (!delivered) entry["error"] = input.channelKey.isEmpty()
        ? QString("No script of the object has an open channel; a script opens one with llOpenRemoteDataChannel.")
        : QString("No script of the object has this channel open.");
  }
  if (!message.isEmpty()) entry["message"] = message;
  m_log.log(t, entry);
  return;
}

// the "changed" input on one object (deliverToObject)
void Sandbox::inputChanged(ObjectInput& in)
{
  const SandboxInput& input = in.input;
  Object& o = in.o;
  const int target = in.target;
  QJsonObject& entry = in.entry;
  const double t = in.t;
  // every script of the object gets changed(flags), as in Second Life
  entry["change"] = input.change;
  // a region change, teleport to another region or region restart frees the object's URLs (Second Life wiki, LSL http server)
  if (input.change & (0x100 | 0x200 | 0x400))
  {
    const int released = releaseObjectUrls(target);
    if (released > 0) entry["urls_released"] = released;
  }
  m_log.log(t, entry);
  for (int i = 0; i < o.slotCount; ++i) m_slots[size_t(o.firstSlot + i)].interp->changedEvent(input.change);
  return;
}

// the "attach" input on one object (deliverToObject)
void Sandbox::inputAttach(ObjectInput& in)
{
  const SandboxInput& input = in.input;
  Object& o = in.o;
  QJsonObject& entry = in.entry;
  const double t = in.t;
  int point = input.point > 0 ? input.point : (o.spec.attached > 0 ? o.spec.attached : 1);
  point = qBound(1, point, MAX_ATTACH_POINT);
  entry["point"] = point;
  const bool already = o.spec.attached > 0;
  if (RlvState* viewer = !already ? rlvFor(o.spec.ownerKey) : nullptr)
  {
    const RlvGate::Verdict v = RlvGate::attach(*viewer, point);
    if (!v.allowed)
    {
      entry["blocked"] = v.reason;
      m_log.log(t, entry);
      return;
    }
  }
  o.spec.attached = point;
  if (!already) o.attachOrder = ++m_attachCounter;
  if (already) entry["note"] = "The object was already attached; only its point changed.";
  m_log.log(t, entry);
  if (!already)
    for (int i = 0; i < o.slotCount; ++i)
      m_slots[size_t(o.firstSlot + i)].interp->attachEvent(m_slots[size_t(o.firstSlot + i)].world->ownerKey());
  return;
}

// the "detach" input on one object (deliverToObject)
void Sandbox::inputDetach(ObjectInput& in)
{
  Object& o = in.o;
  QJsonObject& entry = in.entry;
  const double t = in.t;
  if (o.spec.attached <= 0)
  {
    entry["error"] = "The object is not attached.";
    m_log.log(t, entry);
    return;
  }
  if (RlvState* viewer = wearerRlv(o))
  {
    const RlvGate::Verdict v = RlvGate::detach(*viewer, o.spec.key, o.spec.attached);
    if (!v.allowed)
    {
      entry["blocked"] = v.reason;
      m_log.log(t, entry);
      return;
    }
  }
  // it is dropped where the avatar stands
  o.spec.attached = 0;
  for (int i = 0; i < 3; ++i) o.spec.position[i] = AVATAR_POSITION[i];
  m_log.log(t, entry);
  for (int i = 0; i < o.slotCount; ++i) m_slots[size_t(o.firstSlot + i)].interp->attachEvent(NULL_KEY);
  return;
}

// the "dialog" and "textbox" inputs on one object: a button press or a typed answer (deliverToObject)
void Sandbox::inputDialogAnswer(ObjectInput& in)
{
  const SandboxInput& input = in.input;
  Object& o = in.o;
  const int target = in.target;
  QJsonObject& entry = in.entry;
  const double t = in.t;
  const QString& name = in.name;
  const QString& key = in.key;
// dialog: the avatar presses a button; the button text is said on the dialog's channel.
// textbox: the avatar types text into the object's newest llTextBox; it is said on that channel
const bool answersTextBox = input.type == "textbox";
const QJsonObject& newest = answersTextBox ? o.textBox : o.dialog;
if (newest.isEmpty())
{
  entry["error"] = answersTextBox ? "The object has not shown a text box (llTextBox), so there is nothing to answer."
                                  : "The object has not shown a dialog, so there is no button to press.";
  m_log.log(t, entry);
  return;
}
// the press answers the dialog shown to this avatar, as in Second Life, not the object's newest one when that went
// to someone else (OpenCollar stress test, 6 Dec 2026, item 3)
const QHash<QString, QJsonObject>& byAvatar = answersTextBox ? o.textBoxTo : o.dialogTo;
const QJsonObject shown = byAvatar.value(key.toLower());
if (shown.isEmpty())
{
  entry["error"] = QString(answersTextBox ? "The object showed no text box to %1 (its newest one went to %2), so there is nothing to answer."
                                          : "The object showed no dialog to %1 (its newest one went to %2), so there is no button to press.")
                     .arg(name.isEmpty() ? QStringLiteral("this avatar") : name, newest.value("to").toString());
  m_log.log(t, entry);
  return;
}
const int channel = shown.value("channel").toInt();
const QString button = World::clip(input.text);
entry["channel"] = channel;
entry["text"] = button;
m_log.log(t, entry);
// the sandbox lets the object that showed the dialog hear the answer at any distance, and every
// other object within say range of the avatar on that channel
for (Slot& slot : m_slots)
{
  float p[3];
  where(slot.object, p);
  if (slot.object != target && distance(p, AVATAR_POSITION) > SAY_RANGE) continue;
  slot.interp->syncTo(m_now);
  slot.interp->receive(channel, name, key, button);
}
}


QString Sandbox::rlvBlocksTouch(const QString& toucher, int target) const
{
  RlvState* viewer = rlvFor(toucher);
  if (!viewer) return QString();
  const Object& o = m_objects[size_t(target)];
  RlvGate::TouchTarget tt;
  tt.key = o.spec.key;
  tt.attachPoint = o.spec.attached;
  tt.wearer = ownerOf(o);
  tt.wornBySelf = o.spec.attached > 0 && tt.wearer == toucher;
  float p[3], at[3];
  where(target, p);
  avatarPlace(toucher, at);
  tt.distance = tt.wornBySelf ? 0.0 : distance(p, at);
  const RlvGate::Verdict v = RlvGate::touch(*viewer, tt);
  return v.allowed ? QString() : v.reason;
}

void Sandbox::deliverCross(const SandboxInput& input)
{
  // 15 Dec 2026 (the owner's measurements, sltiming.h): the owner crosses into the next region, and the sandbox's one
  // region is always where the owner is, so every object of the test goes along (worn objects and a vehicle do in Second
  // Life). The scripts run nothing for "pause" seconds (their events wait), then every script gets changed(CHANGED_REGION);
  // llGetRegionName and llGetRegionCorner answer the new region, the objects' URLs are released and OBJECT_SCRIPT_TIME
  // starts high again.
  const double t = m_slots.size() == 1 ? qMax(m_now, m_slots[0].interp->now()) : m_now;
  const QString from = m_region.name;
  QString to = input.region;
  if (to.isEmpty()) to = from == QLatin1String("Next Region") ? QStringLiteral("Sandbox") : QStringLiteral("Next Region");
  m_region.name = to;
  // the next region to the east (to the west at the edge of the grid)
  m_region.corner[0] = m_region.corner[0] + 2.0f * RegionSettings::SIZE > 16777216.0f ? m_region.corner[0] - RegionSettings::SIZE
                                                                                      : m_region.corner[0] + RegionSettings::SIZE;
  const double resume = qMin(t + input.pause, MAX_TIME);
  QJsonObject entry{{"type", "input"}, {"input", "cross"}, {"from_region", from}, {"region", to}, {"pause", input.pause},
                    {"note", input.teleport ? "Simulated teleport: the scripts wait, then get changed(CHANGED_REGION | CHANGED_TELEPORT)."
                                            : "Simulated region crossing: the scripts wait, then get changed(CHANGED_REGION)."}};
  if (input.teleport) entry["teleport"] = true;
  // OpenCollar test round 3 (19 Dec 2026): a rezzed "stays" object is left in the region the owner leaves (it gets no
  // changed event, keeps its URLs and is out of reach of the owner's chat), and is back in reach when the owner returns
  QJsonArray left, back;
  for (Object& o : m_objects)
  {
    if (o.gone() || !o.spec.stays || o.spec.attached > 0) continue;
    if (o.leftIn.isEmpty())
    {
      o.leftIn = from;
      left.append(o.spec.name);
    }
    else if (o.leftIn == to)
    {
      o.leftIn.clear();
      back.append(o.spec.name);
    }
  }
  if (!left.isEmpty()) entry["left_behind"] = left;
  if (!back.isEmpty()) entry["back_in_reach"] = back;
  int released = 0;
  for (size_t i = 0; i < m_objects.size(); ++i)
    if (!m_objects[i].gone() && !m_objects[i].spec.stays) released += releaseObjectUrls(int(i));
  if (released > 0) entry["urls_released"] = released;
  m_log.log(t, entry);
  for (int i : orderedSlots())
  {
    Interpreter& interp = *m_slots[size_t(i)].interp;
    const Object& o = m_objects[size_t(m_slots[size_t(i)].object)];
    if (o.gone() || o.spec.stays) continue;
    interp.syncTo(t);
    interp.crossRegion(resume, input.teleport ? 0x300 : 0x100);
  }
}

void Sandbox::deliverRelog(const SandboxInput& input)
{
  // 18 Dec 2026, the owner's third chat log: a locked cuff said "removed while locked" right after each relog, with no
  // detach before. The owner logs out: the objects the owner wears leave with the owner (their scripts get no events and
  // their timers wait), the owner is not in the region (llGetAgentSize ZERO_VECTOR, llKey2Name "", llGetAgentInfo 0,
  // not in llGetAgentList). With "detach_event" the worn scripts first get attach(NULL_KEY), as scripts should expect
  // (the Second Life wiki: it no longer happens at a logout). After "offline" seconds the owner logs in again
  // (deliverLogin): on_rez, then attach(owner), as at a login in Second Life (the wiki's event order).
  const double t = m_slots.size() == 1 ? qMax(m_now, m_slots[0].interp->now()) : m_now;
  QJsonObject entry{{"type", "input"}, {"input", "relog"}, {"offline", input.offline}, {"detach_event", input.detachEvent},
                    {"name_wait", input.nameWait}};
  if (ownerAwayAt(t))
  {
    entry["error"] = "The owner is logged out already.";
    m_log.log(t, entry);
    return;
  }
  m_relogObjects.clear();
  for (size_t i = 0; i < m_objects.size(); ++i)
  {
    const Object& o = m_objects[i];
    if (!o.gone() && o.spec.attached > 0 && ownerOf(o) == QLatin1String(OWNER_KEY)) m_relogObjects.push_back(int(i));
  }
  entry["worn"] = int(m_relogObjects.size());
  entry["note"] = input.detachEvent ? QStringLiteral("Simulated logout: the worn scripts get attach(NULL_KEY) while the owner is leaving, then stop until the login.")
                                    : QStringLiteral("Simulated logout: the worn scripts stop until the login (no attach(NULL_KEY), as in Second Life today).");
  // OpenCollar test round 3 (19 Dec 2026): the RLV restrictions live in the viewer, and the viewer closes at a logout,
  // so the owner logs in with none; a script has to set them again (a relay asks its sources with ping). The
  // attach(NULL_KEY) of "detach_event" runs first, while the viewer is still there
  const int heldBefore = m_rlv.restrictions().size();
  if (heldBefore > 0) entry["rlv_cleared"] = heldBefore;
  m_log.log(t, entry);
  m_ownerAwayFrom = t;
  m_ownerAwayUntil = qMin(t + input.offline, MAX_TIME);
  for (int index : m_relogObjects)
  {
    const Object& o = m_objects[size_t(index)];
    for (int k = 0; k < o.slotCount; ++k)
    {
      Interpreter& interp = *m_slots[size_t(o.firstSlot + k)].interp;
      interp.syncTo(t);
      if (input.detachEvent)
      {
        interp.attachEvent(NULL_KEY);
        interp.runQueue();
      }
      interp.dropQueue();   // what was waiting is lost with the logout
      interp.setAway(true, t);
    }
  }
  m_rlv.reset();
  SandboxInput login;
  login.type = "relog_login";
  login.at = m_ownerAwayUntil;
  login.nameWait = input.nameWait;
  schedule(login);
}

void Sandbox::deliverLogin(const SandboxInput& input)
{
  const double t = qMax(m_now, input.at);
  m_namesFrom = t;
  m_namesUntil = qMin(t + input.nameWait, MAX_TIME);
  m_log.log(t, QJsonObject{{"type", "input"}, {"input", "relog_login"}, {"worn", int(m_relogObjects.size())},
                           {"note", QString("Simulated login: the worn scripts get on_rez, then attach(owner); for %1 s avatar names are \"\" "
                                            "(llKey2Name, llGetDisplayName, llGetUsername), as in Second Life just after a login.").arg(input.nameWait)}});
  for (int index : m_relogObjects)
  {
    const Object& o = m_objects[size_t(index)];
    if (o.gone()) continue;
    for (int k = 0; k < o.slotCount; ++k)
    {
      Interpreter& interp = *m_slots[size_t(o.firstSlot + k)].interp;
      interp.setAway(false, t);   // on_rez
      interp.attachEvent(QString(OWNER_KEY));
    }
  }
  m_relogObjects.clear();
}

} // namespace lsl
