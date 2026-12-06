/*
 * PinglyMotion Script Lab - what the held RLV restrictions stop the avatar from doing
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "rlvgate.h"

#include <QRegularExpression>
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

QString sendchatFilter(const QString& text, bool emoteHeld, bool& changed)
{
  changed = false;
  if (text.isEmpty()) return text;
  bool filter = false;
  QString out = text;
  if (isEmote(text))
  {
    if (text.contains(QRegularExpression(QStringLiteral("[\"()*=^_?~]"))) || text.contains(QLatin1String(" -")) ||
        text.contains(QLatin1String("- ")) || text.contains(QLatin1String("''")))
      filter = true;
    else if (!emoteHeld)
    {
      // cut after a dot that comes before character 20, else at 20 characters (whole characters, not bytes)
      const int dot = text.indexOf(QLatin1Char('.'));
      const int keep = (dot > 0 && dot < 20) ? dot + 1 : 20;
      const QList<uint> chars = text.toUcs4();
      if (chars.size() > keep) out = QString::fromUcs4(reinterpret_cast<const char32_t*>(chars.constData()), keep);
    }
  }
  else if (text.startsWith(QLatin1Char('/')))
    filter = text.toUcs4().size() > 7;   // a short "/" line (a gesture trigger) goes through
  else
    filter = !(text.size() >= 4 && text.startsWith(QLatin1String("((")) && text.endsWith(QLatin1String("))")));
  if (filter) out = QStringLiteral("...");
  changed = out != text;
  return out;
}

ChatVerdict chat(const RlvState& rlv, int channel, const QString& kind, const QString& text)
{
  ChatVerdict v;
  v.kind = kind;
  if (channel != 0)
  {
    // @sendchannel=n blocks every channel but 0; @sendchannel:<channel>=n of any object is an exception.
    // @sendchannel_sec=n does the same, but only the exceptions of the object that holds it count.
    // @sendchannel_except:<channel>=n blocks that channel, but only while @sendchannel_except=n (no channel) is held
    // too: RLVa counts the form without a channel as the restriction and the channels as its list
    // (RlvActions::canSendChannel, RlvBehaviourSendChannelHandler).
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
    const Held except = held(rlv, QStringLiteral("sendchannel_except"));
    if (!except.plainBy.isEmpty() && holdsOption(except, ch))
    {
      v.allowed = false;
      v.reason = blocked(command("sendchannel_except", ch), holderOf(except, ch), "The chat on channel " + ch + " was not sent.").reason;
      return v;
    }
    return v;
  }

  // channel 0: an emote may be sent on (@rediremote); other chat may be sent on (@redirchat) or blocked (@sendchat)
  const bool emote = isEmote(text);
  const Held redirect = held(rlv, emote ? QStringLiteral("rediremote") : QStringLiteral("redirchat"));
  // RLVa redirects plain chat only when @sendchat would change it: "((out of character))" stays on channel 0
  bool redirectable = true;
  if (!emote) sendchatFilter(text, true, redirectable);
  if (!redirect.options.isEmpty() && redirectable)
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
  if (!sendchat.plainBy.isEmpty())
  {
    // RLVa does not stop the line: it sends what filterChat leaves of it ("..." for plain chat, a shortened emote)
    bool changed = false;
    const QString sent = sendchatFilter(text, !held(rlv, QStringLiteral("emote")).plainBy.isEmpty(), changed);
    if (changed)
    {
      v.text = sent;
      v.reason = "Changed by RLV: " + command("sendchat") + " (held by " + sendchat.plainBy.first() + "). " +
                 (emote && sent != QLatin1String("...") ? QStringLiteral("The emote was shortened to \"") + sent + "\"."
                                                        : QStringLiteral("The chat was sent as \"...\"."));
    }
  }

  // the volume, in RLVa's order (send_chat_from_viewer): @chatnormal makes a shout or normal chat a whisper, else
  // @chatshout makes a shout normal chat, else @chatwhisper makes a whisper normal chat
  const Held shout = held(rlv, QStringLiteral("chatshout"));
  const Held normal = held(rlv, QStringLiteral("chatnormal"));
  const Held whisper = held(rlv, QStringLiteral("chatwhisper"));
  QString volume;
  if ((kind == QLatin1String("shout") || kind == QLatin1String("say")) && !normal.plainBy.isEmpty())
  {
    v.kind = QStringLiteral("whisper");
    volume = "Changed by RLV: " + command("chatnormal") + " (held by " + normal.plainBy.first() + "). " +
             (kind == QLatin1String("shout") ? "The shout became a whisper." : "The chat became a whisper.");
  }
  else if (kind == QLatin1String("shout") && !shout.plainBy.isEmpty())
  {
    v.kind = QStringLiteral("say");
    volume = "Changed by RLV: " + command("chatshout") + " (held by " + shout.plainBy.first() + "). The shout became normal chat.";
  }
  else if (kind == QLatin1String("whisper") && !whisper.plainBy.isEmpty())
  {
    v.kind = QStringLiteral("say");
    volume = "Changed by RLV: " + command("chatwhisper") + " (held by " + whisper.plainBy.first() + "). The whisper became normal chat.";
  }
  if (!volume.isEmpty()) v.reason = v.reason.isEmpty() ? volume : v.reason + " " + volume;
  return v;
}

Verdict touch(const RlvState& rlv, const TouchTarget& t)
{
  // RLVa's RlvActions::canTouch and the viewer's picking (read 4 December 2026):
  // - @interact stops picking anything in the world, so only the avatar's own HUD can be touched;
  // - @touchall: world objects and worn objects, never a HUD; @touchthis:<key>: that object;
  // - a world object: @touchworld (its option is an exception) and @touchfar;
  // - another avatar's attachment: @touchattach (an exception for the object or the wearer), @touchattachother
  //   (with an avatar key as option: that avatar's attachments) and @touchfar;
  // - an own attachment: @touchattach and @touchattachself (@touchattach's exceptions count for both), no @touchfar;
  // - a HUD: @touchhud;
  // - @touchme held by the touched object lets it be touched through every block above but @interact.
  const QString what = QStringLiteral("The touch did not happen.");
  const bool hud = t.hud || (t.wornBySelf && t.attachPoint >= 31 && t.attachPoint <= 38);

  const Held interact = held(rlv, QStringLiteral("interact"));
  if (!interact.plainBy.isEmpty() && !hud) return blocked(command("interact"), interact.plainBy.first(), what);

  bool touchMe = false;
  for (const RlvState::Restriction& r : rlv.restrictions())
    if (r.object == t.key && r.behaviour == QLatin1String("touchme")) touchMe = true;

  const Verdict v = [&]() -> Verdict {
    const Held all = held(rlv, QStringLiteral("touchall"));
    if (!hud && !all.plainBy.isEmpty()) return blocked(command("touchall"), all.plainBy.first(), what);
    const Held thisOne = held(rlv, QStringLiteral("touchthis"));
    if (holdsOption(thisOne, t.key)) return blocked(command("touchthis", t.key), holderOf(thisOne, t.key), what);

    auto tooFar = [&]() -> Verdict {
      const Held far = held(rlv, QStringLiteral("touchfar"));
      double limit = 0.0;
      if (reach(far, limit) && t.distance > limit + 1e-9)
      {
        const QString by = far.plainBy.isEmpty() ? far.optionBy.first() : far.plainBy.first();
        return blocked(far.plainBy.isEmpty() ? command("touchfar", far.options.first()) : command("touchfar"), by,
                       QString("The object is %1 m away; at most %2 m is allowed. The touch did not happen.")
                         .arg(t.distance, 0, 'f', 2).arg(limit, 0, 'f', 2));
      }
      return Verdict();
    };

    if (t.attachPoint <= 0)
    {
      const Held world = held(rlv, QStringLiteral("touchworld"));
      if (!world.plainBy.isEmpty() && !holdsOption(world, t.key)) return blocked(command("touchworld"), world.plainBy.first(), what);
      return tooFar();
    }
    if (hud)
    {
      const Held h = held(rlv, QStringLiteral("touchhud"));
      if (!h.plainBy.isEmpty() && !holdsOption(h, t.key)) return blocked(command("touchhud"), h.plainBy.first(), what);
      return Verdict();
    }
    const Held attach = held(rlv, QStringLiteral("touchattach"));
    if (t.wornBySelf)
    {
      const bool excepted = holdsOption(attach, t.key);
      if (!attach.plainBy.isEmpty() && !excepted) return blocked(command("touchattach"), attach.plainBy.first(), what);
      const Held self = held(rlv, QStringLiteral("touchattachself"));
      if (!self.plainBy.isEmpty() && !excepted) return blocked(command("touchattachself"), self.plainBy.first(), what);
      return Verdict();
    }
    const Held other = held(rlv, QStringLiteral("touchattachother"));
    const bool excepted = holdsOption(attach, t.key) || (!t.wearer.isEmpty() && holdsOption(attach, t.wearer));
    if (!excepted)
    {
      if (!attach.plainBy.isEmpty()) return blocked(command("touchattach"), attach.plainBy.first(), what);
      if (!other.plainBy.isEmpty()) return blocked(command("touchattachother"), other.plainBy.first(), what);
    }
    if (!t.wearer.isEmpty() && holdsOption(other, t.wearer))
      return blocked(command("touchattachother", t.wearer), holderOf(other, t.wearer), what);
    return tooFar();
  }();
  if (!v.allowed && touchMe) return Verdict();
  return v;
}

Verdict sit(const RlvState& rlv, double distance, bool sitting)
{
  // RLVa's RlvActions::canSit and canInteract for a click on an object (a force sit, @sit:<uuid>=force, is not
  // stopped by these): @interact stops the click, @sit stops sitting, @unsit and @standtp stop sitting somewhere
  // else while seated, @sittp and @fartouch limit the distance (the object must be nearer than the limit).
  const QString what = QStringLiteral("The avatar did not sit down.");
  const Held interact = held(rlv, QStringLiteral("interact"));
  if (!interact.plainBy.isEmpty()) return blocked(command("interact"), interact.plainBy.first(), what);
  const Held s = held(rlv, QStringLiteral("sit"));
  if (!s.plainBy.isEmpty()) return blocked(command("sit"), s.plainBy.first(), what);
  if (sitting)
  {
    const Held unsit = held(rlv, QStringLiteral("unsit"));
    if (!unsit.plainBy.isEmpty()) return blocked(command("unsit"), unsit.plainBy.first(), "The avatar stays where it sits.");
    const Held standtp = held(rlv, QStringLiteral("standtp"));
    if (!standtp.plainBy.isEmpty()) return blocked(command("standtp"), standtp.plainBy.first(), "The avatar stays where it sits.");
  }
  for (const QString& name : {QStringLiteral("sittp"), QStringLiteral("touchfar")})
  {
    const Held h = held(rlv, name);
    double limit = 0.0;
    if (reach(h, limit) && distance >= limit - 1e-9)
    {
      const QString by = h.plainBy.isEmpty() ? h.optionBy.first() : h.plainBy.first();
      return blocked(h.plainBy.isEmpty() ? command(name, h.options.first()) : command(name), by,
                     QString("The object is %1 m away; it must be nearer than %2 m. The avatar did not sit down.")
                       .arg(distance, 0, 'f', 2).arg(limit, 0, 'f', 2));
    }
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
