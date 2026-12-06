/*
 * PinglyMotion Script Lab - LSL interpreter: the world with RLV (step 4)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <vector>

#include <QJsonArray>

#include "interp.h"
#include "rlvworld.h"
#include "scriptlab/rlvbehaviours.h"
#include "scriptlab/rlvstate.h"

namespace lsl
{

RlvWorld::RlvWorld(RlvState& rlv) : m_rlv(rlv) {}

void RlvWorld::ownerSay(double time, const QString& text)
{
  if (!text.startsWith('@'))
  {
    World::ownerSay(time, text);
    return;
  }

  const QString line = clip(text);
  RlvState* target = rlvTarget();
  if (!target)
  {
    // llOwnerSay goes to the object's own owner; the RLV viewer here never sees the line
    log(time, QJsonObject{{"type", "rlv_command"}, {"object", objectKey()}, {"text", line},
                          {"error", "The object belongs to another avatar who wears no RLV viewer here: llOwnerSay goes to its owner, so no viewer gets the line (give that avatar \"rlv\": true in \"avatars\" to let it wear one)."}});
    return;
  }
  if (m_lines >= MAX_RLV_LINES)
  {
    if (m_refused++ == 0)
      log(time, QJsonObject{{"type", "rlv_command"}, {"object", objectKey()}, {"text", line}, {"limit", true},
                            {"error", QString("Too many RLV lines from this script in one run (at most %1, a limit of the sandbox, not of Second Life); this and later ones were not run.").arg(MAX_RLV_LINES)}});
    return;
  }
  ++m_lines;

  // Firestorm's RLVa takes RLV lines from every object the owner owns that says them with llOwnerSay, worn or rezzed
  // (the viewer's chat code; RlvHandler::onGC forgets a rezzed one when it is gone). Objects of other owners never
  // reach this viewer (no target above): they need the relay the avatar wears. A rezzed sender is marked "worn": false
  // and pinglyscript warns (rlv-rezzed); the project owner chose this on 4 December 2026.
  const bool worn = rlvWorn();
  const RlvState::ApplyResult result = target->apply(objectKey(), line, true);
  QJsonObject entry{{"type", "rlv_command"}, {"object", objectKey()}, {"text", line}};
  if (!result.ok())
  {
    entry["error"] = result.error;
    entry["refused"] = true;
    log(time, entry);
    return;
  }

  QJsonArray results;
  for (const RlvState::Outcome& outcome : result.outcomes)
  {
    QJsonObject r{{"command", outcome.command.text}, {"behaviour", outcome.command.behaviour}};
    if (!outcome.command.option.isEmpty()) r["option"] = outcome.command.option;
    r["param"] = outcome.command.param;
    r["type"] = Rlv::paramTypeName(outcome.command.type);
    r["result"] = Rlv::resultName(outcome.result);
    if (!outcome.reason.isEmpty()) r["reason"] = outcome.reason;
    if (outcome.result == Rlv::Result::Failed) entry["refused"] = true;   // pinglyscript: rlv-refused, and no_errors counts it
    results << r;
  }
  // Anafin HUD test, gap 6: each reply comes as the replies option says (default: at once); a lost or late reply says so
  QJsonArray replies;
  std::vector<AnswerPlan> plans;
  for (const RlvState::Reply& reply : result.replies)
  {
    const AnswerPlan plan = nextAnswer(AnswerKind::Rlv);
    QJsonObject r{{"channel", reply.channel}, {"text", reply.text}};
    if (plan.result == "none") r["lost"] = true;
    else if (plan.delay > 0.0) r["delay"] = plan.delay;
    replies << r;
    plans.push_back(plan);
  }
  entry["results"] = results;
  entry["replies"] = replies;
  entry["restrictions"] = int(target->restrictions().size());
  if (!worn) entry["worn"] = false;
  log(time, entry);

  // the viewer answers as the owner; the script hears it as a listen event
  if (m_interpreter)
    for (int i = 0; i < int(result.replies.size()); ++i)
    {
      const RlvState::Reply& reply = result.replies[i];
      const AnswerPlan& plan = plans[size_t(i)];
      if (plan.result == "none") continue;
      if (plan.delay > 0.0) m_interpreter->hearLater(time + plan.delay, reply.channel, reply.text);
      else m_interpreter->hear(reply.channel, QString(), QString(), reply.text);
    }
}

QJsonObject RlvWorld::stateJson(const RlvState& rlv)
{
  QJsonObject answer;
  answer["mode"] = Rlv::modeName(rlv.mode());
  answer["rlv_version"] = Rlv::versionDotted(rlv.mode());

  QJsonObject objects;
  const QMap<QString, QStringList> map = rlv.objects();
  for (auto it = map.constBegin(); it != map.constEnd(); ++it) objects[it.key()] = QJsonArray::fromStringList(it.value());
  answer["objects"] = objects;

  QJsonArray restrictions;
  QJsonObject counts;
  for (const RlvState::Restriction& r : rlv.restrictions())
  {
    QJsonObject entry{{"object", r.object}, {"behaviour", r.behaviour}};
    if (!r.option.isEmpty()) entry["option"] = r.option;
    restrictions << entry;
    const QString key = r.option.isEmpty() ? r.behaviour : r.behaviour + ":" + r.option;
    counts[key] = rlv.count(r.behaviour, r.option);
  }
  answer["restrictions"] = restrictions;
  answer["counts"] = counts;

  QJsonArray actions;
  QJsonArray blocked;
  const QMap<QString, bool> allowed = rlv.actions();
  for (const Rlv::Action& action : Rlv::actions())
  {
    const bool yes = allowed.value(action.id, true);
    actions << QJsonObject{{"id", action.id}, {"label", action.label}, {"allowed", yes}};
    if (!yes) blocked << action.id;
  }
  answer["actions"] = actions;
  answer["blocked"] = blocked;

  answer["behaviours"] = QJsonArray::fromStringList(Rlv::behaviourNames(rlv.mode()));
  QJsonArray rlvaOnly;
  for (const Rlv::Behaviour& behaviour : Rlv::behaviours())
    if (behaviour.dialect == Rlv::Dialect::RlvaOnly) rlvaOnly << behaviour.name;
  answer["rlva_only"] = rlvaOnly;
  QJsonObject recorded;
  const QMap<QString, QString> effects = rlv.recorded();
  for (auto it = effects.constBegin(); it != effects.constEnd(); ++it) recorded[it.key()] = it.value();
  answer["recorded"] = recorded;
  return answer;
}

} // namespace lsl
