/*
 * PinglyMotion - check_animation: exact checks for Second Life (issue #129)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <algorithm>
#include <cmath>
#include <vector>

#include <QJsonArray>
#include <QQuaternion>
#include <QStringList>
#include <QtMath>

#include "animation.h"
#include "mathutil.h"
#include "skeletonwalk.h"
#include "animexport.h"
#include "bvhnode.h"
#include "handaxes.h"
#include "handpose.h"
#include "motiondescribe.h"
#include "posedescribe.h"

#include "animcheck.h"

namespace
{
  // ------------------------------------------------------------ thresholds
  // docs/CONTROL.md lists the same numbers.

  // AnimExport: a joint whose every key is within this angle of frame 1 (radians,
  // as the export code compares) never moves and is left out
  const double STATIC_RADIANS = 0.001;
  // a joint is "posed" in frame 1 when it is turned more than this from the start pose (degrees)
  const double POSED_DEGREES = 5.0;
  // a key may pass the joint's limit by this much before it counts (degrees)
  const double LIMIT_TOLERANCE = 0.5;
  // the ankle may sink this far below the floor Second Life stands it on (inches)
  const double UNDER_FLOOR_TOLERANCE = 2.0;
  // both ankles at least this far above that floor ...
  const double FLOATING_HEIGHT = 3.0;
  // ... for at least this long (seconds) is floating; a jump is shorter
  const double FLOATING_SECONDS = 1.0;
  // a foot is down within CONTACT_HEIGHT of the lowest ankle height, up again above
  // LEAVE_HEIGHT (inches), as describe_motion decides contact
  const double CONTACT_HEIGHT = 2.0;
  const double LEAVE_HEIGHT = 3.0;
  // foot sliding, with the numbers of the foot lock (src/footlock.h): a foot is
  // planted when its ankle is within CONTACT_HEIGHT of the lowest ankle and moves
  // slower than PLANT_SPEED (inches per second, 0.2 m/s) for PLANT_FRAMES frames
  // or more; it strays when it moves more than STRAY_INCHES while planted
  const double PLANT_SPEED = 0.2 / 0.0254;
  const int PLANT_FRAMES = 3;
  const double STRAY_INCHES = 1.0;
  const double MAX_DRIFT_INCHES = 0.075 / 0.0254;
  // a foot glides when heel and toe are both within GLIDE_HEIGHT (inches) of where
  // they stand when planted and it moves faster than GLIDE_SPEED (inches per
  // second, 0.25 m/s) over GLIDE_DISTANCE inches or more
  const double GLIDE_HEIGHT = 0.75;
  const double GLIDE_SPEED = 0.25 / 0.0254;
  const double GLIDE_DISTANCE = 2.0;
  // a jerk: one frame step of at least this many degrees (or inches for the hip)
  // that is also at least JERK_RATIO times both neighbouring steps
  const double JERK_DEGREES = 15.0;
  const double JERK_INCHES = 6.0;
  const double JERK_RATIO = 3.0;
  // nothing moves at the start for at least this long (seconds) ...
  const double DEAD_START_SECONDS = 0.5;
  // ... where moving is a joint faster than this (degrees per second) or the hip
  // faster than DEAD_START_HIP_SPEED (inches per second), as describe_motion holds
  const double DEAD_START_SPEED = 10.0;
  const double DEAD_START_HIP_SPEED = 2.0;
  // keys that differ by less than this (degrees, inches) are the same
  const double SAME_KEY = 0.01;
  // lists in a finding are cut after this many entries
  const int MAX_LIST = 8;
  // the finger checks look at every frame of an animation up to this many
  // frames, and at evenly spaced frames of a longer one; the limits are in
  // src/handaxes.h (HandAxes::rangeOf, crossing at HandAxes::CROSS)
  const int FINGER_SAMPLES = 400;
  // crossed fingertips count only when both fingers are bent at most this much (0 to 100)
  const int CROSS_BEND = 50;

  const double HIP_LIMIT_INCHES = AnimExport::MAX_POSITION / AnimExport::INCHES_TO_METERS;

  // ------------------------------------------------------------ helpers

  using MathUtil::rounded;
  using MathUtil::round1;
  using MathUtil::round2;
  QString number(double v, int decimals = 1) { return QString::number(rounded(v, std::pow(10.0, decimals)), 'f', decimals); }

  QQuaternion orientation(BVHNode* node, const QVector3D& r)
  {
    QQuaternion q;
    for (int i = 0; i < node->numChannels; i++)
    {
      switch (node->channelType[i])
      {
        case BVH_XROT: q = q * QQuaternion::fromAxisAndAngle(1, 0, 0, r.x()); break;
        case BVH_YROT: q = q * QQuaternion::fromAxisAndAngle(0, 1, 0, r.y()); break;
        case BVH_ZROT: q = q * QQuaternion::fromAxisAndAngle(0, 0, 1, r.z()); break;
        default: break;
      }
    }
    return q.normalized();
  }


  QJsonObject span(int from, int to) { return QJsonObject{{"from", from}, {"to", to}}; }

  // a finding, collected in order of severity
  struct Findings
  {
    QJsonArray errors, warnings, notes;
    QStringList passed;
    QStringList errorWords, warningWords, noteWords;

    void add(const QString& severity, const QString& check, const QString& message, const QString& word,
             const QJsonObject& extra = QJsonObject())
    {
      QJsonObject finding = extra;
      finding["check"] = check;
      finding["severity"] = severity;
      finding["message"] = message;
      if (severity == "error") { errors << finding; errorWords << word; }
      else if (severity == "warning") { warnings << finding; warningWords << word; }
      else { notes << finding; noteWords << word; }
    }
  };

  // runs of true flags, as frame spans (1-based), at most MAX_LIST, with the total count
  QJsonArray spansOf(const std::vector<bool>& flags, int firstFrame, int minLength, int* total)
  {
    QJsonArray out;
    int count = 0;
    for (int i = 0; i < int(flags.size()); i++)
    {
      if (!flags[i] || (i > 0 && flags[i - 1])) continue;
      int j = i;
      while (j + 1 < int(flags.size()) && flags[j + 1]) j++;
      if (j - i + 1 >= minLength)
      {
        if (count < MAX_LIST) out << span(firstFrame + i, firstFrame + j);
        count++;
      }
      i = j;
    }
    if (total) *total = count;
    return out;
  }

  // what the checks share: the animation, its joints and the findings so far
  struct Check
  {
    Animation* animation = nullptr;
    int frames = 0, last = 0;
    double frameTime = 1.0 / 30.0;
    QList<BVHNode*> joints;
    BVHNode* positionNode = nullptr;
    // which joints move away from frame 1 (checkWhatMoves)
    QHash<BVHNode*, bool> moves;
    bool anyMoves = false, hipMoves = false;
    Findings findings;
  };

  // the motion sampled frame by frame, for the checks on the moving figure
  struct Motion
  {
    MotionDescribe::Samples s;
    int played = 0;            // the first frame Second Life plays
    double floorAnkle = 0;     // ankle height on the floor Second Life stands the figure on
  };

  // ---------------------------------------------------------- length (as AnimExport::write)
  double checkLength(Check& c)
  {
    const int frames = c.frames;
    const double frameTime = c.frameTime;
    Findings& findings = c.findings;
    const double duration = std::max(frames - 2, 1) * frameTime;
    if (duration > AnimExport::MAX_DURATION)
      findings.add("error", "length",
                   QString("The animation is %1 s long; Second Life takes at most %2 s. Remove frames (set_frame_count) or raise the frames per second.")
                     .arg(number(duration)).arg(AnimExport::MAX_DURATION, 0, 'f', 0),
                   QString("too long (%1 s)").arg(number(duration)), QJsonObject{{"seconds", round2(duration)}});
    else findings.passed << "length";
    return duration;
  }

  // ---------------------------------------------------------- which joints move away from frame 1
  // keys decide: between two keys that equal frame 1 the value equals it too
  void checkWhatMoves(Check& c)
  {
    const int last = c.last;
    const QList<BVHNode*>& joints = c.joints;
    BVHNode* positionNode = c.positionNode;
    Findings& findings = c.findings;
    QHash<BVHNode*, bool> moves;
    bool anyMoves = false;
    for (BVHNode* node : joints)
    {
      const QQuaternion q0 = orientation(node, node->frameData(0).rotation());
      bool moved = false;
      for (int key : node->keyframeList())
        if (key > 0 && key <= last && MathUtil::angleRadians(q0, orientation(node, node->frameData(key).rotation())) > STATIC_RADIANS)
        { moved = true; break; }
      moves[node] = moved;
      anyMoves = anyMoves || moved;
    }
    bool hipMoves = false;
    {
      const QVector3D p0 = positionNode->frameData(0).position();
      for (int key : positionNode->keyframeList())
        if (key > 0 && key <= last && (positionNode->frameData(key).position() - p0).lengthSquared() > 0.001) { hipMoves = true; break; }
    }
    if (!anyMoves && !hipMoves)
      findings.add("error", "nothing_moves",
                   "No joint moves away from frame 1, so Second Life gets an empty animation. Pose frame 2 or later differently from frame 1.",
                   "nothing moves");
    else findings.passed << "nothing_moves";
    c.moves = moves;
    c.anyMoves = anyMoves;
    c.hipMoves = hipMoves;
  }

  // ---------------------------------------------------------- frame 1 posed, dropped joints
  void checkFrameOne(Check& c)
  {
    const QList<BVHNode*>& joints = c.joints;
    const QHash<BVHNode*, bool>& moves = c.moves;
    const bool anyMoves = c.anyMoves;
    const bool hipMoves = c.hipMoves;
    Findings& findings = c.findings;
    QJsonArray heldPosed, dropped;
    int droppedOther = 0;
    for (BVHNode* node : joints)
    {
      if (moves.value(node)) continue;
      const bool classic = PoseDescribe::classicJoints().contains(node->name());
      if (!classic) { droppedOther++; continue; }
      dropped << node->name();
      if (node->name() != "hip" && MathUtil::angleDegrees(QQuaternion(), orientation(node, node->frameData(0).rotation())) > POSED_DEGREES)
        heldPosed << node->name();
    }
    if (!heldPosed.isEmpty())
    {
      QStringList names;
      for (const QJsonValue& v : heldPosed) names << PoseDescribe::friendlyName(v.toString());
      findings.add("warning", "frame1_posed",
                   QString("Frame 1 is posed, and %1 keep%2 the frame-1 angle all the time, so Second Life drops %3 and %4 pose is lost. "
                           "Put frame 1 back to the start pose (all angles 0) or give %3 a key that differs from frame 1.")
                     .arg(names.join(", ")).arg(names.size() == 1 ? "s" : "").arg(names.size() == 1 ? "it" : "them")
                     .arg(names.size() == 1 ? "its" : "their"),
                   QString("frame 1 posed (%1)").arg(names.join(", ")), QJsonObject{{"joints", heldPosed}});
    }
    else findings.passed << "frame1_posed";
    if (anyMoves || hipMoves)
    {
      if (!dropped.isEmpty())
      {
        QJsonObject extra{{"joints", dropped}};
        if (droppedOther) extra["other_joints"] = droppedOther;
        findings.add("note", "dropped_joints",
                     QString("%1 classic joint%2 never move%3 from frame 1 and %4 left out on export, so other animations or the default pose control %5: %6.")
                       .arg(dropped.size()).arg(dropped.size() == 1 ? "" : "s").arg(dropped.size() == 1 ? "s" : "")
                       .arg(dropped.size() == 1 ? "is" : "are").arg(dropped.size() == 1 ? "it" : "them")
                       .arg([&] { QStringList n; for (const QJsonValue& v : dropped) n << v.toString(); return n.join(", "); }()),
                     QString("%1 joint%2 left out").arg(dropped.size()).arg(dropped.size() == 1 ? "" : "s"), extra);
      }
      else findings.passed << "dropped_joints";
    }
  }

  // ---------------------------------------------------------- joint limits (keys; between keys the
  // value stays between them, and the overshoot is already cut at the limit)
  void checkJointLimits(Check& c)
  {
    const int last = c.last;
    const QList<BVHNode*>& joints = c.joints;
    Findings& findings = c.findings;
    QJsonArray past;
    QStringList jointsPast;
    int count = 0;
    for (BVHNode* node : joints)
    {
      if (node->type == BVH_POS) continue;
      for (int key : node->keyframeList())
      {
        if (key > last) continue;
        const QVector3D r = node->frameData(key).rotation();
        for (int i = 0; i < node->numChannels; i++)
        {
          int axis = -1;
          if (node->channelType[i] == BVH_XROT) axis = 0;
          else if (node->channelType[i] == BVH_YROT) axis = 1;
          else if (node->channelType[i] == BVH_ZROT) axis = 2;
          if (axis < 0) continue;
          const double low = node->channelMin[i], high = node->channelMax[i];
          if (!(low < high)) continue;
          const double v = r[axis];
          if (v < low - LIMIT_TOLERANCE || v > high + LIMIT_TOLERANCE)
          {
            if (!jointsPast.contains(node->name())) jointsPast << node->name();
            if (count < MAX_LIST)
              past << QJsonObject{{"joint", node->name()}, {"frame", key + 1}, {"axis", QString(QChar('X' + axis))},
                                  {"degrees", round1(v)}, {"limit", round1(v < low ? low : high)}};
            count++;
          }
        }
      }
    }
    if (count)
    {
      QStringList names;
      for (const QString& name : jointsPast.mid(0, MAX_LIST)) names << PoseDescribe::friendlyName(name);
      if (jointsPast.size() > MAX_LIST) names << QString("%1 more joints").arg(jointsPast.size() - MAX_LIST);
      const QJsonObject first = past.first().toObject();
      findings.add("warning", "joint_limits",
                   QString("%1 key value%2 past the joint's natural limit, in %3 (first %4 %5 at frame %6: %7 degrees, limit %8). "
                           "The figure bends in a way a body cannot; motion capture often does this a little.")
                     .arg(count).arg(count == 1 ? " is" : "s are").arg(names.join(", ")).arg(first["joint"].toString(), first["axis"].toString())
                     .arg(first["frame"].toInt()).arg(number(first["degrees"].toDouble())).arg(number(first["limit"].toDouble())),
                   QString("%1 key%2 past joint limits").arg(count).arg(count == 1 ? "" : "s"), QJsonObject{{"keys", past}, {"count", count}});
    }
    else findings.passed << "joint_limits";
  }

  // ---------------------------------------------------------- fingers (WP-02 C5), warnings only:
  // a finger joint bent backwards, the thumb out of its range, crossed
  // fingertips, and a hand with some fingers animated and others left out
  void checkFingers(Check& c)
  {
    Animation* animation = c.animation;
    const int last = c.last;
    const QHash<BVHNode*, bool>& moves = c.moves;
    Findings& findings = c.findings;
    struct Past { QString joint; int frame = 0; int frames = 0; double degrees = 0, limit = 0; QString what; };
    QList<Past> backwards, thumb;
    QJsonArray crossed, missing;
    QStringList crossedWords, missingWords;
    bool anyHand = false;
    const HandPose::Side sides[2] = {HandPose::Side::Left, HandPose::Side::Right};
    const char* handWords[2] = {"left hand", "right hand"};
    HandAxes::JointAxes axes[2][HandPose::jointCount];
    HandAxes::Range ranges[2][HandPose::jointCount];
    bool hasHand[2] = {false, false};
    for (int h = 0; h < 2; h++)
    {
      if (!HandAxes::handFrame(animation, sides[h]).ok) continue;
      hasHand[h] = anyHand = true;
      bool fingerMoves[HandPose::fingerCount] = {};
      bool anyMoves = false;
      for (int row = 0; row < HandPose::jointCount; row++)
      {
        axes[h][row] = HandAxes::calibrate(animation, sides[h], row);
        ranges[h][row] = HandAxes::rangeOf(animation, sides[h], row, axes[h][row]);
        BVHNode* node = PoseDescribe::findJoint(animation, axes[h][row].joint);
        if (node && moves.value(node)) fingerMoves[row / HandPose::partCount] = anyMoves = true;
      }
      QStringList left;
      for (int finger = 0; finger < HandPose::fingerCount; finger++)
        if (!fingerMoves[finger]) left << HandAxes::fingerWord(finger);
      if (anyMoves && !left.isEmpty())
      {
        QJsonArray list;
        for (const QString& word : left) list << word;
        missing << QJsonObject{{"hand", handWords[h]}, {"fingers", list}};
        missingWords << QString("%1 of the %2").arg(left.join(", "), handWords[h]);
      }
    }

    if (anyHand && last >= 1)
    {
      const int stride = std::max(1, (last + FINGER_SAMPLES - 1) / FINGER_SAMPLES);
      QHash<QString, int> crossFirst, crossLast;
      QStringList crossOrder;
      auto note = [](QList<Past>& list, const QString& joint, int frame, double degrees, double limit, const QString& what) {
        for (Past& p : list)
          if (p.joint == joint && p.what == what)
          {
            p.frames++;
            if (std::abs(degrees) > std::abs(p.degrees)) p.degrees = degrees;
            return;
          }
        Past p;
        p.joint = joint; p.frame = frame; p.frames = 1; p.degrees = degrees; p.limit = limit; p.what = what;
        list << p;
      };
      for (int f = 1; f <= last; f = (f == last ? last + 1 : std::min(f + stride, last)))
      {
        const QHash<BVHNode*, QMatrix4x4> world = PoseDescribe::worldTransforms(animation, f);
        for (int h = 0; h < 2; h++)
        {
          if (!hasHand[h]) continue;
          const HandPose::Hand hand = HandAxes::readFrame(animation, sides[h], f);
          for (int row = 0; row < HandPose::jointCount; row++)
          {
            const HandAxes::Range& range = ranges[h][row];
            if (!range.ok) continue;
            const double bend = HandAxes::bendOf(axes[h][row], hand[row]);
            const bool isThumb = row < HandPose::partCount;
            if (bend < -range.back)
              note(isThumb ? thumb : backwards, axes[h][row].joint, f + 1, bend, -range.back, "back");
            else if (isThumb && bend > range.bend)
              note(thumb, axes[h][row].joint, f + 1, bend, range.bend, "bend");
            if (isThumb && range.spreadLow < range.spreadHigh)
            {
              const double spread = HandAxes::spreadOf(axes[h][row], hand[row]);
              if (spread < range.spreadLow) note(thumb, axes[h][row].joint, f + 1, spread, range.spreadLow, "spread");
              else if (spread > range.spreadHigh) note(thumb, axes[h][row].joint, f + 1, spread, range.spreadHigh, "spread");
            }
          }
          const QJsonObject words = HandAxes::describeHand(animation, sides[h], f, world);
          const QJsonObject bends = words["bend"].toObject();
          for (const QJsonValue& v : words["crossing"].toArray())
          {
            // a curled finger's tip lies under its neighbour without crossing it: only fingers
            // bent at most CROSS_BEND count ("ring crosses pinky" with the pinky closed is a fist)
            const QStringList two = v.toString().split(QStringLiteral(" crosses "));
            if (two.size() == 2 && (bends[two[0]].toInt() > CROSS_BEND || bends[two[1]].toInt() > CROSS_BEND)) continue;
            const QString key = QString("%1: %2").arg(handWords[h], v.toString());
            if (!crossFirst.contains(key)) { crossFirst[key] = f + 1; crossOrder << key; }
            crossLast[key] = f + 1;
          }
        }
      }
      for (const QString& key : crossOrder)
      {
        const int colon = key.indexOf(": ");
        if (crossed.size() < MAX_LIST)
          crossed << QJsonObject{{"hand", key.left(colon)}, {"fingers", key.mid(colon + 2)}, {"frames", span(crossFirst[key], crossLast[key])}};
        crossedWords << key;
      }
    }

    auto pastJson = [](const QList<Past>& list) {
      QJsonArray out;
      for (const Past& p : list.mid(0, MAX_LIST))
        out << QJsonObject{{"joint", p.joint}, {"first_frame", p.frame}, {"frames", p.frames}, {"what", p.what},
                           {"degrees", round1(p.degrees)}, {"limit", round1(p.limit)}};
      return out;
    };
    if (anyHand)
    {
      if (!backwards.isEmpty())
      {
        const Past& first = backwards.first();
        findings.add("warning", "finger_backwards",
                     QString("%1 finger joint%2 bend%3 backwards further than a hand can, first %4 at frame %5 (%6 degrees back, a hand goes about %7). "
                             "Use set_hand with a bend of 0 or more for that finger.")
                       .arg(backwards.size()).arg(backwards.size() == 1 ? "" : "s").arg(backwards.size() == 1 ? "s" : "")
                       .arg(first.joint).arg(first.frame).arg(number(-first.degrees, 0)).arg(number(-first.limit, 0)),
                     QString("%1 finger%2 bent backwards").arg(backwards.size()).arg(backwards.size() == 1 ? "" : "s"),
                     QJsonObject{{"joints", pastJson(backwards)}, {"count", int(backwards.size())}});
      }
      else findings.passed << "finger_backwards";

      if (!thumb.isEmpty())
      {
        const Past& first = thumb.first();
        const QString how = first.what == "back" ? QString("bent %1 degrees backwards").arg(number(-first.degrees, 0))
                          : first.what == "bend" ? QString("bent %1 degrees towards the palm").arg(number(first.degrees, 0))
                                                 : QString("turned %1 degrees sideways").arg(number(first.degrees, 0));
        findings.add("warning", "thumb_range",
                     QString("The thumb goes out of its range in %1 joint%2, first %3 at frame %4 (%5, the limit is %6). "
                             "Use set_hand with a thumb word (rest, close, out, across) instead of setting the thumb joints by hand.")
                       .arg(thumb.size()).arg(thumb.size() == 1 ? "" : "s").arg(first.joint).arg(first.frame).arg(how)
                       .arg(number(std::abs(first.limit), 0)),
                     QString("thumb out of range"), QJsonObject{{"joints", pastJson(thumb)}, {"count", int(thumb.size())}});
      }
      else findings.passed << "thumb_range";

      if (!crossedWords.isEmpty())
      {
        const QJsonObject first = crossed.first().toObject();
        findings.add("warning", "finger_crossing",
                     QString("Fingertips cross: %1 (first on frames %2 to %3). Fingers lie side by side; lower the spread or bend the two fingers alike.")
                       .arg(crossedWords.join("; ")).arg(first["frames"].toObject()["from"].toInt()).arg(first["frames"].toObject()["to"].toInt()),
                     QString("fingers crossing"), QJsonObject{{"crossings", crossed}, {"count", int(crossedWords.size())}});
      }
      else findings.passed << "finger_crossing";

      if (!missingWords.isEmpty())
        findings.add("warning", "fingers_missing",
                     QString("Some fingers are not in the animation: the %1 never move from frame 1, so in Second Life they keep the pose of another animation "
                             "while the other fingers of that hand follow this one. Give every finger of an animated hand a key (set_hand sets all five).")
                       .arg(missingWords.join("; ")),
                     QString("fingers missing"), QJsonObject{{"hands", missing}});
      else findings.passed << "fingers_missing";
    }
  }

  // hip offset from frame 1, per axis, as the .anim format stores it
  void checkHipOffset(Check& c, const Motion& m)
  {
    const int last = c.last;
    Findings& findings = c.findings;
    const MotionDescribe::Samples& s = m.s;
    double worst = 0;
    int worstFrame = 0;
    for (int f = 0; f <= last; f++)
    {
      const QVector3D d = s.position["hip"][f] - s.position["hip"][0];
      const double m = qMax(qAbs(d.x()), qMax(qAbs(d.y()), qAbs(d.z())));
      if (m > worst) { worst = m; worstFrame = f; }
    }
    if (worst > HIP_LIMIT_INCHES)
      findings.add("error", "hip_offset",
                   QString("The hip moves %1 inches (%2 m) from frame 1 at frame %3; Second Life takes at most 5 m on each axis and cuts the rest.")
                     .arg(number(worst, 0)).arg(number(worst * AnimExport::INCHES_TO_METERS)).arg(worstFrame + 1),
                   "hip moves over 5 m", QJsonObject{{"frame", worstFrame + 1}, {"inches", round1(worst)}});
    else findings.passed << "hip_offset";
  }

  // a foot under the floor Second Life stands the figure on
  void checkUnderFloor(Check& c, const Motion& m)
  {
    const int last = c.last;
    Findings& findings = c.findings;
    const MotionDescribe::Samples& s = m.s;
    const int played = m.played;
    const double floorAnkle = m.floorAnkle;
    std::vector<bool> under;
    double deepest = 0;
    for (int f = played; f <= last; f++)
    {
      const double low = qMin(s.position["lFoot"][f].y(), s.position["rFoot"][f].y());
      under.push_back(low < floorAnkle - UNDER_FLOOR_TOLERANCE);
      deepest = qMax(deepest, floorAnkle - low);
    }
    int total = 0;
    const QJsonArray spans = spansOf(under, played + 1, 1, &total);
    if (total)
      findings.add("warning", "foot_under_floor",
                   QString("A foot goes up to %1 inches under the floor (frames %2 to %3%4). Second Life stands the hip of frame 1 at standing height, "
                           "so lower the hip less or bend the legs.")
                     .arg(number(deepest)).arg(spans.first().toObject()["from"].toInt()).arg(spans.first().toObject()["to"].toInt())
                     .arg(total > 1 ? QString(" and %1 more stretches").arg(total - 1) : QString()),
                   "foot under the floor", QJsonObject{{"frames", spans}, {"inches", round1(deepest)}});
    else findings.passed << "foot_under_floor";
  }

  // both feet above that floor for a long time
  void checkFloating(Check& c, const Motion& m)
  {
    const int last = c.last;
    const double frameTime = c.frameTime;
    Findings& findings = c.findings;
    const MotionDescribe::Samples& s = m.s;
    const int played = m.played;
    const double floorAnkle = m.floorAnkle;
    std::vector<bool> air;
    for (int f = played; f <= last; f++)
      air.push_back(qMin(s.position["lFoot"][f].y(), s.position["rFoot"][f].y()) > floorAnkle + FLOATING_HEIGHT);
    const int minSteps = int(std::ceil(FLOATING_SECONDS / frameTime)) + 1;
    int total = 0;
    const QJsonArray spans = spansOf(air, played + 1, minSteps, &total);
    if (total)
      findings.add("warning", "floating",
                   QString("Both feet are off the floor for %1 s or more (frames %2 to %3). If the figure should stand, lower the hip or straighten the legs; "
                           "for sitting on something this is expected.")
                     .arg(number(FLOATING_SECONDS)).arg(spans.first().toObject()["from"].toInt()).arg(spans.first().toObject()["to"].toInt()),
                   "floating", QJsonObject{{"frames", spans}});
    else findings.passed << "floating";
  }

  // foot sliding, as the foot lock (src/footlock.h) holds and lifts it: a
  // planted foot that strays from where it stands, or a foot that glides
  // flat along the floor (heel and toe both down) instead of stepping
  void checkFootSliding(Check& c, const Motion& m)
  {
    const int last = c.last;
    const double frameTime = c.frameTime;
    Findings& findings = c.findings;
    const MotionDescribe::Samples& s = m.s;
    const int played = m.played;
    double floorY = s.position["lFoot"][played].y();
    for (int f = played; f <= last; f++)
      floorY = qMin(floorY, double(qMin(s.position["lFoot"][f].y(), s.position["rFoot"][f].y())));
    QJsonArray slides;
    QStringList where;
    int strays = 0, glides = 0;
    double worstStray = 0, longestGlide = 0;
    auto flatStep = [](const QVector3D& a, const QVector3D& b) { QVector3D d = b - a; d.setY(0); return double(d.length()); };
    for (const QString& side : {QStringLiteral("lFoot"), QStringLiteral("rFoot")})
    {
      const std::vector<QVector3D>& p = s.position[side];
      const std::vector<QVector3D>& toe = s.toe.contains(side) ? s.toe[side] : p;
      const QString foot = side == "lFoot" ? "left" : "right";
      // planted: ankle down and nearly still, for PLANT_FRAMES frames or more
      std::vector<bool> still;
      for (int f = played; f <= last; f++)
      {
        const int a = qMax(f - 1, played), b = qMin(f + 1, last);
        const double speed = b > a ? double((p[b] - p[a]).length()) / ((b - a) * frameTime) : 0.0;
        still.push_back(p[f].y() - floorY < CONTACT_HEIGHT && speed < PLANT_SPEED);
      }
      std::vector<double> ankleDown, toeDown;
      int footStrays = 0, footGlides = 0;
      for (int i = 0; i < int(still.size());)
      {
        if (!still[i]) { i++; continue; }
        int e = i;
        while (e + 1 < int(still.size()) && still[e + 1]) e++;
        if (e - i + 1 >= PLANT_FRAMES)
        {
          QVector3D pin;
          for (int k = i; k <= e; k++) pin += p[played + k];
          pin /= float(e - i + 1);
          double drift = 0;
          for (int k = i; k <= e; k++) drift = qMax(drift, flatStep(pin, p[played + k]));
          // further than MAX_DRIFT_INCHES from the middle is a foot dragged on
          // purpose (a crawl), which the foot lock leaves alone: not counted
          if (drift > MAX_DRIFT_INCHES) { i = e + 1; continue; }
          for (int k = i; k <= e; k++)
          {
            ankleDown.push_back(p[played + k].y());
            toeDown.push_back(toe[played + k].y());
          }
          // from the middle: first to last can be twice as far apart
          if (2 * drift > STRAY_INCHES)
          {
            footStrays++;
            worstStray = qMax(worstStray, 2 * drift);
            if (slides.size() < MAX_LIST)
              slides << QJsonObject{{"from", played + i + 1}, {"to", played + e + 1}, {"foot", foot}, {"what", "strays"}, {"inches", round1(2 * drift)}};
          }
        }
        i = e + 1;
      }
      // gliding: heel and toe within GLIDE_HEIGHT of where they stand when planted
      if (!ankleDown.empty())
      {
        auto median = [](std::vector<double> v) { std::nth_element(v.begin(), v.begin() + long(v.size() / 2), v.end()); return v[v.size() / 2]; };
        const double ankleLevel = median(ankleDown), toeLevel = median(toeDown);
        auto flat = [&](int f) { return p[f].y() - ankleLevel < GLIDE_HEIGHT && toe[f].y() - toeLevel < GLIDE_HEIGHT; };
        for (int f = played; f < last;)
        {
          const bool moving = flat(f) && flat(f + 1) && flatStep(p[f], p[f + 1]) / frameTime > GLIDE_SPEED;
          if (!moving) { f++; continue; }
          int e = f;
          double distance = 0;
          while (e < last && flat(e) && flat(e + 1) && flatStep(p[e], p[e + 1]) / frameTime > GLIDE_SPEED)
          {
            distance += flatStep(p[e], p[e + 1]);
            e++;
          }
          if (distance >= GLIDE_DISTANCE)
          {
            footGlides++;
            longestGlide = qMax(longestGlide, distance);
            if (slides.size() < MAX_LIST)
              slides << QJsonObject{{"from", f + 1}, {"to", e + 1}, {"foot", foot}, {"what", "glides"}, {"inches", round1(distance)}};
          }
          f = e;
        }
      }
      if (footStrays) where << QString("%1 foot strays while planted %2 time%3").arg(foot).arg(footStrays).arg(footStrays == 1 ? "" : "s");
      if (footGlides) where << QString("%1 foot glides flat along the floor %2 time%3").arg(foot).arg(footGlides).arg(footGlides == 1 ? "" : "s");
      strays += footStrays;
      glides += footGlides;
    }
    if (strays + glides)
      findings.add("warning", "foot_sliding",
                   QString("A foot slides (%1). Use keep_feet_still: it holds a planted foot where it stands and lifts a gliding foot into a low step.")
                     .arg(where.join(", ")),
                   "foot sliding",
                   QJsonObject{{"frames", slides}, {"strays", strays}, {"glides", glides},
                               {"worst_stray_inches", round1(worstStray)}, {"longest_glide_inches", round1(longestGlide)}});
    else findings.passed << "foot_sliding";
  }

  // jerks: one step much bigger than both neighbours
  void checkJerks(Check& c, const Motion& m)
  {
    Findings& findings = c.findings;
    const MotionDescribe::Samples& s = m.s;
    const int played = m.played;
    QJsonArray jerks;
    int total = 0;
    auto look = [&](const QString& joint, const std::vector<double>& step, double minimum, const QString& unit) {
      for (int i = 1; i + 1 < int(step.size()); i++)
      {
        if (i < played) continue;
        const double around = qMax(step[i - 1], step[i + 1]);
        if (step[i] >= minimum && step[i] >= JERK_RATIO * around)
        {
          if (total < MAX_LIST)
            jerks << QJsonObject{{"joint", joint}, {"from", i + 1}, {"to", i + 2}, {unit, round1(step[i])}};
          total++;
        }
      }
    };
    for (const QString& name : s.joints)
    {
      const std::vector<QQuaternion>& q = s.orientation[name];
      std::vector<double> step;
      for (int i = 0; i + 1 < s.count; i++) step.push_back(MathUtil::angleDegrees(q[i], q[i + 1]));
      look(name, step, JERK_DEGREES, "degrees");
    }
    {
      std::vector<double> step;
      for (int i = 0; i + 1 < s.count; i++) step.push_back((s.position["hip"][i + 1] - s.position["hip"][i]).length());
      look("hip position", step, JERK_INCHES, "inches");
    }
    if (total)
    {
      const QJsonObject first = jerks.first().toObject();
      findings.add("warning", "jerk",
                   QString("%1 sudden jump%2 in a single frame, first %3 from frame %4 to %5. Add a key in between or ease the change.")
                     .arg(total).arg(total == 1 ? "" : "s").arg(first["joint"].toString()).arg(first["from"].toInt()).arg(first["to"].toInt()),
                   QString("%1 jerk%2").arg(total).arg(total == 1 ? "" : "s"), QJsonObject{{"jumps", jerks}, {"count", total}});
    }
    else findings.passed << "jerk";
  }

  // dead start: the first frame anything moves
  void checkDeadStart(Check& c, const Motion& m)
  {
    const double frameTime = c.frameTime;
    Findings& findings = c.findings;
    const MotionDescribe::Samples& s = m.s;
    const int played = m.played;
    int firstMove = -1;
    for (int i = played; i + 1 < s.count && firstMove < 0; i++)
    {
      if ((s.position["hip"][i + 1] - s.position["hip"][i]).length() / frameTime >= DEAD_START_HIP_SPEED) firstMove = i;
      for (const QString& name : s.joints)
        if (MathUtil::angleDegrees(s.orientation[name][i], s.orientation[name][i + 1]) / frameTime >= DEAD_START_SPEED) { firstMove = i; break; }
    }
    const double still = firstMove < 0 ? 0.0 : (firstMove - played) * frameTime;
    if (firstMove >= 0 && still >= DEAD_START_SECONDS)
      findings.add("warning", "dead_start",
                   QString("Nothing moves for the first %1 s (frames %2 to %3). Start the motion earlier or remove the frames before it.")
                     .arg(number(still, 2)).arg(played + 1).arg(firstMove + 1),
                   QString("dead start (%1 s)").arg(number(still, 2)), QJsonObject{{"frames", span(played + 1, firstMove + 1)}, {"seconds", round2(still)}});
    else findings.passed << "dead_start";
  }

  // the loop seam, as describe_motion judges it
  void checkLoopSeam(Check& c)
  {
    Animation* animation = c.animation;
    Findings& findings = c.findings;
    const QJsonObject seam = MotionDescribe::loopSeam(animation);
    const QString verdict = seam["seam"].toString();
    if (verdict == "jump" || verdict == "small jump")
    {
      QStringList names;
      for (const QJsonValue& v : seam["joints"].toArray())
        names << QString("%1 %2 degrees").arg(v.toObject()["friendly"].toString()).arg(number(v.toObject()["degrees"].toDouble(), 0));
      if (seam["hip_jump"].toDouble() > 0.5) names << QString("hip %1 inches").arg(number(seam["hip_jump"].toDouble()));
      findings.add(verdict == "jump" ? "warning" : "note", "loop_seam",
                   QString("If the animation loops, it %1 from frame %2 back to frame %3 (%4). Make the last key equal to the first key of the loop.")
                     .arg(verdict == "jump" ? "jumps" : "jumps a little").arg(seam["loop_out"].toInt()).arg(seam["loop_in"].toInt()).arg(names.join(", ")),
                   QString("loop seam %1").arg(verdict), seam);
    }
    else findings.passed << "loop_seam";
  }

  // the motion, frame by frame (needs two frames or more)
  void checkMotion(Check& c)
  {
    if (c.frames < 2)
    {
      c.findings.passed << "hip_offset" << "foot_under_floor" << "floating" << "foot_sliding" << "jerk" << "dead_start" << "loop_seam";
      return;
    }
    Motion m;
    m.s = MotionDescribe::sample(c.animation, 0, c.last);
    m.played = c.frames > 2 ? 1 : 0;   // Second Life does not play frame 1
    checkHipOffset(c, m);

    // the floor Second Life stands the figure on: frame 1's hip at standing
    // height, the legs straight down (the start pose)
    BVHNode* thigh = PoseDescribe::findJoint(c.animation, "lThigh");
    BVHNode* shin = PoseDescribe::findJoint(c.animation, "lShin");
    BVHNode* foot = PoseDescribe::findJoint(c.animation, "lFoot");
    const double legDrop = -(thigh->offset[1] + shin->offset[1] + foot->offset[1]);
    m.floorAnkle = m.s.position["hip"][0].y() - legDrop;
    checkUnderFloor(c, m);
    checkFloating(c, m);
    checkFootSliding(c, m);
    checkJerks(c, m);
    checkDeadStart(c, m);
    checkLoopSeam(c);
  }

  // ---------------------------------------------------------- keys that change nothing: a key equal
  // to the key before it and the one after it (or the last key, equal to the one before)
  void checkIdenticalKeys(Check& c)
  {
    const int last = c.last;
    const QList<BVHNode*>& joints = c.joints;
    BVHNode* positionNode = c.positionNode;
    Findings& findings = c.findings;
    QJsonArray which;
    int total = 0;
    auto same = [](const FrameData& a, const FrameData& b) {
      const QVector3D r = a.rotation() - b.rotation(), p = a.position() - b.position();
      return qAbs(r.x()) < SAME_KEY && qAbs(r.y()) < SAME_KEY && qAbs(r.z()) < SAME_KEY &&
             qAbs(p.x()) < SAME_KEY && qAbs(p.y()) < SAME_KEY && qAbs(p.z()) < SAME_KEY;
    };
    QList<BVHNode*> withPosition = joints;
    withPosition.prepend(positionNode);
    for (BVHNode* node : withPosition)
    {
      QList<int> keys;
      for (int k : node->keyframeList()) if (k <= last) keys << k;
      int count = 0;
      for (int i = 1; i < keys.size(); i++)
      {
        const FrameData here = node->frameData(keys[i]);
        const bool sameBefore = same(here, node->frameData(keys[i - 1]));
        const bool sameAfter = i + 1 < keys.size() ? same(here, node->frameData(keys[i + 1])) : true;
        if (sameBefore && sameAfter) count++;
      }
      if (count)
      {
        if (which.size() < MAX_LIST) which << QJsonObject{{"joint", node == positionNode ? QString("hip position") : node->name()}, {"keys", count}};
        total += count;
      }
    }
    if (total)
      findings.add("note", "identical_keys",
                   QString("%1 key%2 change%3 nothing (equal to the keys around them); deleting them changes nothing. "
                           "Keep them only to protect a hold while you edit.")
                     .arg(total).arg(total == 1 ? "" : "s").arg(total == 1 ? "s" : ""),
                   QString("%1 identical key%2").arg(total).arg(total == 1 ? "" : "s"), QJsonObject{{"joints", which}, {"count", total}});
    else findings.passed << "identical_keys";
  }

  // the answer: findings by severity, the checks passed and a one-line summary
  QJsonObject answerOf(const Check& c, double duration)
  {
    const int frames = c.frames;
    const Findings& findings = c.findings;
    QJsonArray all;
    for (const QJsonValue& v : findings.errors) all << v;
    for (const QJsonValue& v : findings.warnings) all << v;
    for (const QJsonValue& v : findings.notes) all << v;
    QJsonArray passed;
    for (const QString& name : findings.passed) passed << name;

    QJsonObject answer;
    answer["ok"] = true;
    answer["frames"] = frames;
    answer["seconds"] = round2(duration);
    answer["errors"] = int(findings.errors.size());
    answer["warnings"] = int(findings.warnings.size());
    answer["notes"] = int(findings.notes.size());
    answer["findings"] = all;
    answer["passed"] = passed;

    QStringList parts;
    auto count = [](int n, const char* word) { return QString("%1 %2%3").arg(n).arg(word).arg(n == 1 ? "" : "s"); };
    if (findings.errors.isEmpty() && findings.warnings.isEmpty())
      parts << "No errors or warnings";
    else
      parts << count(int(findings.errors.size()), "error") + ", " + count(int(findings.warnings.size()), "warning");
    QStringList words = findings.errorWords + findings.warningWords;
    if (!words.isEmpty()) parts.last() += ": " + words.join(", ");
    if (!findings.noteWords.isEmpty()) parts << "notes: " + findings.noteWords.join(", ");
    answer["summary"] = parts.join("; ") + ".";
    return answer;
  }

}

QJsonObject AnimCheck::check(Animation* animation)
{
  Check c;
  c.animation = animation;
  c.frames = animation->getNumberOfFrames();
  c.last = c.frames - 1;
  c.frameTime = animation->frameTime();
  if (!std::isfinite(c.frameTime) || c.frameTime <= 0) c.frameTime = 1.0 / 30.0;

  for (const QString& name : {QStringLiteral("hip"), QStringLiteral("lThigh"), QStringLiteral("lShin"), QStringLiteral("lFoot"),
                              QStringLiteral("rFoot")})
    if (!PoseDescribe::findJoint(animation, name))
      return QJsonObject{{"ok", false}, {"error", QString("The skeleton has no joint %1, so the animation cannot be checked.").arg(name)}};

  SkeletonWalk::collect(animation->getMotion(), c.joints);
  c.positionNode = animation->getNode(0);

  const double duration = checkLength(c);
  checkWhatMoves(c);
  checkFrameOne(c);
  checkJointLimits(c);
  checkFingers(c);
  checkMotion(c);
  checkIdenticalKeys(c);
  return answerOf(c, duration);
}
