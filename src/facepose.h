/*
 * PinglyMotion - ready-made face expressions on the Bento face joints (WP-27)
 *
 * The Second Life face joints are levers: each turns around its own point and
 * the skin on it swings with it. The lip corner bone, for example, runs from
 * the middle of the mouth to the corner, so a turn around the forward axis
 * lifts the corner; an eyelid turns around the middle of the eye, so a turn
 * around the sideways axis closes it. PinglyMotion only turns them, as every
 * other joint (BVH axes: X is the figure's left, Y up, Z forward; the face
 * joints' channels are Xrotation Zrotation Yrotation, as the fingers').
 *
 * Measured on the program's own Ruth2 v4 skin (tests/facepose):
 *  - X turns a forward-pointing lever down when positive (lids close, brows
 *    and the jaw go down), up when negative;
 *  - Z lifts a lever that points to the figure's left when positive (the left
 *    lip corner up), so the right corner goes up with a negative Z;
 *  - Y swings a forward lever to the figure's left when positive (the left
 *    lip corner out and back; the eyes look to the figure's left).
 * The other side is the mirror image: the same X, Y and Z turned round (the
 * rule of Mirror and of the Hands tab), except where the eyes look, which is
 * the same turn for both eyes.
 *
 * The face is split into four parts that can be combined: Mouth, Eyes (the
 * lids), Brows and Look (where the eyes point). An expression sets every joint
 * of its parts (the ones it does not name back to 0) and leaves the other
 * parts alone, so Smile and Eyes closed can stand on the same frame. A mood
 * (Happy, Sad, ...) sets Mouth, Eyes and Brows at once. The strength (0 to
 * 100) turns each joint that share of the way along the shortest turn, as the
 * Hands tab's finger sliders do (HandPose::blend).
 *
 * Every angle stays inside the limits of bin/data/SL.lim (the tests check it).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#ifndef FACEPOSE_H
#define FACEPOSE_H

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QVector3D>

#include "handpose.h"

class Animation;

namespace FacePose
{
  enum class Part { Mouth, Eyes, Brows, Look };
  inline constexpr int partCount = 4;

  // "mouth", "eyes", "brows", "look"
  QString partKey(Part part);
  // every part, in the order above
  QList<Part> allParts();

  // the joints a part sets, both sides (and the alternative eyes for Look)
  const QStringList& partJoints(Part part);
  // the part of a face joint; false when the joint is in no part
  bool partOf(const QString& joint, Part* part);

  using Write = HandPose::Write;
  using Writes = HandPose::Writes;

  struct Expression
  {
    QString key;          // "smile": the word of set_face
    QString name;         // "Smile": what a person reads
    QList<Part> parts;    // the parts it sets
    // the joints it turns at full strength, both sides; joints of its parts
    // that are not here go back to 0
    QHash<QString, QVector3D> angles;
    bool mood() const { return parts.size() > 1; }
  };

  // every expression, parts first (mouth, eyes, brows, look), then the moods
  const QVector<Expression>& expressions();
  // the index of an expression by its key or name, any case; -1 for none
  int indexOf(const QString& keyOrName);
  // the keys, for messages: "smile, big_smile, ..."
  QStringList keys();

  // the same turn on the other side of the face: Y and Z turned round
  QVector3D mirrored(const QVector3D& angles);
  // "mFaceLipCornerLeft" -> "mFaceLipCornerRight" and back; the name itself when it has no side
  QString otherSide(const QString& joint);

  // the joints of the expression's parts at strength (0 to 100): its own
  // joints turned that share of the way, the others of its parts 0
  Writes writes(const Expression& expression, int strength);
  // every joint of the parts back to 0
  Writes resetWrites(const QList<Part>& parts);

  // the angles of a frame's face joints (a joint the skeleton lacks reads 0)
  QHash<QString, QVector3D> read(Animation* animation, int frame);

  // what a part shows: the expression of that part it matches and its strength;
  // "neutral" when every joint of the part is 0, "own" when it matches none
  struct Reading
  {
    QString key;          // "smile", "neutral" or "own"
    QString name;         // "Smile", "Neutral" or "Your own"
    int strength = 0;     // 0 to 100 (0 for neutral and own)
  };
  // a joint counts as matching when it is within tolerance degrees
  Reading readPart(const QHash<QString, QVector3D>& face, Part part, double tolerance = 1.0);
  // the mood (Happy, Sad, Angry, Surprised) whose mouth, eyes and brows all match at
  // one strength; key "" when none does (Neutral is never read as a mood)
  Reading readMood(const QHash<QString, QVector3D>& face, double tolerance = 1.0);

  // what the face shows, in words for describe_pose: "neutral face", "happy face
  // 60 percent; look left", "smile; eyes closed"
  QString summary(const QHash<QString, QVector3D>& face);
  // describe_pose's "face": each part's expression (and strength), the mood when one
  // matches, and the summary
  QJsonObject describe(Animation* animation, int frame);
  // describe_motion's "face": the stretches of frames (from 1) where the summary stays
  // the same, while it is not neutral all through; empty when the face never changes
  // from neutral. At most "most" stretches (a note says when there were more).
  QJsonArray changes(Animation* animation, int from, int to, int most = 40);

  // ---- the face over time (WP-27 part 3)

  // the same writes at another frame (0-based) of the animation; the current frame
  // stays where it was. Returns how many joints were turned.
  int applyAt(Animation* animation, int frame, const Writes& writes);

  // How long a blink takes at this many frames per second: closing (about 0.07 s),
  // staying closed (about 0.03 s) and opening again (about 0.12 s), at least one
  // frame for closing and opening.
  struct BlinkTiming
  {
    int close = 1;
    int hold = 0;
    int open = 1;
    int length() const { return close + hold + open; }
  };
  BlinkTiming blinkTiming(int fps);

  // One blink that starts at "start" (0-based): the lids as they are at the start,
  // closed, and as they were at the end again. Lid keys inside the blink go. Returns
  // the frame after the blink's last key, or -1 when the blink does not fit before
  // the last frame (nothing changes then).
  int blink(Animation* animation, int start);

  // The frames where blinks start between first and last (0-based, both inside),
  // about every "seconds" seconds, each gap 60 to 140 percent of it (a range with room
  // for one blink always gets one), from a fixed
  // series of numbers (the same frames every time, on every computer).
  QList<int> blinkStarts(int first, int last, int fps, double seconds = 4.0);

  // blinks at blinkStarts(); returns how many were made
  int blinkRange(Animation* animation, int first, int last, double seconds = 4.0);

  // where "Look at the camera" looks: 80 inches (about 2 metres) straight ahead of
  // the head's place at "frame", at the head's height (the figure faces +Z)
  QVector3D cameraPoint(Animation* animation, int frame);

  // the turn (X, Y, Z in degrees) that points an eye joint at a point in the
  // program's world (inches) at "frame", cut to plus or minus "limit" degrees.
  // reached (may be nullptr) says whether the point was inside the limit.
  QVector3D eyeTurnToward(Animation* animation, int frame, const QString& eye, const QVector3D& point,
                          double limit = 30.0, bool* reached = nullptr);

  // the eyes (both eyes and the alternative eyes) keep looking at "point" from
  // first to last: a key every quarter second and on the last frame, Look keys in
  // between go. Returns how many frames got keys; outOfReach counts the frames
  // where the point was further to the side than the eyes can turn.
  int lookAt(Animation* animation, int first, int last, const QVector3D& point, int* outOfReach = nullptr);
}

#endif
