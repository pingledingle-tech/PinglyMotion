/*
 * PinglyMotion - the window side of BPM help for dances (WP-23, src/beatgrid.h)
 *
 * Edit > Beat grid... opens the small window (src/beatgriddialog.h) and keeps
 * the chosen grid with the animation (its .dingle "extensions", so Save keeps
 * it and the file is marked as changed). Edit > Put keys on the beat moves
 * every key to its nearest beat as one step that Undo takes back. The status
 * line says what happened.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QApplication>
#include <QStatusBar>

#include "animation.h"
#include "animationview.h"
#include "beatgrid.h"
#include "beatgriddialog.h"
#include "pinglymotionwindow.h"
#include "scene.h"
#include "timeline.h"
#include "ui_pinglymotionwindow.h"
#include "undohistory.h"

void PinglyMotionWindow::beatGridFromMenu()
{
  Animation* anim=scene ? scene->getAnimation() : nullptr;
  if(m_empty || !anim) return;
  const BeatGrid::Grid before=BeatGrid::of(anim);
  BeatGridDialog dialog(before,anim->fps(),anim->getNumberOfFrames(),this);
  if(dialog.exec()!=QDialog::Accepted) return;
  const BeatGrid::Grid grid=dialog.grid();
  if(grid!=before)
  {
    anim->setExtensions(BeatGrid::withGrid(anim->extensions(),grid));
    // Save keeps it (in a .dingle file), so the file has unsaved changes now
    anim->setDirty(true);
    timeline->beatGridChanged();
  }
  updateEditActions();
  statusBar()->showMessage(BeatGrid::gridMessage(grid,anim->fps()),8000);
}

void PinglyMotionWindow::putKeysOnBeatFromMenu()
{
  Animation* anim=scene ? scene->getAnimation() : nullptr;
  const BeatGrid::Grid grid=BeatGrid::of(anim);
  const QString why=BeatGrid::putBlocked(!m_empty && anim,playstate!=PLAYSTATE_STOPPED,grid.on());
  if(!why.isEmpty())
  {
    statusBar()->showMessage(why,5000);
    return;
  }
  // one step for Undo: what was changed before this is its own step
  if(m_undo) m_undo->recordPending();
  QApplication::setOverrideCursor(Qt::WaitCursor);
  const BeatGrid::Outcome outcome=BeatGrid::putKeysOnBeat(anim,grid);
  QApplication::restoreOverrideCursor();
  if(outcome.changed())
  {
    updateInputs();
    updateKeyBtn();
    timeline->beatGridChanged();
    ui->animationView->update();
  }
  statusBar()->showMessage(BeatGrid::message(outcome),8000);
}
