/*
 * PinglyMotion - the text card of a reference library clip (WP-02 task E1, issue 19)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <algorithm>
#include <cmath>
#include <vector>

#include <QJsonArray>
#include <QMatrix4x4>
#include <QStringList>
#include <QVector3D>

#include "animation.h"
#include "mathutil.h"
#include "animexport.h"
#include "bvhnode.h"
#include "motiondescribe.h"
#include "posedescribe.h"

#include "librarycard.h"

namespace
{
  // ------------------------------------------------------------ thresholds
  // Every word on a card comes from these (and from the thresholds of motiondescribe.cpp).

  // postures, by the hip's height compared with its height in the clip's own rest pose (frame 1,
  // both measured from the clip's lowest ankle), by how upright the torso is (the vertical share of
  // the hip-to-head line) and by how vertical the thighs are (the vertical share of the line from
  // the hip joint to the knee, 1 is straight down, 0 is level)
  const double UPRIGHT_FROM = 0.5;          // the torso is upright from this share (60 degrees from level)
  const double STAND_HIP_FROM = 0.7;        // standing: hip and thighs at least this share of the rest pose
  const double STAND_THIGH_FROM = 0.7;
  const double SIT_THIGH_BELOW = 0.35;      // sitting: the thighs are near level or higher
  const double KNEEL_HIP_BELOW = 0.55;      // kneeling: thighs still upright but the hip this low
  const double KNEEL_THIGH_FROM = 0.6;
  const double LYING_HIP_BELOW = 0.25;      // torso level and the hip this low: lying
  const double ALL_FOURS_HIP_BELOW = 0.6;   // torso level and the hip this low: on hands and knees
  const double FACE_UP_FROM = 0.5;          // lying: the front of the hip points up (on the back) or down (on the front) from this share
  // a posture shorter than this many frames is part of the move between two others, not a stop
  const int POSTURE_MIN_FRAMES = 6;

  // near the floor, in inches (2.54 cm): an ankle at most this far above the lowest ankle of the clip
  const double FOOT_DOWN_HEIGHT = 2.0;
  // a hand is "near the floor" within this height of the floor (its joint is the wrist)
  const double HAND_NEAR_FLOOR = 8.0;
  // a knee is "near the floor" within this height
  const double KNEE_NEAR_FLOOR = 7.0;

  // a joint is listed in a key pose when one of its axes is at least this many degrees from zero
  const double JOINT_LISTED_FROM = 1.0;

  // transition: the posture at the end of the clip differs from the posture at its start
  // (postures of POSTURE_MIN_FRAMES frames or more)

  // loops: the joints end where they start (describe_motion's seam words "smooth" or "small jump", the hip's own travel not counted)
  // held pose: no joint's main axis spans more than this (degrees), the hip stays within it (inches)
  const double HELD_MOVE_DEGREES = 8.0;
  const double HELD_HIP_INCHES = 2.0;

  // travel: the hip's way over the floor, in inches (1 m is 39 in); under STAYS_UNDER the clip stays in place
  const double STAYS_UNDER = 8.0;
  const double TRAVELS_FROM = 39.0;

  const int MAX_STEPS = 12;

  // ------------------------------------------------------------ helpers

  using MathUtil::round1;

  QString inches(double v)
  {
    return QString("%1 in (%2 m)").arg(QString::number(v, 'f', 1))
        .arg(QString::number(v * AnimExport::INCHES_TO_METERS, 'f', 2));
  }

  QString degrees(double v) { return QString::number(std::round(v), 'f', 0); }

  struct KeyPose
  {
    int frame = 0;   // 0-based
    LibraryCard::Posture posture = LibraryCard::Posture::Standing;
    double hip = 0, head = 0;   // inches above the clip's lowest ankle
    bool footDown[2] = {false, false}, handNear[2] = {false, false}, kneeNear[2] = {false, false};
    QStringList joints;
  };

  struct FrameShape
  {
    double hipShare = 1, thighShare = 1, upright = 1, frontUp = 0;
    bool torsoUp = true;
  };

  LibraryCard::Posture postureOf(const FrameShape& f)
  {
    using P = LibraryCard::Posture;
    if (f.torsoUp && f.upright >= UPRIGHT_FROM)
    {
      if (f.hipShare >= STAND_HIP_FROM && f.thighShare >= STAND_THIGH_FROM) return P::Standing;
      if (f.thighShare < SIT_THIGH_BELOW) return P::Sitting;
      if (f.hipShare < KNEEL_HIP_BELOW && f.thighShare >= KNEEL_THIGH_FROM) return P::Kneeling;
      return P::Crouched;
    }
    if (f.hipShare < LYING_HIP_BELOW)
      return f.frontUp >= FACE_UP_FROM ? P::LyingOnBack : f.frontUp <= -FACE_UP_FROM ? P::LyingOnFront : P::LyingOnSide;
    if (f.hipShare < ALL_FOURS_HIP_BELOW) return P::OnAllFours;
    return P::BentOver;
  }

  QString contactWords(const KeyPose& k)
  {
    QStringList parts;
    parts << (k.footDown[0] && k.footDown[1] ? "both feet down" : k.footDown[0] ? "left foot down only" : k.footDown[1] ? "right foot down only" : "both feet off the floor");
    if (k.kneeNear[0] || k.kneeNear[1])
      parts << (k.kneeNear[0] && k.kneeNear[1] ? "both knees near the floor" : k.kneeNear[0] ? "left knee near the floor" : "right knee near the floor");
    if (k.handNear[0] || k.handNear[1])
      parts << (k.handNear[0] && k.handNear[1] ? "both hands near the floor" : k.handNear[0] ? "left hand near the floor" : "right hand near the floor");
    return parts.join(", ");
  }
}

QString LibraryCard::postureName(Posture posture)
{
  switch (posture)
  {
    case Posture::Standing: return "standing";
    case Posture::Crouched: return "crouched (knees bent, hip lowered)";
    case Posture::Sitting: return "sitting or squatting (thighs level or higher)";
    case Posture::Kneeling: return "kneeling (thighs upright, hip low)";
    case Posture::BentOver: return "bent over";
    case Posture::OnAllFours: return "on hands and knees";
    case Posture::LyingOnBack: return "lying on the back";
    case Posture::LyingOnFront: return "lying on the front";
    case Posture::LyingOnSide: return "lying on the side";
  }
  return QString();
}

QJsonObject LibraryCard::make(Animation* animation, const QString& source)
{
  QJsonObject card;
  const int frames = animation ? animation->getNumberOfFrames() : 0;
  if (frames < 2) return card;
  const int from = 1, to = frames - 1;   // 0-based; frame 0 is the rest pose that is not played

  const MotionDescribe::Samples s = MotionDescribe::sample(animation, 0, to);   // index i is frame i
  if (!s.position.contains("hip") || !s.position.contains("head") || !s.position.contains("lFoot") || !s.position.contains("rFoot"))
    return card;
  const QJsonObject d = MotionDescribe::describe(animation, from, to);

  const std::vector<QVector3D>& hipP = s.position["hip"];
  const std::vector<QVector3D>& headP = s.position["head"];
  // heights are measured from the clip's own floor: the lowest ankle of the clip (describe_motion's rule),
  // compared with the same heights in the rest pose, so a clip whose hip stays at standing height while
  // the legs fold (Mesh2Motion sitting) still reads as sitting
  const double restFloor = std::min(s.position["lFoot"][0].y(), s.position["rFoot"][0].y());
  const double hipRest = hipP[0].y() - restFloor;
  double floor = std::min(s.position["lFoot"][from].y(), s.position["rFoot"][from].y());
  for (int i = from; i <= to; i++) floor = std::min({floor, double(s.position["lFoot"][i].y()), double(s.position["rFoot"][i].y())});
  double hipLowest = hipP[from].y() - floor, hipHighest = hipLowest;
  for (int i = from; i <= to; i++)
  {
    hipLowest = std::min(hipLowest, double(hipP[i].y() - floor));
    hipHighest = std::max(hipHighest, double(hipP[i].y() - floor));
  }

  // ---- steps
  QStringList steps;
  {
    // describe_motion's one-line summary, but without its "the X most" part: when two joints turn almost the
    // same, the compiler and the Qt version decide which one is "most" (the CI runner and a sandbox differed on
    // the head and the neck), so the biggest moves are listed below by a rule of ours instead
    QStringList parts = d.value("summary").toString().split("; ");
    for (QString& part : parts)
      if (part.contains(" most (turns up to"))
      {
        const int moving = d.value("joints").toArray().size();
        part = QString("%1 %2 move").arg(moving).arg(moving == 1 ? "joint" : "joints");
      }
    steps << parts.join("; ");
  }
  const QJsonObject hip = d.value("hip").toObject();
  {
    QString line = QString("Hip: starts %1 above the clip's lowest ankle, ends %2, lowest %3, highest %4 (standing in the rest pose: %5)")
        .arg(inches(hipP[from].y() - floor), inches(hipP[to].y() - floor), inches(hipLowest), inches(hipHighest), inches(hipRest));
    const double path = hip.value("floor_path").toDouble();
    const double forward = hip.value("forward").toDouble(), left = hip.value("left").toDouble();
    if (path < STAYS_UNDER) line += "; stays in place";
    else line += QString("; travels %1 along the floor (%2, %3, as the figure faces)")
        .arg(inches(path), forward >= 0 ? inches(forward) + " forward" : inches(-forward) + " back", left >= 0 ? inches(left) + " to the left" : inches(-left) + " to the right");
    steps << line + ".";
  }
  const QJsonObject contact = d.value("contact").toObject();
  {
    QStringList parts;
    for (const char* side : {"lFoot", "rFoot"})
    {
      const QJsonObject foot = contact.value(side).toObject();
      parts << QString("%1 foot down %2% of the time, %3")
          .arg(side[0] == 'l' ? "left" : "right").arg(int(foot.value("on_floor_percent").toDouble()))
          .arg(foot.value("landings").toInt() == 1 ? QString("1 landing") : QString("%1 landings").arg(foot.value("landings").toInt()));
    }
    QString line = "Feet: " + parts.join("; ");
    const QJsonArray air = contact.value("both_feet_off_floor").toArray();
    if (!air.isEmpty()) line += QString("; both feet off the floor in %1 stretches").arg(air.size());
    const double slide = std::max(contact.value("lFoot").toObject().value("slide_top_speed").toDouble(),
                                  contact.value("rFoot").toObject().value("slide_top_speed").toDouble());
    if (slide >= 2.0) line += QString("; the ankle of a foot that is down moves along the floor up to %1 in/s").arg(round1(slide));
    steps << line + ".";
  }
  {
    // the joints that turn furthest, the first few; sorted here by the reach to the nearest 5 degrees and then by
    // name, so two joints that turn almost the same come in the same order on every platform
    struct Moved { QString text, name; double reach; };
    std::vector<Moved> moved;
    for (const QJsonValue& v : d.value("joints").toArray())
    {
      const QJsonObject j = v.toObject();
      const double reach = std::round(j.value("reach").toDouble() / 5.0) * 5.0;
      moved.push_back({QString("%1 (%2 axis, %3 degrees, %4)").arg(j.value("friendly").toString(), j.value("axis").toString(),
                                                                 degrees(j.value("reach").toDouble()), j.value("speed").toString()),
                       j.value("joint").toString(), reach});
    }
    std::sort(moved.begin(), moved.end(), [](const Moved& x, const Moved& y) {
      return x.reach != y.reach ? x.reach > y.reach : x.name < y.name;
    });
    QStringList parts;
    for (size_t i = 0; i < moved.size() && i < 5; i++) parts << moved[i].text;
    if (!parts.isEmpty())
      steps << QString("Biggest joint moves: %1%2.").arg(parts.join("; "))
                   .arg(moved.size() > size_t(parts.size()) ? QString(" and %1 more").arg(moved.size() - parts.size()) : QString());
  }
  const QJsonObject paths = d.value("paths").toObject();
  {
    QStringList parts;
    for (const QString& name : {QStringLiteral("lHand"), QStringLiteral("rHand")})
    {
      if (!paths.contains(name)) continue;
      const QJsonObject p = paths.value(name).toObject();
      parts << QString("%1 hand travels %2 in the body's frame, %3 to %4 in above the floor")
          .arg(name[0] == 'l' ? "left" : "right").arg(round1(p.value("path").toDouble()))
          .arg(round1(p.value("lowest").toDouble())).arg(round1(p.value("highest").toDouble()));
    }
    if (!parts.isEmpty()) steps << "Hands: " + parts.join("; ") + ".";
  }
  const QJsonObject rhythm = d.value("rhythm").toObject();
  if (rhythm.value("repeats").toBool())
  {
    QString line = QString("Rhythm: repeats every %1 s (%2 per minute, %3 cycles)")
        .arg(QString::number(rhythm.value("period_seconds").toDouble(), 'f', 2)).arg(int(rhythm.value("per_minute").toDouble()))
        .arg(round1(rhythm.value("cycles").toDouble()));
    if (rhythm.contains("feet_alternate")) line += rhythm.value("feet_alternate").toBool() ? "; the feet alternate" : "; the feet do not alternate";
    steps << line + ".";
  }
  else steps << "Rhythm: does not repeat.";
  const QJsonObject loop = d.value("loop").toObject();
  const QString seam = loop.value("seam").toString();
  const double seamDegrees = loop.value("largest_degrees").toDouble();
  const QString jointSeam = seamDegrees <= 2.0 ? "smooth" : seamDegrees <= 10.0 ? "small jump" : "jump";
  if (hip.value("floor_path").toDouble() >= STAYS_UNDER)
    steps << QString("Loop seam: the joints end %1 degrees from where they start (%2); the hip's travel is not counted.").arg(degrees(seamDegrees), jointSeam);
  else
    steps << QString("Loop seam: %1 (largest joint difference %2 degrees, hip jump %3 in).")
        .arg(seam, degrees(seamDegrees), QString::number(loop.value("hip_jump").toDouble(), 'f', 1));
  while (steps.size() > MAX_STEPS) steps.removeLast();

  // ---- postures, over every played frame
  BVHNode* thigh[2] = {PoseDescribe::findJoint(animation, "lThigh"), PoseDescribe::findJoint(animation, "rThigh")};
  BVHNode* shin[2] = {PoseDescribe::findJoint(animation, "lShin"), PoseDescribe::findJoint(animation, "rShin")};
  const int count = to - from + 1;
  std::vector<LibraryCard::Posture> posture(count);
  std::vector<bool> kneeNear[2] = {std::vector<bool>(count), std::vector<bool>(count)};
  for (int f = from; f <= to; f++)
  {
    const QHash<BVHNode*, QMatrix4x4> world = PoseDescribe::worldTransforms(animation, f);
    FrameShape shape;
    const QVector3D torso = headP[f] - hipP[f];
    shape.torsoUp = torso.y() > 0;
    shape.upright = torso.length() > 0 ? std::abs(torso.y()) / torso.length() : 1.0;
    shape.hipShare = hipRest > 0 ? (hipP[f].y() - floor) / hipRest : 1.0;
    double thighSum = 0;
    int sides = 0;
    for (int side = 0; side < 2; side++)
    {
      if (!thigh[side] || !shin[side]) continue;
      const QVector3D top = world.value(thigh[side]).map(QVector3D());
      const QVector3D knee = world.value(shin[side]).map(QVector3D());
      const QVector3D leg = knee - top;
      thighSum += leg.length() > 0 ? -leg.y() / leg.length() : 1.0;
      sides++;
      kneeNear[side][f - from] = knee.y() <= floor + KNEE_NEAR_FLOOR;
    }
    shape.thighShare = sides ? thighSum / sides : 1.0;
    const QVector3D front = world.value(PoseDescribe::findJoint(animation, "hip")).mapVector(QVector3D(0, 0, 1));
    shape.frontUp = front.length() > 0 ? front.y() / front.length() : 0.0;
    posture[f - from] = postureOf(shape);
  }
  // the stops: runs of POSTURE_MIN_FRAMES frames or more; a shorter run belongs to the move between two stops
  struct Stop { LibraryCard::Posture posture; int first, last; };
  std::vector<Stop> stops;
  {
    std::vector<Stop> runs;
    for (int i = 0; i < count; i++)
    {
      if (!runs.empty() && runs.back().posture == posture[i]) runs.back().last = i;
      else runs.push_back({posture[i], i, i});
    }
    for (const Stop& run : runs)
    {
      if (run.last - run.first + 1 < POSTURE_MIN_FRAMES && !(stops.empty() && &run == &runs.front())) continue;
      if (!stops.empty() && stops.back().posture == run.posture) stops.back().last = run.last;
      else stops.push_back(run);
    }
    if (stops.empty()) stops.push_back({posture.front(), 0, count - 1});
  }
  const LibraryCard::Posture startPosture = stops.front().posture, endPosture = stops.back().posture;
  QStringList stopWords;
  for (const Stop& stop : stops)
    stopWords << QString("%1 (frames %2 to %3)").arg(postureName(stop.posture)).arg(from + stop.first + 1).arg(from + stop.last + 1);
  steps << "Postures, in order: " + stopWords.join(", then ") + ".";

  // ---- key poses
  const int middle = from + (to - from) / 2;
  QList<KeyPose> poses;
  QStringList poseLines;
  const char* labels[3] = {"Start", "Middle", "End"};
  const int frameOf[3] = {from, middle, to};
  for (int k = 0; k < 3; k++)
  {
    const int f = frameOf[k];
    KeyPose p;
    p.frame = f;
    p.hip = hipP[f].y() - floor;
    p.head = headP[f].y() - floor;
    p.posture = posture[f - from];
    p.footDown[0] = s.position["lFoot"][f].y() <= floor + FOOT_DOWN_HEIGHT;
    p.footDown[1] = s.position["rFoot"][f].y() <= floor + FOOT_DOWN_HEIGHT;
    if (s.position.contains("lHand")) p.handNear[0] = s.position["lHand"][f].y() <= floor + HAND_NEAR_FLOOR;
    if (s.position.contains("rHand")) p.handNear[1] = s.position["rHand"][f].y() <= floor + HAND_NEAR_FLOOR;
    p.kneeNear[0] = kneeNear[0][f - from];
    p.kneeNear[1] = kneeNear[1][f - from];
    for (const QString& name : s.joints)
    {
      const QVector3D r = s.rotation[name][f];
      if (std::max({std::abs(r.x()), std::abs(r.y()), std::abs(r.z())}) < JOINT_LISTED_FROM) continue;
      p.joints << QString("%1 %2/%3/%4").arg(name, degrees(r.x()), degrees(r.y()), degrees(r.z()));
    }
    poses << p;
    poseLines << QString("%1 (frame %2): %3; hip %4 above the floor, head %5; %6. Joints x/y/z in degrees: %7.")
        .arg(labels[k]).arg(f + 1).arg(postureName(p.posture), inches(p.hip), inches(p.head), contactWords(p),
                                      p.joints.isEmpty() ? QString("all at 0") : p.joints.join(", "));
  }

  // ---- use
  const bool transition = startPosture != endPosture;

  const bool loops = jointSeam == "smooth" || jointSeam == "small jump";
  double mostSpan = 0;
  const QJsonArray joints = d.value("joints").toArray();
  for (const QJsonValue& j : joints) mostSpan = std::max(mostSpan, j.toObject().value("reach").toDouble());
  const bool held = joints.isEmpty() ||
      (mostSpan < HELD_MOVE_DEGREES && hip.value("bob").toDouble() < HELD_HIP_INCHES);
  const double path = hip.value("floor_path").toDouble();

  QStringList use;
  if (transition)
    use << QString("Transition from %1 to %2: a move between two postures, not a pose that can be held and not made to loop.")
        .arg(postureName(startPosture), postureName(endPosture));
  else if (stops.size() > 1)
  {
    QStringList between;
    for (size_t i = 1; i + 1 < stops.size(); i++)
      if (!between.contains(postureName(stops[i].posture))) between << postureName(stops[i].posture);
    if (between.isEmpty()) between << postureName(stops.back().posture);
    use << QString("A whole action that returns to where it began (%1 at start and end), passing through %2: %3.")
        .arg(postureName(startPosture), between.join(", "),
             loops ? QString("the joints end where they start (seam: %1), so it can also run as a loop").arg(jointSeam)
                   : QString("the joints do not end where they start (a %1 at the seam), so it is not made to loop").arg(jointSeam));
  }
  else if (held)
    use << QString("Held pose (%1): hardly moves, can be held or used as a still starting pose.").arg(postureName(startPosture));
  else if (loops)
    use << QString("Loops (%1): the joints end where they start (seam: %2), so it can run as a loop%3.")
        .arg(postureName(startPosture), jointSeam,
             rhythm.value("repeats").toBool() ? QString(", and it repeats inside the clip") : QString(", one cycle"));
  else if (rhythm.value("repeats").toBool())
    use << QString("Repeating motion (%1), but the joints end %2 degrees from where they start: trim to whole cycles before looping.").arg(postureName(startPosture), degrees(seamDegrees));
  else
    use << QString("One-off motion (%1 at start and end): does not repeat, the loop seam is a %2.").arg(postureName(startPosture), jointSeam);
  if (path >= TRAVELS_FROM)
    use << QString("It travels %1 along the floor: for an AO that stays in place, the hip needs holding.").arg(inches(path));
  else if (path >= STAYS_UNDER)
    use << QString("It shifts the hip %1 along the floor.").arg(inches(path));
  else
    use << "It stays in place.";

  // ---- limits
  QStringList limits;
  limits << "No finger motion in the file (the clip has the 19 classic joints only); load_reference and Use this give both hands living finger motion made from the arms (hands: still leaves them at rest).";
  limits << "Proportions differ from the avatar's: check feet and knees in PinglyMotion before building on it.";
  if (source == "cmu")
    limits << "CMU motion capture: a key on every frame; free to use with credit, but no formal licence text (UNCERTAIN); floor clips are mostly transitions.";
  else if (source == "mesh2motion")
    limits << "Mesh2Motion (CC0): the figure does not walk away from its spot, and the quality varies.";

  card["steps"] = QJsonArray::fromStringList(steps);
  card["poses"] = QJsonArray::fromStringList(poseLines);
  card["use"] = use.join(" ");
  card["limits"] = limits.join(" ");
  return card;
}

QString LibraryCard::text(const QJsonObject& card)
{
  if (card.isEmpty()) return QString();
  QStringList lines;
  lines << "Steps:";
  for (const QJsonValue& v : card.value("steps").toArray()) lines << "- " + v.toString();
  lines << "Key poses:";
  for (const QJsonValue& v : card.value("poses").toArray()) lines << "- " + v.toString();
  lines << "Use: " + card.value("use").toString();
  lines << "Limits: " + card.value("limits").toString();
  return lines.join("\n");
}
