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

#include <cmath>

#include "rlvbehaviours.h"
#include "utf8cut.h"

namespace
{
  // an answer is one chat line of at most MAX_REPLY_BYTES UTF-8 bytes, cut between whole characters
  QString cutReply(const QString& text) { return Utf8Cut::prefix(text, RlvState::MAX_REPLY_BYTES); }

  const QString NULL_KEY = QStringLiteral("00000000-0000-0000-0000-000000000000");

  // @getattach from the worn points: one digit per point of the mode's list (index = the LSL point number,
  // 0 is "none" and never worn), or for a point name as option its one digit, empty for a name that is none of them
  QString attachAnswer(const QSet<int>& worn, const QString& option, Rlv::Mode mode)
  {
    const QStringList& names = Rlv::attachmentPoints(mode);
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

  using Folder = RlvState::SharedFolder;
  using Item = RlvState::SharedItem;

  bool hidden(const Folder& f) { return f.name.startsWith(QLatin1Char('.')); }

  // the folder at a path below #RLV ("" is #RLV itself), as RLVa's RlvInventory::getSharedFolder walks it: each
  // part finds a folder with that name (without regard to case), else the first folder not starting with "." whose
  // name contains the part; nullptr when there is none
  template <typename F>
  F* findPath(F& root, const QString& path)
  {
    F* at = &root;
    for (const QString& raw : path.split(QLatin1Char('/'), Qt::SkipEmptyParts))
    {
      const QString part = raw.trimmed();
      F* next = nullptr;
      F* partial = nullptr;
      for (auto& child : at->folders)
      {
        if (child.name.compare(part, Qt::CaseInsensitive) == 0) { next = &child; break; }
        if (!partial && !child.name.startsWith(QLatin1Char('.')) && child.name.contains(part, Qt::CaseInsensitive)) partial = &child;
      }
      if (!next) next = partial;
      if (!next) return nullptr;
      at = next;
    }
    return at;
  }

  // counts the items and the worn items of a folder, with its sub-folders when deep
  void countItems(const Folder& f, bool deep, int& items, int& worn)
  {
    for (const Item& i : f.items) { ++items; if (i.worn) ++worn; }
    if (deep)
      for (const Folder& c : f.folders) countItems(c, true, items, worn);
  }

  // one digit of @getinvworn: 0 no items, 1 none worn, 2 some worn, 3 all worn
  QChar wornDigit(int items, int worn)
  {
    if (items == 0) return QLatin1Char('0');
    if (worn == 0) return QLatin1Char('1');
    return worn == items ? QLatin1Char('3') : QLatin1Char('2');
  }

  // the two digits of a folder: its own items, then the items of all its sub-folders (as Kokua answered:
  // "|03,Sub|30" for a folder whose only item, worn, is in Sub)
  QString wornCode(const Folder& f)
  {
    int own = 0, ownWorn = 0, sub = 0, subWorn = 0;
    countItems(f, false, own, ownWorn);
    for (const Folder& c : f.folders) countItems(c, true, sub, subWorn);
    return QString(wornDigit(own, ownWorn)) + wornDigit(sub, subWorn);
  }

  // every folder below root whose name contains all parts (case-insensitive), depth first, as paths. As RLVa's
  // RlvCriteriaCategoryCollector: a folder whose name starts with "." or "~" never matches, but the folders inside
  // it are still searched.
  void findFolders(const Folder& f, const QString& path, const QStringList& parts, QStringList& out)
  {
    for (const Folder& c : f.folders)
    {
      const QString here = path.isEmpty() ? c.name : path + QLatin1Char('/') + c.name;
      bool match = !c.name.isEmpty() && !c.name.startsWith(QLatin1Char('.')) && !c.name.startsWith(QLatin1Char('~'));
      for (const QString& part : parts)
        if (match && !c.name.contains(part, Qt::CaseInsensitive)) match = false;
      if (match) out << here;
      findFolders(c, here, parts, out);
    }
  }

  // the paths of the folders that hold an item for which pick() is true, depth first
  template <typename P>
  void pathsOf(const Folder& f, const QString& path, P pick, QStringList& out)
  {
    for (const Item& i : f.items)
      if (pick(i)) { if (!out.contains(path)) out << path; break; }
    for (const Folder& c : f.folders) pathsOf(c, path.isEmpty() ? c.name : path + QLatin1Char('/') + c.name, pick, out);
  }

  // every item of a folder (and its sub-folders when deep), for force commands
  void itemsOf(Folder& f, bool deep, std::vector<Item*>& out)
  {
    for (Item& i : f.items) out.push_back(&i);
    if (deep)
      for (Folder& c : f.folders) itemsOf(c, true, out);
  }

  void allItems(Folder& f, std::vector<Item*>& out) { itemsOf(f, true, out); }

  // the folder that holds an item for which pick() is true
  template <typename P>
  Folder* folderOf(Folder& f, P pick)
  {
    for (const Item& i : f.items)
      if (pick(i)) return &f;
    for (Folder& c : f.folders)
      if (Folder* found = folderOf(c, pick)) return found;
    return nullptr;
  }

  // checks a folder before it is taken; counts folders and items
  QString checkFolder(const Folder& f, int depth, int& folders, int& items)
  {
    if (depth > RlvState::MAX_SHARED_DEPTH) return QString("folders go more than %1 levels deep").arg(RlvState::MAX_SHARED_DEPTH);
    for (const Item& i : f.items)
    {
      if (++items > RlvState::MAX_SHARED_ITEMS) return QString("more than %1 items").arg(RlvState::MAX_SHARED_ITEMS);
      if (i.name.isEmpty() || i.name.length() > RlvState::MAX_SHARED_NAME_LENGTH)
        return QString("an item name must be 1 to %1 characters").arg(RlvState::MAX_SHARED_NAME_LENGTH);
      if (i.point < 1 || i.point > 55) return QString("item \"%1\": the point must be an attachment point from 1 to 55").arg(i.name);
      if (!i.object.isEmpty() && !RlvState::validObjectId(i.object)) return QString("item \"%1\": the object is not a valid object id").arg(i.name);
    }
    for (const Folder& c : f.folders)
    {
      if (++folders > RlvState::MAX_SHARED_FOLDERS) return QString("more than %1 folders").arg(RlvState::MAX_SHARED_FOLDERS);
      if (c.name.isEmpty() || c.name.length() > RlvState::MAX_SHARED_NAME_LENGTH || c.name.contains(QLatin1Char('/')) ||
          c.name.contains(QLatin1Char(',')) || c.name.contains(QLatin1Char('|')) || c.name.trimmed() != c.name)
        return QString("a folder name must be 1 to %1 characters, without \"/\", \",\", \"|\" or spaces at the ends").arg(RlvState::MAX_SHARED_NAME_LENGTH);
      const QString problem = checkFolder(c, depth + 1, folders, items);
      if (!problem.isEmpty()) return problem;
    }
    return QString();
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

RlvState::Outcome RlvState::run(const QString& objectId, const Rlv::Command& given, QVector<Reply>& replies, bool& anyChange)
{
  Outcome outcome;
  outcome.command = given;
  // an exception behaviour without a key (@editobj=n): RLVa and Aurora hold it under the null key, Kokua under
  // the empty text it got; it blocks nothing either way (OpenCollar stress test, 6 Dec 2026, item 13)
  const QString nullKey = Rlv::nullKeyNote(given, m_mode);
  Rlv::Command command = given;
  if (!nullKey.isEmpty() && m_mode == Rlv::Mode::Rlva && given.type != Rlv::ParamType::Force) command.option = QString::fromLatin1(Rlv::NULL_KEY_TEXT);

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
      const QString stateKey = entry.stateKey();
      if (m_objects.contains(objectId) && m_objectKeys.value(objectId).contains(stateKey))
      {
        outcome.result = Rlv::Result::Duplicate;
        return outcome;
      }
      // the sandbox's memory guard; Firestorm and Kokua have no such limit (OpenCollar test round 2, gap 2)
      if (m_total >= MAX_RESTRICTIONS)
      {
        outcome.result = Rlv::Result::Failed;
        outcome.reason = QString("the sandbox already holds %1 restrictions, the most it keeps to guard its memory; this is not a viewer limit (Firestorm and Kokua have none)")
                           .arg(MAX_RESTRICTIONS);
        return outcome;
      }
      if (!m_objects.contains(objectId) && m_objects.size() >= MAX_OBJECTS)
      {
        outcome.result = Rlv::Result::Failed;
        outcome.reason = QString("%1 objects already hold restrictions, the most the sandbox keeps to guard its memory; this is not a viewer limit (Firestorm and Kokua have none)")
                           .arg(MAX_OBJECTS);
        return outcome;
      }
      m_objects[objectId].append(entry);
      m_objectKeys[objectId].insert(stateKey);
      if (entry.behaviour == QLatin1String("notify")) m_notifies[objectId] += 1;
      ++m_total;
      m_counts[stateKey] += 1;
      anyChange = true;
      outcome.result = Rlv::Result::Success;
      outcome.reason = nullKey.isEmpty() ? outsideNote(command.behaviour) : nullKey;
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
      // the #RLV folder: @attach, @detach on a folder, @detachme ... are carried out on its items
      if (folderForce(objectId, command, outcome, anyChange)) return outcome;
      outcome.result = Rlv::Result::Retained;
      outcome.reason = QStringLiteral("accepted; force commands are not carried out in the sandbox");
      if (!nullKey.isEmpty()) outcome.reason += QStringLiteral(". ") + nullKey;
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
      // RLVa refuses the debug channel as reply channel (RlvUtil::isValidReplyChannel in Firestorm's source)
      if (m_mode == Rlv::Mode::Rlva && command.channel == 2147483647)
      {
        outcome.result = Rlv::Result::Failed;
        outcome.reason = QStringLiteral("RLVa does not answer on the debug channel 2147483647");
        return outcome;
      }
      Reply reply;
      reply.channel = command.channel;
      if (command.behaviour == QLatin1String("version")) reply.text = Rlv::versionText(true, m_mode);
      else if (command.behaviour == QLatin1String("versionnew")) reply.text = Rlv::versionText(false, m_mode);
      else if (command.behaviour == QLatin1String("versionnum")) reply.text = Rlv::versionNumber(m_mode);
      else if (command.behaviour == QLatin1String("getstatus")) reply.text = status(objectId, command.option, false);
      else if (command.behaviour == QLatin1String("getstatusall")) reply.text = status(objectId, command.option, true);
      else if (command.behaviour == QLatin1String("getcommand"))
      {
        // RLVa: @getcommand[:<part of a name>[;<type>[;<separator>]]], the names alphabetical, joined with ";" unless
        // another separator is given (measured in Firestorm, RLVa 2.4.2, 4 Dec 2026:
        // "showhovertext;showhovertextall;showhovertexthud;showhovertextworld"). Type: empty or any, add, force,
        // reply; another type gives an empty answer, as RLVa answers a failed question.
        const QStringList parts = command.option.split(QLatin1Char(';'));
        const QString part = parts.value(0);
        const QString type = parts.value(1);
        const QString separator = parts.size() >= 3 ? parts.mid(2).join(QLatin1Char(';')) : QStringLiteral(";");
        int wanted = 0;
        bool knownType = true;
        if (type == QLatin1String("add")) wanted = Rlv::AllowAddRemove;
        else if (type == QLatin1String("force")) wanted = Rlv::AllowForce;
        else if (type == QLatin1String("reply")) wanted = Rlv::AllowReply;
        else if (!type.isEmpty() && type != QLatin1String("any")) knownType = false;
        QStringList names;
        if (knownType)
          for (const QString& name : Rlv::behaviourNames(m_mode))
          {
            if (!part.isEmpty() && !name.contains(part)) continue;
            const Rlv::Behaviour* b = Rlv::findBehaviour(name, m_mode);
            if (wanted && (!b || !(b->params & wanted))) continue;
            names << name;
          }
        names.sort();
        names.removeDuplicates();
        reply.text = names.join(separator);
      }
      else if (command.behaviour == QLatin1String("getheightoffset")) reply.text = QStringLiteral("0");
      // the sandbox blacklists nothing, so the number stands alone, as Kokua answered ("2093500", no comma)
      else if (command.behaviour == QLatin1String("versionnumbl")) reply.text = Rlv::versionNumber(m_mode);
      // the zoom limits held now, written as Kokua writes them: 2.000000, or +-1000000.000000 without a limit
      else if (command.behaviour == QLatin1String("getcam_zoommin")) reply.text = QString::number(zoomLimit(false), 'f', 6);
      else if (command.behaviour == QLatin1String("getcam_zoommax")) reply.text = QString::number(zoomLimit(true), 'f', 6);
      else if (command.behaviour == QLatin1String("getcam_zoom"))
      {
        // no camera: zoom 1 (Kokua answered 1.000189 from its real camera), kept inside the limits
        double zoom = 1.0;
        const double max = zoomLimit(true);
        const double min = zoomLimit(false);
        if (zoom > max) zoom = max;
        if (zoom < min) zoom = min;
        reply.text = QString::number(zoom, 'f', 6);
      }
      else if (command.behaviour == QLatin1String("getinv") || command.behaviour == QLatin1String("getinvworn") ||
               command.behaviour == QLatin1String("findfolder") || command.behaviour == QLatin1String("findfolders") ||
               command.behaviour == QLatin1String("getpath") || command.behaviour == QLatin1String("getpathnew"))
        reply.text = folderAnswer(objectId, command);
      else if (command.behaviour == QLatin1String("getsitid"))
      {
        // what the sandbox's avatar sits on; standing, or without a sandbox, the null key
        const QString sitId = m_avatar ? m_avatar->sitId() : QString();
        reply.text = sitId.isEmpty() ? NULL_KEY : sitId;
      }
      else if (command.behaviour == QLatin1String("getgroup")) reply.text = QStringLiteral("none");
      else if (command.behaviour == QLatin1String("getoutfit")) reply.text = Rlv::wornString(Rlv::clothingLayers(m_mode), command.option);
      else if (command.behaviour == QLatin1String("getattach")) reply.text = attachAnswer(wornPoints(), command.option, m_mode);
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
  // RLVa announces a new @notify too, to itself as well: "/notify:2222=add" (measured in Firestorm, RLVa 2.4.2,
  // 4 Dec 2026). Plain RLV mode and the removal of a notification stay unannounced (not measured).
  const bool isNotify = changed.behaviour == QLatin1String("notify");
  if ((isNotify && !(added && m_mode == Rlv::Mode::Rlva)) || !m_objects.contains(objectId) || m_notifies.value(objectId) <= 0) return;
  const QString text = changed.key() + (isNotify ? QStringLiteral("=add") : added ? QStringLiteral("=n") : QStringLiteral("=y"));
  for (const Entry& entry : m_objects.value(objectId))
  {
    if (entry.behaviour != QLatin1String("notify")) continue;
    int channel = 0;
    QString filter;
    if (!parseNotifyOption(entry.option, channel, filter)) continue;
    // the filter is looked for in the whole announced text, option included: "@notify:2222;hud=add" hears its
    // own "/notify:2222;hud=add" (Firestorm, 4 Dec 2026)
    if (!filter.isEmpty() && !text.contains(filter)) continue;
    if (replies.size() >= MAX_REPLIES_PER_LINE) return;
    Reply reply;
    reply.channel = channel;
    reply.text = QStringLiteral("/") + text;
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

double RlvState::zoomLimit(bool max) const
{
  // the most limiting value of every object that holds one: the smallest camzoommax, the largest camzoommin
  const QString name = max ? QStringLiteral("camzoommax") : QStringLiteral("camzoommin");
  bool any = false;
  double limit = 0.0;
  for (auto it = m_objects.constBegin(); it != m_objects.constEnd(); ++it)
    for (const Entry& entry : it.value())
    {
      if (Rlv::canonicalName(entry.behaviour) != name) continue;
      bool ok = false;
      const double value = entry.option.toDouble(&ok);
      if (!ok || !std::isfinite(value)) continue;
      if (!any || (max ? value < limit : value > limit)) limit = value;
      any = true;
    }
  if (!any) return max ? 1000000.0 : -1000000.0;
  return limit;
}

QSet<int> RlvState::wornPoints() const
{
  QSet<int> points = m_avatar ? m_avatar->attachmentPoints() : QSet<int>();
  if (m_hasShared)
  {
    std::vector<Item*> items;
    allItems(const_cast<Folder&>(m_shared), items);
    for (const Item* i : items)
      if (i->worn) points.insert(i->point);
  }
  return points;
}

QString RlvState::folderAnswer(const QString& objectId, const Rlv::Command& command) const
{
  if (!m_hasShared) return QString();
  const QString& b = command.behaviour;
  if (b == QLatin1String("getinv") || b == QLatin1String("getinvworn"))
  {
    const Folder* folder = findPath(m_shared, command.option);
    if (!folder) return QString();
    const bool worn = b == QLatin1String("getinvworn");
    // @getinv: "Sub1,Sub2"; @getinvworn: "|<folder's own code>,Sub1|<code>,Sub2|<code>"
    QStringList parts;
    if (worn) parts << QStringLiteral("|") + wornCode(*folder);
    for (const Folder& c : folder->folders)
      if (!hidden(c)) parts << (worn ? c.name + QStringLiteral("|") + wornCode(c) : c.name);
    return parts.join(QLatin1Char(','));
  }
  if (b == QLatin1String("findfolder") || b == QLatin1String("findfolders"))
  {
    // option: part1&&part2 ...; @findfolders may end with ";<separator>" (a comma by default)
    QString criteria = command.option;
    QString separator = QStringLiteral(",");
    // the RLV specification lets @findfolders end with ";<separator>"; RLVa 2.4.2 does not read it (always a comma)
    if (b == QLatin1String("findfolders") && m_mode == Rlv::Mode::Rlv)
    {
      const int semicolon = criteria.indexOf(QLatin1Char(';'));
      if (semicolon >= 0)
      {
        if (semicolon + 1 < criteria.size()) separator = criteria.mid(semicolon + 1);
        criteria = criteria.left(semicolon);
      }
    }
    const QStringList parts = criteria.split(QStringLiteral("&&"), Qt::SkipEmptyParts);
    if (parts.isEmpty()) return QString();
    QStringList found;
    findFolders(m_shared, QString(), parts, found);
    if (b == QLatin1String("findfolders")) return found.join(separator);
    // @findfolder: the deepest match (the most "/"), the first of those (RlvHandler::onFindFolder)
    QString best;
    int most = -1;
    for (const QString& path : found)
      if (path.count(QLatin1Char('/')) > most) { most = path.count(QLatin1Char('/')); best = path; }
    return best;
  }
  // @getpath / @getpathnew: the folder of this object, or of what is worn on the point named as option
  QStringList found;
  const QString& option = command.option;
  if (option.isEmpty())
    pathsOf(m_shared, QString(), [&](const Item& i) { return i.object == objectId; }, found);
  else
  {
    const int point = Rlv::attachmentPoints(Rlv::Mode::Rlv).indexOf(option.toLower());
    if (point > 0) pathsOf(m_shared, QString(), [&](const Item& i) { return i.worn && i.point == point; }, found);
  }
  if (b == QLatin1String("getpath")) return found.value(0);
  return found.join(QLatin1Char(','));
}

bool RlvState::folderForce(const QString& objectId, const Rlv::Command& command, Outcome& outcome, bool& anyChange)
{
  const QString& b = command.behaviour;
  const QString& option = command.option;
  const int pointNumber = Rlv::attachmentPoints(Rlv::Mode::Rlv).indexOf(option.toLower());
  const bool optionIsPoint = !option.isEmpty() && pointNumber > 0;

  // which command: wear or take off, a folder alone or with its sub-folders, replace what is on the same point
  bool wear = true, deep = false, replace = true, thisFolder = false, me = false, byPoint = false;
  if (b == QLatin1String("attach") || b == QLatin1String("attachoverorreplace")) {}
  else if (b == QLatin1String("attachover")) replace = false;
  else if (b == QLatin1String("attachall") || b == QLatin1String("attachalloverorreplace")) deep = true;
  else if (b == QLatin1String("attachallover")) { deep = true; replace = false; }
  else if (b == QLatin1String("detachall")) { wear = false; deep = true; }
  else if (b == QLatin1String("detach"))
  {
    // @detach=force takes off this object, @detach:<point>=force what is on the point, @detach:<folder>=force the folder
    wear = false;
    if (option.isEmpty()) me = true;
    else if (optionIsPoint) byPoint = true;
  }
  else if (b == QLatin1String("detachme")) { wear = false; me = true; }
  else if (b == QLatin1String("attachthis") || b == QLatin1String("attachthisoverorreplace")) thisFolder = true;
  else if (b == QLatin1String("attachthisover")) { thisFolder = true; replace = false; }
  else if (b == QLatin1String("attachallthis") || b == QLatin1String("attachallthisoverorreplace")) { thisFolder = true; deep = true; }
  else if (b == QLatin1String("attachallthisover")) { thisFolder = true; deep = true; replace = false; }
  else if (b == QLatin1String("detachthis")) { thisFolder = true; wear = false; }
  else if (b == QLatin1String("detachallthis")) { thisFolder = true; wear = false; deep = true; }
  else return false;

  // without a #RLV folder (rlv_folders) the command is retained as before: accepted, not carried out
  if (!m_hasShared) return false;
  outcome.result = Rlv::Result::Retained;

  std::vector<Item*> items;
  QString where;
  if (me)
  {
    std::vector<Item*> all;
    allItems(m_shared, all);
    for (Item* i : all)
      if (!i->object.isEmpty() && i->object == objectId) items.push_back(i);
    where = QStringLiteral("this object");
  }
  else if (byPoint)
  {
    std::vector<Item*> all;
    allItems(m_shared, all);
    for (Item* i : all)
      if (i->point == pointNumber) items.push_back(i);
    where = QStringLiteral("point ") + option;
  }
  else
  {
    Folder* folder = nullptr;
    if (thisFolder && option.isEmpty())
    {
      folder = folderOf(m_shared, [&](const Item& i) { return !i.object.isEmpty() && i.object == objectId; });
      where = QStringLiteral("the folder of this object");
    }
    else if (thisFolder && optionIsPoint)
    {
      folder = folderOf(m_shared, [&](const Item& i) { return i.worn && i.point == pointNumber; });
      where = QStringLiteral("the folder of what is worn on ") + option;
    }
    else
    {
      folder = findPath(m_shared, option);
      if (option.isEmpty()) folder = nullptr;   // a force on #RLV itself is not a folder command
      where = QStringLiteral("#RLV/") + option;
    }
    if (!folder)
    {
      outcome.reason = QStringLiteral("accepted; no shared folder ") + where + QStringLiteral(", so nothing changed");
      return true;
    }
    itemsOf(*folder, deep, items);
    if (items.empty() && !deep && !folder->folders.empty())
    {
      outcome.result = Rlv::Result::Success;
      outcome.reason = QStringLiteral("carried out: ") + where + QStringLiteral(" has no items of its own, only sub-folders; ") +
                       (wear ? QStringLiteral("@attachall") : QStringLiteral("@detachall")) + QStringLiteral(" takes those too (as in Kokua)");
      return true;
    }
  }

  int changedItems = 0;
  for (Item* item : items)
  {
    if (item->worn == wear) continue;
    if (wear && replace)
    {
      // what else is worn on the same point comes off
      std::vector<Item*> all;
      allItems(m_shared, all);
      for (Item* other : all)
        if (other != item && other->worn && other->point == item->point) { other->worn = false; ++changedItems; }
    }
    item->worn = wear;
    ++changedItems;
  }
  if (changedItems > 0) anyChange = true;
  outcome.result = Rlv::Result::Success;
  outcome.reason = QString("carried out on the #RLV folder: %1 item(s) %2 (%3)").arg(changedItems).arg(wear ? "worn" : "taken off", where);
  return true;
}

QString RlvState::setSharedFolders(const SharedFolder& root)
{
  int folders = 0, items = 0;
  const QString problem = checkFolder(root, 0, folders, items);
  if (!problem.isEmpty()) return QStringLiteral("#RLV folder: ") + problem;
  m_shared = root;
  m_shared.name = QStringLiteral("#RLV");
  m_hasShared = true;
  emit changed();
  return QString();
}

void RlvState::clearSharedFolders()
{
  if (!m_hasShared) return;
  m_shared = SharedFolder();
  m_hasShared = false;
  emit changed();
}

void RlvState::removeEntry(const QString& objectId, int index)
{
  QVector<Entry>& list = m_objects[objectId];
  const QString key = list.at(index).stateKey();
  if (list.at(index).behaviour == QLatin1String("notify") && --m_notifies[objectId] <= 0) m_notifies.remove(objectId);
  list.removeAt(index);
  m_objectKeys[objectId].remove(key);
  --m_total;
  if (--m_counts[key] <= 0) m_counts.remove(key);
  if (list.isEmpty())
  {
    m_objects.remove(objectId);
    m_objectKeys.remove(objectId);
    m_notifies.remove(objectId);
  }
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
  m_objectKeys.clear();
  m_notifies.clear();
  m_total = 0;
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
