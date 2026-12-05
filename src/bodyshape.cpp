/*
 * PinglyMotion - the body shape of your own avatar on the figure (WP-26)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "bodyshape.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QJsonObject>

#include <algorithm>
#include <cmath>

namespace
{
  const float INCH = 39.3700787f;   // metres to BVH units

  // Second Life axes (x forward, y left, z up) to BVH axes (x left, y up, z forward)
  QVector3D slToBvh(const QVector3D& v) { return QVector3D(v.y(), v.z(), v.x()); }

  float ratio(float shape, float defaults)
  {
    if (std::fabs(defaults) < 1e-6f || !std::isfinite(shape)) return 1.0f;
    return std::clamp(std::fabs(shape / defaults), BodyShape::MIN_SCALE, BodyShape::MAX_SCALE);
  }

  QVector3D mul(const QVector3D& a, const QVector3D& b) { return QVector3D(a.x() * b.x(), a.y() * b.y(), a.z() * b.z()); }

  double heightOf(const AvatarProfile::Profile& p)
  {
    return AvatarProfile::summary(p).value("sizes").toObject().value("height_cm").toDouble();
  }

  QString tr(const char* text) { return QCoreApplication::translate("BodyShape", text); }
}

namespace BodyShape
{
  Shape fromProfiles(const AvatarProfile::Profile& shape, const AvatarProfile::Profile& defaults)
  {
    Shape out;
    for (const AvatarProfile::Bone& bone : shape.bones)
    {
      const int d = defaults.bone(bone.name);
      if (d < 0) continue;
      const AvatarProfile::Bone& base = defaults.bones[d];
      Joint joint;
      joint.scale = slToBvh(QVector3D(ratio(bone.scale.x(), base.scale.x()), ratio(bone.scale.y(), base.scale.y()),
                                      ratio(bone.scale.z(), base.scale.z())));
      // the root's position is where the avatar stands, not a length
      if (bone.parent >= 0)
      {
        const QVector3D parentScale = shape.bones[bone.parent].scale;
        QVector3D shift = slToBvh(mul(parentScale, bone.pos - base.pos)) * INCH;
        if (!std::isfinite(shift.x()) || !std::isfinite(shift.y()) || !std::isfinite(shift.z())) shift = QVector3D();
        if (shift.length() > MAX_SHIFT_INCHES) shift = shift.normalized() * MAX_SHIFT_INCHES;
        joint.shift = shift;
      }
      const QVector3D change = joint.scale - QVector3D(1, 1, 1);
      const bool sameScale = std::fabs(change.x()) < SAME_SCALE && std::fabs(change.y()) < SAME_SCALE && std::fabs(change.z()) < SAME_SCALE;
      const bool sameShift = joint.shift.length() < SAME_SHIFT_INCHES;
      if (sameScale) joint.scale = QVector3D(1, 1, 1);
      if (sameShift) joint.shift = QVector3D();
      if (!(sameScale && sameShift)) out.joints.insert(bone.name, joint);
    }
    out.heightCm = heightOf(shape);
    out.defaultHeightCm = heightOf(defaults);
    out.warnings = shape.warnings;
    return out;
  }

  QString read(const QByteArray& xml, Source source, const QString& fileName, Shape& out)
  {
    QString error;
    const AvatarProfile::Profile& defaults = AvatarProfile::defaultProfile(&error);
    if (!error.isEmpty()) return error;
    const QString name = source == Source::Aurora ? QStringLiteral("Aurora") : QFileInfo(fileName).fileName();
    AvatarProfile::Profile profile = defaults;
    error = AvatarProfile::applyShape(xml, name, profile);
    if (!error.isEmpty()) return error;
    Shape shape = fromProfiles(profile, defaults);
    shape.source = source;
    shape.fileName = source == Source::File ? name : QString();
    out = shape;
    return QString();
  }

  QString message(const Shape& shape)
  {
    const QString height = QString::number(shape.heightCm / 100.0, 'f', 2);
    const QString usual = QString::number(shape.defaultHeightCm / 100.0, 'f', 2);
    QString text;
    if (shape.isEmpty())
      text = shape.source == Source::Aurora ? tr("Your avatar in Aurora has the default body shape, so the figure stays as it was.")
                                            : tr("%1 has the default body shape, so the figure stays as it was.").arg(shape.fileName);
    else if (shape.source == Source::Aurora)
      text = tr("The figure now has the body shape of your avatar in Aurora: %1 m tall (the default is %2 m).").arg(height, usual);
    else
      text = tr("The figure now has the body shape from %1: %2 m tall (the default is %3 m).").arg(shape.fileName, height, usual);
    if (shape.leftOut == 1)
      text += QLatin1Char(' ') + tr("Aurora left out 1 worn item you may not modify.");
    else if (shape.leftOut > 1)
      text += QLatin1Char(' ') + tr("Aurora left out %1 worn items you may not modify.").arg(shape.leftOut);
    return text;
  }
}
