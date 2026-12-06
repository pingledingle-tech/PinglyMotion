/*
 * PinglyMotion control interface - import_motion (WP-02 task F1, issue #18)
 *
 * The control side of the text-to-motion bridge: a BVH file that an outside
 * tool wrote (the Kimodo helper in tools/kimodo/, or a service the user runs
 * with their own account) is read from the PinglyMotion folder or from a folder
 * the user added in the AI Assistant window, moved onto the Second Life
 * skeleton and cleaned up by src/motionimport.*, saved as a new BVH file in the
 * PinglyMotion folder and opened. This file reads the request and the files;
 * the maths is in src/motionimport.*, src/retarget.*, src/motioncleanup.* and
 * src/footlock.*. Nothing is sent anywhere and no other program is started.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>

#include "constants.h"
#include "controlapi.h"
#include "motionimport.h"

namespace
{
  // the clean-up switches of import_motion, in the order they run, and the field they set
  struct Switch { const char* key; bool MotionImport::Options::* field; };
  const Switch SWITCHES[] = {
    {"first_frame_is_rest_pose", &MotionImport::Options::firstFrameAsRest},
    {"resample", &MotionImport::Options::resample},
    {"smooth", &MotionImport::Options::smooth},
    {"foot_lock", &MotionImport::Options::footLock},
    {"in_place", &MotionImport::Options::inPlace},
    {"loop_seam", &MotionImport::Options::loopSeam},
    {"start_pose", &MotionImport::Options::startPose},
    {"floor", &MotionImport::Options::floor},
    {"plant_hands", &MotionImport::Options::plantHands},
  };

  constexpr int MAX_IGNORED_LISTED = 40;
  constexpr int MAX_NAME_CHARS = 100;
  constexpr int MAX_NUMBERED_NAMES = 99;

  QString shortText(const QString& text, int length)
  {
    return text.size() <= length ? text : text.left(length) + "...";
  }

  bool readSkeleton(AnimFile::Animation& skeleton)
  {
    QFile file(Constants::femaleBvhPath());
    if (file.size() > AnimFile::MAX_FILE_BYTES || !file.open(QIODevice::ReadOnly)) return false;
    const AnimFile::Result parsed = AnimFile::parseBvh(file.read(AnimFile::MAX_FILE_BYTES + 1));
    if (!parsed.ok()) return false;
    skeleton = *parsed.animation;
    return true;
  }
}

QJsonObject ControlApi::importMotion(const QJsonObject& request)
{
  QStringList known = {"command", "path", "save_as"};
  for (const Switch& s : SWITCHES) known << s.key;
  for (auto it = request.begin(); it != request.end(); ++it)
    if (!known.contains(it.key()))
      return fail("import_motion: unknown option \"" + shortText(it.key(), 40) + "\". Options: " + known.mid(1).join(", ") + ".");
  if (!request.value("path").isString() || request.value("path").toString().isEmpty())
    return fail("import_motion needs \"path\": a .bvh file in the PinglyMotion folder (see 'folder' in state), or the whole path of one in a folder the user added in the AI Assistant window.");
  if (request.contains("save_as") && (!request.value("save_as").isString() || request.value("save_as").toString().isEmpty()))
    return fail("\"save_as\" must be a file name ending in .bvh.");

  MotionImport::Options options;
  // on unless switched off: the retarget puts the turns of the source on bones of
  // other lengths, so planted feet drift (the import window keeps it a choice)
  options.footLock = true;
  for (const Switch& s : SWITCHES)
  {
    if (!request.contains(s.key)) continue;
    if (!request.value(s.key).isBool()) return fail(QString("\"%1\" must be true or false.").arg(s.key));
    options.*s.field = request.value(s.key).toBool();
  }

  // the source: a plain name in the work folder, or a whole path inside a folder the user added
  const QString path = request.value("path").toString();
  if (QFileInfo(path).suffix().toLower() != QLatin1String("bvh")) return fail("Only .bvh files can be imported. Convert other files to BVH first, for example in Blender.");
  QString source;
  const bool absolute = QDir::isAbsolutePath(path) && !path.startsWith("\\\\") && !path.startsWith("//");
  if (absolute && !m_aiReadFolders.isEmpty() && insideAllowedFolder(path, m_aiReadFolders) &&
      !insideAllowedFolder(path, QStringList{m_workFolder}))
  {
    const QFileInfo info(QDir::cleanPath(QDir::fromNativeSeparators(path)));
    if (!info.isFile()) return fail("No such file: " + shortText(info.fileName(), 80));
    source = info.canonicalFilePath();
    if (source.isEmpty() || !insideAllowedFolder(source, m_aiReadFolders)) return fail(notAllowedMessage());
  }
  else
  {
    const PathResult inFolder = resolveInWorkFolder(path, true);
    source = inFolder.path;
    if (!inFolder.ok())
      return fail(inFolder.error + ". A file elsewhere can be imported when the user adds its folder in the AI Assistant window, under \"Folders an AI may read scripts from\".");
  }

  // the result: a new BVH file in the work folder, never one that exists
  QString target;
  if (request.contains("save_as"))
  {
    const QString name = request.value("save_as").toString();
    if (QFileInfo(name).suffix().toLower() != QLatin1String("bvh")) return fail("\"save_as\" must be a file name ending in .bvh.");
    const PathResult named = resolveInWorkFolder(name, false);
    if (!named.ok()) return fail(named.error);
    target = named.path;
    if (QFileInfo::exists(target)) return fail("\"save_as\": " + shortText(QFileInfo(target).fileName(), 80) + " already exists. import_motion never replaces a file; choose another name.");
  }
  else
  {
    const QString base = QFileInfo(source).completeBaseName().left(MAX_NAME_CHARS);
    for (int n = 1; n <= MAX_NUMBERED_NAMES && target.isEmpty(); n++)
    {
      const QString name = base + (n == 1 ? QString("_sl.bvh") : QString("_sl_%1.bvh").arg(n));
      const PathResult numbered = resolveInWorkFolder(name, false);
      const QString candidate = numbered.ok() ? numbered.path : QString();
      if (candidate.isEmpty()) return fail("No name for the result could be made from the file name. Give \"save_as\".");
      if (!QFileInfo::exists(candidate)) target = candidate;
    }
    if (target.isEmpty()) return fail("All names up to " + base + "_sl_99.bvh are taken. Give \"save_as\".");
  }
  if (QFileInfo(target).canonicalFilePath() == source || target == source) return fail("The result cannot replace the file it is made from.");
  if (m_host->unsavedChanges()) return fail("There are unsaved changes. Save with save_file first, or ask the user to save or close them in PinglyMotion.");

  QFile input(source);
  if (input.size() > AnimFile::MAX_FILE_BYTES) return fail(QFileInfo(source).fileName() + ": the file is too big for an animation.");
  if (!input.open(QIODevice::ReadOnly)) return fail("Could not read " + shortText(QFileInfo(source).fileName(), 80) + ".");
  const QByteArray bytes = input.read(AnimFile::MAX_FILE_BYTES + 1);
  input.close();

  AnimFile::Animation skeleton;
  if (!readSkeleton(skeleton)) return fail("The program's Second Life skeleton could not be read. Reinstall PinglyMotion.");
  if (options.footLock)
  {
    QFile limits(Constants::limitsFilePath());
    if (limits.size() <= 1024 * 1024 && limits.open(QIODevice::ReadOnly)) options.limits = FootLock::parseLimits(limits.readAll());
  }

  const MotionImport::Result result = MotionImport::convert(bytes, skeleton, options);
  QJsonObject import;
  import["source"] = QFileInfo(source).fileName();
  import["skeleton"] = result.direct ? QString("Second Life")
                     : result.known != Retarget::KnownSkeleton::None ? Retarget::knownSkeletonName(result.known)
                     : QString("matched by joint names");
  import["source_joints"] = result.sourceJoints;
  import["source_frames"] = result.sourceFrames;
  import["source_fps"] = qRound(result.sourceFps * 1000.0) / 1000.0;
  import["matched"] = result.matched;
  QJsonArray ignored;
  for (int i = 0; i < result.ignored.size() && i < MAX_IGNORED_LISTED; i++) ignored << shortText(result.ignored[i], 60);
  import["left_out"] = ignored;
  import["left_out_count"] = result.ignored.size();
  if (!result.ok())
  {
    QJsonObject answer = fail("import_motion: " + result.error);
    answer["import"] = import;
    return answer;
  }
  import["leg_scale"] = qRound(result.legScale * 1000.0f) / 1000.0;
  import["steps"] = QJsonArray::fromStringList(result.steps);
  import["frames"] = result.animation->frames;
  import["fps"] = result.animation->frameTime > 0.0 ? qRound(1000.0 / result.animation->frameTime) / 1000.0 : 0.0;

  QFile out(target);
  const QByteArray written = AnimFile::write(*result.animation);
  if (!out.open(QIODevice::WriteOnly | QIODevice::NewOnly)) return fail("Could not make " + shortText(QFileInfo(target).fileName(), 80) + " in the PinglyMotion folder (it may exist already). Nothing was opened.");
  const bool wrote = out.write(written) == written.size();
  out.close();
  if (!wrote)
  {
    out.remove();
    return fail("Could not write " + shortText(QFileInfo(target).fileName(), 80) + ". Free some disk space and try again.");
  }
  import["saved_as"] = QFileInfo(target).fileName();

  if (const ControlResult opened = m_host->openFile(target); !opened.ok())
  {
    QJsonObject answer = fail(opened.error + " The result was saved as " + QFileInfo(target).fileName() + "; open it with open_file.");
    answer["import"] = import;
    return answer;
  }
  QJsonObject answer = state(QJsonObject());
  answer["import"] = import;
  answer["note"] = "Imported. Made by an outside tool: check it with check_animation and describe_motion before you change it. "
                   "Text-to-motion tools make no fingers, often start in motion, travel and do not loop. "
                   "The licence of the tool that made the file decides whether the animation may be sold.";
  return answer;
}
