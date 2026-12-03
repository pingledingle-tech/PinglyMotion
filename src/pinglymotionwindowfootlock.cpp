/*
 * PinglyMotion - the window side of foot lock (WP-12, src/footlockopen.h)
 *
 * Edit > Keep the feet still holds every foot that stands on the floor in the
 * open animation, as one step that Undo takes back. The status line says
 * what happened. The import window has the same lock as a clean-up choice
 * (src/importoptions.h).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QApplication>
#include <QStatusBar>

#include "animation.h"
#include "animationview.h"
#include "footlockopen.h"
#include "pinglymotionwindow.h"
#include "scene.h"
#include "timeline.h"
#include "ui_pinglymotionwindow.h"
#include "undohistory.h"

void PinglyMotionWindow::keepFeetStillFromMenu()
{
  Animation* anim=scene ? scene->getAnimation() : nullptr;
  if(m_empty || !anim || playstate!=PLAYSTATE_STOPPED) return;
  // one step for Undo: what was changed before this is its own step
  if(m_undo) m_undo->recordPending();
  QApplication::setOverrideCursor(Qt::WaitCursor);
  const FootLockOpen::Outcome outcome=FootLockOpen::apply(*scene->bvh(),anim,FootLock::programLimits());
  QApplication::restoreOverrideCursor();
  if(outcome.changed())
  {
    updateInputs();
    updateKeyBtn();
    timeline->repaint();
    ui->animationView->update();
  }
  statusBar()->showMessage(FootLockOpen::message(outcome),8000);
}
