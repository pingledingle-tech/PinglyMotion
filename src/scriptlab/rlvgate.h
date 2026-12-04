/*
 * PinglyMotion Script Lab - what the held RLV restrictions stop the avatar from doing
 *
 * RlvState only records restrictions. These functions answer, for one thing the avatar tries to do in the
 * sandbox (chat, touch, sit, stand up, wear or take off an attachment), whether the restrictions held now let
 * it happen, and why not. The sandbox asks before it carries out an input of the avatar who wears the RLV
 * viewer; other avatars are never stopped.
 *
 * The rules follow Firestorm's RLVa 2.4.2 (read in its public source, 4 December 2026: RlvActions::canTouch,
 * canInteract, canSit, canSendChannel, RlvHandler::filterChat and the chat code of the viewer; no code copied),
 * the RLV specification ("Restrained Love viewer v2.9 Specification", the RLV wiki) and the behaviour table's own
 * descriptions (rlvbehaviours.cpp). They are not measured in Second Life.
 *
 * QtCore only. Licensed under the GNU General Public License version 2 or later.
 */

#ifndef RLVGATE_H
#define RLVGATE_H

#include <QString>
#include <QVector>

class RlvState;

namespace RlvGate
{
  // The distance @touchfar and @sittp allow without an option, in metres (RLV specification).
  const double DEFAULT_REACH = 1.5;

  struct Verdict
  {
    bool allowed = true;
    // when not allowed: plain words that name the restriction, e.g.
    // "Blocked by RLV: @sendchat=n (held by collar). The chat was not sent."
    QString reason;
  };

  struct ChatVerdict
  {
    bool allowed = true;
    QString reason;            // why it was blocked or changed; empty when nothing happened
    QString kind;              // "say", "whisper" or "shout": the volume after @chatshout, @chatnormal, @chatwhisper
    QVector<int> redirected;   // @redirchat / @rediremote: the channels the line goes to instead of channel 0
    QString text;              // the line as it is sent: "..." under @sendchat, a shortened emote; empty when unchanged
  };

  // The avatar chats: on channel 0 (kind say, whisper or shout) or on another channel.
  ChatVerdict chat(const RlvState& rlv, int channel, const QString& kind, const QString& text);

  struct TouchTarget
  {
    QString key;             // the touched object's key
    int attachPoint = 0;     // 0: rezzed in the world; 1 to 55: worn at that point
    bool wornBySelf = false; // worn by the avatar who touches (else by another avatar)
    QString wearer;          // the key of the avatar who wears it (for @touchattachother:<uuid>)
    double distance = 0.0;   // metres from the avatar
    bool hud = false;        // worn on one of the avatar's own HUD points (31 to 38)
  };
  Verdict touch(const RlvState& rlv, const TouchTarget& target);

  // The avatar clicks an object this far away to sit on it; sitting tells whether it sits somewhere already.
  Verdict sit(const RlvState& rlv, double distance, bool sitting = false);
  // The avatar stands up.
  Verdict stand(const RlvState& rlv);
  // The avatar wears an object at this attachment point.
  Verdict attach(const RlvState& rlv, int point);
  // The avatar takes off the object with this key, worn at this point.
  Verdict detach(const RlvState& rlv, const QString& objectKey, int point);

  // true when the text is an emote ("/me ..." or "/me's ...")
  bool isEmote(const QString& text);

  // What @sendchat leaves of a line on channel 0, as RLVa's filterChat does with the viewer's default settings
  // (RestrainedLoveShowEllipsis and RestrainedLoveCanOOC on): "..." for plain chat, the line itself for
  // "((out of character))" and for a "/" line of at most 7 characters; an emote is "..." when it holds one of
  // " ( ) * = ^ _ ? ~ or " -", "- ", "''", else, without @emote, it is cut after a dot before character 20 or at
  // 20 characters. changed is false when the line goes out as it is.
  QString sendchatFilter(const QString& text, bool emoteHeld, bool& changed);
}

#endif
