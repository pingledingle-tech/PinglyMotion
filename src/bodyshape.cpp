/*
 * PinglyMotion - the body shape of your own avatar on the figure (WP-26)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "bodyshape.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSettings>

#include "constants.h"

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
    auto profile = std::make_shared<AvatarProfile::Profile>(defaults);
    error = AvatarProfile::applyShape(xml, name, *profile);
    if (!error.isEmpty()) return error;
    Shape shape = fromProfiles(*profile, defaults);
    shape.source = source;
    shape.fileName = source == Source::File ? name : QString();
    // what avatar_profile shows as its source
    profile->source = source == Source::Aurora ? QStringLiteral("your avatar in Aurora (View > Body)")
                                               : name + QStringLiteral(" (View > Body)");
    shape.profile = profile;
    shape.xml = xml;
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

  QString rememberedPath()
  {
    const QSettings settings(QSettings::IniFormat, QSettings::UserScope, Constants::organizationName(), Constants::applicationName());
    return QFileInfo(settings.fileName()).absolutePath() + QStringLiteral("/body_shape.json");
  }

  QString remember(const QByteArray& xml, Source source, const QString& fileName, int leftOut)
  {
    if (xml.size() > AvatarProfile::MAX_SHAPE_BYTES) return tr("The body shape is too big to be kept for the next start.");
    QJsonObject kept;
    kept["version"] = 1;
    kept["source"] = source == Source::Aurora ? QStringLiteral("aurora") : QStringLiteral("file");
    if (source == Source::File) kept["file"] = QFileInfo(fileName).fileName();
    kept["left_out"] = qMax(0, leftOut);
    kept["xml"] = QString::fromUtf8(xml);
    const QString path = rememberedPath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return tr("The body shape could not be kept for the next start: %1").arg(file.errorString());
    file.write(QJsonDocument(kept).toJson(QJsonDocument::Compact));
    if (!file.commit()) return tr("The body shape could not be kept for the next start: %1").arg(file.errorString());
    return QString();
  }

  bool recallFrom(const QByteArray& bytes, Shape& out, QString* error)
  {
    auto failed = [error](const QString& why) {
      if (error) *error = tr("The body shape kept from last time could not be used: %1").arg(why);
      return false;
    };
    if (error) error->clear();
    if (bytes.size() > RECALL_LIMIT) return failed(tr("the file is too big."));
    QJsonParseError parse;
    const QJsonDocument document = QJsonDocument::fromJson(bytes, &parse);
    if (parse.error != QJsonParseError::NoError || !document.isObject()) return failed(tr("the file is damaged."));
    const QJsonObject kept = document.object();
    if (kept.value("version").toInt() != 1) return failed(tr("it was kept by another version of PinglyMotion."));
    const QString source = kept.value("source").toString();
    if (source != QLatin1String("aurora") && source != QLatin1String("file")) return failed(tr("the file is damaged."));
    const QByteArray xml = kept.value("xml").toString().toUtf8();
    if (xml.isEmpty() || xml.size() > AvatarProfile::MAX_SHAPE_BYTES) return failed(tr("the file is damaged."));
    const Source from = source == QLatin1String("aurora") ? Source::Aurora : Source::File;
    QString name = QFileInfo(kept.value("file").toString()).fileName();
    if (from == Source::File && name.isEmpty()) name = QStringLiteral("body_shape.xml");
    Shape shape;
    const QString readError = read(xml, from, name, shape);
    if (!readError.isEmpty()) return failed(readError);
    shape.leftOut = qBound(0, kept.value("left_out").toInt(), 1000);
    out = shape;
    return true;
  }

  bool recall(Shape& out, QString* error)
  {
    if (error) error->clear();
    QFile file(rememberedPath());
    if (!file.exists()) return false;
    if (file.size() > RECALL_LIMIT)
    {
      if (error) *error = tr("The body shape kept from last time could not be used: %1").arg(tr("the file is too big."));
      return false;
    }
    if (!file.open(QIODevice::ReadOnly))
    {
      if (error) *error = tr("The body shape kept from last time could not be used: %1").arg(file.errorString());
      return false;
    }
    return recallFrom(file.read(RECALL_LIMIT + 1), out, error);
  }

  void forget()
  {
    QFile::remove(rememberedPath());
  }

  QString recalledMessage(const Shape& shape)
  {
    const QString height = QString::number(shape.heightCm / 100.0, 'f', 2);
    if (shape.source == Source::Aurora)
      return tr("The figure has the body shape of your avatar in Aurora from last time: %1 m tall. View > Body > Default body shape goes back.").arg(height);
    return tr("The figure has the body shape from %1 from last time: %2 m tall. View > Body > Default body shape goes back.").arg(shape.fileName, height);
  }
}
