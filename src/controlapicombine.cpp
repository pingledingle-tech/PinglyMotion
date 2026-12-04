/*
 * PinglyMotion control interface - combine_motion (text to motion, part 1)
 *
 * Two clips put together by body part: the whole body from the base clip and
 * the chosen parts (for example both arms) from the top clip, so "sits and
 * waves" can be made from a clip that sits and a clip that waves. A clip is a
 * reference library clip (by id, its bytes checked against the index like
 * load_reference) or a .bvh file in the PinglyMotion folder. The result is
 * saved as a new BVH file in the PinglyMotion folder and opened. This file
 * reads the request and the files; the maths is in src/motioncombine.*.
 * Nothing is sent anywhere and no other program is started.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>

#include <cmath>

#include "constants.h"
#include "controlapi.h"
#include "motioncombine.h"

namespace
{
  struct Switch { const char* key; bool MotionCombine::Options::* field; };
  const Switch SWITCHES[] = {
    {"foot_lock", &MotionCombine::Options::footLock},
    {"in_place", &MotionCombine::Options::inPlace},
    {"loop_seam", &MotionCombine::Options::loopSeam},
    {"start_pose", &MotionCombine::Options::startPose},
  };

  constexpr int MAX_NUMBERED_NAMES = 99;
  constexpr int MAX_LISTED = 60;

  QString shortText(const QString& text, int length)
  {
    const QString t = text.simplified();
    return t.size() <= length ? t : t.left(length) + "...";
  }

  QJsonArray listed(const QStringList& names)
  {
    QJsonArray out;
    for (int i = 0; i < names.size() && i < MAX_LISTED; i++) out << names[i];
    return out;
  }
}

QJsonObject ControlApi::combineMotion(const QJsonObject& request)
{
  QStringList known = {"command", "base", "top", "parts", "length", "seconds", "shorter", "blend_frames", "save_as"};
  for (const Switch& s : SWITCHES) known << s.key;
  for (auto it = request.begin(); it != request.end(); ++it)
    if (!known.contains(it.key()))
      return fail("combine_motion: unknown option \"" + shortText(it.key(), 40) + "\". Options: " + known.mid(1).join(", ") + ".");
  for (const char* key : {"base", "top"})
    if (!request.value(key).isString() || request.value(key).toString().isEmpty())
      return fail(QString("combine_motion needs \"%1\": a clip id from find_reference, or a .bvh file name in the PinglyMotion folder.").arg(key));

  MotionCombine::Options options;
  if (request.contains("parts"))
  {
    const QJsonValue value = request.value("parts");
    if (!value.isArray() || value.toArray().isEmpty() || value.toArray().size() > MotionCombine::partNames().size())
      return fail("\"parts\" must be a list of body parts: " + MotionCombine::partNames().join(", ") + ".");
    options.parts.clear();
    for (const QJsonValue& part : value.toArray())
    {
      const std::optional<MotionCombine::Part> p = part.isString() ? MotionCombine::partFromName(part.toString()) : std::nullopt;
      if (!p) return fail("Unknown body part \"" + shortText(part.toString(), 30) + "\". Parts: " + MotionCombine::partNames().join(", ") + ".");
      if (!options.parts.contains(*p)) options.parts << *p;
    }
  }
  if (request.contains("length") && request.contains("seconds")) return fail("Give \"length\" or \"seconds\", not both.");
  if (request.contains("length"))
  {
    const QString length = request.value("length").toString();
    if (length == QLatin1String("base")) options.length = MotionCombine::Length::Base;
    else if (length == QLatin1String("top")) options.length = MotionCombine::Length::Top;
    else if (length == QLatin1String("longest")) options.length = MotionCombine::Length::Longest;
    else return fail("\"length\" must be base, top or longest.");
  }
  if (request.contains("seconds"))
  {
    const QJsonValue value = request.value("seconds");
    if (!value.isDouble() || !(value.toDouble() >= MotionCombine::MIN_SECONDS && value.toDouble() <= MotionCombine::MAX_SECONDS))
      return fail(QString("\"seconds\" must be a number from %1 to %2.").arg(MotionCombine::MIN_SECONDS).arg(MotionCombine::MAX_SECONDS));
    options.seconds = value.toDouble();
  }
  if (request.contains("shorter"))
  {
    const QString shorter = request.value("shorter").toString();
    if (shorter == QLatin1String("loop")) options.shorter = MotionCombine::Shorter::Loop;
    else if (shorter == QLatin1String("hold")) options.shorter = MotionCombine::Shorter::Hold;
    else return fail("\"shorter\" must be loop or hold.");
  }
  if (request.contains("blend_frames"))
  {
    const QJsonValue value = request.value("blend_frames");
    if (!value.isDouble() || value.toDouble() != std::floor(value.toDouble()) || value.toDouble() < 0 || value.toDouble() > MotionCombine::MAX_BLEND)
      return fail(QString("\"blend_frames\" must be a whole number from 0 to %1.").arg(MotionCombine::MAX_BLEND));
    options.blendFrames = value.toInt();
  }
  for (const Switch& s : SWITCHES)
  {
    if (!request.contains(s.key)) continue;
    if (!request.value(s.key).isBool()) return fail(QString("\"%1\" must be true or false.").arg(s.key));
    options.*s.field = request.value(s.key).toBool();
  }

  // the result: a new BVH file in the work folder, never one that exists
  QString target;
  if (request.contains("save_as"))
  {
    if (!request.value("save_as").isString()) return fail("\"save_as\" must be a file name ending in .bvh.");
    const QString name = request.value("save_as").toString();
    if (QFileInfo(name).suffix().toLower() != QLatin1String("bvh")) return fail("\"save_as\" must be a file name ending in .bvh.");
    const PathResult named = resolveInWorkFolder(name, false);
    if (!named.ok()) return fail(named.error);
    target = named.path;
    if (QFileInfo::exists(target)) return fail("\"save_as\": " + shortText(QFileInfo(target).fileName(), 80) + " already exists. combine_motion never replaces a file; choose another name.");
  }
  else
  {
    for (int n = 1; n <= MAX_NUMBERED_NAMES && target.isEmpty(); n++)
    {
      const PathResult numbered = resolveInWorkFolder(n == 1 ? QString("combined.bvh") : QString("combined_%1.bvh").arg(n), false);
      if (!numbered.ok()) return fail(numbered.error);
      if (!QFileInfo::exists(numbered.path)) target = numbered.path;
    }
    if (target.isEmpty()) return fail("All names up to combined_99.bvh are taken. Give \"save_as\".");
  }

  // the two clips: a library id (checked against the index) or a .bvh file in the work folder
  struct Clip { AnimFile::Animation anim; QJsonObject about; };
  auto readClip = [this](const QString& which, const QString& name, Clip& out) -> QString {
    QByteArray bytes;
    if (name.endsWith(QLatin1String(".bvh"), Qt::CaseInsensitive))
    {
      const PathResult inFolder = resolveInWorkFolder(name, true);
      if (!inFolder.ok()) return QString("\"%1\": %2").arg(which, inFolder.error);
      QFile input(inFolder.path);
      if (input.size() > AnimFile::MAX_FILE_BYTES) return QString("\"%1\": the file is too big for an animation.").arg(which);
      if (!input.open(QIODevice::ReadOnly)) return QString("\"%1\": could not read %2.").arg(which, shortText(QFileInfo(inFolder.path).fileName(), 80));
      bytes = input.read(AnimFile::MAX_FILE_BYTES + 1);
      out.about = QJsonObject{{"file", QFileInfo(inFolder.path).fileName()}};
    }
    else
    {
      const ReferenceData clip = readReferenceClip(name);
      if (!clip.ok()) return QString("\"%1\": %2").arg(which, clip.error);
      bytes = clip.bytes;
      out.about = QJsonObject{{"id", clip.id}, {"name", clip.name}, {"licence", clip.licence}, {"credit", clip.credit}};
    }
    const AnimFile::Result parsed = AnimFile::parseBvh(bytes);
    if (!parsed.ok()) return QString("\"%1\" is not a BVH file that can be read: %2").arg(which, shortText(parsed.error, 200));
    out.anim = *parsed.animation;
    return QString();
  };
  Clip base, top;
  if (const QString problem = readClip("base", request.value("base").toString(), base); !problem.isEmpty()) return fail(problem);
  if (const QString problem = readClip("top", request.value("top").toString(), top); !problem.isEmpty()) return fail(problem);
  if (m_host->unsavedChanges()) return fail("There are unsaved changes. Save with save_file first, or ask the user to save or close them in PinglyMotion.");

  if (options.footLock)
  {
    QFile limits(Constants::limitsFilePath());
    if (limits.size() <= 1024 * 1024 && limits.open(QIODevice::ReadOnly)) options.limits = FootLock::parseLimits(limits.readAll());
  }

  const MotionCombine::Result result = MotionCombine::combine(base.anim, top.anim, options);
  if (!result.ok()) return fail("combine_motion: " + result.error);

  QJsonObject combine;
  combine["base"] = base.about;
  combine["top"] = top.about;
  combine["from_top"] = listed(result.fromTop);
  combine["missing_in_top"] = listed(result.missingInTop);
  combine["base_frames_used"] = result.baseFrames;
  combine["top_frames_used"] = result.topFrames;
  combine["base_plays"] = result.baseRepeats;
  combine["top_plays"] = result.topRepeats;
  combine["start_pose_left_out"] = QJsonObject{{"base", result.baseStartPoseLeftOut}, {"top", result.topStartPoseLeftOut}};
  combine["steps"] = QJsonArray::fromStringList(result.steps);
  combine["frames"] = result.animation->frames;
  combine["fps"] = 30;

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
  combine["saved_as"] = QFileInfo(target).fileName();

  if (const ControlResult opened = m_host->openFile(target); !opened.ok())
  {
    QJsonObject answer = fail(opened.error + " The result was saved as " + QFileInfo(target).fileName() + "; open it with open_file.");
    answer["combine"] = combine;
    return answer;
  }
  QJsonObject answer = state(QJsonObject());
  answer["combine"] = combine;
  answer["note"] = "Combined. Check it with check_animation and describe_motion: a part from another clip can reach through the body "
                   "(an arm into the legs of a sitting pose) or look stiff at the seam. Fix it with set_pose. "
                   "Keep the credit of both clips when you pass the animation on.";
  return answer;
}
