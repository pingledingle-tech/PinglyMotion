/*
 * PinglyMotion - living hands: finger motion over a whole animation
 *
 * The library clips (library/, 19 classic joints) and many other files move
 * no fingers, so the hands stay stiff when a clip is used as a start. This
 * file gives both hands small, natural finger movements over the whole
 * animation, made from the animation itself, so no outside finger data is
 * needed:
 *
 *  - a resting curl: a relaxed hand is never flat, and the fingers curl more
 *    from the index to the pinky (each finger a little more than the one
 *    before it); the thumb curls less;
 *  - the arm's own speed: the turn of the shoulder, elbow and wrist from one
 *    frame to the next. Fast arms make a firmer hand in a run or a fight and a
 *    more open one in a wave or a dance; the fingers follow the arm a moment
 *    late, as real fingers do;
 *  - a little life: slow, small changes per finger, so a held pose does not
 *    freeze. They repeat exactly over the animation's length, so a looping
 *    clip loops without a jump;
 *  - spread: an open hand fans its fingers a little, a closed one holds them
 *    together.
 *
 * How the hand behaves comes from the clip's tags (moodOf) or, when they are
 * not known, the relaxed hand. Everything is worked out from numbers alone
 * (curves()), so tests can check it exactly; apply() writes the result as key
 * frames of the 30 finger joints, the same angles the Hands tab writes
 * (HandPose::blend towards Tight Grip, HandPose::withSpread). The same clip
 * always gets the same hands (seedOf: no random numbers that change between
 * runs).
 *
 * Used by load_reference (every library clip opens with living hands unless
 * "hands": "still" is asked), by the Library panel's Use this (the same
 * route) and by the Hands tab's "Make the fingers move" button.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#ifndef HANDMOTION_H
#define HANDMOTION_H

#include <QString>
#include <QStringList>

#include <array>
#include <vector>

#include "handpose.h"

class Animation;

namespace HandMotion
{
  // how the hands behave
  enum class Mood
  {
    Relaxed,   // walking, standing, sitting: a soft, half-open hand
    Firm,      // running, fighting, climbing, working: a firmer hand when the arms move fast
    Open       // waving, talking, dancing: a more open hand when the arms move fast
  };
  QString moodName(Mood mood);   // "relaxed", "firm", "open"
  // the mood of a clip from its tags (library/index.json): wave, talk and gesture
  // are Open first; then fight, weapon, tool, work, climb, run, sport, angry and
  // jump are Firm; then dance, happy, emote, music and funny are Open; else Relaxed
  Mood moodOf(const QStringList& tags);

  // a number from a text that is the same on every run and every computer
  // (FNV-1a over the UTF-8 bytes), so the same clip gets the same hands
  quint32 seedOf(const QString& text);

  // the bend of the five fingers (Thumb, Index, Middle, Ring, Pinky) in percent
  // towards Tight Grip, and the spread in degrees (HandPose::withSpread), at one frame
  struct HandFrame
  {
    std::array<double, HandPose::fingerCount> bend{};
    double spread = 0;
  };

  // the limits the curves stay inside
  inline constexpr double bendMin = 2.0;    // a living hand is never quite flat
  inline constexpr double bendMax = 85.0;
  inline constexpr double spreadLow = -20.0;
  inline constexpr double spreadHigh = 4.0;

  // One hand's frames from its arm's speed. armSpeed holds one number per frame:
  // how far the shoulder, elbow and wrist turned since the frame before, in
  // degrees per second, summed (frame 0 is not used and may be 0). The answer
  // has one HandFrame per frame; frame 0 is left at 0 (the reference pose).
  // side moves the slow life to other phases, so the two hands differ.
  std::vector<HandFrame> curves(const std::vector<double>& armSpeed, double fps, Mood mood, quint32 seed,
                                HandPose::Side side);

  // the arm speeds of one side of an animation, as curves() wants them
  std::vector<double> armSpeeds(Animation* anim, HandPose::Side side);

  // true when a finger joint of either hand has a key after frame 0
  bool hasFingerMotion(Animation* anim);

  struct Result
  {
    int frames = 0;      // frames that got finger keys
    int keys = 0;        // keys written, over all finger joints
    Mood mood = Mood::Relaxed;
    QString error;       // why nothing was written; empty when it worked
    bool ok() const { return error.isEmpty(); }
  };

  // the frames, from 1, that get a key: about six a second, and the last frame
  std::vector<int> keyFrames(int frameCount, double fps);

  // Gives both hands living hands over the whole animation: every finger key after
  // frame 0 is replaced, the key of frame 0 is kept. Marks the animation as changed
  // and tells the timeline and the view. closed is the Tight Grip preset.
  Result apply(Animation* anim, const HandPose::Preset& closed, Mood mood, quint32 seed);
  // the same with the program's own Tight Grip preset (HandAxes::presets)
  Result apply(Animation* anim, Mood mood, quint32 seed);
}

#endif
