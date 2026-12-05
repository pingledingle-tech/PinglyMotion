/*
 * PinglyMotion - BPM help for dances (WP-23): the beat grid
 *
 * A dance is made to music with a steady tempo, counted in beats per minute
 * (BPM). The beat grid turns that tempo into frames, so the timeline can draw
 * a line on each beat and keys can land on the beat without counting frames:
 *
 *  - Edit > Beat grid... sets the tempo (typed, or tapped with the music), the
 *    beats in a bar and the frame of the first beat (src/beatgriddialog.h);
 *  - the timeline draws a thin line on each beat and a thicker one at the
 *    start of each bar (src/timeline.cpp), and a dragged key snaps to the
 *    nearest beat while "Keys snap to the beat" is on (Alt places it freely);
 *  - Edit > Put keys on the beat moves every key to its nearest beat
 *    (BeatGrid::putKeysOnBeat, one step for Undo).
 *
 * The grid is kept with the animation in the "extensions" object of its
 * .dingle file under "pinglymotion.beatGrid" (docs/DINGLE_FORMAT.md): a BVH
 * file cannot keep it.
 *
 * Frames are counted from 0 here, as Animation counts them. Frame 0 is
 * Second Life's reference frame (the start pose, "frame 1" on screen), so the
 * first beat is on frame 1 ("frame 2" on screen) unless the user moves it.
 * A beat that falls between two frames goes to the nearest frame: at 30
 * frames a second and 128 beats a minute the beats are 14 and 15 frames apart
 * in turn, and they never drift away from the music.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#ifndef BEATGRID_H
#define BEATGRID_H

#include <QCoreApplication>
#include <QJsonObject>
#include <QString>
#include <QVector>

class Animation;

namespace BeatGrid
{
  inline constexpr const char* context = "BeatGrid";
  // the key in the .dingle file's "extensions" object
  inline constexpr const char* extensionKey = "pinglymotion.beatGrid";

  // what the dialog and the file accept
  inline constexpr double minBpm = 20.0;
  inline constexpr double maxBpm = 300.0;
  inline constexpr double defaultBpm = 120.0;
  inline constexpr int maxBeatsPerBar = 16;
  inline constexpr int defaultBeatsPerBar = 4;
  // tap tempo: the last taps count, a pause longer than this starts again
  inline constexpr int maxTaps = 8;
  inline constexpr qint64 tapPauseMs = 2000;

  struct Grid
  {
    // 0 is off: no lines, no snapping
    double bpm = 0.0;
    // the frame of the first beat (0-based; 1 is the first frame after the reference frame)
    int firstBeat = 1;
    int beatsPerBar = defaultBeatsPerBar;
    // a dragged key lands on the nearest beat
    bool snap = true;
    bool on() const { return bpm >= minBpm && bpm <= maxBpm; }
    bool operator==(const Grid& o) const
    {
      return bpm == o.bpm && firstBeat == o.firstBeat && beatsPerBar == o.beatsPerBar && snap == o.snap;
    }
    bool operator!=(const Grid& o) const { return !(*this == o); }
  };

  // read from an animation's extensions; a missing or broken entry is an off grid
  Grid fromExtensions(const QJsonObject& extensions);
  // the extensions with this grid in them (an off grid takes the entry away);
  // everything else in the object stays as it was
  QJsonObject withGrid(QJsonObject extensions, const Grid& grid);
  // the animation's grid (an off grid without an animation)
  Grid of(Animation* anim);

  // frames in one beat at this frame rate (0 when the grid is off or fps is not positive)
  double framesPerBeat(double bpm, int fps);
  // the frame of beat number index (0 is the first beat), rounded to the nearest frame
  int beatFrame(const Grid& grid, int fps, int index);
  // every beat frame from the first beat up to frames-1, in order; empty when off
  QVector<int> beatFrames(const Grid& grid, int fps, int frames);
  // true when beat number index (counted in beatFrames' order) starts a bar
  bool startsBar(const Grid& grid, int index);
  // the beat frame nearest to frame, within firstBeat..frames-1; frame itself when off
  int nearestBeat(const Grid& grid, int fps, int frame, int frames);
  // beats per minute from tap times in milliseconds (oldest first): the average
  // gap of the last maxTaps taps after the last pause; 0 with fewer than two
  double bpmFromTaps(const QVector<qint64>& tapsMs);

  // Edit > Put keys on the beat: every key of every joint between the first and
  // the last frame moves to its nearest beat. When several keys of one joint
  // want the same beat, the nearest one moves and the others stay where they
  // are, so the keys keep their order; a key already on a beat stays. The first
  // and the last frame never move.
  struct Outcome
  {
    int moved = 0;
    int stayed = 0;   // their beat already has (or gets) another key of that joint
    bool gridOff = false;
    bool changed() const { return moved > 0; }
  };
  Outcome putKeysOnBeat(Animation* anim, const Grid& grid);

  // texts (one table for the window, the dialog and tests/beatgrid)
  QString tr(const char* source);
  inline constexpr const char* gridOff = QT_TRANSLATE_NOOP("BeatGrid", "Turn on the beat grid first: Edit > Beat grid...");
  inline constexpr const char* noKeys = QT_TRANSLATE_NOOP("BeatGrid", "All keys are already on the beat.");
  // the status line after Put keys on the beat
  QString message(const Outcome& outcome);
  // the status line after the dialog: "Beat grid on: 120 BPM, one beat is 15 frames." or "Beat grid off."
  QString gridMessage(const Grid& grid, int fps);
  // why Edit > Put keys on the beat cannot be used now, empty when it can
  QString putBlocked(bool animationOpen, bool playing, bool gridOn);
}

#endif
