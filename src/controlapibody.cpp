/*
 * PinglyMotion control interface - the body measuring commands (WP-02, part B):
 * avatar_profile (B1), measure_clearance (B2), check_balance (B3) and
 * suggest_hover (B4). The measuring itself is in src/avatarprofile.* and
 * src/bodymeasure.*; this file reads the files and the requests.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>

#include "animation.h"
#include "bodymeasure.h"
#include "bvh.h"
#include "controlapi.h"

ControlApi::ProfileResult ControlApi::profile()
{
  if (m_profile) return {m_profile.get(), QString()};
  // WP-26 part 2: the body shape the window shows (View > Body)
  m_windowProfile = m_host ? m_host->bodyShapeProfile() : nullptr;
  if (m_windowProfile) return {m_windowProfile.get(), QString()};
  QString error;
  const AvatarProfile::Profile& p = AvatarProfile::defaultProfile(&error);
  if (!error.isEmpty()) return {nullptr, error};
  return {&p, QString()};
}

QString ControlApi::profileFrom()
{
  if (m_profile) return QStringLiteral("avatar_profile");
  if (m_host && m_host->bodyShapeProfile()) return QStringLiteral("window");
  return QStringLiteral("default");
}

QString ControlApi::loadShape(const QString& key, const QString& path, AvatarProfile::Profile& out)
{
  if (QFileInfo(path).suffix().toLower() != QLatin1String("xml"))
    return QString("\"%1\" must be a shape .xml file in the PinglyMotion folder (Appearance to XML in the viewer).").arg(key);
  QString error;
  const PathResult inFolder = resolveInWorkFolder(path, true);
  if (!inFolder.ok()) return inFolder.error;
  const QString file = inFolder.path;
  QFile in(file);
  if (in.size() > AvatarProfile::MAX_SHAPE_BYTES) return QFileInfo(file).fileName() + ": the file is too big to be a shape XML.";
  if (!in.open(QIODevice::ReadOnly)) return "Could not read " + QFileInfo(file).fileName() + ".";
  const QByteArray data = in.read(AvatarProfile::MAX_SHAPE_BYTES + 1);
  out = AvatarProfile::defaultProfile(&error);
  if (!error.isEmpty()) return error;
  return AvatarProfile::applyShape(data, QFileInfo(file).fileName(), out);
}

QJsonObject ControlApi::avatarProfile(const QJsonObject& request)
{
  if (request.contains("reset") && !request.value("reset").isBool()) return fail("\"reset\" must be true or false.");
  if (request.contains("shape") && (!request.value("shape").isString() || request.value("shape").toString().isEmpty()))
    return fail("\"shape\" must be the file name of a shape XML in the PinglyMotion folder.");
  if (request.value("reset").toBool() && request.contains("shape")) return fail("Give \"shape\" or \"reset\", not both.");

  if (request.value("reset").toBool()) m_profile.reset();
  if (request.contains("shape"))
  {
    auto loaded = std::make_shared<AvatarProfile::Profile>();
    const QString error = loadShape("shape", request.value("shape").toString(), *loaded);
    if (!error.isEmpty()) return fail(error);
    m_profile = loaded;
  }
  const ProfileResult shape = profile();
  if (!shape.ok()) return fail(shape.error);
  const AvatarProfile::Profile* p = shape.profile;
  QJsonObject answer = AvatarProfile::summary(*p);
  answer["body_from"] = profileFrom();
  answer["ok"] = true;
  return answer;
}

QJsonObject ControlApi::measureClearance(const QJsonObject& request)
{
  const ProfileResult shape = profile();
  if (!shape.ok()) return fail(shape.error);
  const AvatarProfile::Profile* p = shape.profile;
  QJsonObject answer = BodyMeasure::clearance(*p, m_host->animation(), request);
  if (answer.value("ok").toBool()) answer["body_from"] = profileFrom();
  return answer;
}

QJsonObject ControlApi::checkBalance(const QJsonObject& request)
{
  const ProfileResult shape = profile();
  if (!shape.ok()) return fail(shape.error);
  const AvatarProfile::Profile* p = shape.profile;
  QJsonObject answer = BodyMeasure::balance(*p, m_host->animation(), request);
  if (answer.value("ok").toBool()) answer["body_from"] = profileFrom();
  return answer;
}

namespace
{
  QString readState(const QJsonObject& object, const QString& fallback, QString& state)
  {
    state = object.contains("state") ? object.value("state").toString() : fallback;
    if (state != QLatin1String("stand") && state != QLatin1String("ground")) return "\"state\" must be stand or ground.";
    return QString();
  }
}

QJsonObject ControlApi::suggestHover(const QJsonObject& request)
{
  const int MAX_ITEMS = 50;
  double standHover = 0;
  if (request.contains("stand_hover"))
  {
    if (!request.value("stand_hover").isDouble() || qAbs(request.value("stand_hover").toDouble()) > 200)
      return fail("\"stand_hover\" must be the owner's hover for standing in cm, from -200 to 200.");
    standHover = request.value("stand_hover").toDouble();
  }
  QString defaultState;
  QString error = readState(request, "stand", defaultState);
  if (!error.isEmpty()) return fail(error);
  QStringList defaultGroups;
  QString defaultType;
  error = BodyMeasure::parseContact(request, "kneel", defaultGroups, defaultType);
  if (!error.isEmpty()) return fail(error);
  if (request.contains("files") && request.contains("shapes")) return fail("Give \"files\" (animations) or \"shapes\" (shape XML files), not both.");
  QString savePath;
  if (request.contains("save"))
  {
    if (!request.value("save").isString() || QFileInfo(request.value("save").toString()).suffix().toLower() != QLatin1String("txt"))
      return fail("\"save\" must be a file name ending in .txt in the PinglyMotion folder.");
    const PathResult inFolder = resolveInWorkFolder(request.value("save").toString(), false);
    if (!inFolder.ok()) return fail(inFolder.error);
    savePath = inFolder.path;
    if (QFileInfo::exists(savePath)) return fail("Will not replace " + QFileInfo(savePath).fileName() + ": give a new file name.");
  }

  // one item of "files" or "shapes": a file name, or an object with its own name, type, contact and state
  struct Item { QString file, name, type, state; QStringList groups; };
  auto readItem = [&](const QJsonValue& value, const char* key, Item& item) -> QString {
    QJsonObject object;
    if (value.isString()) object["file"] = value.toString();
    else if (value.isObject()) object = value.toObject();
    else return QString("Each entry of \"%1\" must be a file name or {file, name, type, contact, state}.").arg(key);
    item.file = object.value("file").toString();
    if (item.file.isEmpty()) return QString("An entry of \"%1\" has no \"file\".").arg(key);
    item.name = object.contains("name") ? object.value("name").toString() : QFileInfo(item.file).completeBaseName();
    if (object.contains("type") || object.contains("contact"))
    {
      const QString e = BodyMeasure::parseContact(object, "kneel", item.groups, item.type);
      if (!e.isEmpty()) return item.file + ": " + e;
    }
    else { item.groups = defaultGroups; item.type = defaultType; }
    return readState(object, defaultState, item.state);
  };

  QJsonArray rows;
  QList<BodyMeasure::HoverRow> table;
  auto addRow = [&](const Item& item, QJsonObject row) {
    row.remove("ok");
    row["name"] = BodyMeasure::cleanName(item.name);
    row["type"] = item.type;
    row["state"] = item.state;
    if (!item.file.isEmpty()) row["file"] = QFileInfo(item.file).fileName();
    rows.append(row);
    table << BodyMeasure::HoverRow{item.name, row["hover_cm"].toDouble(), item.state};
  };

  if (request.contains("shapes"))
  {
    const QJsonValue shapes = request.value("shapes");
    if (!shapes.isArray() || shapes.toArray().isEmpty() || shapes.toArray().size() > MAX_ITEMS)
      return fail(QString("\"shapes\" must be a list of 1 to %1 shape XML files saved while a pose played.").arg(MAX_ITEMS));
    if (!request.value("stand_shape").isString() || request.value("stand_shape").toString().isEmpty())
      return fail("With \"shapes\", give \"stand_shape\": a shape XML saved while standing, for the floor.");
    AvatarProfile::Profile stand;
    error = loadShape("stand_shape", request.value("stand_shape").toString(), stand);
    if (!error.isEmpty()) return fail(error);
    for (const QJsonValue& value : shapes.toArray())
    {
      Item item;
      error = readItem(value, "shapes", item);
      if (!error.isEmpty()) return fail(error);
      AvatarProfile::Profile pose;
      error = loadShape("shapes", item.file, pose);
      if (!error.isEmpty()) return fail(error);
      const QJsonObject row = BodyMeasure::hoverOfShapes(stand, pose, item.groups, standHover);
      if (!row.value("ok").toBool()) return row;
      addRow(item, row);
    }
  }
  else
  {
    const ProfileResult shape = profile();
    if (!shape.ok()) return fail(shape.error);
    const AvatarProfile::Profile* p = shape.profile;
    auto measure = [&](Animation* animation, const Item& item) -> QString {
      int from = 0, to = 0;
      const QString e = BodyMeasure::parseRange(request, animation->getNumberOfFrames(), from, to);
      if (!e.isEmpty()) return (item.file.isEmpty() ? QString() : QFileInfo(item.file).fileName() + ": ") + e;
      const QJsonObject row = BodyMeasure::hoverOfAnimation(*p, animation, from, to, item.groups, standHover);
      if (!row.value("ok").toBool()) return row.value("error").toString();
      QJsonObject withFrames = row;
      withFrames["from"] = from + 1;
      withFrames["to"] = to + 1;
      addRow(item, withFrames);
      return QString();
    };
    if (request.contains("files"))
    {
      const QJsonValue files = request.value("files");
      if (!files.isArray() || files.toArray().isEmpty() || files.toArray().size() > MAX_ITEMS)
        return fail(QString("\"files\" must be a list of 1 to %1 animation files in the PinglyMotion folder.").arg(MAX_ITEMS));
      for (const QJsonValue& value : files.toArray())
      {
        Item item;
        error = readItem(value, "files", item);
        if (!error.isEmpty()) return fail(error);
        std::unique_ptr<BVH> bvh;
        std::unique_ptr<Animation> animation;
        error = loadVersion("files", item.file, bvh, animation);
        if (!error.isEmpty()) return fail(error);
        error = measure(animation.get(), item);
        if (!error.isEmpty()) return fail(error);
      }
    }
    else
    {
      Animation* animation = m_host->animation();
      if (!animation) return fail("No animation is open. Open one, or give \"files\" or \"shapes\".");
      Item item;
      item.name = request.contains("name") ? request.value("name").toString()
                  : (m_host->fileName().isEmpty() ? QStringLiteral("animation") : QFileInfo(m_host->fileName()).completeBaseName());
      item.groups = defaultGroups;
      item.type = defaultType;
      item.state = defaultState;
      error = measure(animation, item);
      if (!error.isEmpty()) return fail(error);
    }
  }

  QJsonObject answer;
  answer["ok"] = true;
  answer["rows"] = rows;
  answer["stand_hover_cm"] = standHover;
  // shapes: the shape files themselves are the body
  answer["body_from"] = request.contains("shapes") ? QStringLiteral("shapes") : profileFrom();
  answer["notecard"] = BodyMeasure::notecard(table);
  answer["note"] = "A starting value per animation. The owner fine-tunes it with the AO's hover slider (\"too high\" or \"too low\" "
                   "changes the hover, not the animation), and the AO saves it per outfit. It holds for the outfit and shoes of the "
                   "profile; another outfit or shoes need their own values. Hover is applied by another code path in ground sit, so "
                   "ground values can differ from stand values for the same pose.";
  if (!savePath.isEmpty())
  {
    QFile out(savePath);
    if (!out.open(QIODevice::NewOnly | QIODevice::WriteOnly)) return fail("Could not write " + QFileInfo(savePath).fileName() + ".");
    out.write(answer["notecard"].toString().toUtf8());
    answer["saved"] = QFileInfo(savePath).fileName();
  }
  return answer;
}
