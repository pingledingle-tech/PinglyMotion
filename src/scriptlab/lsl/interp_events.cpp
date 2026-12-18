/*
 * PinglyMotion Script Lab - LSL interpreter: what reaches a script from outside
 *
 * Inputs and chat it hears, touches, link messages, HTTP and remote data, money, collisions, targets,
 * linkset data, changed and control events. Moved out of interp.cpp when that file passed about 1200 lines
 * again (review of 14 Dec 2026; docs/DEV.md): no line of the code changed. The run, the limits, the
 * variables and the event queue stay in interp.cpp, statements and expressions in interp_eval.cpp.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <cmath>

#include "interp.h"

namespace lsl
{

void Interpreter::addInput(const Input& input)
{
  Input in = input;
  if (!std::isfinite(in.at) || in.at < 0.0) in.at = 0.0;
  auto it = m_inputs.begin();
  while (it != m_inputs.end() && it->at <= in.at) ++it;
  m_inputs.insert(it, in);
}

void Interpreter::hear(int channel, const QString& name, const QString& id, const QString& text)
{
  Input in;
  in.at = m_now;
  in.channel = channel;
  in.name = name;
  in.id = id;
  in.text = text;
  in.viewer = true;
  deliverInput(in);
}

void Interpreter::deliverInput(const Input& input)
{
  const QString name = input.name.isEmpty() ? m_world.ownerName() : input.name;
  const QString id = input.id.isEmpty() ? m_world.ownerKey() : input.id;
  if (input.type == "touch")
  {
    m_world.log(m_now, QJsonObject{{"type", "input"}, {"input", "touch"}, {"name", name}});
    // a click: touch_start, touch and touch_end at once (holding a touch is a Sandbox input)
    touch(id, name, 0, TouchPhase::Start);
    touch(id, name, 0, TouchPhase::Held);
    touch(id, name, 0, TouchPhase::End);
    return;
  }
  const QString text = World::clip(input.text);
  QJsonObject entry{{"type", "input"}, {"input", "chat"}, {"channel", input.channel}, {"name", name}, {"text", text}};
  // OpenCollar test round 2, gap 4: a viewer answer is not a test input (compare took it as the end of the start-up)
  if (input.viewer) entry["from"] = "viewer";
  m_world.log(m_now, entry);
  receive(input.channel, name, id, text);
}

void Interpreter::receive(int channel, const QString& name, const QString& id, const QString& text, quint64 from)
{
  if (m_stopped) return;
  const QString clipped = World::chatClip(text);
  // a copy: queueing never changes the listens, but keep the loop independent of them
  const std::vector<Listen> listens = m_listens;
  for (const Listen& l : listens)
  {
    if (!l.active || l.channel != channel) continue;
    if (!l.name.isEmpty() && l.name != name) continue;
    if (!l.id.isEmpty() && l.id != "00000000-0000-0000-0000-000000000000" && l.id != id) continue;
    if (!l.message.isEmpty() && l.message != clipped) continue;
    queueEvent(Event{"listen", {Value::integer(channel), Value::string(name), Value::key(id), Value::string(clipped)}, QString(), QString(), {}, from});
  }
}

void Interpreter::touch(const QString& id, const QString& name, int link, TouchPhase phase)
{
  touch(std::vector<std::pair<QString, QString>>{{id, name}}, link, phase);
}

void Interpreter::touch(const std::vector<std::pair<QString, QString>>& touchers, int link, TouchPhase phase, const TouchHit& hit)
{
  if (touchers.empty()) return;
  std::vector<Detected> list;   // the touchers and the prim touched
  for (const auto& who : touchers)
  {
    Detected d;
    d.key = d.owner = who.first;
    d.name = who.second;
    d.link = link;
    d.touch = true;
    d.hit = hit;   // every avatar of one touch event hit the same place (the input names one)
    // issue 649: llDetectedPos, llDetectedRot and llDetectedVel are the touching avatar's, as in Second Life (the
    // owner stands at <128, 128, 20>; an avatar of the "avatars" list has its own values); anyone else stays at zero
    ObjectDetails details;
    if (m_world.details(who.first, details) && details.avatar)
    {
      for (int k = 0; k < 3; ++k) { d.position[k] = details.position[k]; d.velocity[k] = details.velocity[k]; }
      for (int k = 0; k < 4; ++k) d.rotation[k] = details.rotation[k];
    }
    list.push_back(d);
  }
  // num_detected is the number of avatars that touch in this event (1 unless the input names more)
  const QString& id = touchers[0].first;
  const QString& name = touchers[0].second;
  const std::vector<Value> args{Value::integer(int(touchers.size()))};
  switch (phase)
  {
    case TouchPhase::Start: queueEvent(Event{"touch_start", args, id, name, list}); break;
    case TouchPhase::Held: queueEvent(Event{"touch", args, id, name, list}); break;
    case TouchPhase::End: queueEvent(Event{"touch_end", args, id, name, list}); break;
  }
}

void Interpreter::attachEvent(const QString& id)
{
  m_scriptKick = m_now;   // OBJECT_SCRIPT_TIME is high after an attach (sltiming.h); a detach counts as well
  queueEvent(Event{"attach", {Value::key(id)}, QString(), QString()});
}

void Interpreter::objectRezEvent(const QString& id)
{
  queueEvent(Event{"object_rez", {Value::key(id)}, QString(), QString()});
}

void Interpreter::linkMessage(int sender, int num, const QString& str, const QString& id, quint64 from)
{
  queueEvent(Event{"link_message", {Value::integer(sender), Value::integer(num), Value::string(str), Value::key(id)}, QString(), QString(), {}, from});
}

void Interpreter::httpResponseEvent(const QString& id, int status, int truncatedAt, const QString& body, double at)
{
  const int HTTP_BODY_TRUNCATED = 0;
  std::vector<Value> metadata;
  if (truncatedAt >= 0) metadata = {Value::integer(HTTP_BODY_TRUNCATED), Value::integer(truncatedAt)};
  const Event event{"http_response", {Value::key(id), Value::integer(status), Value::makeList(metadata), Value::string(body)}, QString(), QString()};
  if (at > m_now) queueLater(at, event);
  else queueEvent(event);
}

void Interpreter::dropExpiredRequests()
{
  m_incoming.erase(std::remove_if(m_incoming.begin(), m_incoming.end(),
                                  [this](const IncomingRequest& r) { return m_now - r.at > HTTP_HEADER_TIMEOUT; }),
                   m_incoming.end());
}

bool Interpreter::httpRequestEvent(const IncomingRequest& request)
{
  dropExpiredRequests();
  int waiting = 0;
  for (const IncomingRequest& r : m_incoming)
    if (m_now - r.at <= HTTP_RESPONSE_TIMEOUT) ++waiting;
  if (waiting >= MAX_PENDING_HTTP) return false;
  m_incoming.push_back(request);
  queueEvent(Event{"http_request", {Value::key(request.id), Value::string(request.method), Value::string(request.body)}, QString(), QString()});
  return true;
}

bool Interpreter::remoteDataRequest(const QString& channel, const QString& message, const QString& sender, int idata, const QString& sdata)
{
  if (m_remoteChannel.isEmpty() || (!channel.isEmpty() && channel != m_remoteChannel)) return false;
  m_remoteReceived.append(message);
  while (m_remoteReceived.size() > MAX_REMOTE_MESSAGES) m_remoteReceived.removeFirst();
  queueEvent(Event{"remote_data", {Value::integer(2), Value::key(m_remoteChannel), Value::key(message), Value::string(sender),
                                   Value::integer(idata), Value::string(sdata)}, QString(), QString()});
  return true;
}

bool Interpreter::remoteDataReply(const QString& message, const QString& sender, int idata, const QString& sdata)
{
  if (!m_remoteSent.contains(message)) return false;
  m_remoteSent.removeAll(message);
  const QString channel = m_remoteSentChannel.take(message);
  queueEvent(Event{"remote_data", {Value::integer(3), Value::key(channel), Value::key(message), Value::string(sender),
                                   Value::integer(idata), Value::string(sdata)}, QString(), QString()});
  return true;
}

void Interpreter::moneyEvent(const QString& id, int amount)
{
  queueEvent(Event{"money", {Value::key(id), Value::integer(amount)}, QString(), QString()});
}

void Interpreter::collisionEvent(const QString& id, const QString& name, int link, const QString& eventName, const float* velocity)
{
  Detected d;   // the other object or avatar in the collision (its position is not simulated); one at a time
  d.key = d.owner = id;
  d.name = name;
  d.link = link;
  if (velocity)
    for (int k = 0; k < 3; ++k) d.velocity[k] = velocity[k];
  queueEvent(Event{eventName, {Value::integer(1)}, id, name, {d}});
}

void Interpreter::landCollisionEvent(const QString& eventName, const float pos[3])
{
  queueEvent(Event{eventName, {Value::vector(pos[0], pos[1], pos[2])}, QString(), QString()});
}

void Interpreter::movingEvent(bool end)
{
  queueEvent(Event{end ? "moving_end" : "moving_start", {}, QString(), QString()});
}

void Interpreter::atTargetEvent(int tnum, const float targetpos[3], const float ourpos[3])
{
  queueEvent(Event{"at_target", {Value::integer(tnum), Value::vector(targetpos[0], targetpos[1], targetpos[2]),
                                  Value::vector(ourpos[0], ourpos[1], ourpos[2])}, QString(), QString()});
}

void Interpreter::notAtTargetEvent()
{
  queueEvent(Event{"not_at_target", {}, QString(), QString()});
}

void Interpreter::pathUpdateEvent(int type)
{
  queueEvent(Event{"path_update", {Value::integer(type), Value::makeList({})}, QString(), QString()});
}

int Interpreter::addTarget(const float pos[3], float range)
{
  static const size_t MAX_TARGETS = 64;
  if (m_targets.size() >= MAX_TARGETS) m_targets.erase(m_targets.begin());   // the oldest goes, so a loop cannot grow it
  TargetEntry t;
  t.handle = m_nextTarget++;
  for (int i = 0; i < 3; ++i) t.pos[i] = pos[i];
  t.range = range;
  m_targets.push_back(t);
  return t.handle;
}

void Interpreter::removeTarget(int handle)
{
  for (size_t i = 0; i < m_targets.size(); ++i)
    if (m_targets[i].handle == handle) { m_targets.erase(m_targets.begin() + long(i)); return; }
}

void Interpreter::checkTargets(const float ourpos[3])
{
  if (m_targets.empty() || stopped() || !running()) return;
  bool reached = false;
  const std::vector<TargetEntry> targets = m_targets;
  for (const TargetEntry& t : targets)
  {
    const double dx = double(ourpos[0]) - t.pos[0], dy = double(ourpos[1]) - t.pos[1], dz = double(ourpos[2]) - t.pos[2];
    if (std::sqrt(dx * dx + dy * dy + dz * dz) > double(t.range)) continue;
    reached = true;
    atTargetEvent(t.handle, t.pos, ourpos);
  }
  if (!reached) notAtTargetEvent();
}

static float rotationAngle(const float a[4], const float b[4])
{
  // the angle between two rotations: 2 * acos(|a . b|) for unit quaternions (a rotation without length is made a unit first)
  const double la = std::sqrt(double(a[0]) * a[0] + double(a[1]) * a[1] + double(a[2]) * a[2] + double(a[3]) * a[3]);
  const double lb = std::sqrt(double(b[0]) * b[0] + double(b[1]) * b[1] + double(b[2]) * b[2] + double(b[3]) * b[3]);
  if (!(la > 0.0) || !(lb > 0.0)) return 0.0f;
  double dot = 0.0;
  for (int i = 0; i < 4; ++i) dot += double(a[i]) * b[i];
  dot = std::fabs(dot) / (la * lb);
  if (dot > 1.0) dot = 1.0;
  return float(2.0 * std::acos(dot));
}

int Interpreter::addRotTarget(const float rot[4], float error)
{
  static const size_t MAX_TARGETS = 64;
  if (m_rotTargets.size() >= MAX_TARGETS) m_rotTargets.erase(m_rotTargets.begin());   // the oldest goes, so a loop cannot grow it
  RotTargetEntry t;
  t.handle = m_nextRotTarget++;
  for (int i = 0; i < 4; ++i) t.rot[i] = rot[i];
  t.error = error;
  m_rotTargets.push_back(t);
  return t.handle;
}

void Interpreter::removeRotTarget(int handle)
{
  for (size_t i = 0; i < m_rotTargets.size(); ++i)
    if (m_rotTargets[i].handle == handle) { m_rotTargets.erase(m_rotTargets.begin() + long(i)); return; }
}

void Interpreter::checkRotTargets(const float ourrot[4])
{
  if (m_rotTargets.empty() || stopped() || !running()) return;
  bool reached = false;
  const std::vector<RotTargetEntry> targets = m_rotTargets;
  for (const RotTargetEntry& t : targets)
  {
    if (rotationAngle(ourrot, t.rot) > t.error) continue;
    reached = true;
    queueEvent(Event{"at_rot_target", {Value::integer(t.handle), Value::rotation(t.rot[0], t.rot[1], t.rot[2], t.rot[3]),
                                       Value::rotation(ourrot[0], ourrot[1], ourrot[2], ourrot[3])}, QString(), QString()});
  }
  if (!reached) queueEvent(Event{"not_at_rot_target", {}, QString(), QString()});
}

void Interpreter::linksetDataEvent(int action, const QString& name, const QString& value)
{
  queueEvent(Event{"linkset_data", {Value::integer(action), Value::string(name), Value::string(value)}, QString(), QString()});
}

void Interpreter::changedEvent(int flags)
{
  if (flags & (0x100 | 0x400)) m_arrivedAt = m_now;   // CHANGED_REGION or CHANGED_TELEPORT: an arrival (llGetSPMaxMemory)
  queueEvent(Event{"changed", {Value::integer(flags)}, QString(), QString()});
}

bool Interpreter::experienceAnswer(const QString& agent, int reason)
{
  if (!m_experienceAsked.removeOne(agent)) return false;
  if (reason == 0) queueEvent(Event{"experience_permissions", {Value::key(agent)}, QString(), QString()});
  else queueEvent(Event{"experience_permissions_denied", {Value::key(agent), Value::integer(reason)}, QString(), QString()});
  return true;
}

void Interpreter::controlEvent(const QString& id, int levels, int edges)
{
  if (m_controls == 0 || !(m_permissions & 0x4) || m_permissionKey.isEmpty() || id != m_permissionKey) return;
  const int l = levels & m_controls, e = edges & m_controls;
  if (l == 0 && e == 0) return;
  queueEvent(Event{"control", {Value::key(id), Value::integer(l), Value::integer(e)}, QString(), QString()});
}

} // namespace lsl
