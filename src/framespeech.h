/*
 * PinglyMotion
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef FRAMESPEECH_H
#define FRAMESPEECH_H

// What a screen reader hears about the current frame (audit 18 Dec 2026). The play row showed only
// a bare number; now the frame label and the frame slider are named "Frame 3 of 30", and stepping
// through a stopped animation is said out loud (Qt 6.8 and newer). Never while playing, that would
// talk over everything, and not while the slider is dragged or has the focus: it says its own value
// then. Kept apart from the window so tests/framespeech can run it with real widgets.

#include <QAbstractSlider>
#include <QAccessible>
#include <QCoreApplication>
#include <QLabel>

namespace FrameSpeech
{
  // frame counts from 0 here, the user sees it from 1
  inline QString text(int frame, int frames)
  {
    return QCoreApplication::translate("PinglyMotionWindow", "Frame %1 of %2").arg(frame + 1).arg(frames);
  }

  // names the label and the slider after the slider's frame; true when it was also said out loud
  inline bool update(QLabel* label, QAbstractSlider* slider, int frames, bool stopped)
  {
    const QString spoken = text(slider->value(), frames);
    label->setAccessibleName(spoken);
    slider->setAccessibleName(spoken);
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    if (stopped && QAccessible::isActive() && !slider->isSliderDown() && !slider->hasFocus())
    {
      QAccessibleAnnouncementEvent announcement(label, spoken);
      QAccessible::updateAccessibility(&announcement);
      return true;
    }
#else
    Q_UNUSED(stopped)
#endif
    return false;
  }
}

#endif
