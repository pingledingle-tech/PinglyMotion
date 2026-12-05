/*
 * PinglyMotion - BPM help for dances (WP-23): the beat grid (src/beatgrid.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "beatgrid.h"

#include <QJsonValue>
#include <QLocale>
#include <QMap>

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "animation.h"
#include "bvhnode.h"
#include "constants.h"
#include "menuspec.h"

namespace
{
  // a whole number inside the range, or the fallback
  int wholeNumber(const QJsonValue& value, int low, int high, int fallback)
  {
    if (!value.isDouble()) return fallback;
    const double d = value.toDouble();
    if (d != std::floor(d) || d < low || d > high) return fallback;
    return int(d);
  }
}

QString BeatGrid::tr(const char* source)
{
  return QCoreApplication::translate(context, source);
}

BeatGrid::Grid BeatGrid::fromExtensions(const QJsonObject& extensions)
{
  Grid grid;
  const QJsonValue value = extensions.value(QLatin1String(extensionKey));
  if (!value.isObject()) return grid;
  const QJsonObject o = value.toObject();
  const QJsonValue bpm = o.value(QLatin1String("bpm"));
  if (!bpm.isDouble()) return grid;
  const double b = bpm.toDouble();
  if (!std::isfinite(b) || b < minBpm || b > maxBpm) return grid;
  grid.bpm = b;
  grid.firstBeat = wholeNumber(o.value(QLatin1String("firstBeat")), 0, 1000000, 1);
  grid.beatsPerBar = wholeNumber(o.value(QLatin1String("beatsPerBar")), 1, maxBeatsPerBar, defaultBeatsPerBar);
  const QJsonValue snap = o.value(QLatin1String("snap"));
  grid.snap = snap.isBool() ? snap.toBool() : true;
  return grid;
}

QJsonObject BeatGrid::withGrid(QJsonObject extensions, const Grid& grid)
{
  if (!grid.on())
  {
    extensions.remove(QLatin1String(extensionKey));
    return extensions;
  }
  QJsonObject o;
  o.insert(QLatin1String("bpm"), grid.bpm);
  o.insert(QLatin1String("firstBeat"), std::max(0, grid.firstBeat));
  o.insert(QLatin1String("beatsPerBar"), std::clamp(grid.beatsPerBar, 1, maxBeatsPerBar));
  o.insert(QLatin1String("snap"), grid.snap);
  extensions.insert(QLatin1String(extensionKey), o);
  return extensions;
}

BeatGrid::Grid BeatGrid::of(Animation* anim)
{
  return anim ? fromExtensions(anim->extensions()) : Grid();
}

double BeatGrid::framesPerBeat(double bpm, int fps)
{
  if (fps <= 0 || bpm < minBpm || bpm > maxBpm) return 0.0;
  return 60.0 * double(fps) / bpm;
}

int BeatGrid::beatFrame(const Grid& grid, int fps, int index)
{
  return grid.firstBeat + int(std::lround(double(index) * framesPerBeat(grid.bpm, fps)));
}

QVector<int> BeatGrid::beatFrames(const Grid& grid, int fps, int frames)
{
  QVector<int> beats;
  if (!grid.on() || framesPerBeat(grid.bpm, fps) <= 0.0) return beats;
  for (int i = 0;; i++)
  {
    const int f = beatFrame(grid, fps, i);
    if (f >= frames) break;
    beats.append(f);
  }
  return beats;
}

bool BeatGrid::startsBar(const Grid& grid, int index)
{
  return index % std::max(1, grid.beatsPerBar) == 0;
}

int BeatGrid::nearestBeat(const Grid& grid, int fps, int frame, int frames)
{
  const double step = framesPerBeat(grid.bpm, fps);
  if (!grid.on() || step <= 0.0 || frames <= 0) return frame;
  if (grid.firstBeat >= frames) return frame;
  if (frame <= grid.firstBeat) return grid.firstBeat;
  // the beats on either side of frame; the nearer one wins (the earlier one on a tie)
  const int index = int(std::floor(double(frame - grid.firstBeat) / step));
  int best = beatFrame(grid, fps, index);
  for (int i : {index - 1, index + 1, index + 2})
  {
    if (i < 0) continue;
    const int f = beatFrame(grid, fps, i);
    if (f >= frames) continue;
    if (std::abs(f - frame) < std::abs(best - frame) || (std::abs(f - frame) == std::abs(best - frame) && f < best)) best = f;
  }
  if (best >= frames) best = beatFrame(grid, fps, std::max(0, index - 1));
  return best;
}

double BeatGrid::bpmFromTaps(const QVector<qint64>& tapsMs)
{
  // only the taps after the last pause, at most maxTaps of them
  int start = 0;
  for (int i = 1; i < tapsMs.size(); i++)
    if (tapsMs[i] - tapsMs[i - 1] > tapPauseMs || tapsMs[i] <= tapsMs[i - 1]) start = i;
  start = std::max(start, int(tapsMs.size()) - maxTaps);
  const int taps = int(tapsMs.size()) - start;
  if (taps < 2) return 0.0;
  const double gap = double(tapsMs.last() - tapsMs[start]) / double(taps - 1);
  if (gap <= 0.0) return 0.0;
  const double bpm = std::round(600000.0 / gap) / 10.0;
  return std::clamp(bpm, minBpm, maxBpm);
}

BeatGrid::Outcome BeatGrid::putKeysOnBeat(Animation* anim, const Grid& grid)
{
  Outcome outcome;
  if (!anim) return outcome;
  if (!grid.on())
  {
    outcome.gridOff = true;
    return outcome;
  }
  const int frames = anim->getNumberOfFrames();
  const int fps = anim->fps();
  const int frameBefore = anim->getFrame();
  for (int track = 0; track < Constants::numParts(); track++)
  {
    BVHNode* joint = anim->getNode(track);
    if (!joint) continue;
    // the keys of this joint that are not on a beat yet, by the beat they want
    QMap<int, QList<int>> wanted;
    QMap<int, bool> beatTaken;
    for (int key : joint->keyframeList())
    {
      if (key <= 0 || key >= frames - 1) continue;
      const int beat = nearestBeat(grid, fps, key, frames);
      if (beat == key) beatTaken[beat] = true;
      else wanted[beat].append(key);
    }
    for (auto it = wanted.cbegin(); it != wanted.cend(); ++it)
    {
      const int beat = it.key();
      QList<int> keys = it.value();
      // the first and the last frame always keep their own key
      if (beatTaken.value(beat) || beat <= 0 || beat >= frames - 1 || anim->isKeyFrame(track, beat))
      {
        outcome.stayed += int(keys.size());
        continue;
      }
      // the nearest key moves (the earlier one on a tie), the others stay
      std::sort(keys.begin(), keys.end(), [beat](int a, int b)
      {
        const int da = std::abs(a - beat), db = std::abs(b - beat);
        return da != db ? da < db : a < b;
      });
      anim->moveKeyFrame(track, keys.first(), beat);
      outcome.moved++;
      outcome.stayed += int(keys.size()) - 1;
    }
  }
  anim->setFrame(frameBefore);
  return outcome;
}

QString BeatGrid::message(const Outcome& outcome)
{
  if (outcome.gridOff) return tr(gridOff);
  if (outcome.moved == 0 && outcome.stayed == 0) return tr(noKeys);
  QString text = outcome.moved == 1 ? tr(QT_TRANSLATE_NOOP("BeatGrid", "1 key moved onto the beat."))
                                     : tr(QT_TRANSLATE_NOOP("BeatGrid", "%1 keys moved onto the beat.")).arg(outcome.moved);
  if (outcome.stayed > 0)
    text += QLatin1Char(' ') + (outcome.stayed == 1
                                  ? tr(QT_TRANSLATE_NOOP("BeatGrid", "1 key stayed: another key is already on its beat."))
                                  : tr(QT_TRANSLATE_NOOP("BeatGrid", "%1 keys stayed: another key is already on their beat.")).arg(outcome.stayed));
  if (outcome.moved > 0)
    text += QLatin1Char(' ') + tr(QT_TRANSLATE_NOOP("BeatGrid", "Undo takes it back."));
  return text;
}

QString BeatGrid::gridMessage(const Grid& grid, int fps)
{
  if (!grid.on()) return tr(QT_TRANSLATE_NOOP("BeatGrid", "Beat grid off."));
  const double step = framesPerBeat(grid.bpm, fps);
  return tr(QT_TRANSLATE_NOOP("BeatGrid", "Beat grid on: %1 BPM, one beat is %2 frames."))
    .arg(QLocale().toString(grid.bpm, 'g', 4), QLocale().toString(step, 'f', step == std::floor(step) ? 0 : 1));
}

QString BeatGrid::putBlocked(bool animationOpen, bool playing, bool gridOn)
{
  if (!animationOpen) return QCoreApplication::translate("MenuSpec", MenuSpec::openFirst);
  if (playing) return QCoreApplication::translate("MenuSpec", MenuSpec::setKeyStopPlaying);
  if (!gridOn) return tr(gridOff);
  return QString();
}
