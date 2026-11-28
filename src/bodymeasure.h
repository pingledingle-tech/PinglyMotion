/*
 * PinglyMotion - measuring the body (WP-02, tasks B2, B3 and B4)
 *
 * Three measurements an assistant needs to judge an animation without
 * hundreds of calls and without estimating, all computed by the program on
 * every frame in one run, on the body of the avatar profile
 * (src/avatarprofile.*):
 *
 * - clearance (measure_clearance, B2): the gap between body parts and the
 *   height above the floor on every frame, with two limits: the collision
 *   volumes (blue, inside the skin) overlapping is surely wrong ("through"),
 *   the rig boxes of a shape XML (yellow, around the mesh) apart is surely
 *   free; in between is "uncertain". The worst moment of each pair, the frames
 *   it happens on, and in a walk the steps and the passing found by the
 *   program itself (feet adjacent, from the ankle positions; foot contact from
 *   the foot height, as in the foot velocity method of O'Connor et al. 2007).
 * - balance (check_balance, B3): the centre of mass (each collision volume
 *   weighs as much as its size) over the parts that touch the floor (feet,
 *   knees, hands...), with the margin to the edge of that support.
 * - hover (suggest_hover, B4): a starting value for Second Life's hover per
 *   animation, so the parts that should touch the floor (the contact set of
 *   the pose type) do touch it; also from shape XML files saved while a pose
 *   plays (the method in docs/research/HOVER_AND_POSE_HEIGHT.md). The owner
 *   fine-tunes the value with the AO's slider; the answer says so.
 *
 * Lengths in the answers are centimetres; frames are counted from 1. Frame 1
 * is the reference pose and is left out by default. Nothing changes in the
 * animation or the window.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef BODYMEASURE_H
#define BODYMEASURE_H

#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QString>
#include <QStringList>

#include "avatarprofile.h"

class Animation;

namespace BodyMeasure
{
  constexpr int MAX_PAIRS = 64;
  constexpr int MAX_REPORTED_PAIRS = 40;
  constexpr int MAX_FRAMES = 5000;

  // the frame range of a request, 0-based out; frame 1 (the reference pose) is left
  // out unless "from" is given. Empty when it worked.
  QString parseRange(const QJsonObject& request, int frames, int& from, int& to);

  // the contact set: the body part groups that should touch the floor, from "type"
  // (stand, kneel, sit, lie, crawl) or "contact" (a list of groups); typeName says
  // which. Empty when it worked.
  QString parseContact(const QJsonObject& request, const QString& defaultType, QStringList& groups, QString& typeName);

  QJsonObject clearance(const AvatarProfile::Profile& profile, Animation* animation, const QJsonObject& request);
  QJsonObject balance(const AvatarProfile::Profile& profile, Animation* animation, const QJsonObject& request);

  // hover for one animation from the posed profile; standHover is the owner's hover
  // for plain standing in cm (0 when not known)
  QJsonObject hoverOfAnimation(const AvatarProfile::Profile& profile, Animation* animation, int from, int to,
                               const QStringList& groups, double standHover);
  // hover from a shape XML saved while the pose played, against one saved while standing
  QJsonObject hoverOfShapes(const AvatarProfile::Profile& stand, const AvatarProfile::Profile& pose,
                            const QStringList& groups, double standHover);

  // the hover table as notecard text: one line per row, name|hover in cm|state
  struct HoverRow
  {
    QString name;
    double hoverCm = 0;
    QString state;
  };
  QString notecard(const QList<HoverRow>& rows);
  // a name that fits a notecard line and a Second Life inventory name
  QString cleanName(const QString& name);
}

#endif
