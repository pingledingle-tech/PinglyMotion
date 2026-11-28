/*
 * PinglyMotion - compare: the difference between two versions of an animation (WP-02, task A2)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <algorithm>
#include <cmath>
#include <limits>

#include <QHash>
#include <QJsonArray>
#include <QMatrix4x4>
#include <QQuaternion>
#include <QSet>
#include <QVector3D>

#include "animation.h"
#include "animexport.h"
#include "bvhnode.h"
#include "easing.h"
#include "jointpositions.h"
#include "posedescribe.h"

#include "animcompare.h"

namespace
{
  double round1(double value) { return std::round(value * 10.0) / 10.0; }
  double round2(double value) { return std::round(value * 100.0) / 100.0; }
  double round3(double value) { return std::round(value * 1000.0) / 1000.0; }

  QJsonArray vector(const QVector3D& v)
  {
    return QJsonArray{round2(v.x()), round2(v.y()), round2(v.z())};
  }

  // a joint's own rotation as one quaternion, in its channel order (as describe_motion does)
  QQuaternion orientation(BVHNode* node, int frame)
  {
    const QVector3D r = node->frameData(frame).rotation();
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

  // the angle in degrees of the one rotation that takes a to b
  double angleBetween(const QQuaternion& a, const QQuaternion& b)
  {
    const double dot = qBound(0.0, double(qAbs(QQuaternion::dotProduct(a, b))), 1.0);
    return qRadiansToDegrees(2.0 * std::acos(dot));
  }

  BVHNode* byName(Animation* animation, const QString& name)
  {
    for (BVHNode* node : JointPositions::allJoints(animation))
      if (node->name() == name) return node;
    return nullptr;
  }

  // the largest difference of one joint over the frames, and where it differs
  struct Track
  {
    double largest = 0;
    int frame = -1;          // 0-based, of the largest
    QVector3D difference;    // variant minus base at that frame (moves only)
    int first = -1, last = -1;
    int frames = 0;          // how many frames differ

    void add(double value, int at, const QVector3D& d, double from)
    {
      if (value > largest + 1e-9) { largest = value; frame = at; difference = d; }
      if (value < from) return;
      if (first < 0) first = at;
      last = at;
      frames++;
    }
    bool changed() const { return frames > 0; }
  };

  QJsonArray frameRanges(const std::vector<bool>& changed, int from)
  {
    QJsonArray ranges;
    int start = -1;
    for (int i = 0; i <= int(changed.size()); i++)
    {
      const bool on = i < int(changed.size()) && changed[i];
      if (on && start < 0) start = i;
      if (!on && start >= 0)
      {
        ranges.append(QJsonArray{from + start + 1, from + i});
        start = -1;
      }
    }
    return ranges;
  }

  QString rangesText(const QJsonArray& ranges)
  {
    QStringList parts;
    for (const QJsonValue& value : ranges)
    {
      const QJsonArray r = value.toArray();
      parts << (r[0].toInt() == r[1].toInt() ? QString::number(r[0].toInt())
                                             : QString("%1-%2").arg(r[0].toInt()).arg(r[1].toInt()));
    }
    if (parts.size() > 1) return "frames " + parts.mid(0, parts.size() - 1).join(", ") + " and " + parts.last();
    return (parts.first().contains('-') ? "frames " : "frame ") + parts.first();
  }

  // the key frames (0-based) of a joint, with the easing into each
  QMap<int, QString> keysOf(Animation* animation, BVHNode* node)
  {
    QMap<int, QString> keys;
    if (!node) return keys;
    for (int frame : node->keyframeList()) keys.insert(frame, AnimCompare::keyEasing(animation, node, frame));
    return keys;
  }

  QJsonArray frameList(const QList<int>& frames)
  {
    QJsonArray list;
    for (int i = 0; i < frames.size() && i < AnimCompare::MAX_KEY_FRAMES; i++) list.append(frames[i] + 1);
    return list;
  }
}

namespace AnimCompare
{

QString keyEasing(Animation* animation, BVHNode* node, int frame)
{
  int start = frame - 1;
  while (start >= 0 && !node->isKeyframe(start)) start--;
  if (start < 0) return QString::fromLatin1(Easing::technicalName(Easing::defaultPreset()));
  if (animation->customCurve(node, start)) return QStringLiteral("custom");
  return QString::fromLatin1(Easing::technicalName(
    Easing::segmentPreset(animation->curve(node, start), animation->easeOut(node, start), animation->easeIn(node, frame))));
}

QJsonObject compare(Animation* base, Animation* variant, const Options& options)
{
  const int baseFrames = base->getNumberOfFrames();
  const int variantFrames = variant->getNumberOfFrames();
  const int common = std::min(baseFrames, variantFrames);
  const int from = options.from < 0 ? 0 : options.from;
  const int to = options.to < 0 ? common - 1 : options.to;
  if (common < 1 || from > to || to >= common)
    return QJsonObject{{"ok", false}, {"error", QString("The frames to compare must be from 1 to %1, the frames both versions have.").arg(common)}};

  // the joints both versions have, by name, in the variant's skeleton order
  QList<BVHNode*> wanted = options.joints.isEmpty() ? JointPositions::allJoints(variant) : options.joints;
  QList<QPair<BVHNode*, BVHNode*>> joints;   // base, variant
  QStringList missing;
  for (BVHNode* node : wanted)
  {
    if (BVHNode* other = byName(base, node->name())) joints << qMakePair(other, node);
    else missing << node->name();
  }
  QList<QPair<QPair<BVHNode*, BVHNode*>, QPair<BVHNode*, BVHNode*>>> pairs;   // (base a, b), (variant a, b)
  for (const auto& pair : options.pairs)
  {
    BVHNode* ba = byName(base, pair.first);
    BVHNode* bb = byName(base, pair.second);
    BVHNode* va = byName(variant, pair.first);
    BVHNode* vb = byName(variant, pair.second);
    if (!ba || !bb || !va || !vb)
      return QJsonObject{{"ok", false}, {"error", QString("The pair %1 and %2 is not in both versions.").arg(pair.first, pair.second)}};
    pairs << qMakePair(qMakePair(ba, bb), qMakePair(va, vb));
  }

  const int count = to - from + 1;
  QVector<Track> turned(joints.size()), moved(joints.size());
  Track hipPosition;
  std::vector<double> byFrame(count, 0.0);
  std::vector<QString> byFrameJoint(count);
  std::vector<bool> frameChanged(count, false);
  struct PairTrack { QJsonArray base, variant; double largest = 0; int frame = -1; double baseAt = 0, variantAt = 0;
                     double baseMin = std::numeric_limits<double>::max(), variantMin = std::numeric_limits<double>::max();
                     int baseMinFrame = 0, variantMinFrame = 0; };
  QVector<PairTrack> pairTracks(pairs.size());

  for (int frame = from; frame <= to; frame++)
  {
    const int i = frame - from;
    const QHash<BVHNode*, QMatrix4x4> baseWorld = PoseDescribe::worldTransforms(base, frame);
    const QHash<BVHNode*, QMatrix4x4> variantWorld = PoseDescribe::worldTransforms(variant, frame);
    auto at = [](const QHash<BVHNode*, QMatrix4x4>& world, BVHNode* node) { return world.value(node).map(QVector3D()); };

    for (int j = 0; j < joints.size(); j++)
    {
      const QVector3D d = at(variantWorld, joints[j].second) - at(baseWorld, joints[j].first);
      const double move = d.length();
      moved[j].add(move, frame, d, MOVE_FROM);
      const double turn = angleBetween(orientation(joints[j].first, frame), orientation(joints[j].second, frame));
      turned[j].add(turn, frame, QVector3D(), TURN_FROM);
      if (move > byFrame[i] + 1e-9) { byFrame[i] = move; byFrameJoint[i] = joints[j].second->name(); }
      if (move >= MOVE_FROM || turn >= TURN_FROM) frameChanged[i] = true;
    }
    const QVector3D hip = variant->getNode(0)->frameData(frame).position() - base->getNode(0)->frameData(frame).position();
    hipPosition.add(hip.length(), frame, hip, MOVE_FROM);
    if (hip.length() >= MOVE_FROM) frameChanged[i] = true;

    for (int p = 0; p < pairs.size(); p++)
    {
      const double b = at(baseWorld, pairs[p].first.first).distanceToPoint(at(baseWorld, pairs[p].first.second));
      const double v = at(variantWorld, pairs[p].second.first).distanceToPoint(at(variantWorld, pairs[p].second.second));
      PairTrack& t = pairTracks[p];
      t.base.append(round2(b));
      t.variant.append(round2(v));
      if (qAbs(v - b) > t.largest + 1e-9) { t.largest = qAbs(v - b); t.frame = frame; t.baseAt = b; t.variantAt = v; }
      if (b < t.baseMin - 1e-9) { t.baseMin = b; t.baseMinFrame = frame; }
      if (v < t.variantMin - 1e-9) { t.variantMin = v; t.variantMinFrame = frame; }
    }
  }

  QJsonObject answer;
  answer["ok"] = true;
  answer["base"] = options.baseName;
  answer["variant"] = options.variantName;
  answer["from"] = from + 1;
  answer["to"] = to + 1;
  answer["frames"] = count;
  answer["frame_count"] = QJsonObject{{"base", baseFrames}, {"variant", variantFrames}};
  answer["fps"] = QJsonObject{{"base", base->fps()}, {"variant", variant->fps()}};
  answer["units"] = "inches and degrees; differences are the variant minus the base";
  answer["axes"] = "x is the figure's left, y is up, z is forward, as the figure stands in the start pose";

  QJsonArray notes;
  if (baseFrames != variantFrames)
    notes.append(QString("The versions have different lengths (base %1 frames, variant %2): only frames 1 to %3 are compared.")
                   .arg(baseFrames).arg(variantFrames).arg(common));
  if (base->fps() != variant->fps())
    notes.append(QString("The versions play at different speeds (base %1 fps, variant %2 fps): frames are compared by number, not by time.")
                   .arg(base->fps()).arg(variant->fps()));
  if (base->getLoopInPoint() != variant->getLoopInPoint() || base->getLoopOutPoint() != variant->getLoopOutPoint())
    notes.append(QString("The loop points differ (base %1 to %2, variant %3 to %4).")
                   .arg(base->getLoopInPoint() + 1).arg(base->getLoopOutPoint() + 1)
                   .arg(variant->getLoopInPoint() + 1).arg(variant->getLoopOutPoint() + 1));
  if (!missing.isEmpty()) notes.append("Joints only in the variant, not compared: " + missing.join(", ") + ".");

  // turned: the edits themselves, the largest first
  QList<int> order;
  for (int j = 0; j < joints.size(); j++) if (turned[j].changed()) order << j;
  std::stable_sort(order.begin(), order.end(), [&turned](int a, int b) { return turned[a].largest > turned[b].largest; });
  QJsonArray turnedList;
  for (int j : order.mid(0, MAX_LISTED))
    turnedList.append(QJsonObject{{"joint", joints[j].second->name()}, {"degrees", round1(turned[j].largest)},
                                  {"frame", turned[j].frame + 1},
                                  {"frames", QJsonArray{turned[j].first + 1, turned[j].last + 1}},
                                  {"changed_frames", turned[j].frames}});
  answer["turned"] = turnedList;
  if (order.size() > MAX_LISTED) answer["turned_more"] = int(order.size()) - MAX_LISTED;
  const int turnedCount = order.size();

  // moved: every joint whose place differs, the largest first
  order.clear();
  for (int j = 0; j < joints.size(); j++) if (moved[j].changed()) order << j;
  std::stable_sort(order.begin(), order.end(), [&moved](int a, int b) { return moved[a].largest > moved[b].largest; });
  QJsonArray movedList;
  for (int j : order.mid(0, MAX_LISTED))
    movedList.append(QJsonObject{{"joint", joints[j].second->name()}, {"inches", round2(moved[j].largest)},
                                 {"metres", round3(moved[j].largest * AnimExport::INCHES_TO_METERS)},
                                 {"frame", moved[j].frame + 1}, {"difference", vector(moved[j].difference)},
                                 {"frames", QJsonArray{moved[j].first + 1, moved[j].last + 1}},
                                 {"changed_frames", moved[j].frames}});
  answer["moved"] = movedList;
  if (order.size() > MAX_LISTED) answer["moved_more"] = int(order.size()) - MAX_LISTED;
  const int movedCount = order.size();
  int unchanged = 0;
  for (int j = 0; j < joints.size(); j++) if (!moved[j].changed() && !turned[j].changed()) unchanged++;
  answer["unchanged_joints"] = unchanged;

  QJsonObject hip{{"changed", hipPosition.changed()}};
  if (hipPosition.changed())
  {
    hip["inches"] = round2(hipPosition.largest);
    hip["frame"] = hipPosition.frame + 1;
    hip["difference"] = vector(hipPosition.difference);
    hip["frames"] = QJsonArray{hipPosition.first + 1, hipPosition.last + 1};
  }
  answer["hip_position"] = hip;

  QJsonArray byFrameList;
  for (int i = 0; i < count; i++) byFrameList.append(round2(byFrame[i]));
  answer["by_frame"] = byFrameList;
  const QJsonArray changedRanges = frameRanges(frameChanged, from);
  answer["changed_frames"] = changedRanges;
  const int changedFrameCount = int(std::count(frameChanged.begin(), frameChanged.end(), true));
  answer["unchanged_frames"] = count - changedFrameCount;

  // keys: frames only one version has a key on, and keys whose easing differs
  QJsonArray keyList;
  int keyJoints = 0;
  QList<QPair<BVHNode*, BVHNode*>> keyed = joints;
  keyed.prepend(qMakePair(base->getNode(0), variant->getNode(0)));
  for (const auto& joint : keyed)
  {
    const QMap<int, QString> b = keysOf(base, joint.first);
    const QMap<int, QString> v = keysOf(variant, joint.second);
    QList<int> onlyBase, onlyVariant;
    QJsonArray easing;
    for (auto it = b.constBegin(); it != b.constEnd(); ++it)
    {
      if (it.key() < from || it.key() > to) continue;
      if (!v.contains(it.key())) onlyBase << it.key();
      else if (v.value(it.key()) != it.value() && easing.size() < MAX_KEY_FRAMES)
        easing.append(QJsonObject{{"frame", it.key() + 1}, {"base", it.value()}, {"variant", v.value(it.key())}});
    }
    for (auto it = v.constBegin(); it != v.constEnd(); ++it)
      if (it.key() >= from && it.key() <= to && !b.contains(it.key())) onlyVariant << it.key();
    if (onlyBase.isEmpty() && onlyVariant.isEmpty() && easing.isEmpty()) continue;
    keyJoints++;
    if (keyList.size() >= MAX_LISTED) continue;
    QJsonObject entry{{"joint", joint.second == variant->getNode(0) ? QStringLiteral("position") : joint.second->name()}};
    if (!onlyBase.isEmpty()) entry["only_base"] = frameList(onlyBase);
    if (!onlyVariant.isEmpty()) entry["only_variant"] = frameList(onlyVariant);
    if (!easing.isEmpty()) entry["easing"] = easing;
    keyList.append(entry);
  }
  answer["keys"] = keyList;
  if (keyJoints > keyList.size()) answer["keys_more"] = keyJoints - int(keyList.size());

  if (!pairs.isEmpty())
  {
    QJsonArray list;
    for (int p = 0; p < pairs.size(); p++)
    {
      const PairTrack& t = pairTracks[p];
      QJsonObject entry{{"a", options.pairs[p].first}, {"b", options.pairs[p].second},
                        {"base", t.base}, {"variant", t.variant},
                        {"base_min", QJsonObject{{"frame", t.baseMinFrame + 1}, {"inches", round2(t.baseMin)}}},
                        {"variant_min", QJsonObject{{"frame", t.variantMinFrame + 1}, {"inches", round2(t.variantMin)}}}};
      if (t.frame >= 0 && t.largest >= MOVE_FROM)
        entry["largest_change"] = QJsonObject{{"frame", t.frame + 1}, {"base", round2(t.baseAt)}, {"variant", round2(t.variantAt)},
                                              {"inches", round2(t.variantAt - t.baseAt)}};
      list.append(entry);
    }
    answer["pairs"] = list;
  }

  const bool same = changedFrameCount == 0 && keyJoints == 0;
  answer["same"] = same;
  answer["notes"] = notes;

  QString summary;
  if (same)
    summary = QString("No difference on frames %1 to %2: every joint and the hip are within %3 degrees and %4 inches, and the keys are the same.")
                .arg(from + 1).arg(to + 1).arg(TURN_FROM).arg(MOVE_FROM);
  else if (changedFrameCount == 0)
    summary = QString("The poses are the same on frames %1 to %2, but the keys differ in %3 joint(s).").arg(from + 1).arg(to + 1).arg(keyJoints);
  else
  {
    QStringList parts;
    parts << QString("%1 joint(s) turned and %2 moved on %3; %4 of %5 frames unchanged")
               .arg(turnedCount).arg(movedCount).arg(rangesText(changedRanges)).arg(count - changedFrameCount).arg(count);
    if (!movedList.isEmpty())
    {
      const QJsonObject most = movedList.first().toObject();
      parts << QString("largest move %1 %2 inches at frame %3").arg(most["joint"].toString())
                 .arg(most["inches"].toDouble()).arg(most["frame"].toInt());
    }
    parts << (hipPosition.changed() ? QString("the hip position differs by up to %1 inches").arg(round2(hipPosition.largest))
                                    : QString("the hip position is the same"));
    if (keyJoints) parts << QString("keys differ in %1 joint(s)").arg(keyJoints);
    summary = parts.join("; ") + ".";
  }
  answer["summary"] = summary;
  return answer;
}

}
