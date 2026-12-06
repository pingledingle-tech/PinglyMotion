/*
 * PinglyMotion control interface - the commands: screenshots, figures, descriptions, comparing, motion scripts, export, dance preview and camera
 *
 * Part of the class ControlApi (controlapi.h); controlapi.cpp has the command table, the frame, pose, key and file commands.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QBuffer>
#include <QCryptographicHash>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSaveFile>
#include <QThread>
#include <QStandardPaths>
#include <QtMath>

#include <algorithm>
#include <cmath>

#include "animation.h"
#include "animcompare.h"
#include "animcheck.h"
#include "animexport.h"
#include "animexportdialog.h"
#include "animlayer.h"
#include "animimport.h"
#include "bvh.h"
#include "bodydescribe.h"
#include "bvhnode.h"
#include "camera.h"
#include "flooropen.h"
#include "footlockopen.h"
#include "handmotion.h"
#include "jointpositions.h"
#include "librarycard.h"
#include "mathutil.h"
#include "motiondescribe.h"
#include "motionscript.h"
#include "motionsearch.h"
#include "posedescribe.h"
#include "scriptlab/rlvbehaviours.h"
#include "screenshotsheet.h"
#include "skeletonwalk.h"
#include "usersettings.h"

#include "controlapi.h"
#include "applog.h"
#include "scriptlab/lsl/control.h"
#include "scriptlab/lsl/crawl.h"
#include "scriptlab/lsl/expect.h"
#include "scriptlab/lsl/lexer.h"
#include "scriptlab/lsl/rlvworld.h"
#include "scriptlab/labfolder.h"
#include "scriptlab/labimprove.h"
#include "scriptlab/labweight.h"
#include "controlapilimits.h"

QJsonObject ControlApi::screenshot(const QJsonObject& request)
{
  const bool sheet = request.contains("views") || request.contains("frames") || request.contains("labels") ||
                     request.contains("trail") || request.contains("markers");
  if (sheet) return screenshotSheet(request);

  int width = request.contains("width") ? request.value("width").toInt(0) : 800;
  if (width < 100 || width > MAX_SCREENSHOT_WIDTH) return fail(QString("\"width\" must be from 100 to %1.").arg(MAX_SCREENSHOT_WIDTH));

  QImage image = m_host->screenshot(width, width * 3 / 4);
  if (image.isNull()) return fail("The 3D view could not be captured.");
  return pngAnswer(image);
}

QJsonObject ControlApi::pngAnswer(const QImage& image)
{
  QByteArray png;
  QBuffer buffer(&png);
  buffer.open(QIODevice::WriteOnly);
  image.save(&buffer, "PNG");

  QJsonObject answer = ok();
  answer["mime_type"] = "image/png";
  answer["width"] = image.width();
  answer["height"] = image.height();
  answer["png_base64"] = QString::fromLatin1(png.toBase64());
  return answer;
}

// screenshot with views, frames, labels, trail or markers (src/screenshotsheet.h)
QJsonObject ControlApi::screenshotSheet(const QJsonObject& request)
{
  // captions and labels are text drawn with QPainter, which needs a GUI application
  if (!qobject_cast<QGuiApplication*>(QCoreApplication::instance()))
    return fail("Pictures with views, frames, labels, trail or markers need the program's window.");
  static const struct { const char* name; float angle; } VIEWS[] =
  {
    {"front", 0.0f}, {"right", 90.0f}, {"back", 180.0f}, {"left", 270.0f}, {"three_quarter", 45.0f},
  };
  const int MAX_VIEWS = 6, MAX_FRAMES_IN_STRIP = 12, MAX_SHEET_SIDE = 4000, TRAIL_SAMPLES = 30;

  for (const char* key : {"labels", "trail", "markers"})
    if (request.contains(key) && !request.value(key).isBool()) return fail(QString("\"%1\" must be true or false.").arg(key));
  const bool labels = request.value("labels").toBool(false);
  const bool trail = request.value("trail").toBool(false);
  const bool markers = request.value("markers").toBool(true);

  QStringList views;
  QList<float> angles;
  if (request.contains("views"))
  {
    const QJsonValue value = request.value("views");
    const QJsonArray list = value.toArray();
    if (!value.isArray() || list.isEmpty() || list.size() > MAX_VIEWS)
      return fail(QString("\"views\" must be a list of 1 to %1 of: front, back, left, right, three_quarter.").arg(MAX_VIEWS));
    for (const QJsonValue& entry : list)
    {
      const QString view = entry.toString().toLower();
      bool found = false;
      for (const auto& known : VIEWS)
        if (view == QLatin1String(known.name)) { views << view; angles << known.angle; found = true; }
      if (!found) return fail("Unknown view in \"views\". Use front, back, left, right or three_quarter.");
    }
  }

  Animation* animation = m_host->animation();
  const int frameCount = animation->getNumberOfFrames();
  QList<int> frames;   // 1-based
  if (request.contains("frames"))
  {
    const QJsonValue value = request.value("frames");
    const QJsonArray list = value.toArray();
    if (!value.isArray() || list.isEmpty() || list.size() > MAX_FRAMES_IN_STRIP)
      return fail(QString("\"frames\" must be a list of 1 to %1 frame numbers.").arg(MAX_FRAMES_IN_STRIP));
    for (const QJsonValue& entry : list)
    {
      const int frame = entry.toInt(0);
      if (!entry.isDouble() || entry.toDouble() != frame || frame < 1 || frame > frameCount)
        return fail(QString("Every frame in \"frames\" must be a whole number from 1 to %1.").arg(frameCount));
      frames << frame;
    }
  }

  const bool grid = !views.isEmpty() || !frames.isEmpty();
  int width = request.contains("width") ? request.value("width").toInt(0) : (grid ? 400 : 800);
  if (width < 100 || width > MAX_SCREENSHOT_WIDTH) return fail(QString("\"width\" must be from 100 to %1.").arg(MAX_SCREENSHOT_WIDTH));
  const int height = width * 3 / 4;

  // the layout: views alone in a near-square grid, frames alone in rows of 4,
  // both together one row per frame and one column per view
  int columns = 1, cells = 1;
  if (!views.isEmpty() && !frames.isEmpty()) { columns = views.size(); cells = views.size() * frames.size(); }
  else if (!views.isEmpty()) { columns = int(std::ceil(std::sqrt(double(views.size())))); cells = views.size(); }
  else if (!frames.isEmpty()) { columns = qMin(int(frames.size()), 4); cells = frames.size(); }
  const int rows = (cells + columns - 1) / columns;
  if (columns * width > MAX_SHEET_SIDE || rows * height > MAX_SHEET_SIDE)
    return fail(QString("The picture would be %1 by %2 pixels; the most is %3 on each side. Give a smaller \"width\".")
                  .arg(columns * width).arg(rows * height).arg(MAX_SHEET_SIDE));

  const int startFrame = animation->getFrame();
  const QVector3D camera = m_host->camera();
  const double frameTime = animation->frameTime();

  // the frames the trail is sampled at: frame 2 (Second Life does not play frame 1) to the last
  QList<int> trailFrames;
  if (trail)
  {
    const int first = frameCount > 1 ? 1 : 0, last = frameCount - 1;
    const int count = qMin(TRAIL_SAMPLES, last - first + 1);
    for (int i = 0; i < count; i++)
    {
      const int frame = count == 1 ? first : first + int(std::lround(double(i) * (last - first) / (count - 1)));
      if (trailFrames.isEmpty() || trailFrames.last() != frame) trailFrames << frame;
    }
  }

  QVector<QImage> images;
  QJsonArray cellList;
  bool marksMissing = false;
  for (int i = 0; i < cells; i++)
  {
    const int row = i / columns, column = i % columns;
    QString view;
    float angle = 0.0f;
    int frame = startFrame + 1;
    if (!views.isEmpty() && !frames.isEmpty()) { view = views.at(column); angle = angles.at(column); frame = frames.at(row); }
    else if (!views.isEmpty()) { view = views.at(i); angle = angles.at(i); }
    else if (!frames.isEmpty()) frame = frames.at(i);

    ScreenshotSheet::Request shot;
    shot.overrideCamera = !view.isEmpty();
    shot.height = camera.x();
    shot.angle = angle;
    shot.distance = camera.z();
    shot.hideMarkers = !markers;
    shot.wantMarks = labels;

    // the trail first: small pictures of the same view at the sampled frames, only for the joint positions
    QVector<QVector<ScreenshotSheet::Mark>> dots;
    const int trailWidth = 160;
    for (int sample : trailFrames)
    {
      goToFrame(sample);
      ScreenshotSheet::Request dot = shot;
      dot.hideMarkers = true;
      dot.wantMarks = true;
      ScreenshotSheet::Scope scope(&dot);
      m_host->screenshot(trailWidth, trailWidth * 3 / 4);
      dots << dot.marks;
    }

    if (animation->getFrame() != frame - 1) goToFrame(frame - 1);
    QImage image;
    {
      ScreenshotSheet::Scope scope(&shot);
      image = m_host->screenshot(width, height);
    }
    if (image.isNull()) { if (animation->getFrame() != startFrame) goToFrame(startFrame); return fail("The 3D view could not be captured."); }
    image = image.convertToFormat(QImage::Format_RGB32);
    if (image.size() != QSize(width, height)) image = image.scaled(width, height);

    if (trail) ScreenshotSheet::drawTrail(image, dots, double(width) / trailWidth);
    if (labels)
    {
      if (shot.marks.isEmpty()) marksMissing = true;
      ScreenshotSheet::drawLabels(image, shot.marks);
    }

    QStringList caption;
    QJsonObject cell{{"cell", i + 1}, {"row", row + 1}, {"column", column + 1}};
    if (!view.isEmpty()) { caption << view; cell["view"] = view; }
    if (!frames.isEmpty())
    {
      const double seconds = std::round((frame - 1) * frameTime * 100.0) / 100.0;
      caption << QString("frame %1, %2 s").arg(frame).arg(seconds, 0, 'f', 2);
      cell["frame"] = frame;
      cell["seconds"] = seconds;
    }
    ScreenshotSheet::drawCaption(image, caption.join(", "));
    if ((labels || trail) && i == 0) ScreenshotSheet::drawLegend(image);
    images << image;
    cellList << cell;
  }
  if (animation->getFrame() != startFrame) goToFrame(startFrame);

  QJsonObject answer = pngAnswer(grid ? ScreenshotSheet::grid(images, columns) : images.first());
  answer["columns"] = columns;
  answer["rows"] = rows;
  answer["cell_width"] = width;
  answer["cell_height"] = height;
  answer["cells"] = cellList;
  if (labels || trail) answer["legend"] = ScreenshotSheet::legend();
  if (marksMissing) answer["note"] = "The joint positions could not be found in this picture, so the labels are missing.";
  return answer;
}

QJsonObject ControlApi::setFigure(const QJsonObject& request)
{
  const QString figure = request.value("figure").toString().toLower();
  if (figure != "female" && figure != "male") return fail("\"figure\" must be \"female\" or \"male\".");

  m_host->setMale(figure == "male");
  m_host->refresh();
  QJsonObject answer = ok();
  answer["figure"] = m_host->male() ? "male" : "female";
  return answer;
}

QJsonObject ControlApi::describePose(const QJsonObject& request)
{
  if (const ControlResult frameSet = applyFrame(request); !frameSet.ok()) return fail(frameSet.error);
  return PoseDescribe::describe(m_host->animation(), m_host->animation()->getFrame());
}

QJsonObject ControlApi::describeMotion(const QJsonObject& request)
{
  Animation* animation = m_host->animation();
  const int frames = animation->getNumberOfFrames();
  if (frames < 2) return fail("The animation has only one frame, so nothing moves. Add frames with set_frame_count first.");

  // frame 1 is the reference that Second Life does not play: start at frame 2 unless asked
  int from = frames > 2 ? 2 : 1;
  int to = frames;
  for (const char* key : {"from", "to"})
  {
    if (!request.contains(key)) continue;
    const QJsonValue value = request.value(key);
    const int frame = value.toInt(0);
    if (!value.isDouble() || value.toDouble() != frame || frame < 1 || frame > frames)
      return fail(QString("\"%1\" must be a whole number from 1 to %2.").arg(key).arg(frames));
    (QString(key) == "from" ? from : to) = frame;
  }
  if (from >= to) return fail(QString("\"from\" (%1) must be before \"to\" (%2): a motion needs at least two frames.").arg(from).arg(to));
  return MotionDescribe::describe(animation, from - 1, to - 1);
}

QJsonObject ControlApi::describeBody(const QJsonObject&)
{
  return BodyDescribe::describe(m_host->animation(), m_host->male(), UserSettings::body());
}

QJsonObject ControlApi::jointPositions(const QJsonObject& request)
{
  Animation* animation = m_host->animation();
  const JointPositions::Parsed parsed = JointPositions::parse(animation, request);
  if (!parsed.ok()) return fail(parsed.error);
  return JointPositions::measure(animation, parsed.request);
}

namespace
{
  // a version for compare, from the whole bytes of its file (docs/DEV.md, "Web-ready code": the
  // reading is done by the caller), checked as the window checks a file before opening it
  struct Version
  {
    std::unique_ptr<BVH> bvh;
    std::unique_ptr<Animation> animation;
  };

  QString versionFromBytes(const QString& file, const QByteArray& data, Version& out)
  {
    const BVH::CheckResult check = BVH::checkFile(file, &data);
    if (!check.ok()) return QFileInfo(file).fileName() + ": " + check.error;
    out.bvh.reset(new BVH());
    out.animation.reset(new Animation(out.bvh.get(), file, &data));
    if (!out.animation->getMotion() || out.animation->getNumberOfFrames() < 1)
      return QFileInfo(file).fileName() + ": the file has no animation that can be compared.";
    return QString();
  }
}

QString ControlApi::loadVersion(const QString& key, const QString& path, std::unique_ptr<BVH>& bvh, std::unique_ptr<Animation>& animation)
{
  const QString suffix = QFileInfo(path).suffix().toLower();
  if (suffix != "dingle" && suffix != "bvh" && suffix != "avm")
    return QString("\"%1\" must be a .dingle, .bvh or .avm file in the PinglyMotion folder.").arg(key);
  QString error;
  const PathResult inFolder = resolveInWorkFolder(path, true);
  if (!inFolder.ok()) return inFolder.error;
  const QString file = inFolder.path;
  QFile in(file);
  if (in.size() > AnimFile::MAX_FILE_BYTES) return QFileInfo(file).fileName() + ": the file is too big to be an animation.";
  if (!in.open(QIODevice::ReadOnly)) return "Could not read " + QFileInfo(file).fileName() + ".";
  const QByteArray data = in.read(AnimFile::MAX_FILE_BYTES + 1);
  if (data.size() > AnimFile::MAX_FILE_BYTES) return QFileInfo(file).fileName() + ": the file is too big to be an animation.";
  Version version;
  error = versionFromBytes(file, data, version);
  if (!error.isEmpty()) return error;
  bvh = std::move(version.bvh);
  animation = std::move(version.animation);
  return QString();
}

QJsonObject ControlApi::compare(const QJsonObject& request)
{
  if (!request.value("base").isString() || request.value("base").toString().isEmpty())
    return fail("Missing \"base\": the file name of the version to compare against, for example walk-original.dingle.");
  if (request.contains("variant") && (!request.value("variant").isString() || request.value("variant").toString().isEmpty()))
    return fail("\"variant\" must be a file name in the PinglyMotion folder; leave it out to compare with the open animation.");

  std::unique_ptr<BVH> baseBvh, variantBvh;
  std::unique_ptr<Animation> baseAnimation, variantAnimation;
  QString error = loadVersion("base", request.value("base").toString(), baseBvh, baseAnimation);
  if (!error.isEmpty()) return fail(error);
  AnimCompare::Options options;
  options.baseName = QFileInfo(request.value("base").toString()).fileName();
  Animation* variant = m_host->animation();
  if (request.contains("variant"))
  {
    error = loadVersion("variant", request.value("variant").toString(), variantBvh, variantAnimation);
    if (!error.isEmpty()) return fail(error);
    variant = variantAnimation.get();
    options.variantName = QFileInfo(request.value("variant").toString()).fileName();
  }
  else
  {
    if (!variant) return fail("No animation is open. Open the changed version, or give it as \"variant\".");
    options.variantName = m_host->fileName().isEmpty() ? QStringLiteral("the open animation")
                                                       : "the open animation (" + QFileInfo(m_host->fileName()).fileName() + ")";
  }

  const int common = std::min(baseAnimation->getNumberOfFrames(), variant->getNumberOfFrames());
  error = JointPositions::parseRange(request, common, options.from, options.to);
  if (!error.isEmpty()) return fail(error + " Both versions have that many frames.");
  if (request.contains("joints"))
  {
    error = JointPositions::parseJoints(variant, request.value("joints"), options.joints);
    if (!error.isEmpty()) return fail(error);
  }
  if (request.contains("pairs"))
  {
    QList<QPair<BVHNode*, BVHNode*>> pairs;
    error = JointPositions::parsePairs(variant, request.value("pairs"), pairs);
    if (!error.isEmpty()) return fail(error);
    for (const auto& pair : pairs) options.pairs << qMakePair(pair.first->name(), pair.second->name());
  }
  return AnimCompare::compare(baseAnimation.get(), variant, options);
}

QJsonObject ControlApi::motionScript(const QJsonObject& request)
{
  QStringList only;
  if (request.contains("joints"))
  {
    const QJsonValue value = request.value("joints");
    if (!value.isArray() || value.toArray().isEmpty())
      return fail("\"joints\" must be a list of joint names, for example [\"rShldr\", \"rForeArm\"], or position for the hip position.");
    for (const QJsonValue& entry : value.toArray())
    {
      const QString name = entry.toString();
      if (!entry.isString()) return fail("\"joints\" must be a list of joint names.");
      if (name != QLatin1String(MotionScript::positionName))
      {
        const JointResult jointFound = findJoint(name);
        if (!jointFound.ok()) return fail(jointFound.error);
        BVHNode* node = jointFound.joint;
        if (node->type == BVH_POS) return fail("Use position for the hip position.");
      }
      only << name;
    }
  }
  const MotionScript::Written written = MotionScript::write(m_host->animation(), only);
  QJsonObject answer = ok();
  answer["script"] = written.text;
  answer["rows"] = written.rows;
  if (!written.custom.isEmpty())
  {
    answer["custom"] = QJsonArray::fromStringList(written.custom);
    answer["note"] = "Some keys use a custom curve from the curve editor (easing custom). load_motion_script refuses custom: change it to one of the six names first.";
  }
  return answer;
}

QJsonObject ControlApi::loadMotionScript(const QJsonObject& request)
{
  if (!request.value("script").isString()) return fail("\"script\" must be the motion script as text.");
  bool merge = false;
  if (request.contains("mode"))
  {
    const QString mode = request.value("mode").toString();
    if (!request.value("mode").isString() || (mode != QLatin1String("replace") && mode != QLatin1String("merge")))
      return fail("\"mode\" must be \"replace\" (a new animation, the default) or \"merge\" (on top of the open animation).");
    merge = mode == QLatin1String("merge");
  }
  const MotionScript::Result parsed = MotionScript::parse(request.value("script").toString());
  if (!parsed.ok()) return fail("The motion script was not loaded, nothing changed:\n" + parsed.error);

  if (merge)
  {
    Animation* animation = m_host->animation();
    if (!animation) return fail("There is no open animation to merge into. Use mode replace, or open a file first.");
    const MotionScript::Merged merged = MotionScript::merge(animation, *parsed.value, UserSettings::protectFirstFrame());
    if (!merged.ok()) return fail("The motion script was not merged, nothing changed:\n" + merged.error);
    m_host->refresh();

    QJsonObject answer = state(QJsonObject());
    answer["mode"] = "merge";
    answer["keys"] = merged.keys;
    answer["added"] = merged.added;
    answer["changed"] = merged.changed;
    answer["outside_limits"] = QJsonArray::fromStringList(merged.outsideLimits);
    if (!merged.outsideLimits.isEmpty())
      answer["note"] = "Some angles are past the joint's limits; they were kept. check_animation lists them.";
    return answer;
  }

  // the open animation has the same skeleton as the new one: check the joints before anything changes
  if (m_host->animation())
  {
    const QString problem = MotionScript::check(m_host->animation(), *parsed.value);
    if (!problem.isEmpty()) return fail("The motion script was not loaded, nothing changed:\n" + problem);
  }
  if (m_host->unsavedChanges()) return fail("There are unsaved changes. Save with save_file first, or ask the user to save or close them in PinglyMotion.");

  if (const ControlResult made = m_host->newAnimation(); !made.ok()) return fail(made.error);
  Animation* animation = m_host->animation();
  if (!animation) return fail("No animation could be made.");
  const MotionScript::Applied applied = MotionScript::apply(animation, *parsed.value);
  if (!applied.ok()) return fail("The motion script was not loaded:\n" + applied.error);
  goToFrame(animation->getNumberOfFrames() > 1 ? 1 : 0);
  m_host->refresh();

  QJsonObject answer = state(QJsonObject());
  answer["keys"] = applied.keys;
  answer["outside_limits"] = QJsonArray::fromStringList(applied.outsideLimits);
  if (!applied.outsideLimits.isEmpty())
    answer["note"] = "Some angles are past the joint's limits; they were kept. check_animation lists them.";
  return answer;
}

QJsonObject ControlApi::checkAnimation(const QJsonObject&)
{
  return AnimCheck::check(m_host->animation());
}

QJsonObject ControlApi::putOnFloor(const QJsonObject&)
{
  BVH bvh;
  const FloorOpen::Outcome outcome = FloorOpen::apply(bvh, m_host->animation());
  if (!outcome.ok()) return fail(outcome.error);
  if (outcome.changed()) m_host->refresh();
  QJsonObject answer = ok();
  answer["gap_inches"] = MathUtil::round1(outcome.gap);
  answer["moved_inches"] = MathUtil::round1(outcome.shift);
  answer["lowest_part"] = outcome.lowestPart;
  answer["lowest_frame"] = outcome.lowestFrame;
  if (!outcome.changed()) answer["note"] = "Already on the floor (within 1 inch). Nothing changed.";
  return answer;
}

QJsonObject ControlApi::keepFeetStill(const QJsonObject&)
{
  BVH bvh;
  const FootLockOpen::Outcome outcome = FootLockOpen::apply(bvh, m_host->animation(), FootLock::programLimits());
  if (!outcome.ok()) return fail(outcome.error);
  if (outcome.changed()) m_host->refresh();
  QJsonObject answer = ok();
  answer["held"] = outcome.contacts;
  answer["lifted"] = outcome.glides;
  answer["changed_joints"] = int(outcome.joints.size());
  if (outcome.contacts == 0) answer["note"] = "No foot stands still on the floor here, so nothing changed.";
  else if (!outcome.changed()) answer["note"] = "The feet already stand still. Nothing changed.";
  return answer;
}

QJsonObject ControlApi::exportAnim(const QJsonObject& request)
{
  const QString path = request.value("path").toString();
  if (path.isEmpty()) return fail("Missing \"path\". Give a file name ending in .anim.");
  if (QFileInfo(path).suffix().toLower() != "anim") return fail("The file name must end in .anim.");

  // the same settings as the export dialog, with its defaults
  AnimExportUi::Settings settings;
  if (request.contains("priority"))
  {
    const QJsonValue value = request.value("priority");
    const int priority = value.toInt(-1);
    if (!value.isDouble() || value.toDouble() != priority || priority < 0 || priority > AnimExport::MAX_PRIORITY)
      return fail(QString("\"priority\" must be a whole number from 0 to %1.").arg(AnimExport::MAX_PRIORITY));
    settings.priority = priority;
  }
  for (const char* key : {"ease_in", "ease_out"})
  {
    if (!request.contains(key)) continue;
    const QJsonValue value = request.value(key);
    if (!value.isDouble() || !qIsFinite(value.toDouble()) || value.toDouble() < 0.0 || value.toDouble() > AnimExport::MAX_DURATION)
      return fail(QString("\"%1\" must be a number of seconds from 0 to %2.").arg(key).arg(AnimExport::MAX_DURATION, 0, 'f', 0));
    (QString(key) == "ease_in" ? settings.slowStart : settings.slowFinish) = value.toDouble();
  }
  if (request.contains("loop"))
  {
    if (!request.value("loop").isBool()) return fail("\"loop\" must be true or false.");
    settings.loop = request.value("loop").toBool();
  }
  if (request.contains("finger_priority"))
  {
    const QJsonValue value = request.value("finger_priority");
    const int priority = value.toInt(-2);
    if (!value.isDouble() || value.toDouble() != priority || priority < 0 || priority > AnimExport::MAX_PRIORITY)
      return fail(QString("\"finger_priority\" must be a whole number from 0 to %1 (the priority of the 30 finger joints).").arg(AnimExport::MAX_PRIORITY));
    settings.fingerPriority = priority;
  }
  QHash<QString, int> jointPriority;
  if (request.contains("joint_priority"))
  {
    if (!request.value("joint_priority").isObject())
      return fail("\"joint_priority\" must be an object of joint names and priorities, for example {\"rHand\": 4, \"mHandIndex1Right\": 5}.");
    const QJsonObject list = request.value("joint_priority").toObject();
    for (auto it = list.begin(); it != list.end(); ++it)
    {
      QString error;
      const JointResult jointFound = findJoint(it.key());
      if (!jointFound.ok()) return fail("\"joint_priority\": " + jointFound.error);
      BVHNode* node = jointFound.joint;
      const int priority = it.value().toInt(-1);
      if (!it.value().isDouble() || it.value().toDouble() != priority || priority < 0 || priority > AnimExport::MAX_PRIORITY)
        return fail(QString("\"joint_priority\": the priority of %1 must be a whole number from 0 to %2.").arg(it.key()).arg(AnimExport::MAX_PRIORITY));
      jointPriority[AnimExport::slJointName(node->name())] = priority;
    }
  }
  const QStringList handPoses = AnimExportUi::handPoseNames();
  if (request.contains("hand_pose"))
  {
    const QString name = request.value("hand_pose").toString().trimmed();
    int found = -1;
    for (int i = 0; i < handPoses.size(); i++)
      if (handPoses.at(i).compare(name, Qt::CaseInsensitive) == 0) found = i;
    if (found < 0) return fail("\"hand_pose\" must be one of: " + handPoses.join(", ") + ".");
    settings.handPose = found;
  }
  // a layer for on top of a dance (WP-11): only the joints that move, priority 5 unless given
  if (request.contains("layer"))
  {
    if (!request.value("layer").isBool()) return fail("\"layer\" must be true or false.");
    settings.layer = request.value("layer").toBool();
    if (settings.layer && !request.contains("priority")) settings.priority = AnimLayer::layerPriority;
  }

  QString error;
  const PathResult inFolder = resolveInWorkFolder(path, false);
  if (!inFolder.ok()) return fail(inFolder.error);
  const QString file = inFolder.path;
  if (QFileInfo::exists(file)) return fail("A file with this name already exists: " + QFileInfo(file).fileName() + ". Choose another name.");

  // check_animation first: an error means Second Life refuses the file or loses part of it
  Animation* animation = m_host->animation();
  const QJsonObject check = AnimCheck::check(animation);
  if (!check.value("ok").toBool()) return check;
  QStringList errors, warnings;
  for (const QJsonValue& value : check.value("findings").toArray())
  {
    const QJsonObject finding = value.toObject();
    if (finding.value("severity").toString() == "error") errors << finding.value("message").toString();
    else if (finding.value("severity").toString() == "warning") warnings << finding.value("message").toString();
  }
  if (!errors.isEmpty())
  {
    QJsonObject answer = fail("Not exported: check_animation found " + QString(errors.size() == 1 ? "an error" : "errors") +
                              " that Second Life would refuse. " + errors.join(" "));
    answer["check"] = check;
    return answer;
  }

  // the same data and options as File > Export for Second Life (.anim)
  BVH bvh;
  const AnimFile::Animation model = bvh.snapshot(animation, AnimFile::Format::Bvh);
  const QString problem = AnimExportUi::problemBeforeExport(model);
  if (!problem.isEmpty()) return fail(QString(problem).replace('\n', ' '));
  AnimExport::Options options = AnimExportUi::toOptions(settings, model.frameTime,
                                                       animation->getLoopInPoint(), animation->getLoopOutPoint());
  options.jointPriority = jointPriority;
  const AnimExport::Result result = AnimExport::write(model, options);
  if (!result.ok())
  {
    if (settings.layer && AnimExport::movingJoints(model).isEmpty())
      return fail("The file was not saved. With layer true only the joints that move are written, and this animation moves no joint yet. Set keys from frame 2 first.");
    return fail("The file was not saved. " + result.error);
  }

  // never replaces a file, even one that appeared since the check above
  QFile out(file);
  if (!out.open(QIODevice::WriteOnly | QIODevice::NewOnly))
    return fail("Could not write " + QFileInfo(file).fileName() + ": " + out.errorString());
  if (out.write(result.bytes) != result.bytes.size() || !out.flush())
  {
    const QString reason = out.errorString();
    out.close();
    out.remove();
    return fail("Could not write " + QFileInfo(file).fileName() + ": " + reason);
  }
  out.close();

  // which joints the file holds: the writer leaves out joints that never move
  QStringList written, leftOut;
  const AnimImport::Result readBack = AnimImport::parse(result.bytes);
  if (readBack.ok())
    for (const AnimImport::Joint& joint : readBack.motion->joints) written << joint.name;
  for (const AnimFile::Joint& joint : model.joints)
  {
    if (joint.kind == AnimFile::JointKind::EndSite) continue;
    const QString name = AnimExport::slJointName(joint.name);
    if (!written.contains(name)) leftOut << joint.name;
  }

  QJsonObject answer = ok();
  answer["file"] = QFileInfo(file).fileName();
  answer["bytes"] = int(result.bytes.size());
  answer["seconds"] = qRound(AnimExportUi::durationSeconds(model) * 100.0) / 100.0;
  answer["priority"] = options.basePriority;
  answer["finger_priority"] = options.fingerPriority < 0 ? options.basePriority : options.fingerPriority;
  if (!jointPriority.isEmpty())
  {
    QJsonObject own;
    for (auto it = jointPriority.begin(); it != jointPriority.end(); ++it) own[it.key()] = it.value();
    answer["joint_priority"] = own;
  }
  answer["layer"] = options.layer;
  answer["loop"] = options.loop;
  if (options.loop)
  {
    answer["loop_in"] = animation->getLoopInPoint() + 1;
    answer["loop_out"] = animation->getLoopOutPoint() + 1;
  }
  answer["ease_in"] = options.easeIn;
  answer["ease_out"] = options.easeOut;
  answer["hand_pose"] = handPoses.value(options.handPose);
  answer["joints_written"] = int(written.size());
  answer["joints_left_out"] = QJsonArray::fromStringList(leftOut);
  warnings += result.warnings;
  answer["warnings"] = QJsonArray::fromStringList(warnings);
  answer["note"] = "Upload this file in Second Life: Build > Upload > Animation (.anim). The animation itself is not changed.";
  return answer;
}

// layered animations (WP-11): a dance under the open animation in the 3D view
QJsonObject ControlApi::dancePreview(const QJsonObject& request)
{
  const bool hasPath = request.contains("path");
  const bool hasOff = request.contains("off");
  if (hasPath == hasOff) return fail("Give either \"path\" (the dance) or \"off\": true.");
  if (hasOff)
  {
    if (!request.value("off").isBool() || !request.value("off").toBool()) return fail("\"off\" must be true.");
    if (const ControlResult stopped = m_host->setDancePreview(QString()); !stopped.ok()) return fail(stopped.error);
  }
  else
  {
    const QString path = request.value("path").toString();
    if (path.isEmpty()) return fail("Missing \"path\".");
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix != "dingle" && suffix != "bvh" && suffix != "avm" && suffix != "anim")
      return fail("Only .dingle, .bvh, .avm and .anim files can be a dance.");
    const PathResult inFolder = resolveInWorkFolder(path, true);
    if (!inFolder.ok()) return fail(inFolder.error);
    if (const ControlResult started = m_host->setDancePreview(inFolder.path); !started.ok()) return fail(started.error);
  }
  m_host->refresh();

  Animation* animation = m_host->animation();
  QJsonObject answer = ok();
  const QString dance = m_host->dancePreview();
  answer["dance"] = dance.isEmpty() ? QJsonValue() : QJsonValue(dance);
  answer["layer_joints"] = QJsonArray::fromStringList(AnimLayer::movingJoints(animation->getMotion()));
  answer["hip_position"] = AnimLayer::moves(animation->getNode(0), true);
  return answer;
}

QJsonObject ControlApi::setCamera(const QJsonObject& request)
{
  // focus on a joint (phase 2c-a): the camera looks at where that joint is now instead of at
  // the middle of the figure, from the Picked joint (F key) distance unless one is given
  BVHNode* focus = nullptr;
  if (request.contains("joint"))
  {
    const QJsonValue value = request.value("joint");
    if (!value.isString() || value.toString().isEmpty()) return fail("\"joint\" must be a joint name, for example rHand. Use the \"joints\" command to see the names.");
    const JointResult jointFound = findJoint(value.toString());
    if (!jointFound.ok()) return fail(jointFound.error);
    focus = jointFound.joint;
    if (request.value("reset").toBool(false)) return fail("Give either reset or joint, not both.");
  }

  QVector3D target;
  if (request.value("reset").toBool(false))
  {
    m_host->resetCamera();
  }
  else
  {
    // angle 0 is the start view, which shows the figure from the front
    static const struct { const char* name; float angle; } views[] =
    {
      {"front", 0.0f}, {"right", 90.0f}, {"back", 180.0f}, {"left", 270.0f}, {"three_quarter", 45.0f},
    };

    const QVector3D now = m_host->camera();
    float angle = now.y();
    if (request.contains("view"))
    {
      const QString view = request.value("view").toString().toLower();
      bool found = false;
      for (const auto& entry : views)
        if (view == QLatin1String(entry.name)) { angle = entry.angle; found = true; }
      if (!found) return fail("\"view\" must be front, back, left, right or three_quarter.");
    }
    else if (request.contains("angle"))
    {
      if (!request.value("angle").isDouble() || !qIsFinite(request.value("angle").toDouble())) return fail("\"angle\" must be a number of degrees.");
      angle = request.value("angle").toDouble();
    }
    else if (!focus && !request.contains("height") && !request.contains("distance"))
    {
      return fail("Give a view, an angle, height, distance, a joint, or reset: true.");
    }

    float height = now.x();
    if (request.contains("height"))
    {
      const QJsonValue value = request.value("height");
      if (!value.isDouble() || value.toDouble() < 2.0 || value.toDouble() > 80.0) return fail("\"height\" must be from 2 to 80 degrees.");
      height = value.toDouble();
    }
    // nearer is allowed with a joint: the F key looks at a hand from 20
    const double nearest = focus ? 10.0 : 30.0;
    float distance = focus ? Camera::focusDistance(focus->name()) : now.z();
    if (request.contains("distance"))
    {
      const QJsonValue value = request.value("distance");
      if (!value.isDouble() || value.toDouble() < nearest || value.toDouble() > 500.0)
        return fail(focus ? "\"distance\" must be from 10 to 500 with a joint." : "\"distance\" must be from 30 to 500.");
      distance = value.toDouble();
    }
    if (focus)
    {
      target = m_host->jointPosition(focus);
      m_host->setCameraFocus(height, angle, distance, target);
    }
    else
      m_host->setCamera(height, angle, distance);
  }

  const QVector3D camera = m_host->camera();
  QJsonObject answer = ok();
  answer["camera"] = QJsonObject{{"height", qRound(camera.x())}, {"angle", qRound(camera.y())}, {"distance", qRound(camera.z())}};
  if (focus)
  {
    // one decimal, in the 3D view's units (inches, like the hip position)
    auto rounded = [](float v) { return std::round(double(v) * 10.0) / 10.0; };
    answer["joint"] = focus->name();
    answer["target"] = QJsonArray{rounded(target.x()), rounded(target.y()), rounded(target.z())};
    answer["note"] = "The animation is not changed. The camera looks at " + focus->name() +
                     "; a later set_camera without joint looks at the middle of the figure again. Take a screenshot to see the new view.";
  }
  else
    answer["note"] = "The animation is not changed. Take a screenshot to see the new view.";
  return answer;
}
