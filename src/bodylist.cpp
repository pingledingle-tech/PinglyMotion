/*
 * PinglyMotion - the named body list (src/bodylist.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "bodylist.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <algorithm>
#include <cmath>

#include "bodymeasure.h"

namespace
{
  QString tr(const char* text) { return QCoreApplication::translate("BodyList", text); }

  QString clean(const QString& text, int limit)
  {
    QString out;
    for (const QChar c : text)
      out += (c.unicode() < 0x20 || c.unicode() == 0x7f || c.category() == QChar::Other_Format) ? QChar(' ') : c;
    return out.simplified().left(limit).trimmed();
  }
}

namespace BodyList
{
  int List::indexOf(const QString& name) const
  {
    if (name.isEmpty()) return -1;
    for (int i = 0; i < bodies.size(); ++i)
      if (bodies[i].name.compare(name, Qt::CaseInsensitive) == 0) return i;
    return -1;
  }

  QString cleanName(const QString& name) { return clean(name, MAX_NAME); }

  QString cleanPose(const QString& pose)
  {
    // the notecard keeps | for its columns
    return clean(QString(pose).replace(QLatin1Char('|'), QLatin1Char(' ')), MAX_POSE_NAME);
  }

  double cleanHover(double cm)
  {
    if (!std::isfinite(cm)) return 0.0;
    return std::round(std::clamp(cm, MIN_HOVER_CM, MAX_HOVER_CM) * 10.0) / 10.0;
  }

  QString nameProblem(const List& list, const QString& name, int index)
  {
    const QString cleaned = cleanName(name);
    if (cleaned.isEmpty()) return tr("Give the body a name.");
    const int other = list.indexOf(cleaned);
    if (other >= 0 && other != index) return tr("Another body has this name already.");
    return QString();
  }

  QString suggestedName(const List& list, const BodyShape::Shape& shape)
  {
    QString base = shape.source == BodyShape::Source::Aurora ? tr("Aurora body") : QFileInfo(shape.fileName).completeBaseName();
    base = cleanName(base);
    if (base.isEmpty()) base = tr("Body");
    base = base.left(MAX_NAME - 5).trimmed();
    QString name = base;
    for (int n = 2; list.indexOf(name) >= 0; ++n) name = QStringLiteral("%1 (%2)").arg(base).arg(n);
    return name;
  }

  int indexOfShape(const List& list, const QByteArray& xml)
  {
    if (xml.isEmpty()) return -1;
    for (int i = 0; i < list.bodies.size(); ++i)
      if (list.bodies[i].xml == xml) return i;
    return -1;
  }

  int add(List& list, const QString& name, const BodyShape::Shape& shape, QString* error)
  {
    auto failed = [error](const QString& why) {
      if (error) *error = why;
      return -1;
    };
    if (error) error->clear();
    if (list.isFull()) return failed(tr("The list is full: remove a body first."));
    if (shape.xml.isEmpty() || shape.xml.size() > AvatarProfile::MAX_SHAPE_BYTES) return failed(tr("Open a shape file or take one from Aurora first."));
    const QString problem = nameProblem(list, name, -1);
    if (!problem.isEmpty()) return failed(problem);
    Body body;
    body.name = cleanName(name);
    body.source = shape.source;
    body.fileName = shape.source == BodyShape::Source::File ? QFileInfo(shape.fileName).fileName() : QString();
    body.leftOut = std::clamp(shape.leftOut, 0, 1000);
    body.xml = shape.xml;
    list.bodies << body;
    return int(list.bodies.size()) - 1;
  }

  QString shapeOf(const Body& body, BodyShape::Shape& out)
  {
    QString name = body.fileName;
    if (body.source == BodyShape::Source::File && name.isEmpty()) name = QStringLiteral("body_shape.xml");
    BodyShape::Shape shape;
    const QString error = BodyShape::read(body.xml, body.source, name, shape);
    if (!error.isEmpty()) return error;
    shape.leftOut = body.leftOut;
    out = shape;
    return QString();
  }

  QString notecard(const Body& body)
  {
    QList<BodyMeasure::HoverRow> rows;
    for (const HoverRow& row : body.hover)
      rows << BodyMeasure::HoverRow{row.pose, row.cm, row.ground ? QStringLiteral("ground") : QStringLiteral("stand")};
    return BodyMeasure::notecard(rows);
  }

  QString path()
  {
    return QFileInfo(BodyShape::rememberedPath()).absolutePath() + QStringLiteral("/bodies.json");
  }

  QByteArray toJson(const List& list)
  {
    QJsonArray bodies;
    for (const Body& body : list.bodies)
    {
      QJsonArray hover;
      for (const HoverRow& row : body.hover)
        hover.append(QJsonObject{{"pose", row.pose}, {"cm", row.cm}, {"ground", row.ground}});
      QJsonObject kept;
      kept["name"] = body.name;
      kept["source"] = body.source == BodyShape::Source::Aurora ? QStringLiteral("aurora") : QStringLiteral("file");
      if (body.source == BodyShape::Source::File) kept["file"] = body.fileName;
      kept["left_out"] = body.leftOut;
      kept["xml"] = QString::fromUtf8(body.xml);
      kept["hover"] = hover;
      bodies.append(kept);
    }
    const QString active = list.activeIndex() >= 0 ? list.bodies[list.activeIndex()].name : QString();
    return QJsonDocument(QJsonObject{{"version", 1}, {"active", active}, {"bodies", bodies}}).toJson(QJsonDocument::Compact);
  }

  bool loadFrom(const QByteArray& bytes, List& out, QString* error)
  {
    auto failed = [error](const QString& why) {
      if (error) *error = tr("The body list kept from last time could not be used: %1").arg(why);
      return false;
    };
    if (error) error->clear();
    if (bytes.size() > FILE_LIMIT) return failed(tr("the file is too big."));
    QJsonParseError parse;
    const QJsonDocument document = QJsonDocument::fromJson(bytes, &parse);
    if (parse.error != QJsonParseError::NoError || !document.isObject()) return failed(tr("the file is damaged."));
    const QJsonObject kept = document.object();
    if (kept.value("version").toInt() != 1) return failed(tr("it was kept by another version of PinglyMotion."));
    if (!kept.value("bodies").isArray()) return failed(tr("the file is damaged."));
    const QJsonArray bodies = kept.value("bodies").toArray();
    if (bodies.size() > MAX_BODIES) return failed(tr("the file is damaged."));
    List list;
    for (const QJsonValue& value : bodies)
    {
      if (!value.isObject()) return failed(tr("the file is damaged."));
      const QJsonObject b = value.toObject();
      Body body;
      body.name = cleanName(b.value("name").toString());
      if (body.name.isEmpty() || list.indexOf(body.name) >= 0) return failed(tr("the file is damaged."));
      const QString source = b.value("source").toString();
      if (source != QLatin1String("aurora") && source != QLatin1String("file")) return failed(tr("the file is damaged."));
      body.source = source == QLatin1String("aurora") ? BodyShape::Source::Aurora : BodyShape::Source::File;
      if (body.source == BodyShape::Source::File)
      {
        body.fileName = QFileInfo(b.value("file").toString()).fileName();
        if (body.fileName.isEmpty()) body.fileName = QStringLiteral("body_shape.xml");
      }
      body.leftOut = std::clamp(b.value("left_out").toInt(), 0, 1000);
      body.xml = b.value("xml").toString().toUtf8();
      if (body.xml.isEmpty() || body.xml.size() > AvatarProfile::MAX_SHAPE_BYTES) return failed(tr("the file is damaged."));
      const QJsonValue hover = b.value("hover");
      if (!hover.isUndefined() && !hover.isArray()) return failed(tr("the file is damaged."));
      const QJsonArray rows = hover.toArray();
      if (rows.size() > MAX_HOVER_ROWS) return failed(tr("the file is damaged."));
      for (const QJsonValue& r : rows)
      {
        if (!r.isObject()) return failed(tr("the file is damaged."));
        const QJsonObject o = r.toObject();
        HoverRow row;
        row.pose = cleanPose(o.value("pose").toString());
        if (!o.value("cm").isDouble()) return failed(tr("the file is damaged."));
        row.cm = cleanHover(o.value("cm").toDouble());
        row.ground = o.value("ground").toBool();
        body.hover << row;
      }
      list.bodies << body;
    }
    const QString active = kept.value("active").toString();
    list.active = list.indexOf(active) >= 0 ? list.bodies[list.indexOf(active)].name : QString();
    out = list;
    return true;
  }

  bool load(List& out, QString* error)
  {
    if (error) error->clear();
    QFile file(path());
    if (!file.exists()) return false;
    if (file.size() > FILE_LIMIT)
    {
      if (error) *error = tr("The body list kept from last time could not be used: %1").arg(tr("the file is too big."));
      return false;
    }
    if (!file.open(QIODevice::ReadOnly))
    {
      if (error) *error = tr("The body list kept from last time could not be used: %1").arg(file.errorString());
      return false;
    }
    return loadFrom(file.read(FILE_LIMIT + 1), out, error);
  }

  QString save(const List& list)
  {
    const QString where = path();
    if (list.bodies.isEmpty())
    {
      QFile::remove(where);
      return QString();
    }
    const QByteArray bytes = toJson(list);
    if (bytes.size() > FILE_LIMIT) return tr("The body list is too big to be kept for the next start.");
    QDir().mkpath(QFileInfo(where).absolutePath());
    QSaveFile file(where);
    if (!file.open(QIODevice::WriteOnly)) return tr("The body list could not be kept for the next start: %1").arg(file.errorString());
    file.write(bytes);
    if (!file.commit()) return tr("The body list could not be kept for the next start: %1").arg(file.errorString());
    return QString();
  }
}
