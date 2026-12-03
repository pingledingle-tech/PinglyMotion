/*
 * PinglyMotion Script Lab - what the held RLV restrictions stop the avatar from doing
 *
 * RlvState only records restrictions. These functions answer, for one thing the avatar tries to do in the
 * sandbox (chat, touch, sit, stand up, wear or take off an attachment), whether the restrictions held now let
 * it happen, and why not. The sandbox asks before it carries out an input of the avatar who wears the RLV
 * viewer; other avatars are never stopped.
 *
 * The rules follow the RLV specification ("Restrained Love viewer v2.9 Specification", the RLV wiki) and the
 * behaviour table's own descriptions (rlvbehaviours.cpp). They are not measured in Second Life; where the
 * specification leaves a case open the comment in rlvgate.cpp says so and the sandbox lets the action happen.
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
  };
  Verdict touch(const RlvState& rlv, const TouchTarget& target);

  // The avatar sits on an object this far away.
  Verdict sit(const RlvState& rlv, double distance);
  // The avatar stands up.
  Verdict stand(const RlvState& rlv);
  // The avatar wears an object at this attachment point.
  Verdict attach(const RlvState& rlv, int point);
  // The avatar takes off the object with this key, worn at this point.
  Verdict detach(const RlvState& rlv, const QString& objectKey, int point);

  // true when the text is an emote ("/me ..." or "/me's ...")
  bool isEmote(const QString& text);
}

#endif
