/*
 * PinglyMotion - the text card of a reference library clip (WP-02 task E1, issue 19)
 *
 * One card per library clip, made by the program from the clip itself, so an AI
 * assistant can choose a clip by reading instead of guessing from a name:
 *
 *   steps  what happens, step by step: an extract of describe_motion (the one-line
 *          summary, the hip, the feet, the rhythm and the loop seam)
 *   poses  key poses as numbers: at the start, the middle and the end of the clip
 *          (frames 2, the middle one and the last, because frame 1 is the rest pose that
 *          Second Life does not play): the posture in words, the hip height, the head
 *          height, which feet, knees and hands are near the floor, and every joint
 *          that is turned by one degree or more (x/y/z in degrees)
 *   use    how the clip can be used, by the program's own rule: a move between two
 *          postures is "a transition ... not a pose that can be held"; a clip that
 *          repeats with a smooth seam "loops"; a clip that stays in postures but
 *          moves little is a held pose; what the clip does to the hip's place
 *   limits what the card cannot say (no fingers, reference proportions, the source's
 *          own limits, such as "stays in place")
 *
 * The words come from the thresholds at the top of librarycard.cpp (and those of
 * motiondescribe.cpp). Nothing here is written by hand per clip. The cards are stored
 * in library/cards.json by tools/library_cards.cpp and read by find_reference and
 * load_reference (src/controlapi.cpp). Classic joints only, like describe_motion.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LIBRARYCARD_H
#define LIBRARYCARD_H

#include <QJsonObject>
#include <QString>

class Animation;

namespace LibraryCard
{
  // "animation" is an open library clip (frame 0 is the rest pose), "source" the clip's
  // source id in library/index.json ("cmu", "mesh2motion", "quaternius"; another id gets
  // only the general limits). Returns {"steps": [...], "poses": [...], "use": "...",
  // "limits": "..."}; the current frame of "animation" is not changed. At least two
  // frames (the rest pose and one played frame) are needed, otherwise the card is empty.
  QJsonObject make(Animation* animation, const QString& source);

  // the card as plain text for an assistant: a few lines, "Steps:", "Key poses:", "Use:", "Limits:"
  QString text(const QJsonObject& card);

  // the posture words, exposed for the tests
  enum class Posture { Standing, Crouched, Sitting, Kneeling, BentOver, OnAllFours, LyingOnBack, LyingOnFront, LyingOnSide };
  QString postureName(Posture posture);
}

#endif
