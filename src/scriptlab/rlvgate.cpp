/*
 * PinglyMotion Script Lab - what the held RLV restrictions stop the avatar from doing
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "rlvgate.h"

#include <QStringList>

#include "rlvbehaviours.h"
#include "rlvstate.h"

namespace RlvGate
{

namespace
{
  // every held restriction of one behaviour (an old name counts as the new one)
  struct Held
  {
    QStringList plainBy;     // objects that hold it without an option
    QStringList options;     // the options held (any object)
    QVector<QString> optionBy;
  };

  Held held(const RlvState& rlv, const QString& behaviour)
  {
    Held h;
    for (const RlvState::Restriction& r : rlv.restrictions())
    {
      if (Rlv::canonicalName(r.behaviour) != behaviour) continue;
      if (r.option.isEmpty())
      {
        if (!h.plainBy.contains(r.object)) h.plainBy << r.object;
      }
      else
      {
        h.options << r.option;
        h.optionBy << r.object;
      }
    }
    return h;
  }

  bool holdsOption(const Held& h, const QString& option) { return h.options.contains(option); }

  QString command(const QString& behaviour, const QString& option = QString())
  {
    return "@" + behaviour + (option.isEmpty() ? QString() : ":" + option) + "=n";
  }

  Verdict blocked(const QString& cmd, const QString& by, const QString& what)
  {
    Verdict v;
    v.allowed = false;
    v.reason = "Blocked by RLV: " + cmd + " (held by " + by + "). " + what;
    return v;
  }

  // the smallest distance any @<behaviour> allows: 1.5 m without an option, else the option
  bool reach(const Held& h, double& limit)
  {
    bool any = false;
    limit = 1e30;
    if (!h.plainBy.isEmpty())
    {
      limit = DEFAULT_REACH;
      any = true;
    }
    for (const QString& o : h.options)
    {
      bool ok = false;
      const double d = o.toDouble(&ok);
      if (!ok || d < 0.0) continue;
      if (d < limit) limit = d;
      any = true;
    }
    return any;
  }

  QString pointName(int point)
  {
    const QStringList& names = Rlv::attachmentPoints();
    return point > 0 && point < names.size() ? names.at(point).toLower() : QString();
  }

  // the object that holds an option, for the reason
  QString holderOf(const Held& h, const QString& option)
  {
    for (int i = 0; i < h.options.size(); ++i)
      if (h.options.at(i) == option) return h.optionBy.at(i);
    return QString();
  }
}

bool isEmote(const QString& text)
{
  return text.startsWith(QLatin1String("/me ")) || text.startsWith(QLatin1String("/me'")) || text == QLatin1String("/me");
}

ChatVerdict chat(const RlvState& rlv, int channel, const QString& kind, const QString& text)
{
  ChatVerdict v;
  v.kind = kind;
  if (channel != 0)
  {
    // @sendchannel=n blocks every channel but 0; @sendchannel:<channel>=n of any object is an exception.
    // @sendchannel_sec=n does the same, but only the exceptions of the object that holds it count.
    // @sendchannel_except is not used here: its meaning differs between the sources (left open, see the PR).
    const QString ch = QString::number(channel);
    const Held plain = held(rlv, QStringLiteral("sendchannel"));
    if (!plain.plainBy.isEmpty() && !holdsOption(plain, ch))
    {
      v.allowed = false;
      v.reason = blocked(command("sendchannel"), plain.plainBy.first(), "The chat on channel " + ch + " was not sent.").reason;
      return v;
    }
    const Held sec = held(rlv, QStringLiteral("sendchannel_sec"));
    for (const QString& object : sec.plainBy)
    {
      bool excepted = false;
      for (const RlvState::Restriction& r : rlv.restrictions())
        if (r.object == object && r.option == ch && (r.behaviour == QLatin1String("sendchannel") || r.behaviour == QLatin1String("sendchannel_sec")))
          excepted = true;
      if (!excepted)
      {
        v.allowed = false;
        v.reason = blocked(command("sendchannel_sec"), object, "The chat on channel " + ch + " was not sent.").reason;
        return v;
      }
    }
    return v;
  }

  // channel 0: an emote may be sent on (@rediremote); other chat may be sent on (@redirchat) or blocked (@sendchat)
  const bool emote = isEmote(text);
  const Held redirect = held(rlv, emote ? QStringLiteral("rediremote") : QStringLiteral("redirchat"));
  if (!redirect.options.isEmpty())
  {
    QStringList shown;
    for (const QString& o : redirect.options)
    {
      bool ok = false;
      const int c = o.toInt(&ok);
      if (ok && c > 0 && !v.redirected.contains(c))
      {
        v.redirected << c;
        shown << o;
      }
    }
    if (!v.redirected.isEmpty())
    {
      v.reason = "Changed by RLV: " + command(emote ? "rediremote" : "redirchat", redirect.options.first()) + " (held by " +
                 redirect.optionBy.first() + "). The line was sent on channel " + shown.join(", ") + " instead of channel 0.";
      return v;
    }
  }
  const Held sendchat = held(rlv, QStringLiteral("sendchat"));
  if (!sendchat.plainBy.isEmpty() && !emote)
  {
    v.allowed = false;
    v.reason = blocked(command("sendchat"), sendchat.plainBy.first(), "The chat was not sent.").reason;
    return v;
  }
  // The specification says an emote still goes through under @sendchat, shortened unless @emote is held; how it
  // is shortened is not measured, so the sandbox sends it whole.

  // the volume: one change, as the specification lists them
  const Held shout = held(rlv, QStringLiteral("chatshout"));
  const Held normal = held(rlv, QStringLiteral("chatnormal"));
  const Held whisper = held(rlv, QStringLiteral("chatwhisper"));
  if (kind == QLatin1String("shout") && !shout.plainBy.isEmpty())
  {
    v.kind = QStringLiteral("say");
    v.reason = "Changed by RLV: " + command("chatshout") + " (held by " + shout.plainBy.first() + "). The shout became normal chat.";
  }
  else if (kind == QLatin1String("say") && !normal.plainBy.isEmpty())
  {
    v.kind = QStringLiteral("whisper");
    v.reason = "Changed by RLV: " + command("chatnormal") + " (held by " + normal.plainBy.first() + "). The chat became a whisper.";
  }
  else if (kind == QLatin1String("whisper") && !whisper.plainBy.isEmpty())
  {
    v.kind = QStringLiteral("say");
    v.reason = "Changed by RLV: " + command("chatwhisper") + " (held by " + whisper.plainBy.first() + "). The whisper became normal chat.";
  }
  return v;
}

Verdict touch(const RlvState& rlv, const TouchTarget& t)
{
  const QString what = QStringLiteral("The touch did not happen.");
  // @touchme of the touched object lets it be touched through the touch blocks below (not through @touchfar or
  // @interact: the specification does not say, so those still block)
  bool touchMe = false;
  for (const RlvState::Restriction& r : rlv.restrictions())
    if (r.object == t.key && r.behaviour == QLatin1String("touchme")) touchMe = true;

  const Held interact = held(rlv, QStringLiteral("interact"));
  if (!interact.plainBy.isEmpty()) return blocked(command("interact"), interact.plainBy.first(), what);

  const bool hud = t.wornBySelf && t.attachPoint >= 31 && t.attachPoint <= 38;
  if (!hud)
  {
    const Held far = held(rlv, QStringLiteral("touchfar"));
    double limit = 0.0;
    if (reach(far, limit) && t.distance > limit + 1e-9)
    {
      const QString by = far.plainBy.isEmpty() ? far.optionBy.first() : far.plainBy.first();
      Verdict v = blocked(far.plainBy.isEmpty() ? command("touchfar", far.options.first()) : command("touchfar"), by,
                          QString("The object is %1 m away; at most %2 m is allowed. The touch did not happen.")
                            .arg(t.distance, 0, 'f', 2).arg(limit, 0, 'f', 2));
      return v;
    }
  }
  if (touchMe) return Verdict();

  const Held all = held(rlv, QStringLiteral("touchall"));
  if (!all.plainBy.isEmpty()) return blocked(command("touchall"), all.plainBy.first(), what);
  const Held thisOne = held(rlv, QStringLiteral("touchthis"));
  if (holdsOption(thisOne, t.key)) return blocked(command("touchthis", t.key), holderOf(thisOne, t.key), what);

  if (t.attachPoint <= 0)
  {
    const Held world = held(rlv, QStringLiteral("touchworld"));
    if (!world.plainBy.isEmpty() && !holdsOption(world, t.key)) return blocked(command("touchworld"), world.plainBy.first(), what);
    return Verdict();
  }
  if (hud)
  {
    const Held h = held(rlv, QStringLiteral("touchhud"));
    if (!h.plainBy.isEmpty() && !holdsOption(h, t.key)) return blocked(command("touchhud"), h.plainBy.first(), what);
    return Verdict();
  }
  if (t.wornBySelf)
  {
    const Held self = held(rlv, QStringLiteral("touchattachself"));
    if (!self.plainBy.isEmpty()) return blocked(command("touchattachself"), self.plainBy.first(), what);
    return Verdict();
  }
  // another avatar's attachment (the table: @touchattach blocks the attachments of other avatars)
  const Held attach = held(rlv, QStringLiteral("touchattach"));
  if (!attach.plainBy.isEmpty()) return blocked(command("touchattach"), attach.plainBy.first(), what);
  const Held other = held(rlv, QStringLiteral("touchattachother"));
  if (!other.plainBy.isEmpty()) return blocked(command("touchattachother"), other.plainBy.first(), what);
  if (!t.wearer.isEmpty() && holdsOption(other, t.wearer))
    return blocked(command("touchattachother", t.wearer), holderOf(other, t.wearer), what);
  return Verdict();
}

Verdict sit(const RlvState& rlv, double distance)
{
  const QString what = QStringLiteral("The avatar did not sit down.");
  const Held s = held(rlv, QStringLiteral("sit"));
  if (!s.plainBy.isEmpty()) return blocked(command("sit"), s.plainBy.first(), what);
  const Held tp = held(rlv, QStringLiteral("sittp"));
  double limit = 0.0;
  if (reach(tp, limit) && distance > limit + 1e-9)
  {
    const QString by = tp.plainBy.isEmpty() ? tp.optionBy.first() : tp.plainBy.first();
    return blocked(tp.plainBy.isEmpty() ? command("sittp", tp.options.first()) : command("sittp"), by,
                   QString("The object is %1 m away; at most %2 m is allowed. The avatar did not sit down.")
                     .arg(distance, 0, 'f', 2).arg(limit, 0, 'f', 2));
  }
  return Verdict();
}

Verdict stand(const RlvState& rlv)
{
  const Held u = held(rlv, QStringLiteral("unsit"));
  if (!u.plainBy.isEmpty()) return blocked(command("unsit"), u.plainBy.first(), "The avatar stays seated.");
  return Verdict();
}

Verdict attach(const RlvState& rlv, int point)
{
  const QString what = QStringLiteral("The object was not worn.");
  const QString name = pointName(point);
  const Held add = held(rlv, QStringLiteral("addattach"));
  if (!add.plainBy.isEmpty()) return blocked(command("addattach"), add.plainBy.first(), what);
  if (!name.isEmpty() && holdsOption(add, name)) return blocked(command("addattach", name), holderOf(add, name), what);
  // @detach:<point>=n locks the point: nothing is worn there or taken off from it
  const Held lock = held(rlv, QStringLiteral("detach"));
  if (!name.isEmpty() && holdsOption(lock, name)) return blocked(command("detach", name), holderOf(lock, name), what);
  return Verdict();
}

Verdict detach(const RlvState& rlv, const QString& objectKey, int point)
{
  const QString what = QStringLiteral("The object stays on.");
  const QString name = pointName(point);
  const Held lock = held(rlv, QStringLiteral("detach"));
  if (lock.plainBy.contains(objectKey)) return blocked(command("detach"), objectKey, "The object is locked and stays on.");
  if (!name.isEmpty() && holdsOption(lock, name)) return blocked(command("detach", name), holderOf(lock, name), what);
  const Held rem = held(rlv, QStringLiteral("remattach"));
  if (!rem.plainBy.isEmpty()) return blocked(command("remattach"), rem.plainBy.first(), what);
  if (!name.isEmpty() && holdsOption(rem, name)) return blocked(command("remattach", name), holderOf(rem, name), what);
  return Verdict();
}

} // namespace RlvGate
