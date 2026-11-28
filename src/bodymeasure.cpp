/*
 * PinglyMotion - measuring the body (WP-02, tasks B2, B3 and B4). See bodymeasure.h.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "bodymeasure.h"

#include <QJsonArray>
#include <QPointF>

#include <algorithm>
#include <cmath>
#include <limits>

#include "animation.h"
#include "bvhnode.h"
#include "jointpositions.h"

using AvatarProfile::Body;
using AvatarProfile::Fit;
using AvatarProfile::Profile;
using AvatarProfile::Shape;

namespace BodyMeasure
{

namespace
{
  // blue below the floor by more than this counts as through the floor
  const double FLOOR_TOLERANCE = 0.005;
  // without the yellow limit, a blue gap under this is uncertain
  const double BLUE_MARGIN = 0.02;
  // parts this close to the lowest point carry the body (balance)
  const double SUPPORT_TOLERANCE = 0.02;
  // a foot this close to its lowest height stands on the floor (walk)
  const double PLANTED_TOLERANCE = 0.015;

  double cm(double metres) { return std::round(metres * 1000.0) / 10.0; }

  QJsonObject fail(const QString& error) { return QJsonObject{{"ok", false}, {"error", error}}; }

  // frame ranges [first, last], 1-based, from a list of 0-based frames in order
  QJsonArray ranges(const QList<int>& frames)
  {
    QJsonArray out;
    for (int i = 0; i < frames.size();)
    {
      int j = i;
      while (j + 1 < frames.size() && frames[j + 1] == frames[j] + 1) j++;
      out.append(QJsonArray{frames[i] + 1, frames[j] + 1});
      i = j + 1;
    }
    return out;
  }

  // the steps between two bones in the skeleton (0 the same bone, 1 parent and child)
  int boneDistance(const Profile& p, int a, int b)
  {
    QList<int> up;
    for (int i = a; i >= 0; i = p.bones[i].parent) up << i;
    int steps = 0;
    for (int i = b; i >= 0; i = p.bones[i].parent, steps++)
    {
      const int at = up.indexOf(i);
      if (at >= 0) return at + steps;
    }
    return 1000;
  }

  // a part by its collision volume name, or by a joint name (lShin, mKneeLeft): the
  // first volume on that bone
  int findVolume(const Profile& p, const Fit& f, Animation* animation, const QString& name)
  {
    for (int i = 0; i < p.volumes.size(); i++)
      if (p.volumes[i].name.compare(name, Qt::CaseInsensitive) == 0) return i;
    int bone = p.bone(name);
    for (int i = 0; bone < 0 && i < f.nodes.size(); i++)
      if (f.nodes[i] && f.nodes[i]->name() == name) bone = i;
    for (int i = 0; bone < 0 && i < p.bones.size(); i++)
      if (p.bones[i].aliases.contains(name)) bone = i;
    Q_UNUSED(animation)
    for (int i = 0; bone >= 0 && i < p.volumes.size(); i++)
      if (p.volumes[i].bone == bone) return i;
    return -1;
  }

  QString volumeList(const Profile& p)
  {
    QStringList names;
    for (const AvatarProfile::Volume& v : p.volumes) names << v.name;
    return names.join(", ");
  }

  // the gap between the yellow boxes of two blue parts, or -1 when one has no box
  double yellowGap(const Body& body, const Shape& a, const Shape& b)
  {
    const int ia = body.yellowOfBone.value(a.bone, -1);
    const int ib = body.yellowOfBone.value(b.bone, -1);
    if (ia < 0 || ib < 0) return -1;
    return AvatarProfile::gap(body.yellow[ia], body.yellow[ib]);
  }

  // the bottom point of a shape (the point furthest down)
  QVector3D bottom(const Shape& s) { return AvatarProfile::support(s, QVector3D(0, -1, 0)); }

  // ---------------------------------------------------------------- convex hull

  double cross(const QPointF& o, const QPointF& a, const QPointF& b)
  {
    return (a.x() - o.x()) * (b.y() - o.y()) - (a.y() - o.y()) * (b.x() - o.x());
  }

  QList<QPointF> hull(QList<QPointF> points)
  {
    std::sort(points.begin(), points.end(), [](const QPointF& a, const QPointF& b) {
      return a.x() < b.x() || (a.x() == b.x() && a.y() < b.y());
    });
    points.erase(std::unique(points.begin(), points.end()), points.end());
    if (points.size() < 3) return points;
    QList<QPointF> h(2 * points.size());
    int k = 0;
    for (int i = 0; i < points.size(); i++)
    {
      while (k >= 2 && cross(h[k - 2], h[k - 1], points[i]) <= 1e-12) k--;
      h[k++] = points[i];
    }
    for (int i = points.size() - 2, t = k + 1; i >= 0; i--)
    {
      while (k >= t && cross(h[k - 2], h[k - 1], points[i]) <= 1e-12) k--;
      h[k++] = points[i];
    }
    h.resize(k - 1);
    return h;
  }

  double segmentDistance(const QPointF& p, const QPointF& a, const QPointF& b)
  {
    const QPointF ab = b - a;
    const double length = ab.x() * ab.x() + ab.y() * ab.y();
    double t = length > 0 ? ((p.x() - a.x()) * ab.x() + (p.y() - a.y()) * ab.y()) / length : 0;
    t = std::clamp(t, 0.0, 1.0);
    const QPointF c = a + ab * t;
    return std::hypot(p.x() - c.x(), p.y() - c.y());
  }

  // how far inside the support the point is (negative: outside, by that much)
  double margin(const QList<QPointF>& h, const QPointF& p)
  {
    if (h.isEmpty()) return -1;
    if (h.size() == 1) return -std::hypot(p.x() - h[0].x(), p.y() - h[0].y());
    if (h.size() == 2) return -segmentDistance(p, h[0], h[1]);
    double nearest = std::numeric_limits<double>::max();
    bool inside = true;
    for (int i = 0; i < h.size(); i++)
    {
      const QPointF& a = h[i];
      const QPointF& b = h[(i + 1) % h.size()];
      if (cross(a, b, p) < 0) inside = false;
      nearest = std::min(nearest, segmentDistance(p, a, b));
    }
    return inside ? nearest : -nearest;
  }

  // points on the surface of a collision volume, for the contact patch
  QList<QVector3D> surface(const Shape& s)
  {
    QList<QVector3D> out;
    const int rings = 8, around = 16;
    for (int i = 0; i <= rings; i++)
    {
      const double theta = M_PI * i / rings;
      for (int j = 0; j < (i == 0 || i == rings ? 1 : around); j++)
      {
        const double phi = 2 * M_PI * j / around;
        const double u[3] = {std::sin(theta) * std::cos(phi), std::sin(theta) * std::sin(phi), std::cos(theta)};
        QVector3D point = s.centre;
        for (int k = 0; k < 3; k++) point += s.axis[k] * float(s.half[k] * u[k]);
        out << point;
      }
    }
    return out;
  }
}

// ------------------------------------------------------------------ requests

QString parseRange(const QJsonObject& request, int frames, int& from, int& to)
{
  const QString error = JointPositions::parseRange(request, frames, from, to);
  if (!error.isEmpty()) return error;
  if (!request.contains("from") && frames > 1 && to >= 1) from = std::max(from, 1);
  if (to - from + 1 > MAX_FRAMES)
    return QString("That is %1 frames; at most %2 are measured in one answer. Give a shorter range (\"from\", \"to\").")
      .arg(to - from + 1).arg(MAX_FRAMES);
  return QString();
}

QString parseContact(const QJsonObject& request, const QString& defaultType, QStringList& groups, QString& typeName)
{
  static const QList<QPair<QString, QStringList>> types = {
    {"stand", {"feet"}},
    {"kneel", {"thighs", "lower_legs"}},
    {"sit", {"hips", "thighs", "lower_legs"}},
    {"lie", {"feet", "lower_legs", "thighs", "hips", "torso", "arms", "hands", "head"}},
    {"crawl", {"lower_legs", "thighs", "hands", "arms"}},
  };
  QStringList typeNames;
  for (const auto& t : types) typeNames << t.first;
  groups.clear();
  if (request.contains("contact"))
  {
    if (!request.value("contact").isArray() || request.value("contact").toArray().isEmpty())
      return "\"contact\" must be a list of body part groups: " + AvatarProfile::groupNames().join(", ") + ".";
    for (const QJsonValue& v : request.value("contact").toArray())
    {
      const QString g = v.toString();
      if (!AvatarProfile::groupNames().contains(g))
        return QString("Unknown body part group \"%1\" in \"contact\". Groups: %2.").arg(g, AvatarProfile::groupNames().join(", "));
      if (!groups.contains(g)) groups << g;
    }
    typeName = "contact";
    return QString();
  }
  typeName = request.contains("type") ? request.value("type").toString() : defaultType;
  for (const auto& t : types)
    if (t.first == typeName) { groups = t.second; return QString(); }
  return QString("Unknown \"type\" \"%1\". Types: %2 (or give \"contact\").").arg(typeName, typeNames.join(", "));
}

// ------------------------------------------------------------------ clearance (B2)

QJsonObject clearance(const Profile& p, Animation* animation, const QJsonObject& request)
{
  if (!animation || !animation->getMotion() || animation->getNumberOfFrames() < 1) return fail("No animation is open.");
  int from = 0, to = 0;
  QString error = parseRange(request, animation->getNumberOfFrames(), from, to);
  if (!error.isEmpty()) return fail(error);
  if (request.contains("all") && !request.value("all").isBool()) return fail("\"all\" must be true or false.");
  const bool all = request.value("all").toBool(false);

  const Fit f = AvatarProfile::fit(p, animation);
  const Body standing = AvatarProfile::standing(p, f, animation);

  // the pairs: asked for, or every pair of parts that are not neighbours and do not touch standing
  struct Pair { int a, b; bool asked; };
  QList<Pair> pairs;
  QJsonArray touching;
  if (request.contains("pairs"))
  {
    const QJsonValue value = request.value("pairs");
    if (!value.isArray() || value.toArray().isEmpty() || value.toArray().size() > MAX_PAIRS)
      return fail(QString("\"pairs\" must be a list of 1 to %1 pairs, for example [[\"L_LOWER_LEG\",\"R_LOWER_LEG\"]] "
                          "or [[\"lShin\",\"rShin\"]].").arg(MAX_PAIRS));
    for (const QJsonValue& entry : value.toArray())
    {
      const QJsonArray pair = entry.toArray();
      if (pair.size() != 2 || !pair[0].isString() || !pair[1].isString())
        return fail("Each pair must be two names, for example [\"L_LOWER_LEG\",\"R_LOWER_LEG\"].");
      const int a = findVolume(p, f, animation, pair[0].toString());
      const int b = findVolume(p, f, animation, pair[1].toString());
      if (a < 0 || b < 0)
        return fail(QString("Unknown body part \"%1\". Use a collision volume (%2) or a joint name such as lShin.")
                      .arg(a < 0 ? pair[0].toString() : pair[1].toString(), volumeList(p)));
      if (a == b) return fail("A pair needs two different body parts: " + pair[0].toString() + " twice.");
      pairs << Pair{a, b, true};
    }
  }
  else
  {
    for (int a = 0; a < p.volumes.size(); a++)
      for (int b = a + 1; b < p.volumes.size(); b++)
      {
        if (boneDistance(p, p.volumes[a].bone, p.volumes[b].bone) <= 1) continue;
        // parts that already touch (or are uncertain) standing straight are not judged by default
        const double blue = AvatarProfile::gap(standing.blue[a], standing.blue[b]);
        const double yellow = f.hasYellow ? yellowGap(standing, standing.blue[a], standing.blue[b]) : -1;
        if (blue <= 0 || (yellow >= 0 ? yellow <= 0 : blue < BLUE_MARGIN))
        {
          touching.append(QJsonArray{p.volumes[a].name, p.volumes[b].name});
          continue;
        }
        pairs << Pair{a, b, false};
      }
  }

  struct Track
  {
    double worst = std::numeric_limits<double>::max();
    int worstFrame = 0;
    double worstYellow = -1;
    QList<int> through, uncertain;
  };
  QVector<Track> tracks(pairs.size());

  // floor: per part, and the lowest part on every frame
  struct PartTrack { double lowest = std::numeric_limits<double>::max(); int frame = 0; double worst = 0; int worstFrame = 0; QList<int> through; };
  QVector<PartTrack> parts(p.volumes.size());
  QHash<QString, QPair<double, int>> groupLowest, groupLowestYellow;
  QJsonArray lowestCm, lowestPart;

  // walk: the bottom of each foot, the ankles, the knees
  const int footL = findVolume(p, f, animation, "L_FOOT"), footR = findVolume(p, f, animation, "R_FOOT");
  const int kneeVolL = findVolume(p, f, animation, "L_LOWER_LEG"), kneeVolR = findVolume(p, f, animation, "R_LOWER_LEG");
  const int ankleL = p.bone("mAnkleLeft"), ankleR = p.bone("mAnkleRight");
  const int kneeL = p.bone("mKneeLeft"), kneeR = p.bone("mKneeRight");
  QList<double> heightL, heightR, kneeGap, kneeJoints;
  QList<QVector3D> bottomL, bottomR, ankleLeft, ankleRight, hips;

  for (int frame = from; frame <= to; frame++)
  {
    const Body body = AvatarProfile::posed(p, f, animation, frame);
    for (int i = 0; i < pairs.size(); i++)
    {
      const Shape& a = body.blue[pairs[i].a];
      const Shape& b = body.blue[pairs[i].b];
      double blue = AvatarProfile::gap(a, b);
      if (blue <= 0) blue = AvatarProfile::overlapDepth(a, b);
      const double yellow = f.hasYellow ? yellowGap(body, a, b) : -1;
      Track& t = tracks[i];
      if (blue <= 0) t.through << frame;
      else if (yellow >= 0 ? yellow <= 0 : blue < BLUE_MARGIN) t.uncertain << frame;
      if (blue < t.worst - 1e-9) { t.worst = blue; t.worstFrame = frame; t.worstYellow = yellow; }
    }

    double frameLowest = std::numeric_limits<double>::max();
    QString frameLowestPart;
    for (int i = 0; i < body.blue.size(); i++)
    {
      const double h = AvatarProfile::lowest(body.blue[i]) - f.floorBlue;
      PartTrack& t = parts[i];
      if (h < t.lowest - 1e-9) { t.lowest = h; t.frame = frame; }
      if (h < -FLOOR_TOLERANCE) { t.through << frame; if (h < t.worst) { t.worst = h; t.worstFrame = frame; } }
      if (h < frameLowest) { frameLowest = h; frameLowestPart = body.blue[i].name; }
      const QString& g = body.blue[i].group;
      if (!groupLowest.contains(g) || h < groupLowest.value(g).first - 1e-9) groupLowest.insert(g, qMakePair(h, frame));
    }
    for (const Shape& s : body.yellow)
    {
      const double h = AvatarProfile::lowest(s) - f.floorYellow;
      if (!groupLowestYellow.contains(s.group) || h < groupLowestYellow.value(s.group).first - 1e-9)
        groupLowestYellow.insert(s.group, qMakePair(h, frame));
    }
    lowestCm.append(cm(frameLowest));
    lowestPart.append(frameLowestPart);

    if (footL >= 0 && footR >= 0)
    {
      heightL << AvatarProfile::lowest(body.blue[footL]) - f.floorBlue;
      heightR << AvatarProfile::lowest(body.blue[footR]) - f.floorBlue;
      bottomL << bottom(body.blue[footL]);
      bottomR << bottom(body.blue[footR]);
    }
    if (ankleL >= 0 && ankleR >= 0) { ankleLeft << body.joints[ankleL]; ankleRight << body.joints[ankleR]; }
    if (kneeL >= 0 && kneeR >= 0) kneeJoints << body.joints[kneeL].distanceToPoint(body.joints[kneeR]);
    if (kneeVolL >= 0 && kneeVolR >= 0) kneeGap << AvatarProfile::gap(body.blue[kneeVolL], body.blue[kneeVolR]);
    hips << body.joints.value(0);
  }

  QJsonObject answer;
  answer["ok"] = true;
  answer["profile"] = p.fromShape ? "shape XML: " + p.source : QStringLiteral("default Second Life shape");
  answer["yellow_limit"] = f.hasYellow;
  answer["from"] = from + 1;
  answer["to"] = to + 1;
  answer["frames"] = to - from + 1;
  answer["units"] = "centimetres";
  answer["limits"] = f.hasYellow
    ? "blue: the collision volumes, inside the skin; overlapping is surely wrong (through). yellow: the rig boxes around the mesh "
      "(clothes and shoes included); apart is surely free. Blue apart but yellow meeting is uncertain: the owner judges it."
    : "blue: the collision volumes, inside the skin; overlapping is surely wrong (through). No shape XML with rig boxes is loaded, "
      "so the mesh is not known: a blue gap under 2 cm is uncertain. Load one with avatar_profile for the yellow limit.";

  // pairs: the asked ones, or those that are through or uncertain at some moment
  QList<int> order;
  for (int i = 0; i < pairs.size(); i++)
    if (pairs[i].asked || all || !tracks[i].through.isEmpty() || !tracks[i].uncertain.isEmpty()) order << i;
  std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return tracks[a].worst < tracks[b].worst; });
  const int cap = all ? 400 : (request.contains("pairs") ? MAX_PAIRS : MAX_REPORTED_PAIRS);
  QJsonArray list;
  int throughPairs = 0, uncertainPairs = 0;
  for (int i : order)
  {
    const Track& t = tracks[i];
    const QString status = !t.through.isEmpty() ? "through" : (!t.uncertain.isEmpty() ? "uncertain" : "free");
    if (status == QLatin1String("through")) throughPairs++;
    else if (status == QLatin1String("uncertain")) uncertainPairs++;
    if (list.size() >= cap) continue;
    QJsonObject worst{{"frame", t.worstFrame + 1}, {"blue_cm", cm(t.worst)}};
    worst["yellow_cm"] = t.worstYellow >= 0 ? QJsonValue(cm(t.worstYellow)) : QJsonValue();
    list.append(QJsonObject{{"a", p.volumes[pairs[i].a].name}, {"b", p.volumes[pairs[i].b].name}, {"status", status},
                            {"worst", worst}, {"through", ranges(t.through)}, {"uncertain", ranges(t.uncertain)}});
  }
  answer["pairs"] = list;
  answer["pairs_checked"] = pairs.size();
  if (order.size() > list.size()) answer["pairs_not_shown"] = int(order.size() - list.size());
  if (!request.contains("pairs")) answer["touching_when_standing"] = touching;

  // floor
  QJsonObject floor;
  floor["reference"] = "0 is the bottom of the feet standing straight; negative is under the floor";
  QJsonArray throughFloor;
  for (int i = 0; i < parts.size(); i++)
    if (!parts[i].through.isEmpty())
      throughFloor.append(QJsonObject{{"part", p.volumes[i].name}, {"frames", ranges(parts[i].through)},
                                      {"worst_cm", cm(parts[i].worst)}, {"worst_frame", parts[i].worstFrame + 1}});
  floor["through_floor"] = throughFloor;
  QJsonObject byGroup;
  for (const QString& g : AvatarProfile::groupNames())
  {
    if (!groupLowest.contains(g)) continue;
    QJsonObject entry{{"blue_cm", cm(groupLowest.value(g).first)}, {"frame", groupLowest.value(g).second + 1}};
    if (groupLowestYellow.contains(g))
      entry["yellow_cm"] = cm(groupLowestYellow.value(g).first), entry["yellow_frame"] = groupLowestYellow.value(g).second + 1;
    byGroup[g] = entry;
  }
  floor["lowest_by_group"] = byGroup;
  floor["lowest_cm"] = lowestCm;
  floor["lowest_part"] = lowestPart;
  answer["floor"] = floor;

  // walk: steps and passing, found from the feet
  QJsonValue walk;
  const int n = heightL.size();
  if (n >= 4 && ankleLeft.size() == n)
  {
    QVector3D direction = hips.last() - hips.first();
    direction.setY(0);
    const bool inPlace = direction.length() < 0.1f;
    if (inPlace) direction = QVector3D(0, 0, 1);
    direction.normalize();
    const QVector3D side = QVector3D::crossProduct(QVector3D(0, 1, 0), direction).normalized();

    QList<double> passing;
    QJsonArray passingFrames, kneesAtPassing;
    for (int i = 0; i + 1 < n; i++)
    {
      const double s0 = QVector3D::dotProduct(ankleLeft[i] - ankleRight[i], direction);
      const double s1 = QVector3D::dotProduct(ankleLeft[i + 1] - ankleRight[i + 1], direction);
      if ((s0 < 0 && s1 >= 0) || (s0 > 0 && s1 <= 0))
      {
        const double t = s0 == s1 ? 0 : s0 / (s0 - s1);
        const double frame = from + i + t;
        passing << frame;
        passingFrames.append(std::round((frame + 1) * 10.0) / 10.0);
        QJsonObject knees;
        if (kneeJoints.size() == n) knees["joints_apart_cm"] = cm(kneeJoints[i] + (kneeJoints[i + 1] - kneeJoints[i]) * t);
        if (kneeGap.size() == n) knees["blue_gap_cm"] = cm(std::min(kneeGap[i], kneeGap[i + 1]));
        knees["frame"] = std::round((frame + 1) * 10.0) / 10.0;
        kneesAtPassing.append(knees);
      }
    }

    QJsonArray steps;
    int stepsL = 0, stepsR = 0;
    for (int foot = 0; foot < 2; foot++)
    {
      const QList<double>& h = foot == 0 ? heightL : heightR;
      const QList<QVector3D>& b = foot == 0 ? bottomL : bottomR;
      const double low = *std::min_element(h.begin(), h.end());
      for (int i = 0; i < n;)
      {
        if (h[i] > low + PLANTED_TOLERANCE) { i++; continue; }
        int j = i;
        while (j + 1 < n && h[j + 1] <= low + PLANTED_TOLERANCE) j++;
        if (j > i)
        {
          double sideways = 0, along = 0;
          for (int k = i; k <= j; k++)
          {
            const QVector3D d = b[k] - b[i];
            sideways = std::max(sideways, double(std::fabs(QVector3D::dotProduct(d, side))));
            along = std::max(along, double(std::fabs(QVector3D::dotProduct(d, direction))));
          }
          steps.append(QJsonObject{{"foot", foot == 0 ? "left" : "right"}, {"from", from + i + 1}, {"to", from + j + 1},
                                   {"sideways_cm", cm(sideways)}, {"along_cm", cm(along)}});
          (foot == 0 ? stepsL : stepsR)++;
        }
        i = j + 1;
      }
    }
    if (!passing.isEmpty() && stepsL > 0 && stepsR > 0)
    {
      QJsonObject w;
      w["in_place"] = inPlace;
      w["passing_frames"] = passingFrames;
      w["knees_at_passing"] = kneesAtPassing;
      w["steps"] = steps;
      w["note"] = "Passing: the frame (with tenths, between two frames) where the ankles are level along the walking direction. "
                  "A step: the frames a foot stays within 1.5 cm of its lowest height; sideways_cm and along_cm say how far it "
                  "moves on the floor meanwhile (in a walk in place along_cm is the treadmill movement).";
      walk = w;
    }
  }
  answer["walk"] = walk;

  QString summary;
  if (throughPairs == 0 && throughFloor.isEmpty())
    summary = QString("Nothing goes through: %1 pairs of body parts checked on %2 frames").arg(pairs.size()).arg(to - from + 1);
  else
    summary = QString("%1 pairs go through each other and %2 parts go under the floor (%3 pairs checked on %4 frames)")
                .arg(throughPairs).arg(throughFloor.size()).arg(pairs.size()).arg(to - from + 1);
  if (uncertainPairs) summary += QString("; %1 pairs are uncertain").arg(uncertainPairs);
  summary += ".";
  answer["summary"] = summary;
  return answer;
}

// ------------------------------------------------------------------ balance (B3)

QJsonObject balance(const Profile& p, Animation* animation, const QJsonObject& request)
{
  if (!animation || !animation->getMotion() || animation->getNumberOfFrames() < 1) return fail("No animation is open.");
  int from = 0, to = 0;
  const QString error = parseRange(request, animation->getNumberOfFrames(), from, to);
  if (!error.isEmpty()) return fail(error);
  double tolerance = SUPPORT_TOLERANCE;
  if (request.contains("tolerance_cm"))
  {
    const double t = request.value("tolerance_cm").toDouble(-1);
    if (!request.value("tolerance_cm").isDouble() || t < 0.1 || t > 20) return fail("\"tolerance_cm\" must be a number from 0.1 to 20.");
    tolerance = t / 100.0;
  }

  const Fit f = AvatarProfile::fit(p, animation);
  QJsonArray margins, supports;
  QList<int> out, edge;
  double worst = std::numeric_limits<double>::max();
  int worstFrame = from;
  QJsonObject worstEntry;
  for (int frame = from; frame <= to; frame++)
  {
    const Body body = AvatarProfile::posed(p, f, animation, frame);
    double mass = 0;
    QVector3D com;
    double low = std::numeric_limits<double>::max();
    for (const Shape& s : body.blue)
    {
      mass += s.mass;
      com += s.centre * float(s.mass);
      low = std::min(low, AvatarProfile::lowest(s));
    }
    if (mass <= 0) return fail("The profile has no collision volumes to weigh.");
    com /= float(mass);

    QList<QPointF> points;
    QStringList groups;
    for (const Shape& s : body.blue)
    {
      if (AvatarProfile::lowest(s) > low + tolerance) continue;
      if (!groups.contains(s.group)) groups << s.group;
      // the lower half of a part that rests on the floor is its footprint (a foot flattens under
      // the weight, a shin lies along the floor)
      for (const QVector3D& point : surface(s))
        if (point.y() <= s.centre.y()) points << QPointF(point.x(), point.z());
      const QVector3D b = bottom(s);
      points << QPointF(b.x(), b.z());
    }
    const QList<QPointF> h = hull(points);
    const double m = margin(h, QPointF(com.x(), com.z()));
    margins.append(cm(m));
    std::sort(groups.begin(), groups.end(), [](const QString& a, const QString& b) {
      return AvatarProfile::groupNames().indexOf(a) < AvatarProfile::groupNames().indexOf(b);
    });
    supports.append(groups.join("+"));
    if (m < 0) out << frame;
    else if (m < 0.02) edge << frame;
    if (m < worst - 1e-9)
    {
      worst = m;
      worstFrame = frame;
      worstEntry = QJsonObject{{"frame", frame + 1}, {"margin_cm", cm(m)}, {"support", groups.join("+")},
                               {"centre_of_mass_cm", QJsonArray{cm(com.x()), cm(com.y() - f.floorBlue), cm(com.z())}}};
    }
  }

  QJsonObject answer;
  answer["ok"] = true;
  answer["profile"] = p.fromShape ? "shape XML: " + p.source : QStringLiteral("default Second Life shape");
  answer["from"] = from + 1;
  answer["to"] = to + 1;
  answer["frames"] = to - from + 1;
  answer["units"] = "centimetres";
  answer["how"] = "The centre of mass (each collision volume weighs as much as its size) seen from above, against the area "
                  "spanned by the parts within the tolerance of the lowest point (the parts that carry the body once hover "
                  "puts the lowest point on the floor). margin_cm: how far inside the edge of that area it is; negative is "
                  "outside, by that much: the figure would tip over.";
  answer["margin_cm"] = margins;
  answer["support"] = supports;
  answer["out_of_balance"] = ranges(out);
  answer["near_the_edge"] = ranges(edge);
  answer["worst"] = worstEntry;
  Q_UNUSED(worstFrame)
  QString summary;
  if (out.isEmpty())
    summary = QString("In balance on all %1 frames; the smallest margin is %2 cm on frame %3.").arg(to - from + 1).arg(cm(worst)).arg(worstEntry["frame"].toInt());
  else
    summary = QString("Out of balance on %1 of %2 frames; the worst is frame %3, %4 cm outside the support (%5). "
                      "A step or a turn may leave the support for a moment; a held pose should not.")
                .arg(out.size()).arg(to - from + 1).arg(worstEntry["frame"].toInt()).arg(-cm(worst)).arg(worstEntry["support"].toString());
  answer["summary"] = summary;
  return answer;
}

// ------------------------------------------------------------------ hover (B4)

QJsonObject hoverOfAnimation(const Profile& p, Animation* animation, int from, int to, const QStringList& groups, double standHover)
{
  if (!animation || !animation->getMotion() || animation->getNumberOfFrames() < 1) return fail("No animation.");
  const Fit f = AvatarProfile::fit(p, animation);
  struct Lowest { double low = std::numeric_limits<double>::max(), high = -std::numeric_limits<double>::max(); int frame = 0; QString part; bool any = false; };
  Lowest blue, yellow;
  for (int frame = from; frame <= to; frame++)
  {
    const Body body = AvatarProfile::posed(p, f, animation, frame);
    auto scan = [&](const QList<Shape>& shapes, double floor, Lowest& out) {
      double frameLow = std::numeric_limits<double>::max();
      QString part;
      for (const Shape& s : shapes)
      {
        if (!groups.contains(s.group)) continue;
        const double h = AvatarProfile::lowest(s) - floor;
        if (h < frameLow) { frameLow = h; part = s.name; }
      }
      if (part.isEmpty()) return;
      out.any = true;
      out.high = std::max(out.high, frameLow);
      if (frameLow < out.low - 1e-9) { out.low = frameLow; out.frame = frame; out.part = part; }
    };
    scan(body.blue, f.floorBlue, blue);
    if (f.hasYellow) scan(body.yellow, f.floorYellow, yellow);
  }
  if (!blue.any) return fail("No body part of the contact set was found.");

  const bool useYellow = yellow.any;
  const Lowest& used = useYellow ? yellow : blue;
  const double hover = standHover - used.low * 100.0;
  QJsonObject answer;
  answer["ok"] = true;
  answer["hover_cm"] = std::round(hover * 10.0) / 10.0;
  answer["basis"] = useYellow ? "yellow: the rig boxes of the shape XML (the mesh, clothes and shoes included)"
                              : "blue: the collision volumes (inside the skin; the skin and clothes add a little, so the true value is usually a bit higher)";
  answer["hover_blue_cm"] = std::round((standHover - blue.low * 100.0) * 10.0) / 10.0;
  answer["hover_yellow_cm"] = yellow.any ? QJsonValue(std::round((standHover - yellow.low * 100.0) * 10.0) / 10.0) : QJsonValue();
  answer["lowest_part"] = used.part;
  answer["lowest_frame"] = used.frame + 1;
  answer["lowest_cm"] = cm(used.low);
  answer["spread_cm"] = cm(used.high - used.low);
  answer["rlv"] = QString("@adjustheight:%1=force").arg(hover / 100.0, 0, 'f', 3);
  return answer;
}

QJsonObject hoverOfShapes(const Profile& stand, const Profile& pose, const QStringList& groups, double standHover)
{
  auto lowestOf = [](const Profile& p, const QStringList& g, QString& part) {
    double low = std::numeric_limits<double>::max();
    for (const AvatarProfile::RigBox& b : p.rigBoxes)
    {
      const QString& name = p.bones[b.bone].name;
      if (!g.contains(AvatarProfile::groupOfBone(name))) continue;
      if (b.tmin.z() < low) { low = b.tmin.z(); part = name; }
    }
    return low;
  };
  QString standPart, posePart;
  const double standLow = lowestOf(stand, {"feet"}, standPart);
  const double poseLow = lowestOf(pose, groups, posePart);
  if (standPart.isEmpty()) return fail(stand.source + ": no joint_rig_info boxes for the feet, so the floor is not known.");
  if (posePart.isEmpty()) return fail(pose.source + ": no joint_rig_info boxes for the body parts of the contact set.");
  const double hover = standHover + (standLow - poseLow) * 100.0;
  QJsonObject answer;
  answer["ok"] = true;
  answer["hover_cm"] = std::round(hover * 10.0) / 10.0;
  answer["basis"] = "yellow: the rig boxes saved in the shape XML files (tmin, the pose as it played)";
  answer["lowest_part"] = posePart;
  answer["lowest_m"] = std::round(poseLow * 1000.0) / 1000.0;
  answer["stand_lowest_m"] = std::round(standLow * 1000.0) / 1000.0;
  answer["rlv"] = QString("@adjustheight:%1=force").arg(hover / 100.0, 0, 'f', 3);
  return answer;
}

QString cleanName(const QString& name)
{
  QString out;
  for (const QChar c : name)
    out += (c == '|' || c.unicode() < 0x20 || c.unicode() == 0x7f) ? QChar(' ') : c;
  return out.simplified().left(63);
}

QString notecard(const QList<HoverRow>& rows)
{
  QString text;
  text += "# PinglyMotion hover table. One line per animation: name|hover in cm|state (stand or ground)\n";
  text += "# Starting values only: fine-tune each with the AO's hover slider and save it there.\n";
  text += "# They hold for the outfit and shoes of the avatar profile they were measured with.\n";
  for (const HoverRow& row : rows)
    text += QString("%1|%2|%3\n").arg(cleanName(row.name)).arg(row.hoverCm, 0, 'f', 1).arg(row.state);
  return text;
}

}
