/*
 * PinglyMotion Script Lab - RLV restriction state
 *
 * Licence note: per-object command lists, counters, @clear and @getstatus
 * follow RLVa (Firestorm viewer, LGPL 2.1, copyright Kitty Barnett); modified
 * port, see rlvstate.h and CREDITS.md.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "rlvstate.h"

#include "rlvbehaviours.h"
#include "utf8cut.h"

namespace
{
  // an answer is one chat line of at most MAX_REPLY_BYTES UTF-8 bytes, cut between whole characters
  QString cutReply(const QString& text) { return Utf8Cut::prefix(text, RlvState::MAX_REPLY_BYTES); }

  const QString NULL_KEY = QStringLiteral("00000000-0000-0000-0000-000000000000");

  // @getattach from the worn points: one digit per point of Rlv::attachmentPoints() (index = the LSL point number,
  // 0 is "none" and never worn), or for a point name as option its one digit, empty for a name that is none of them
  QString attachAnswer(const QSet<int>& worn, const QString& option)
  {
    const QStringList& names = Rlv::attachmentPoints();
    if (!option.isEmpty())
    {
      const int index = names.indexOf(option);
      if (index < 0) return QString();
      return (index > 0 && worn.contains(index)) ? QStringLiteral("1") : QStringLiteral("0");
    }
    QString text(names.size(), QLatin1Char('0'));
    for (int i = 1; i < names.size(); i++)
      if (worn.contains(i)) text[i] = QLatin1Char('1');
    return text;
  }
}

RlvState::RlvState(QObject* parent) : QObject(parent)
{
}

bool RlvState::validObjectId(const QString& id)
{
  if (id.isEmpty() || id.length() > MAX_OBJECT_ID_LENGTH) return false;
  if (id.trimmed() != id) return false;
  for (const QChar c : id)
  {
    const ushort u = c.unicode();
    const bool ok = (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9') ||
                    u == '-' || u == '_' || u == '.' || u == ' ';
    if (!ok) return false;
  }
  return true;
}

const char* const RlvState::NOT_WORN =
  "The object is not worn: only a worn object sets RLV restrictions or forces something. A rezzed object (furniture, a trap) "
  "talks to a worn relay instead (lsl_run option \"relay\").";

RlvState::ApplyResult RlvState::apply(const QString& objectId, const QString& text, bool worn)
{
  ApplyResult result;
  if (!validObjectId(objectId))
  {
    result.error = QString("Object id must be 1 to %1 characters: letters, digits, \"-\", \"_\", \".\" or space").arg(MAX_OBJECT_ID_LENGTH);
    return result;
  }
  const Rlv::ParseResult parsed = Rlv::parseLine(text);
  if (!parsed.ok())
  {
    result.error = parsed.error;
    return result;
  }

  bool anyChange = false;
  for (const Rlv::Command& command : parsed.commands)
  {
    // the owner's rule (3 December 2026): only a worn object controls RLV; a rezzed one needs a relay. Questions,
    // lifting (=y) and @clear still go through: Kokua answered questions from a box on the ground (test 1).
    if (!worn && (command.type == Rlv::ParamType::Add || command.type == Rlv::ParamType::Force) && Rlv::checkCommand(command, m_mode).isEmpty())
    {
      Outcome refused;
      refused.command = command;
      refused.result = Rlv::Result::Failed;
      refused.reason = NOT_WORN;
      result.outcomes << refused;
      continue;
    }
    result.outcomes << run(objectId, command, result.replies, anyChange);
  }
  if (anyChange) emit changed();
  return result;
}

RlvState::Outcome RlvState::run(const QString& objectId, const Rlv::Command& command, QVector<Reply>& replies, bool& anyChange)
{
  Outcome outcome;
  outcome.command = command;

  const QString problem = Rlv::checkCommand(command, m_mode);
  if (!problem.isEmpty())
  {
    outcome.result = Rlv::Result::Failed;
    outcome.reason = problem;
    return outcome;
  }

  // RLVa refuses an option value of the wrong type (docs/RLV_OPTION_TYPES.md): an add or
  // force fails and changes nothing; a remove finds nothing held under that option, so it
  // is "unset", as in RLVa. The warning says what to write instead.
  const QString badValue = Rlv::optionProblem(command, m_mode);
  if (!badValue.isEmpty())
  {
    outcome.result = command.type == Rlv::ParamType::Remove ? Rlv::Result::Unset : Rlv::Result::Failed;
    outcome.reason = badValue;
    return outcome;
  }

  switch (command.type)
  {
    case Rlv::ParamType::Clear:
    {
      // @clear removes all of this object's restrictions, @clear=<filter> those whose
      // "behaviour[:option]" contains the filter
      const QString filter = command.param;
      QVector<Entry> removed;
      if (m_objects.contains(objectId))
      {
        for (int i = m_objects[objectId].size() - 1; i >= 0; i--)
        {
          if (filter.isEmpty() || m_objects[objectId].at(i).key().contains(filter))
          {
            removed << m_objects[objectId].at(i);
            removeEntry(objectId, i);
            anyChange = true;
            if (!m_objects.contains(objectId)) break;
          }
        }
      }
      // the object's forced values go with it (a sandbox choice, docs/DECISIONS.md)
      for (auto it = m_recordedBy.begin(); it != m_recordedBy.end();)
      {
        const QString key = it.key() + QLatin1Char(':') + m_recorded.value(it.key());
        if (it.value() == objectId && (filter.isEmpty() || key.contains(filter)))
        {
          m_recorded.remove(it.key());
          it = m_recordedBy.erase(it);
          anyChange = true;
        }
        else ++it;
      }
      // the notify entries that are still there hear about what was lifted (oldest first)
      for (int i = removed.size() - 1; i >= 0; i--) notifyChange(objectId, removed.at(i), false, replies);
      outcome.result = Rlv::Result::Success;
      return outcome;
    }

    case Rlv::ParamType::Add:
    {
      const Entry entry{command.behaviour, command.option};
      if (command.behaviour == QLatin1String("notify"))
      {
        int channel = 0;
        QString filter;
        if (!parseNotifyOption(command.option, channel, filter))
        {
          outcome.result = Rlv::Result::Failed;
          outcome.reason = QStringLiteral("@notify needs a channel from 1 to 2147483647 as option (channel 0 is refused), then an optional \";<filter>\"");
          return outcome;
        }
      }
      if (m_objects.contains(objectId))
      {
        for (const Entry& held : m_objects.value(objectId))
          if (held.stateKey() == entry.stateKey()) { outcome.result = Rlv::Result::Duplicate; return outcome; }
        if (m_objects.value(objectId).size() >= MAX_RESTRICTIONS_PER_OBJECT)
        {
          outcome.result = Rlv::Result::Failed;
          outcome.reason = QString("this object already holds %1 restrictions (the most allowed)").arg(MAX_RESTRICTIONS_PER_OBJECT);
          return outcome;
        }
      }
      else if (m_objects.size() >= MAX_OBJECTS)
      {
        outcome.result = Rlv::Result::Failed;
        outcome.reason = QString("%1 objects already hold restrictions (the most allowed)").arg(MAX_OBJECTS);
        return outcome;
      }
      m_objects[objectId].append(entry);
      m_counts[entry.stateKey()] += 1;
      anyChange = true;
      outcome.result = Rlv::Result::Success;
      outcome.reason = outsideNote(command.behaviour);
      notifyChange(objectId, entry, true, replies);
      return outcome;
    }

    case Rlv::ParamType::Remove:
    {
      const QString key = Entry{command.behaviour, command.option}.stateKey();
      if (m_objects.contains(objectId))
      {
        const QVector<Entry>& list = m_objects[objectId];
        for (int i = 0; i < list.size(); i++)
        {
          if (list.at(i).stateKey() == key)
          {
            const Entry lifted = list.at(i);
            removeEntry(objectId, i);
            anyChange = true;
            outcome.result = Rlv::Result::Success;
            notifyChange(objectId, lifted, false, replies);
            return outcome;
          }
        }
      }
      outcome.result = Rlv::Result::Unset;
      return outcome;
    }

    case Rlv::ParamType::Force:
    {
      outcome.result = Rlv::Result::Retained;
      outcome.reason = QStringLiteral("accepted; force commands are not carried out in the sandbox");
      const Rlv::Behaviour* behaviour = Rlv::findBehaviour(command.behaviour, m_mode);
      if (behaviour && behaviour->external)
      {
        // acts outside the sandbox: remember it and say so in the log, change nothing real
        QString option = command.option;
        option.truncate(MAX_RECORDED_LENGTH);
        const QString recordKey = Rlv::canonicalName(command.behaviour);
        if (!m_recorded.contains(recordKey) && m_recorded.size() >= MAX_RECORDED_ENTRIES)
        {
          outcome.result = Rlv::Result::Failed;
          outcome.reason = QString("%1 outside effects are already recorded (the most allowed)").arg(MAX_RECORDED_ENTRIES);
          return outcome;
        }
        // a new or changed value is a change the 3D view can follow
        if (!m_recorded.contains(recordKey) || m_recorded.value(recordKey) != option ||
            m_recordedBy.value(recordKey) != objectId)
          anyChange = true;
        m_recorded.insert(recordKey, option);
        m_recordedBy.insert(recordKey, objectId);
        outcome.reason = QStringLiteral("accepted; ") + behaviour->note;
      }
      return outcome;
    }

    case Rlv::ParamType::Reply:
    {
      Reply reply;
      reply.channel = command.channel;
      if (command.behaviour == QLatin1String("version")) reply.text = Rlv::versionText(true);
      else if (command.behaviour == QLatin1String("versionnew")) reply.text = Rlv::versionText(false);
      else if (command.behaviour == QLatin1String("versionnum")) reply.text = Rlv::versionNumber();
      else if (command.behaviour == QLatin1String("getstatus")) reply.text = status(objectId, command.option, false);
      else if (command.behaviour == QLatin1String("getstatusall")) reply.text = status(objectId, command.option, true);
      else if (command.behaviour == QLatin1String("getcommand"))
      {
        // RLVa: the behaviours this viewer knows whose name contains the option
        for (const QString& name : Rlv::behaviourNames(m_mode))
          if (command.option.isEmpty() || name.contains(command.option)) reply.text += QStringLiteral("/") + name;
      }
      else if (command.behaviour == QLatin1String("getheightoffset")) reply.text = QStringLiteral("0");
      else if (command.behaviour == QLatin1String("versionnumbl")) reply.text = Rlv::versionNumber() + QStringLiteral(",");
      else if (command.behaviour == QLatin1String("getcam_zoommin")) reply.text = QStringLiteral("1");
      else if (command.behaviour == QLatin1String("getsitid"))
      {
        // what the sandbox's avatar sits on; standing, or without a sandbox, the null key
        const QString sitId = m_avatar ? m_avatar->sitId() : QString();
        reply.text = sitId.isEmpty() ? NULL_KEY : sitId;
      }
      else if (command.behaviour == QLatin1String("getgroup")) reply.text = QStringLiteral("none");
      else if (command.behaviour == QLatin1String("getoutfit")) reply.text = Rlv::wornString(Rlv::clothingLayers(), command.option);
      else if (command.behaviour == QLatin1String("getattach"))
        reply.text = m_avatar ? attachAnswer(m_avatar->attachmentPoints(), command.option)
                              : Rlv::wornString(Rlv::attachmentPoints(), command.option);
      else if (command.behaviour.startsWith(QLatin1String("getdebug_")))
        reply.text = m_recorded.value(QStringLiteral("setdebug_") + command.behaviour.mid(9));
      else if (command.behaviour.startsWith(QLatin1String("getenv_")))
        reply.text = m_recorded.value(QStringLiteral("setenv_") + command.behaviour.mid(7));
      else if (Rlv::findBehaviour(command.behaviour, m_mode) &&
               Rlv::findBehaviour(command.behaviour, m_mode)->group == Rlv::Group::Reply)
      {
        // questions about the avatar, inventory and camera: the sandbox has none, so the answer is empty
      }
      else
      {
        outcome.result = Rlv::Result::Failed;
        outcome.reason = QStringLiteral("no answer for this behaviour");
        return outcome;
      }
      reply.text = cutReply(reply.text);
      replies << reply;
      outcome.result = Rlv::Result::Success;
      return outcome;
    }

    case Rlv::ParamType::Invalid:
      break;
  }
  outcome.result = Rlv::Result::Failed;
  outcome.reason = QStringLiteral("bad syntax");
  return outcome;
}

bool RlvState::parseNotifyOption(const QString& option, int& channel, QString& filter)
{
  const int semicolon = option.indexOf(QLatin1Char(';'));
  const QString number = semicolon < 0 ? option : option.left(semicolon);
  if (number.isEmpty() || number.length() > 10) return false;
  qint64 value = 0;
  for (const QChar c : number)
  {
    if (c < QLatin1Char('0') || c > QLatin1Char('9')) return false;
    value = value * 10 + (c.unicode() - '0');
  }
  if (value < 1 || value > 2147483647LL) return false;
  channel = static_cast<int>(value);
  filter = semicolon < 0 ? QString() : option.mid(semicolon + 1);
  return true;
}

void RlvState::notifyChange(const QString& objectId, const Entry& changed, bool added, QVector<Reply>& replies) const
{
  // a change of a notification itself is not announced
  if (changed.behaviour == QLatin1String("notify") || !m_objects.contains(objectId)) return;
  for (const Entry& entry : m_objects.value(objectId))
  {
    if (entry.behaviour != QLatin1String("notify")) continue;
    int channel = 0;
    QString filter;
    if (!parseNotifyOption(entry.option, channel, filter)) continue;
    if (!filter.isEmpty() && !changed.behaviour.contains(filter)) continue;
    if (replies.size() >= MAX_REPLIES_PER_LINE) return;
    Reply reply;
    reply.channel = channel;
    reply.text = QStringLiteral("/") + changed.key() + (added ? QStringLiteral("=n") : QStringLiteral("=y"));
    reply.text = cutReply(reply.text);
    replies << reply;
  }
}

QString RlvState::outsideNote(const QString& behaviour) const
{
  const Rlv::Behaviour* known = Rlv::findBehaviour(behaviour, m_mode);
  return (known && known->external) ? known->note : QString();
}

QString RlvState::status(const QString& objectId, const QString& option, bool all) const
{
  // option: <filter>[;<separator>], the separator is "/" by default
  QString filter = option;
  QString separator = QStringLiteral("/");
  const int semicolon = option.indexOf(QLatin1Char(';'));
  if (semicolon >= 0)
  {
    filter = option.left(semicolon);
    const QString given = option.mid(semicolon + 1);
    if (!given.isEmpty()) separator = given;
  }

  QString text;
  for (auto it = m_objects.constBegin(); it != m_objects.constEnd(); ++it)
  {
    if (!all && it.key() != objectId) continue;
    for (const Entry& entry : it.value())
    {
      if (!filter.isEmpty() && !entry.behaviour.contains(filter)) continue;
      text += separator + entry.key();
      // more characters than bytes allowed: already too long, the caller cuts it
      if (text.length() > MAX_REPLY_BYTES) return text;
    }
  }
  return text;
}

void RlvState::removeEntry(const QString& objectId, int index)
{
  QVector<Entry>& list = m_objects[objectId];
  const QString key = list.at(index).stateKey();
  list.removeAt(index);
  if (--m_counts[key] <= 0) m_counts.remove(key);
  if (list.isEmpty()) m_objects.remove(objectId);
}

bool RlvState::has(const QString& behaviour, const QString& option) const
{
  return count(behaviour, option) > 0;
}

int RlvState::count(const QString& behaviour, const QString& option) const
{
  return m_counts.value(Entry{behaviour, option}.stateKey(), 0);
}

QVector<RlvState::Restriction> RlvState::restrictions() const
{
  QVector<Restriction> list;
  for (auto it = m_objects.constBegin(); it != m_objects.constEnd(); ++it)
    for (const Entry& entry : it.value()) list << Restriction{it.key(), entry.behaviour, entry.option};
  return list;
}

QMap<QString, QStringList> RlvState::objects() const
{
  QMap<QString, QStringList> map;
  for (auto it = m_objects.constBegin(); it != m_objects.constEnd(); ++it)
  {
    QStringList commands;
    for (const Entry& entry : it.value()) commands << entry.key();
    map.insert(it.key(), commands);
  }
  return map;
}

QMap<QString, bool> RlvState::actions() const
{
  QMap<QString, bool> map;
  for (const Rlv::Action& action : Rlv::actions()) map.insert(action.id, true);
  // a restriction with an option is an exception or a limited form, so only plain ones block
  for (const Rlv::Behaviour& behaviour : Rlv::behaviours())
    if (m_counts.value(behaviour.name, 0) > 0)
      for (const QString& id : behaviour.blocks) map.insert(id, false);
  return map;
}

void RlvState::reset()
{
  const bool had = !m_objects.isEmpty() || !m_recorded.isEmpty();
  m_objects.clear();
  m_counts.clear();
  m_recorded.clear();
  m_recordedBy.clear();
  if (had) emit changed();
}

const RlvState::Avatar* RlvState::setAvatar(const Avatar* avatar)
{
  const Avatar* before = m_avatar;
  m_avatar = avatar;
  return before;
}

void RlvState::setMode(Rlv::Mode mode)
{
  if (mode == m_mode) return;
  reset();
  m_mode = mode;
  emit modeChanged();
}
