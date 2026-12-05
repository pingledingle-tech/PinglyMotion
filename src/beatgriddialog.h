/*
 * PinglyMotion - Edit > Beat grid... (WP-23, src/beatgrid.h)
 *
 * The small window that sets the beat grid of the open animation:
 *
 *  - Show beats on the timeline (the grid is on or off);
 *  - Beats per minute, typed, or found by pressing Tap the beat with the music
 *    (four taps or more; a pause of two seconds starts again);
 *  - Beats in a bar (4 for most dance music, 3 for a waltz);
 *  - First beat at frame, counted from 1 as the timeline counts (frame 1 is
 *    the start pose, so the first beat is on frame 2 unless moved);
 *  - Keys snap to the beat (a dragged key lands on the nearest beat).
 *
 * A line under them says how many frames one beat and one bar are at the
 * animation's frame rate. Colours, sizes and buttons follow
 * docs/DESIGN_SYSTEM.md (theme tokens). The window changes nothing itself:
 * the main window reads grid() (src/pinglymotionwindowbeat.cpp).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#ifndef BEATGRIDDIALOG_H
#define BEATGRIDDIALOG_H

#include <QDialog>
#include <QElapsedTimer>
#include <QVector>

#include "beatgrid.h"

class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QSpinBox;

namespace BeatGridSpec
{
  inline constexpr const char* context = "BeatGridSpec";
  inline constexpr const char* title = QT_TRANSLATE_NOOP("BeatGridSpec", "Beat grid");
  inline constexpr const char* line = QT_TRANSLATE_NOOP("BeatGridSpec", "Set the tempo of the music. The timeline shows each beat, and keys can snap to it.");
  inline constexpr const char* show = QT_TRANSLATE_NOOP("BeatGridSpec", "Show beats on the timeline");
  inline constexpr const char* bpm = QT_TRANSLATE_NOOP("BeatGridSpec", "Beats per minute");
  inline constexpr const char* tap = QT_TRANSLATE_NOOP("BeatGridSpec", "Tap the beat");
  inline constexpr const char* tapLine = QT_TRANSLATE_NOOP("BeatGridSpec", "Play the music and press Tap the beat with it, four times or more.");
  inline constexpr const char* beatsPerBar = QT_TRANSLATE_NOOP("BeatGridSpec", "Beats in a bar");
  inline constexpr const char* firstBeat = QT_TRANSLATE_NOOP("BeatGridSpec", "First beat at frame");
  inline constexpr const char* snap = QT_TRANSLATE_NOOP("BeatGridSpec", "Keys snap to the beat");
  inline constexpr const char* snapLine = QT_TRANSLATE_NOOP("BeatGridSpec", "A key you drag lands on the nearest beat. Hold Alt to place it freely.");
  inline constexpr const char* cancel = QT_TRANSLATE_NOOP("BeatGridSpec", "Cancel");
  inline constexpr const char* use = QT_TRANSLATE_NOOP("BeatGridSpec", "Use this grid");
  QString tr(const char* source);
  // "One beat is 15 frames at 30 frames a second. A bar is 60 frames."
  QString sizeLine(const BeatGrid::Grid& grid, int fps);
}

class BeatGridDialog : public QDialog
{
  Q_OBJECT
  public:
    // grid: the animation's grid now (an off grid opens with 120 BPM ready);
    // fps and frames: the animation's frame rate and length
    BeatGridDialog(const BeatGrid::Grid& grid, int fps, int frames, QWidget* parent = nullptr);
    // the grid as chosen (off when Show beats on the timeline is off)
    BeatGrid::Grid grid() const;
    // a tap at this time in milliseconds (Tap the beat uses the dialog's own clock)
    void tap(qint64 ms);

    QCheckBox* showBox() const { return m_show; }
    QDoubleSpinBox* bpmBox() const { return m_bpm; }
    QPushButton* tapButton() const { return m_tap; }
    QSpinBox* beatsPerBarBox() const { return m_beatsPerBar; }
    QSpinBox* firstBeatBox() const { return m_firstBeat; }
    QCheckBox* snapBox() const { return m_snap; }
    QLabel* sizeLabel() const { return m_size; }
    QPushButton* useButton() const { return m_use; }
    QPushButton* cancelButton() const { return m_cancel; }

  private:
    void updateState();
    int m_fps = 0;
    QVector<qint64> m_taps;
    QElapsedTimer m_clock;
    QCheckBox* m_show = nullptr;
    QDoubleSpinBox* m_bpm = nullptr;
    QPushButton* m_tap = nullptr;
    QSpinBox* m_beatsPerBar = nullptr;
    QSpinBox* m_firstBeat = nullptr;
    QCheckBox* m_snap = nullptr;
    QLabel* m_size = nullptr;
    QPushButton* m_use = nullptr;
    QPushButton* m_cancel = nullptr;
};

#endif
