/*
 * PinglyMotion - joint_positions: where every joint is on every frame (WP-02, task A1)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <cmath>
#include <limits>

#include <QHash>
#include <QJsonArray>
#include <QMatrix4x4>
#include <QSet>
#include <QVector3D>

#include "animation.h"
#include "animexport.h"
#include "bvhnode.h"
#include "posedescribe.h"
#include "skeletonwalk.h"

#include "jointpositions.h"

namespace
{
  double round2(double value) { return std::round(value * 100.0) / 100.0; }
  double round3(double value) { return std::round(value * 1000.0) / 1000.0; }

  QJsonArray point(const QVector3D& v)
  {
    return QJsonArray{round2(v.x()), round2(v.y()), round2(v.z())};
  }

  QJsonObject length(double inches, int frame)
  {
    return QJsonObject{{"frame", frame + 1}, {"inches", round2(inches)},
                       {"metres", round3(inches * AnimExport::INCHES_TO_METERS)}};
  }

  BVHNode* jointByName(Animation* animation, const QString& name)
  {
    for (BVHNode* node : JointPositions::allJoints(animation))
      if (node->name() == name) return node;
    return nullptr;
  }
}

namespace JointPositions
{

QList<BVHNode*> allJoints(Animation* animation)
{
  QList<BVHNode*> list;
  SkeletonWalk::collect(animation->getMotion(), list);
  return list;
}

QString parseJoints(Animation* animation, const QJsonValue& value, QList<BVHNode*>& out)
{
  out.clear();
  if (!value.isArray() || value.toArray().isEmpty())
    return "\"joints\" must be a list of joint names from the joints command, for example [\"lShin\", \"rShin\"].";
  QSet<BVHNode*> wanted;
  for (const QJsonValue& entry : value.toArray())
  {
    if (!entry.isString()) return "\"joints\" must be a list of joint names (text).";
    BVHNode* node = jointByName(animation, entry.toString());
    if (!node)
      return QString("Unknown joint \"%1\" in \"joints\". The joints command lists the names.").arg(entry.toString().left(64));
    wanted.insert(node);
  }
  // skeleton order, each joint once, whatever order the request used
  for (BVHNode* node : allJoints(animation))
    if (wanted.contains(node)) out << node;
  return QString();
}

QString parseRange(const QJsonObject& request, int frames, int& from, int& to)
{
  from = 0;
  to = frames - 1;
  for (const char* key : {"from", "to"})
  {
    if (!request.contains(key)) continue;
    const QJsonValue value = request.value(key);
    const double number = value.toDouble(0);
    if (!value.isDouble() || number != std::floor(number) || number < 1 || number > frames)
      return QString("\"%1\" must be a whole number from 1 to %2.").arg(key).arg(frames);
    (QString(key) == "from" ? from : to) = int(number) - 1;
  }
  if (from > to) return QString("\"from\" (%1) must not be after \"to\" (%2).").arg(from + 1).arg(to + 1);
  return QString();
}

QString parsePairs(Animation* animation, const QJsonValue& value, QList<QPair<BVHNode*, BVHNode*>>& out)
{
  out.clear();
  const QString shape = "\"pairs\" must be a list of joint pairs, for example [[\"lShin\", \"rShin\"], [\"lFoot\", \"rFoot\"]].";
  if (!value.isArray() || value.toArray().isEmpty()) return shape;
  const QJsonArray list = value.toArray();
  if (list.size() > MAX_PAIRS) return QString("At most %1 pairs.").arg(MAX_PAIRS);
  for (const QJsonValue& entry : list)
  {
    const QJsonArray pair = entry.toArray();
    if (!entry.isArray() || pair.size() != 2 || !pair.at(0).isString() || !pair.at(1).isString()) return shape;
    BVHNode* a = jointByName(animation, pair.at(0).toString());
    BVHNode* b = jointByName(animation, pair.at(1).toString());
    if (!a || !b)
      return QString("Unknown joint \"%1\" in \"pairs\". The joints command lists the names.")
               .arg((a ? pair.at(1) : pair.at(0)).toString().left(64));
    if (a == b) return QString("A pair needs two different joints, not \"%1\" twice.").arg(a->name());
    out << qMakePair(a, b);
  }
  return QString();
}

Parsed parse(Animation* animation, const QJsonObject& request)
{
  Parsed parsed;
  Request& r = parsed.request;
  const int frames = animation->getNumberOfFrames();
  if (frames < 1 || !animation->getMotion()) { parsed.error = "The animation has no frames."; return parsed; }

  if (request.contains("positions"))
  {
    if (!request.value("positions").isBool()) { parsed.error = "\"positions\" must be true or false."; return parsed; }
    r.positions = request.value("positions").toBool();
  }
  if (request.contains("joints"))
  {
    parsed.error = parseJoints(animation, request.value("joints"), r.joints);
    if (!parsed.ok()) return parsed;
  }
  else
    r.joints = allJoints(animation);
  if (request.contains("pairs"))
  {
    parsed.error = parsePairs(animation, request.value("pairs"), r.pairs);
    if (!parsed.ok()) return parsed;
  }
  if (!r.positions && r.pairs.isEmpty())
  {
    parsed.error = "With \"positions\": false, give \"pairs\": there is nothing else to answer.";
    return parsed;
  }
  parsed.error = parseRange(request, frames, r.from, r.to);
  if (!parsed.ok()) return parsed;

  const qint64 count = r.positions ? qint64(r.joints.size()) * (r.to - r.from + 1) : 0;
  if (count > MAX_POSITIONS)
    parsed.error = QString("That is %1 joint positions (%2 joints on %3 frames); at most %4 fit in one answer. "
                           "Ask for fewer joints (\"joints\") or a shorter range (\"from\", \"to\"), or only "
                           "the distances (\"pairs\" with \"positions\": false).")
                     .arg(count).arg(r.joints.size()).arg(r.to - r.from + 1).arg(MAX_POSITIONS);
  return parsed;
}

QJsonObject measure(Animation* animation, const Request& request)
{
  QHash<BVHNode*, QJsonArray> tracks;
  struct PairTrack
  {
    QJsonArray distance;
    double min = std::numeric_limits<double>::max(), max = -1;
    int minFrame = 0, maxFrame = 0;
  };
  QVector<PairTrack> pairs(request.pairs.size());

  for (int frame = request.from; frame <= request.to; frame++)
  {
    const QHash<BVHNode*, QMatrix4x4> world = PoseDescribe::worldTransforms(animation, frame);
    auto at = [&world](BVHNode* node) { return world.value(node).map(QVector3D()); };
    if (request.positions)
      for (BVHNode* node : request.joints) tracks[node].append(point(at(node)));
    for (int i = 0; i < request.pairs.size(); i++)
    {
      const double d = at(request.pairs[i].first).distanceToPoint(at(request.pairs[i].second));
      PairTrack& t = pairs[i];
      t.distance.append(round2(d));
      // the first frame wins a tie, so the answer does not depend on rounding noise
      if (d < t.min - 1e-9) { t.min = d; t.minFrame = frame; }
      if (d > t.max + 1e-9) { t.max = d; t.maxFrame = frame; }
    }
  }

  QJsonObject answer;
  answer["ok"] = true;
  answer["from"] = request.from + 1;
  answer["to"] = request.to + 1;
  answer["frames"] = request.to - request.from + 1;
  answer["units"] = "inches (a metre is 39.37 inches)";
  answer["axes"] = "x is the figure's left, y is up, z is forward, as the figure stands in the start pose; the floor is y 0";
  if (request.positions)
  {
    QJsonObject positions;
    QJsonArray order;
    for (BVHNode* node : request.joints)
    {
      positions[node->name()] = tracks.value(node);
      order.append(node->name());
    }
    answer["joints"] = order;
    answer["positions"] = positions;
  }
  if (!request.pairs.isEmpty())
  {
    QJsonArray list;
    for (int i = 0; i < request.pairs.size(); i++)
    {
      const PairTrack& t = pairs[i];
      list.append(QJsonObject{{"a", request.pairs[i].first->name()}, {"b", request.pairs[i].second->name()},
                              {"distance", t.distance}, {"min", length(t.min, t.minFrame)},
                              {"max", length(t.max, t.maxFrame)}});
    }
    answer["pairs"] = list;
  }
  return answer;
}

}
