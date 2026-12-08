/*
 * PinglyMotion - fuzz target for the body shape on the figure (WP-26, audit 5 Dec finding 4)
 *
 * The body shape comes from a shape XML file the user opens (View > Body >
 * Body shape from file), from Aurora over the live link, and from
 * body_shape.json, the file that keeps the shape for the next start. All three
 * go through here:
 *
 *   - the input as a shape XML file and as Aurora's shape (BodyShape::read):
 *     an accepted shape names only bones of the default skeleton, every scale
 *     stays between MIN_SCALE and MAX_SCALE, every shift is finite and at most
 *     MAX_SHIFT_INCHES long, the heights are finite numbers and every number
 *     in the summary the measuring commands show is finite;
 *   - the input as body_shape.json (BodyShape::recallFrom, what recall() does
 *     at start): a refused file always says why, an accepted one keeps the same
 *     rules;
 *   - the input as the "xml" of a body_shape.json that is otherwise right: it
 *     must give the same answer as reading the XML directly;
 *   - the input as bodies.json, the named body list (BodyList::loadFrom): a
 *     refused file always says why; an accepted list keeps its limits (at most
 *     MAX_BODIES bodies with clean, unique names, a shape in each, at most
 *     MAX_HOVER_ROWS hover rows with finite values in range) and gives the
 *     same list again after being written and read back.
 *
 * fuzz_control reads shape XML too, but only up to 2 KB and slowly (about 30
 * inputs a second); a real shape file is 20 to 400 KB. Nothing may crash.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <cmath>
#include <cstdlib>

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "avatarprofile.h"
#include "bodylist.h"
#include "bodyshape.h"

namespace
{

void check(bool ok)
{
  if (!ok) abort();
}

void quiet(QtMsgType type, const QMessageLogContext&, const QString& message)
{
  if (type == QtFatalMsg)
  {
    fprintf(stderr, "%s\n", qPrintable(message));
    abort();
  }
}

bool allFinite(const QJsonValue& value)
{
  if (value.isDouble()) return std::isfinite(value.toDouble());
  if (value.isArray())
  {
    for (const QJsonValue& v : value.toArray()) if (!allFinite(v)) return false;
  }
  else if (value.isObject())
  {
    const QJsonObject object = value.toObject();
    for (auto it = object.begin(); it != object.end(); ++it) if (!allFinite(it.value())) return false;
  }
  return true;
}

bool finite(const QVector3D& v)
{
  return std::isfinite(v.x()) && std::isfinite(v.y()) && std::isfinite(v.z());
}

// the rules every accepted shape keeps
void checkShape(const BodyShape::Shape& shape, BodyShape::Source source)
{
  const AvatarProfile::Profile& defaults = AvatarProfile::defaultProfile();
  check(shape.source == source);
  check(source == BodyShape::Source::Aurora ? shape.fileName.isEmpty() : !shape.fileName.isEmpty());
  check(!shape.fileName.contains(QLatin1Char('/')));
  check(shape.joints.size() <= defaults.bones.size());
  for (auto it = shape.joints.constBegin(); it != shape.joints.constEnd(); ++it)
  {
    check(defaults.bone(it.key()) >= 0);
    const QVector3D& scale = it.value().scale;
    const QVector3D& shift = it.value().shift;
    check(finite(scale) && finite(shift));
    for (int i = 0; i < 3; ++i) check(scale[i] >= BodyShape::MIN_SCALE && scale[i] <= BodyShape::MAX_SCALE);
    check(shift.length() <= BodyShape::MAX_SHIFT_INCHES * 1.001f);
  }
  check(std::isfinite(shape.heightCm) && std::isfinite(shape.defaultHeightCm));
  check(shape.leftOut >= 0 && shape.leftOut <= 1000);
  check(shape.profile != nullptr);
  check(shape.profile->bones.size() == defaults.bones.size());
  check(!shape.profile->source.isEmpty());
  check(allFinite(AvatarProfile::summary(*shape.profile)));
  check(!BodyShape::message(shape).isEmpty());
  check(!BodyShape::recalledMessage(shape).isEmpty());
}

} // namespace

extern "C" int LLVMFuzzerInitialize(int* argc, char*** argv)
{
  qInstallMessageHandler(quiet);
  static QCoreApplication app(*argc, *argv);
  QString error;
  AvatarProfile::defaultProfile(&error);
  check(error.isEmpty());
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const unsigned char* data, size_t size)
{
  const QByteArray bytes(reinterpret_cast<const char*>(data), static_cast<int>(size));

  // a shape XML file, as View > Body > Body shape from file reads it
  BodyShape::Shape fromFile;
  const QString fileError = BodyShape::read(bytes, BodyShape::Source::File, QStringLiteral("/a/b/shape.xml"), fromFile);
  if (fileError.isEmpty()) checkShape(fromFile, BodyShape::Source::File);
  // the same bytes as Aurora's shape over the live link gives the same answer
  if (!bytes.isEmpty() && (data[0] & 1))
  {
    BodyShape::Shape fromAurora;
    const QString auroraError = BodyShape::read(bytes, BodyShape::Source::Aurora, QString(), fromAurora);
    check(auroraError.isEmpty() == fileError.isEmpty());
    if (auroraError.isEmpty())
    {
      checkShape(fromAurora, BodyShape::Source::Aurora);
      check(fromAurora.joints.size() == fromFile.joints.size());
    }
  }

  // the bytes as body_shape.json, the shape kept for the next start
  BodyShape::Shape recalled;
  QString recallError;
  if (BodyShape::recallFrom(bytes, recalled, &recallError))
  {
    check(recallError.isEmpty());
    checkShape(recalled, recalled.source);
  }
  else
  {
    check(!recallError.isEmpty());
  }

  // the bytes as the XML of a body_shape.json that is otherwise right: the same answer as reading the XML
  // (the JSON holds text, so only bytes that are valid UTF-8 survive the trip unchanged)
  const QString text = QString::fromUtf8(bytes);
  if (!bytes.isEmpty() && text.toUtf8() == bytes)
  {
    const QJsonObject kept{{"version", 1}, {"source", "file"}, {"file", "C:/x/kept.xml"}, {"left_out", int(size % 7) - 2}, {"xml", text}};
    BodyShape::Shape wrapped;
    QString wrappedError;
    const bool ok = BodyShape::recallFrom(QJsonDocument(kept).toJson(QJsonDocument::Compact), wrapped, &wrappedError);
    check(ok == fileError.isEmpty());
    if (ok)
    {
      checkShape(wrapped, BodyShape::Source::File);
      check(wrapped.joints.size() == fromFile.joints.size());
      check(wrapped.fileName == QLatin1String("kept.xml"));
    }
  }

  // the bytes as bodies.json, the named body list kept for the next start
  BodyList::List list;
  QString listError;
  if (BodyList::loadFrom(bytes, list, &listError))
  {
    check(listError.isEmpty());
    check(list.bodies.size() <= BodyList::MAX_BODIES);
    for (int i = 0; i < list.bodies.size(); ++i)
    {
      const BodyList::Body& body = list.bodies[i];
      check(!body.name.isEmpty() && body.name == BodyList::cleanName(body.name));
      check(list.indexOf(body.name) == i);
      check(!body.xml.isEmpty() && body.xml.size() <= AvatarProfile::MAX_SHAPE_BYTES);
      check(!body.fileName.contains(QLatin1Char('/')));
      check(body.leftOut >= 0 && body.leftOut <= 1000);
      check(body.hover.size() <= BodyList::MAX_HOVER_ROWS);
      for (const BodyList::HoverRow& row : body.hover)
      {
        check(std::isfinite(row.cm) && row.cm >= BodyList::MIN_HOVER_CM && row.cm <= BodyList::MAX_HOVER_CM);
        check(!row.pose.contains(QLatin1Char('|')) && row.pose.size() <= BodyList::MAX_POSE_NAME);
      }
      check(!BodyList::notecard(body).isEmpty());
    }
    check(list.active.isEmpty() || list.activeIndex() >= 0);
    // written and read back, the list is the same
    const QByteArray written = BodyList::toJson(list);
    BodyList::List again;
    check(BodyList::loadFrom(written, again));
    check(BodyList::toJson(again) == written);
  }
  else
  {
    check(!listError.isEmpty());
  }
  return 0;
}
