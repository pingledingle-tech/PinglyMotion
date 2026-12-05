/*
 * PinglyMotion - living hands: finger motion over a whole animation
 * (see handmotion.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#include "handmotion.h"

#include <QByteArray>
#include <QMap>
#include <QQuaternion>

#include <algorithm>
#include <cmath>

#include "animation.h"
#include "bvhnode.h"
#include "handaxes.h"
#include "mathutil.h"

namespace HandMotion
{
  namespace
  {
    constexpr double pi = 3.14159265358979323846;

    // what each mood does with the hand
    struct Style
    {
      double base;        // resting bend of the middle finger, percent
      double gain;        // added bend at full arm speed (negative: the hand opens)
      double life;        // size of the slow changes, percent
      double spread;      // resting spread, degrees
      double spreadGain;  // added spread at full arm speed
    };

    Style styleOf(Mood mood)
    {
      switch (mood)
      {
        case Mood::Firm: return {30.0, 35.0, 2.0, -12.0, -4.0};
        case Mood::Open: return {12.0, -8.0, 4.0, -6.0, 8.0};
        case Mood::Relaxed: break;
      }
      return {24.0, 10.0, 3.0, -10.0, 0.0};
    }

    // each finger's bend next to the middle finger's: the index a little straighter,
    // the ring and pinky a little more curled; the thumb follows at a share
    constexpr double cascade[HandPose::fingerCount] = {0.0, -5.0, 0.0, 4.0, 8.0};
    constexpr double thumbShare = 0.6;

    // the arm speed (sum of shoulder, elbow and wrist, degrees per second) that counts as full
    constexpr double fullSpeed = 360.0;
    // how late the fingers follow the arm, seconds
    constexpr double lag = 0.12;
    // the fingers trail a sudden arm move: their bend drops by up to this much, percent
    constexpr double trail = 6.0;

    // a number from 0 to 1 from the seed, the same every run
    double unit(quint32& state)
    {
      // xorshift32
      state ^= state << 13;
      state ^= state >> 17;
      state ^= state << 5;
      return (state & 0xffffff) / double(0x1000000);
    }

    QString armName(HandPose::Side side, const char* part)
    {
      return QLatin1String(side == HandPose::Side::Left ? "l" : "r") + QLatin1String(part);
    }

    QQuaternion turnAt(BVHNode* node, int frame)
    {
      return HandPose::turnOf(node->frameData(frame).rotation(), node->channelOrder);
    }
  }

  QString moodName(Mood mood)
  {
    switch (mood)
    {
      case Mood::Firm: return QStringLiteral("firm");
      case Mood::Open: return QStringLiteral("open");
      case Mood::Relaxed: break;
    }
    return QStringLiteral("relaxed");
  }

  Mood moodOf(const QStringList& tags)
  {
    auto any = [&tags](std::initializer_list<const char*> words)
    {
      for (const char* word : words)
        if (tags.contains(QLatin1String(word), Qt::CaseInsensitive)) return true;
      return false;
    };
    if (any({"wave", "talk", "gesture"})) return Mood::Open;
    if (any({"fight", "weapon", "tool", "work", "climb", "run", "sport", "angry", "jump"})) return Mood::Firm;
    if (any({"dance", "happy", "emote", "music", "funny"})) return Mood::Open;
    return Mood::Relaxed;
  }

  quint32 seedOf(const QString& text)
  {
    quint32 hash = 2166136261u;
    for (const char byte : text.toUtf8())
    {
      hash ^= static_cast<quint8>(byte);
      hash *= 16777619u;
    }
    return hash ? hash : 1u;
  }

  std::vector<HandFrame> curves(const std::vector<double>& armSpeed, double fps, Mood mood, quint32 seed,
                                HandPose::Side side)
  {
    const int frames = static_cast<int>(armSpeed.size());
    std::vector<HandFrame> out(static_cast<size_t>(std::max(frames, 0)));
    if (frames < 2) return out;
    if (!(fps > 0.0)) fps = 30.0;
    const Style style = styleOf(mood);

    // the arm speed as a share of full speed, followed a moment late (an average that
    // forgets the past over `lag` seconds); run twice over the frames, so the start
    // already knows the end and a looping clip has no jump
    const double keep = std::exp(-1.0 / (fps * lag));
    std::vector<double> raw(static_cast<size_t>(frames), 0.0);
    for (int f = 1; f < frames; ++f)
    {
      const double speed = std::isfinite(armSpeed[size_t(f)]) ? armSpeed[size_t(f)] : 0.0;
      raw[size_t(f)] = std::clamp(speed / fullSpeed, 0.0, 1.5);
    }
    std::vector<double> late(static_cast<size_t>(frames), 0.0);
    double follow = 0.0;
    for (int pass = 0; pass < 2; ++pass)
      for (int f = 1; f < frames; ++f)
      {
        follow = keep * follow + (1.0 - keep) * raw[size_t(f)];
        late[size_t(f)] = follow;
      }

    // the slow life: two waves per finger that fit a whole number of times into the
    // animation (about one every four seconds and one every two and a half), so the
    // end meets the start; the phases come from the seed, the other hand gets others
    const double length = (frames - 1) / fps;
    const double slowWaves = std::max(1.0, std::round(length / 4.0));
    const double fastWaves = std::max(slowWaves + 1.0, std::round(length / 2.5));
    quint32 state = seed ^ (side == HandPose::Side::Left ? 0x9e3779b9u : 0x7f4a7c15u);
    if (!state) state = 1;
    double phaseSlow[HandPose::fingerCount];
    double phaseFast[HandPose::fingerCount];
    for (int finger = 0; finger < HandPose::fingerCount; ++finger)
    {
      phaseSlow[finger] = 2.0 * pi * unit(state);
      phaseFast[finger] = 2.0 * pi * unit(state);
    }

    for (int f = 1; f < frames; ++f)
    {
      const double share = std::clamp(late[size_t(f)], 0.0, 1.0);
      // a sudden arm move pulls the fingers a little straighter before they catch up
      const double sudden = std::clamp(raw[size_t(f)] - late[size_t(f)], -1.0, 1.0);
      const double t = (f - 1) / std::max(1.0, double(frames - 1));
      double wave[HandPose::fingerCount];
      for (int finger = 0; finger < HandPose::fingerCount; ++finger)
        wave[finger] = 0.6 * std::sin(2.0 * pi * slowWaves * t + phaseSlow[finger]) +
                       0.4 * std::sin(2.0 * pi * fastWaves * t + phaseFast[finger]);
      // neighbouring fingers move together a little (the ring finger follows the middle and pinky)
      wave[3] = 0.5 * wave[3] + 0.25 * wave[2] + 0.25 * wave[4];

      const double middle = style.base + style.gain * share - trail * sudden;
      HandFrame& frame = out[size_t(f)];
      for (int finger = 1; finger < HandPose::fingerCount; ++finger)
        frame.bend[size_t(finger)] = std::clamp(middle + cascade[finger] + style.life * wave[finger], bendMin, bendMax);
      frame.bend[0] = std::clamp(thumbShare * middle + style.life * wave[0], bendMin, bendMax);

      // spread: the mood's rest and speed, and a hand that closes past 40 percent
      // draws its fingers together (fully at 80 percent)
      double spread = style.spread + style.spreadGain * share;
      const double closing = std::clamp((frame.bend[2] - 40.0) / 40.0, 0.0, 1.0);
      spread += (spreadLow - spread) * closing;
      frame.spread = std::clamp(spread, spreadLow, spreadHigh);
    }
    return out;
  }

  std::vector<double> armSpeeds(Animation* anim, HandPose::Side side)
  {
    std::vector<double> speeds;
    if (!anim) return speeds;
    const int frames = anim->getNumberOfFrames();
    speeds.assign(static_cast<size_t>(std::max(frames, 0)), 0.0);
    const double fps = anim->fps() > 0 ? anim->fps() : 30.0;
    QList<BVHNode*> chain;
    for (const char* part : {"Shldr", "ForeArm", "Hand"})
      if (BVHNode* node = HandPose::node(anim, armName(side, part))) chain << node;
    if (chain.isEmpty()) return speeds;
    for (int f = 2; f < frames; ++f)
    {
      double degrees = 0.0;
      for (BVHNode* node : chain) degrees += MathUtil::angleRadians(turnAt(node, f - 1), turnAt(node, f)) * 180.0 / pi;
      speeds[size_t(f)] = degrees * fps;
    }
    // frame 1 comes after the reference pose, not after a moving frame: it gets frame 2's speed
    if (frames > 2) speeds[1] = speeds[2];
    return speeds;
  }

  bool hasFingerMotion(Animation* anim)
  {
    if (!anim) return false;
    for (HandPose::Side side : {HandPose::Side::Left, HandPose::Side::Right})
      for (int i = 0; i < HandPose::jointCount; ++i)
        if (BVHNode* node = HandPose::node(anim, HandPose::jointName(side, i)))
          for (int key : node->keyframeList())
            if (key > 0) return true;
    return false;
  }

  std::vector<int> keyFrames(int frameCount, double fps)
  {
    std::vector<int> frames;
    if (frameCount < 2) return frames;
    if (!(fps > 0.0)) fps = 30.0;
    const int step = std::max(1, static_cast<int>(std::lround(fps / 6.0)));
    for (int f = 1; f < frameCount; f += step) frames.push_back(f);
    if (frames.back() != frameCount - 1) frames.push_back(frameCount - 1);
    return frames;
  }

  Result apply(Animation* anim, const HandPose::Preset& closed, Mood mood, quint32 seed)
  {
    Result result;
    result.mood = mood;
    if (!anim) { result.error = QStringLiteral("No animation is open."); return result; }
    const int frames = anim->getNumberOfFrames();
    if (frames < 2) { result.error = QStringLiteral("The animation has only one frame."); return result; }
    const double fps = anim->fps() > 0 ? anim->fps() : 30.0;
    const std::vector<int> keys = keyFrames(frames, fps);

    bool anyJoint = false;
    for (HandPose::Side side : {HandPose::Side::Left, HandPose::Side::Right})
    {
      const std::vector<HandFrame> hand = curves(armSpeeds(anim, side), fps, mood, seed, side);
      const HandPose::SpreadAxes axes = HandAxes::spreadAxes(anim, side);
      const HandPose::Hand& full = closed.hand(side);

      // the 15 joints' angles at each key frame
      std::vector<HandPose::Hand> poses;
      poses.reserve(keys.size());
      for (int f : keys)
      {
        HandPose::Hand pose = HandPose::openHand();
        const HandFrame& at = hand[size_t(f)];
        for (int finger = 0; finger < HandPose::fingerCount; ++finger)
          for (int part = 0; part < HandPose::partCount; ++part)
          {
            const int row = finger * HandPose::partCount + part;
            pose[size_t(row)] = HandPose::blend(full[size_t(row)], at.bend[size_t(finger)] / 100.0);
          }
        if (HandPose::knows(axes)) pose = HandPose::withSpread(pose, axes, at.spread);
        poses.push_back(pose);
      }

      for (int row = 0; row < HandPose::jointCount; ++row)
      {
        BVHNode* node = HandPose::node(anim, HandPose::jointName(side, row));
        if (!node) continue;
        anyJoint = true;
        QMap<int, FrameData> map;
        // frame 0 (the reference pose) keeps what it had
        const FrameData first = node->frameData(0);
        map.insert(0, FrameData(0, first.position(), first.rotation()));
        for (size_t k = 0; k < keys.size(); ++k)
        {
          const int f = keys[k];
          map.insert(f, FrameData(f, node->frameData(f).position(), poses[k][size_t(row)]));
          ++result.keys;
        }
        node->setKeyframeMap(map);
        emit anim->redrawTrack(anim->getPartIndex(node));
      }
    }
    if (!anyJoint)
    {
      result.keys = 0;
      result.error = QStringLiteral("This figure has no finger joints.");
      return result;
    }
    result.frames = static_cast<int>(keys.size());
    anim->setDirty(true);
    emit anim->frameChanged();
    return result;
  }

  Result apply(Animation* anim, Mood mood, quint32 seed)
  {
    const QVector<HandPose::Preset>& presets = HandAxes::presets();
    const int closed = HandPose::presetIndex(presets, QLatin1String(HandPose::closedPreset));
    if (closed < 0)
    {
      Result result;
      result.mood = mood;
      result.error = QStringLiteral("The finger poses could not be read.");
      return result;
    }
    return apply(anim, presets[closed], mood, seed);
  }
}
