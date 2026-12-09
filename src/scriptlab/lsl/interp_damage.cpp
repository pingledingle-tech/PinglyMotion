/*
 * PinglyMotion Script Lab - LSL interpreter: damage, health and the game controller events (group 4 of the WP-08 gap job)
 *
 * Moved out of interp.cpp when that file passed about 1200 lines (code review of 8 Dec 2026; docs/DEV.md). How one hit is
 * shared by every script it reaches is in sandbox_damage.cpp; the rules and guesses are in docs/LSL_GAP_FUNCTIONS.md, group 4.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "interp.h"
#include "lsl_constants.h"

namespace lsl
{

QString Interpreter::damageTarget() const
{
  return m_world.attachPoint() > 0 ? m_world.ownerKey() : m_world.objectKey();
}

void Interpreter::damageEvent(const QString& source, const QString& name, double amount, int type, const QString& owner, bool onDamage)
{
  Detected d;
  d.key = source;
  d.owner = owner.isEmpty() ? source : owner;
  d.name = name;
  d.type = source == m_world.ownerKey() ? lc::AGENT : lc::SCRIPTED;
  d.damageEvent = true;
  d.damage = d.originalDamage = float(amount);
  d.damageType = type;
  if (!(onDamage && queueDamage(d))) finishDamage({d});
}

bool Interpreter::queueDamage(const Detected& d)
{
  if (!handles("on_damage")) return false;
  // WP-08 task 33: hits that wait for this script come in one on_damage (the wiki: its number is "the number of damage events
  // pending"), at most MAX_DAMAGE_DETECTED of them (the sandbox's choice, the most llDetected* gives in other events)
  for (auto it = m_queue.rbegin(); it != m_queue.rend(); ++it)
    if (it->name == "on_damage" && it->detected.size() < MAX_DAMAGE_DETECTED)
    {
      it->detected.push_back(d);
      it->args = {Value::integer(qint32(it->detected.size()))};
      return true;
    }
  return queueEvent(Event{"on_damage", {Value::integer(1)}, d.key, d.name, {d}});
}

void Interpreter::endInterruptedDamage()
{
  // a stop or reset inside on_damage: the damage as llAdjustDamage left it is still applied
  if (!m_damageAdjustable) return;
  m_damageAdjustable = false;
  std::vector<Detected> done;
  done.swap(m_damageInFlight);
  finishDamage(done);
}

void Interpreter::finishDamage(const std::vector<Detected>& damage)
{
  std::vector<Detected> local;
  for (const Detected& d : damage)
    if (d.damageHit == 0 || !m_world.damageDone(m_now, d)) local.push_back(d);
  if (!local.empty()) applyDamage(local);
}

// a plain World (one script alone): an attachment's damage hits its wearer's health; an object's health is its PRIM_HEALTH,
// which damage never changes (the wiki, PRIM_HEALTH and OBJECT_HEALTH)
void Interpreter::applyDamage(const std::vector<Detected>& damage)
{
  const bool avatar = m_world.attachPoint() > 0;
  const QString target = damageTarget();
  double before = 0.0, health = 0.0;
  bool died = false;
  if (avatar)
  {
    double total = 0.0;
    for (const Detected& d : damage) total += double(d.damage);
    died = m_world.shared().hitAvatar(target, total, m_now, before, health);
  }
  if (!m_world.logFull())
  {
    QJsonObject entry{{"type", "damage"}, {"target", target}};
    if (avatar)
    {
      entry["health"] = health;
      entry["note"] = "Simulated: the sandbox applies the damage as the lsl-definitions describe it; real Second Life needs a damage-enabled parcel.";
    }
    else entry["note"] = "Simulated: an object's health is its PRIM_HEALTH, which damage does not change (Second Life wiki, PRIM_HEALTH).";
    m_world.log(m_now, entry);
  }
  finalDamage(damage);
  if (died) deathEvent();
}

void Interpreter::finalDamage(const std::vector<Detected>& damage)
{
  if (handles("final_damage"))
    queueEvent(Event{"final_damage", {Value::integer(qint32(damage.size()))}, damage.empty() ? QString() : damage[0].key,
                     damage.empty() ? QString() : damage[0].name, damage});
}

void Interpreter::deathEvent()
{
  queueEvent(Event{"on_death", {}, QString(), QString()});
}

void Interpreter::gameControlEvent(const QString& id, int mode, int buttons, const QList<double>& axes, bool deliver)
{
  SharedState::GameControl& gc = m_world.shared().gameControl[id.toLower()];
  gc.mode = mode;
  gc.buttons = buttons;
  gc.axes = axes;
  if (!deliver) return;
  std::vector<Value> list;
  for (double v : axes) list.push_back(Value::number(float(v)));
  queueEvent(Event{"game_control", {Value::key(id), Value::integer(buttons), Value::makeList(list)}, QString(), QString()});
}

} // namespace lsl
