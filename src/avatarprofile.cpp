/*
 * PinglyMotion - avatar profile: the body read from a Second Life shape XML
 * (WP-02, task B1). See avatarprofile.h.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "avatarprofile.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QMatrix3x3>
#include <QMatrix4x4>
#include <QXmlStreamReader>

#include <algorithm>
#include <cmath>
#include <limits>

#include "animation.h"
#include "bvhnode.h"
#include "constants.h"
#include "posedescribe.h"
#include "skeletonwalk.h"

namespace AvatarProfile
{

namespace
{
  const double INCH = 0.0254;
  // no position in a shape file is further than this from its parent, and no scale bigger
  const double MAX_POSITION = 10.0;
  const double MAX_SCALE = 10.0;

  double round1(double v) { return std::round(v * 10.0) / 10.0; }

  // three numbers separated by spaces; false when it is not that or a number is out of range
  bool parseVector(const QStringView text, QVector3D& out, double limit, bool positive)
  {
    const QList<QStringView> parts = text.split(u' ', Qt::SkipEmptyParts);
    if (parts.size() != 3) return false;
    float v[3];
    for (int i = 0; i < 3; i++)
    {
      bool ok = false;
      const double d = parts[i].toDouble(&ok);
      if (!ok || !std::isfinite(d) || std::fabs(d) > limit) return false;
      if (positive && d < 0) return false;
      v[i] = float(d);
    }
    out = QVector3D(v[0], v[1], v[2]);
    return true;
  }

  // Second Life writes shape XML as encoding="US-ASCII". Qt reads that only where it is built
  // with ICU (not on Windows), so it is read as UTF-8, which ASCII is a part of.
  QByteArray asciiAsUtf8(const QByteArray& xml)
  {
    if (!xml.startsWith("<?xml")) return xml;
    const int end = xml.indexOf("?>");
    if (end < 0 || end > 256) return xml;
    QByteArray declaration = xml.left(end);
    const QByteArray lower = declaration.toLower();
    for (const char* name : {"\"us-ascii\"", "'us-ascii'", "\"ascii\"", "'ascii'"})
    {
      const int at = lower.indexOf(name);
      if (at < 0) continue;
      declaration.replace(at, int(qstrlen(name)), "\"UTF-8\"");
      return declaration + xml.mid(end);
    }
    return xml;
  }

  QVector3D mul(const QVector3D& a, const QVector3D& b) { return QVector3D(a.x() * b.x(), a.y() * b.y(), a.z() * b.z()); }

  // a collision volume's turn in Second Life's axes (x, then y, then z)
  QQuaternion volumeRotation(const QVector3D& degrees)
  {
    return QQuaternion::fromAxisAndAngle(0, 0, 1, degrees.z()) * QQuaternion::fromAxisAndAngle(0, 1, 0, degrees.y()) *
           QQuaternion::fromAxisAndAngle(1, 0, 0, degrees.x());
  }

  // the parameters worth showing: size, hover and the shoes (they lift the foot)
  bool keepParam(const QString& name)
  {
    const QString n = name.toLower();
    return n == QLatin1String("height") || n.contains("hover") || n.contains("heel") || n.contains("platform") ||
           n.contains("shoe") || n.contains("foot_size") || n == QLatin1String("foot size") || n.contains("leg_length") ||
           n == QLatin1String("leg length");
  }

  // the world position of every bone standing straight, pelvis at the origin, Second Life axes
  void restPositions(const Profile& p, QList<QVector3D>& position, QList<QVector3D>& acc)
  {
    position.clear();
    acc.clear();
    for (const Bone& bone : p.bones)
    {
      if (bone.parent < 0)
      {
        position << QVector3D();
        acc << bone.scale;
      }
      else
      {
        position << position[bone.parent] + mul(acc[bone.parent], bone.pos);
        acc << mul(acc[bone.parent], bone.scale);
      }
    }
  }

  QQuaternion rotationOf(const QMatrix4x4& m)
  {
    return QQuaternion::fromRotationMatrix(m.normalMatrix()).normalized();
  }

  double radiusAlong(const Shape& s, const QVector3D& u)
  {
    if (s.box)
    {
      double r = std::numeric_limits<double>::max();
      for (int k = 0; k < 3; k++)
      {
        const double c = std::fabs(QVector3D::dotProduct(s.axis[k], u));
        if (c > 1e-9) r = std::min(r, double(s.half[k]) / c);
      }
      return r == std::numeric_limits<double>::max() ? 0.0 : r;
    }
    double sum = 0;
    for (int k = 0; k < 3; k++)
    {
      if (s.half[k] <= 0) return 0;
      const double c = QVector3D::dotProduct(s.axis[k], u) / s.half[k];
      sum += c * c;
    }
    return sum > 0 ? 1.0 / std::sqrt(sum) : 0.0;
  }

  Body buildBody(const Profile& p, const Fit& f, const QHash<BVHNode*, QMatrix4x4>& world)
  {
    Body body;
    const int n = p.bones.size();
    QList<QQuaternion> turn;
    turn.reserve(n);
    body.joints.reserve(n);
    for (int i = 0; i < n; i++)
    {
      const Bone& bone = p.bones[i];
      BVHNode* node = f.nodes.value(i, nullptr);
      const bool known = node && world.contains(node);
      const QQuaternion r = known ? rotationOf(world.value(node)) : (bone.parent >= 0 ? turn[bone.parent] : QQuaternion());
      QVector3D position;
      if (bone.parent < 0)
        position = (known ? world.value(node).map(QVector3D()) * float(INCH) : QVector3D()) + QVector3D(0, float(f.shift), 0);
      else
        position = body.joints[bone.parent] + turn[bone.parent].rotatedVector(toProgram(mul(f.acc[bone.parent], bone.pos)));
      turn << r;
      body.joints << position;
    }

    static const QVector3D unit[3] = {QVector3D(1, 0, 0), QVector3D(0, 1, 0), QVector3D(0, 0, 1)};
    for (const Volume& v : p.volumes)
    {
      if (v.bone < 0 || v.bone >= n) continue;
      Shape s;
      s.name = v.name;
      s.bone = p.bones[v.bone].name;
      s.group = groupOfBone(s.bone);
      const QQuaternion& r = turn[v.bone];
      const QVector3D& acc = f.acc[v.bone];
      s.centre = body.joints[v.bone] + r.rotatedVector(toProgram(mul(acc, v.pos)));
      const QQuaternion own = volumeRotation(v.rot);
      for (int k = 0; k < 3; k++)
      {
        s.axis[k] = r.rotatedVector(toProgram(own.rotatedVector(unit[k]))).normalized();
        s.half[k] = float(std::fabs(acc[k] * v.scale[k]));
      }
      s.mass = double(s.half[0]) * s.half[1] * s.half[2];
      body.blue << s;
    }
    for (const RigBox& b : p.rigBoxes)
    {
      if (b.bone < 0 || b.bone >= n) continue;
      Shape s;
      s.box = true;
      s.bone = s.name = p.bones[b.bone].name;
      s.group = groupOfBone(s.bone);
      const QQuaternion& r = turn[b.bone];
      const QVector3D middle = (b.min + b.max) * 0.5f;
      const QVector3D half = (b.max - b.min) * 0.5f;
      s.centre = body.joints[b.bone] + r.rotatedVector(toProgram(middle));
      for (int k = 0; k < 3; k++)
      {
        s.axis[k] = r.rotatedVector(toProgram(unit[k])).normalized();
        s.half[k] = std::fabs(half[k]);
      }
      body.yellowOfBone.insert(s.bone, body.yellow.size());
      body.yellow << s;
    }
    return body;
  }
}

// ------------------------------------------------------------------ groups

QStringList groupNames()
{
  return {"feet", "lower_legs", "thighs", "hips", "torso", "arms", "hands", "head", "extra"};
}

QString groupOfBone(const QString& b)
{
  if (b.startsWith("mAnkle") || b.startsWith("mFoot") || b.startsWith("mToe")) return "feet";
  if (b == QLatin1String("mKneeLeft") || b == QLatin1String("mKneeRight")) return "lower_legs";
  if (b == QLatin1String("mHipLeft") || b == QLatin1String("mHipRight")) return "thighs";
  if (b == QLatin1String("mPelvis") || b == QLatin1String("mSpine1") || b == QLatin1String("mSpine2") || b == QLatin1String("mGroin")) return "hips";
  if (b == QLatin1String("mTorso") || b == QLatin1String("mSpine3") || b == QLatin1String("mSpine4") || b == QLatin1String("mChest")) return "torso";
  if (b.startsWith("mCollar") || b.startsWith("mShoulder") || b.startsWith("mElbow")) return "arms";
  if (b.startsWith("mWrist") || b.startsWith("mHand")) return "hands";
  if (b == QLatin1String("mNeck") || b == QLatin1String("mHead") || b == QLatin1String("mSkull") || b.startsWith("mEye") || b.startsWith("mFace"))
    return "head";
  return "extra";
}

const RigBox* Profile::rigBox(int index) const
{
  for (const RigBox& b : rigBoxes)
    if (b.bone == index) return &b;
  return nullptr;
}

// ------------------------------------------------------------------ reading

QString readSkeleton(const QByteArray& xml, Profile& out)
{
  out = Profile();
  out.source = "default";
  QXmlStreamReader reader(xml);
  QList<int> stack;
  int elements = 0;
  while (!reader.atEnd())
  {
    reader.readNext();
    if (reader.tokenType() == QXmlStreamReader::DTD) return "avatar_skeleton.xml: a DTD is not allowed.";
    if (++elements > MAX_ELEMENTS * 4) return "avatar_skeleton.xml: too many elements.";
    if (reader.isStartElement())
    {
      const QXmlStreamAttributes a = reader.attributes();
      if (reader.name() == QLatin1String("bone"))
      {
        Bone bone;
        bone.name = a.value("name").toString();
        bone.aliases = a.value("aliases").toString().split(' ', Qt::SkipEmptyParts);
        bone.parent = stack.isEmpty() ? -1 : stack.last();
        if (bone.name.isEmpty() || out.boneIndex.contains(bone.name) || !parseVector(a.value("pos"), bone.pos, MAX_POSITION, false))
          return "avatar_skeleton.xml: a bone without a name or a position.";
        if (a.hasAttribute("scale") && !parseVector(a.value("scale"), bone.scale, MAX_SCALE, true))
          return "avatar_skeleton.xml: bad scale on " + bone.name + ".";
        out.boneIndex.insert(bone.name, out.bones.size());
        stack << out.bones.size();
        out.bones << bone;
      }
      else if (reader.name() == QLatin1String("collision_volume"))
      {
        Volume v;
        v.name = a.value("name").toString();
        v.bone = stack.isEmpty() ? -1 : stack.last();
        if (v.name.isEmpty() || v.bone < 0 || !parseVector(a.value("pos"), v.pos, MAX_POSITION, false) ||
            !parseVector(a.value("scale"), v.scale, MAX_SCALE, true))
          return "avatar_skeleton.xml: a collision volume without a bone, position or scale.";
        if (a.hasAttribute("rot") && !parseVector(a.value("rot"), v.rot, 360.0, false))
          return "avatar_skeleton.xml: bad rotation on " + v.name + ".";
        out.volumes << v;
      }
    }
    else if (reader.isEndElement() && reader.name() == QLatin1String("bone") && !stack.isEmpty())
      stack.removeLast();
  }
  if (reader.hasError()) return "avatar_skeleton.xml: " + reader.errorString();
  if (out.bones.isEmpty() || out.bone("mPelvis") != 0) return "avatar_skeleton.xml: no skeleton starting at mPelvis.";
  return QString();
}

const Profile& defaultProfile(QString* error)
{
  static QString loadError;
  static const Profile profile = [] {
    Profile p;
    QFile file(Constants::pinglyMotionDataPath() + "/firestorm/avatar_skeleton.xml");
    if (!file.open(QIODevice::ReadOnly))
    {
      loadError = "The default skeleton (data/firestorm/avatar_skeleton.xml) could not be read.";
      return p;
    }
    loadError = readSkeleton(file.read(MAX_SHAPE_BYTES), p);
    return p;
  }();
  if (error) *error = loadError;
  return profile;
}

QString applyShape(const QByteArray& xml, const QString& fileName, Profile& p)
{
  if (xml.size() > MAX_SHAPE_BYTES) return fileName + ": the file is too big to be a shape XML.";
  if (p.bones.isEmpty()) return "No skeleton to put the shape on.";

  Profile out = p;
  out.source = fileName;
  out.fromShape = true;
  out.rigBoxes.clear();
  out.params.clear();
  out.warnings.clear();
  out.jointOffsets = 0;
  out.hasPelvisFixup = false;

  QHash<QString, int> volumeIndex;
  for (int i = 0; i < out.volumes.size(); i++) volumeIndex.insert(out.volumes[i].name, i);

  QXmlStreamReader reader(asciiAsUtf8(xml));
  int elements = 0, bones = 0, volumes = 0, unknown = 0, bad = 0;
  bool rootSeen = false;
  const QString notShape = fileName + ": this is not a shape XML. Save one in the viewer with Develop > Avatar > "
                                      "Character Tests > Appearance to XML.";
  while (!reader.atEnd())
  {
    reader.readNext();
    if (reader.tokenType() == QXmlStreamReader::DTD) return fileName + ": a DTD is not allowed in a shape XML.";
    if (reader.tokenType() == QXmlStreamReader::EntityReference) return fileName + ": entities are not allowed in a shape XML.";
    if (!reader.isStartElement()) continue;
    if (++elements > MAX_ELEMENTS) return fileName + ": too many elements for a shape XML.";
    if (!rootSeen)
    {
      rootSeen = true;
      if (reader.name() != QLatin1String("linden_genepool")) return notShape;
      continue;
    }
    const QXmlStreamAttributes a = reader.attributes();
    const QStringView element = reader.name();
    const QString name = a.value("name").toString();
    if (element == QLatin1String("param"))
    {
      bool okId = false, okValue = false;
      const int id = a.value("id").toInt(&okId);
      const double value = a.value("value").toDouble(&okValue);
      if (okId && okValue && std::isfinite(value) && keepParam(name) && out.params.size() < 40)
        out.params << Param{id, name.left(64), value};
    }
    else if (element == QLatin1String("bone"))
    {
      const int i = out.bone(name);
      QVector3D pos, scale;
      if (i < 0) { unknown++; continue; }
      if (!parseVector(a.value("position"), pos, MAX_POSITION, false) || !parseVector(a.value("scale"), scale, MAX_SCALE, true)) { bad++; continue; }
      // the root has no parent: its position is where the avatar stands, not a length
      if (out.bones[i].parent >= 0) out.bones[i].pos = pos;
      out.bones[i].scale = scale;
      bones++;
    }
    else if (element == QLatin1String("collision_volume"))
    {
      const int i = volumeIndex.value(name, -1);
      QVector3D pos, scale;
      if (i < 0) { unknown++; continue; }
      if (!parseVector(a.value("position"), pos, MAX_POSITION, false) || !parseVector(a.value("scale"), scale, MAX_SCALE, true)) { bad++; continue; }
      out.volumes[i].pos = pos;
      out.volumes[i].scale = scale;
      volumes++;
    }
    else if (element == QLatin1String("joint_rig_info"))
    {
      RigBox box;
      box.bone = out.bone(name);
      if (box.bone < 0) { unknown++; continue; }
      if (!parseVector(a.value("min"), box.min, MAX_POSITION, false) || !parseVector(a.value("max"), box.max, MAX_POSITION, false) ||
          !parseVector(a.value("tmin"), box.tmin, MAX_POSITION * 1000, false) || !parseVector(a.value("tmax"), box.tmax, MAX_POSITION * 1000, false))
      { bad++; continue; }
      if (box.max.x() < box.min.x() || box.max.y() < box.min.y() || box.max.z() < box.min.z()) { bad++; continue; }
      // one box per bone: a second one for the same bone replaces the first
      bool replaced = false;
      for (RigBox& existing : out.rigBoxes)
        if (existing.bone == box.bone) { existing = box; replaced = true; }
      if (!replaced) out.rigBoxes << box;
    }
    else if (element == QLatin1String("joint_offset"))
      out.jointOffsets++;
    else if (element == QLatin1String("pelvis_fixup"))
    {
      bool ok = false;
      const double z = a.value("z").toDouble(&ok);
      if (ok && std::isfinite(z) && std::fabs(z) < MAX_POSITION) { out.pelvisFixup = z; out.hasPelvisFixup = true; }
    }
  }
  if (!rootSeen) return notShape;
  if (reader.hasError()) return fileName + ": " + reader.errorString();
  if ( (bones == 0 && volumes == 0 && out.rigBoxes.isEmpty())) return notShape;
  if (bones == 0) out.warnings << "The file has no bone sizes; the default skeleton is used for the lengths.";
  if (volumes == 0) out.warnings << "The file has no collision volumes; the default ones are used.";
  if (out.rigBoxes.isEmpty())
    out.warnings << "The file has no joint_rig_info boxes, so the yellow limit (the mesh) is not known; only the collision volumes are used.";
  if (unknown) out.warnings << QString("%1 entries name a bone or volume this skeleton does not have; they were skipped.").arg(unknown);
  if (bad) out.warnings << QString("%1 entries had numbers that could not be read; they were skipped.").arg(bad);
  p = out;
  return QString();
}

// ------------------------------------------------------------------ summary

QJsonObject summary(const Profile& p)
{
  QJsonObject answer;
  answer["source"] = p.fromShape ? "shape XML: " + p.source : QStringLiteral("default Second Life shape (no shape XML loaded)");
  answer["from_shape"] = p.fromShape;
  answer["bones"] = p.bones.size();
  answer["collision_volumes"] = p.volumes.size();
  answer["rig_boxes"] = p.rigBoxes.size();
  answer["yellow_limit"] = !p.rigBoxes.isEmpty();

  QList<QVector3D> pos, acc;
  restPositions(p, pos, acc);
  auto at = [&](const char* name) { const int i = p.bone(name); return i >= 0 ? pos[i] : QVector3D(); };
  // the bottom of the feet: the lowest point of the foot volumes, standing straight
  double floor = 0;
  bool first = true;
  double top = 0;
  for (const Volume& v : p.volumes)
  {
    if (v.bone < 0) continue;
    const QVector3D centre = pos[v.bone] + mul(acc[v.bone], v.pos);
    const QVector3D half = mul(acc[v.bone], v.scale);
    if (groupOfBone(p.bones[v.bone].name) == QLatin1String("feet"))
    {
      const double bottom = centre.z() - std::fabs(half.z());
      if (first || bottom < floor) floor = bottom;
      first = false;
    }
    if (v.name == QLatin1String("HEAD")) top = centre.z() + std::fabs(half.z());
  }
  QJsonObject sizes;
  auto cm = [](double metres) { return round1(metres * 100.0); };
  sizes["height_cm"] = cm(top - floor);
  sizes["hip_joint_height_cm"] = cm((at("mHipLeft").z() + at("mHipRight").z()) / 2 - floor);
  sizes["knee_height_cm"] = cm((at("mKneeLeft").z() + at("mKneeRight").z()) / 2 - floor);
  sizes["ankle_height_cm"] = cm((at("mAnkleLeft").z() + at("mAnkleRight").z()) / 2 - floor);
  sizes["thigh_length_cm"] = cm(at("mHipLeft").distanceToPoint(at("mKneeLeft")));
  sizes["lower_leg_length_cm"] = cm(at("mKneeLeft").distanceToPoint(at("mAnkleLeft")));
  sizes["hip_joints_apart_cm"] = cm(at("mHipLeft").distanceToPoint(at("mHipRight")));
  sizes["shoulders_apart_cm"] = cm(at("mShoulderLeft").distanceToPoint(at("mShoulderRight")));
  sizes["upper_arm_length_cm"] = cm(at("mShoulderLeft").distanceToPoint(at("mElbowLeft")));
  sizes["forearm_length_cm"] = cm(at("mElbowLeft").distanceToPoint(at("mWristLeft")));
  answer["sizes"] = sizes;

  // the thickness of the limbs from the collision volumes (blue, inside the skin)
  QJsonObject thickness;
  for (const Volume& v : p.volumes)
  {
    if (v.bone < 0) continue;
    const QVector3D half = mul(acc[v.bone], v.scale);
    thickness[v.name] = QJsonArray{cm(2 * std::fabs(half.x())), cm(2 * std::fabs(half.y())), cm(2 * std::fabs(half.z()))};
  }
  answer["collision_volume_sizes_cm"] = thickness;
  answer["collision_volume_sizes_axes"] = "front to back, side to side, up and down (Second Life's x, y, z), standing straight";

  // the mesh around the feet against the blue foot: high heels and platforms show here
  QJsonObject feet;
  QJsonArray shoes;
  for (const Param& param : p.params) shoes.append(QJsonObject{{"id", param.id}, {"name", param.name}, {"value", param.value}});
  feet["shape_values"] = shoes;
  if (!p.rigBoxes.isEmpty())
  {
    double meshFloor = 0;
    bool any = false;
    for (const RigBox& b : p.rigBoxes)
    {
      if (groupOfBone(p.bones[b.bone].name) != QLatin1String("feet")) continue;
      const double bottom = pos[b.bone].z() + b.min.z();
      if (!any || bottom < meshFloor) meshFloor = bottom;
      any = true;
    }
    if (any)
    {
      feet["mesh_below_blue_foot_cm"] = cm(floor - meshFloor);
      feet["note"] = "How far the worn mesh (shoes included) reaches below the blue foot volume, standing straight. "
                     "A big value usually means heels or platforms.";
    }
  }
  answer["feet"] = feet;
  if (p.hasPelvisFixup) answer["pelvis_fixup_cm"] = cm(p.pelvisFixup);
  if (p.jointOffsets) answer["joint_offsets"] = p.jointOffsets;

  QJsonArray warnings;
  for (const QString& w : p.warnings) warnings.append(w);
  answer["warnings"] = warnings;
  answer["notes"] = QJsonArray{
    "Blue: the collision volumes lie inside the skin. Two of them overlapping is surely wrong.",
    "Yellow: the rig boxes (joint_rig_info) lie around everything worn, clothes, hair and shoes included. Two of them apart is surely free.",
    "The numbers only hold for the outfit and shoes worn when the shape XML was saved."};
  return answer;
}

// ------------------------------------------------------------------ posing

Fit fit(const Profile& p, Animation* animation)
{
  Fit f;
  QList<BVHNode*> all;
  if (animation && animation->getMotion()) SkeletonWalk::collect(animation->getMotion(), all);
  QHash<QString, BVHNode*> byName;
  for (BVHNode* node : all) byName.insert(node->name(), node);

  QList<QVector3D> pos;
  restPositions(p, pos, f.acc);
  for (const Bone& bone : p.bones)
  {
    BVHNode* node = byName.value(bone.name, nullptr);
    for (int i = 0; !node && i < bone.aliases.size(); i++) node = byName.value(bone.aliases[i], nullptr);
    f.nodes << node;
  }

  // the program standing straight: hip at the origin, every angle 0
  QHash<BVHNode*, QMatrix4x4> rest;
  if (animation && animation->getMotion())
    SkeletonWalk::place(animation->getMotion(), QMatrix4x4(), [](BVHNode*) { return QVector3D(); }, rest);
  // the lowest feet joints (ankles, feet, toes) of the program and of the profile, hip at the origin
  double programJoints = 0, profileJoints = 0;
  bool firstJoint = true, firstProfile = true;
  for (int i = 0; i < p.bones.size(); i++)
  {
    if (groupOfBone(p.bones[i].name) != QLatin1String("feet")) continue;
    if (firstProfile || pos[i].z() < profileJoints) profileJoints = pos[i].z();
    firstProfile = false;
    BVHNode* node = f.nodes[i];
    if (!node || !rest.contains(node)) continue;
    const double y = rest.value(node).map(QVector3D()).y();
    if (firstJoint || y < programJoints) programJoints = y;
    firstJoint = false;
  }
  // Second Life stands the hip of frame 1 (the reference pose) at standing height, so
  // standing straight is frame 1's hip height (src/animcheck.cpp, foot_under_floor)
  f.standHip = (animation && animation->getNumberOfFrames() > 0) ? double(animation->getNode(0)->frameData(0).position().y())
                                                                 : double(Animation::StandingHipHeight);
  // the profile's feet joints stand where the program's do when both stand straight
  f.shift = -profileJoints - (-programJoints * INCH);

  const Body standing = AvatarProfile::standing(p, f, animation);
  bool firstBlue = true, firstYellow = true;
  for (const Shape& s : standing.blue)
    if (s.group == QLatin1String("feet")) { const double l = lowest(s); if (firstBlue || l < f.floorBlue) f.floorBlue = l; firstBlue = false; }
  for (const Shape& s : standing.yellow)
    if (s.group == QLatin1String("feet")) { const double l = lowest(s); if (firstYellow || l < f.floorYellow) f.floorYellow = l; firstYellow = false; }
  f.hasYellow = !firstYellow;
  return f;
}

Body posed(const Profile& p, const Fit& f, Animation* animation, int frame)
{
  if (!animation || !animation->getMotion()) return buildBody(p, f, {});
  return buildBody(p, f, PoseDescribe::worldTransforms(animation, frame));
}

Body standing(const Profile& p, const Fit& f, Animation* animation)
{
  QHash<BVHNode*, QMatrix4x4> world;
  if (animation && animation->getMotion())
  {
    QMatrix4x4 base;
    base.translate(0, float(f.standHip), 0);
    SkeletonWalk::place(animation->getMotion(), base, [](BVHNode*) { return QVector3D(); }, world);
  }
  return buildBody(p, f, world);
}

// ------------------------------------------------------------------ geometry

double lowest(const Shape& s)
{
  double down = 0;
  if (s.box)
    for (int k = 0; k < 3; k++) down += double(s.half[k]) * std::fabs(double(s.axis[k].y()));
  else
  {
    for (int k = 0; k < 3; k++)
    {
      const double d = double(s.half[k]) * double(s.axis[k].y());
      down += d * d;
    }
    down = std::sqrt(down);
  }
  return s.centre.y() - down;
}

QVector3D support(const Shape& s, const QVector3D& d)
{
  QVector3D out = s.centre;
  if (s.box)
  {
    for (int k = 0; k < 3; k++) out += s.axis[k] * (QVector3D::dotProduct(s.axis[k], d) >= 0 ? s.half[k] : -s.half[k]);
    return out;
  }
  double w[3], length = 0;
  for (int k = 0; k < 3; k++)
  {
    w[k] = double(s.half[k]) * QVector3D::dotProduct(s.axis[k], d);
    length += w[k] * w[k];
  }
  length = std::sqrt(length);
  if (length < 1e-12) return out;
  for (int k = 0; k < 3; k++) out += s.axis[k] * float(s.half[k] * w[k] / length);
  return out;
}

double gap(const Shape& a, const Shape& b)
{
  // Gilbert's method on the difference of the two shapes: the gap is the distance from
  // the origin to the set of all points of a minus points of b
  QVector3D x = a.centre - b.centre;
  const double tolerance = 1e-5;   // a hundredth of a millimetre
  for (int i = 0; i < 200; i++)
  {
    const double length = x.length();
    if (length < tolerance) return 0;
    const QVector3D s = support(a, -x) - support(b, x);
    // no point of the set is closer along x than s: the gap is at least this
    if (length - QVector3D::dotProduct(s, x) / length < tolerance) return length;
    const QVector3D step = s - x;
    const double stepLength = QVector3D::dotProduct(step, step);
    if (stepLength < 1e-18) return length;
    const double t = std::clamp(-double(QVector3D::dotProduct(x, step)) / stepLength, 0.0, 1.0);
    x += step * float(t);
  }
  return x.length() < 1e-4 ? 0 : x.length();
}

double overlapDepth(const Shape& a, const Shape& b)
{
  const QVector3D d = b.centre - a.centre;
  const double length = d.length();
  if (length < 1e-9) return -std::min(radiusAlong(a, QVector3D(0, 1, 0)), radiusAlong(b, QVector3D(0, 1, 0)));
  const QVector3D u = d / float(length);
  return std::min(0.0, length - radiusAlong(a, u) - radiusAlong(b, -u));
}

}
