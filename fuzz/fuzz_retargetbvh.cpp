/*
 * PinglyMotion - fuzz target for importing a BVH from another skeleton (issue 250)
 *
 * Reads any bytes as a BVH file (AnimFile::parseBvh), then does what File >
 * Import BVH from another skeleton does: Retarget::mapSkeletons() matches the
 * foreign joint names and tree onto the program's Second Life skeleton
 * (bin/data/SLFemale.bvh), and Retarget::retarget() moves the motion over,
 * with the header and with the first frame as the rest pose. It must never
 * crash or hang, a refused file must give a reason, and every result must keep
 * the rules of a parsed animation (Retarget::validate).
 *
 * Then the same file goes through MotionImport::convert() (WP-02 task F1, the
 * control command import_motion) with every clean-up step switched on:
 * resample, smooth, foot lock, in place, loop seam and start pose.
 *
 * The file is also put together with the import's result by body part
 * (MotionCombine::combine, the control command combine_motion; text to
 * motion part 1), both ways round, with the parts, the length, repeat or hold
 * and the clean-up steps chosen from the input's size.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <cstdlib>

#include <QFile>

#include "animfile.h"
#include "motioncombine.h"
#include "motionimport.h"
#include "retarget.h"

static void check(bool ok)
{
  if (!ok) abort();
}

// the program's Second Life skeleton, read once from the source tree's data folder
static const AnimFile::Animation& target()
{
  static const AnimFile::Animation anim = [] {
    QFile file(QString(PINGLYMOTION_SOURCE_DATAPATH) + "/SLFemale.bvh");
    if (!file.open(QIODevice::ReadOnly)) abort();
    const AnimFile::Result r = AnimFile::parseBvh(file.readAll());
    if (!r.ok()) abort();
    return *r.animation;
  }();
  return anim;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
  if (size > static_cast<size_t>(AnimFile::MAX_FILE_BYTES) + 1) return -1;
  const QByteArray bytes = QByteArray::fromRawData(reinterpret_cast<const char*>(data), static_cast<qsizetype>(size));
  const AnimFile::Result parsed = AnimFile::parseBvh(bytes);
  if (!parsed.ok()) return -1;   // the parser has its own target (fuzz_animfile)
  const AnimFile::Animation& source = *parsed.animation;

  const Retarget::Mapping mapping = Retarget::mapSkeletons(source, target());
  for (const auto& pair : mapping.pairs)
  {
    check(pair.first >= 0 && pair.first < source.joints.size());
    check(pair.second >= 0 && pair.second < target().joints.size());
  }

  for (const bool firstFrameAsRest : {false, true})
  {
    Retarget::Options options;
    options.firstFrameAsRest = firstFrameAsRest;
    const Retarget::Result r = Retarget::retarget(source, target(), options);
    if (!r.ok())
    {
      check(!r.error.isEmpty());
      continue;
    }
    check(r.error.isEmpty());
    check(Retarget::validate(*r.animation, true).isEmpty());
    check(r.animation->frames == source.frames);
    check(r.legScale == r.legScale);   // not NaN
  }

  // import_motion: retarget and every clean-up step in one call
  MotionImport::Options all;
  all.firstFrameAsRest = (size & 1) != 0;
  all.smooth = all.footLock = all.inPlace = all.loopSeam = true;
  const MotionImport::Result imported = MotionImport::convert(source, target(), all);
  if (!imported.ok()) check(!imported.error.isEmpty());
  else
  {
    check(imported.error.isEmpty());
    check(Retarget::validate(*imported.animation, true).isEmpty());
    check(imported.steps.size() == 7);   // the six chosen steps and the floor (on by default)
    check(imported.matched + imported.ignored.size() <= imported.sourceJoints);

    // combine_motion: the file (on any skeleton) and the import's result, both ways round
    MotionCombine::Options combine;
    combine.parts.clear();
    for (int p = 0; p < MotionCombine::partNames().size(); p++)
      if ((size >> p) & 1) combine.parts << static_cast<MotionCombine::Part>(p);
    if (combine.parts.isEmpty()) combine.parts << MotionCombine::Part::Arms;
    combine.length = static_cast<MotionCombine::Length>((size >> 2) % 3);
    combine.shorter = (size & 8) ? MotionCombine::Shorter::Hold : MotionCombine::Shorter::Loop;
    combine.blendFrames = int(size % 12);
    combine.seconds = (size & 16) ? 0.5 + double(size % 40) / 4.0 : 0.0;
    combine.footLock = combine.inPlace = combine.loopSeam = (size & 32) != 0;
    for (const bool sourceFirst : {false, true})
    {
      const MotionCombine::Result c = sourceFirst ? MotionCombine::combine(source, *imported.animation, combine)
                                                  : MotionCombine::combine(*imported.animation, source, combine);
      if (!c.ok())
      {
        check(!c.error.isEmpty());
        continue;
      }
      check(Retarget::validate(*c.animation, true).isEmpty());
      check(c.animation->frames >= 1 && c.animation->frames <= AnimFile::MAX_FRAMES);
      check(!c.fromTop.isEmpty());
    }
  }
  return 0;
}
