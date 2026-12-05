/*
 * PinglyMotion - the window side of two figures held together (WP-19,
 * src/figureholddialog.h, src/figureholdopen.h)
 *
 * Edit > Hold a hand on the other figure... is shown in Expert mode, where a
 * second figure can be added (docs/UX_DECISIONS.md 6m). It is greyed with
 * its reason without two figures or while playing. The window asks for the
 * hand, the joint, where and the frames; the active figure's arm then gets
 * the hold as one step that Undo takes back, and the status line says how
 * many frames were held and how many were out of reach. The other figure is
 * never changed.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QApplication>
#include <QStatusBar>

#include "animation.h"
#include "animationview.h"
#include "figureholddialog.h"
#include "figureholdopen.h"
#include "figures.h"
#include "footlock.h"
#include "pinglymotionwindow.h"
#include "scene.h"
#include "timeline.h"
#include "ui_pinglymotionwindow.h"
#include "undohistory.h"
#include "usersettings.h"

void PinglyMotionWindow::updateHoldHandAction()
{
  if(!m_holdHandAction) return;
  const QString why=FigureHoldSpec::blocked(!m_empty,animationIds.count(),playstate!=PLAYSTATE_STOPPED);
  m_holdHandAction->setVisible(UserSettings::expertMode());
  m_holdHandAction->setEnabled(why.isEmpty());
  m_holdHandAction->setToolTip(why);
  m_holdHandAction->setStatusTip(why);
}

void PinglyMotionWindow::holdHandFromMenu()
{
  Animation* held=scene ? scene->getAnimation() : nullptr;
  const QString why=FigureHoldSpec::blocked(!m_empty && held,animationIds.count(),playstate!=PLAYSTATE_STOPPED);
  if(!UserSettings::expertMode() || !why.isEmpty())
  {
    if(!why.isEmpty()) statusBar()->showMessage(why,5000);
    return;
  }
  Animation* other=nullptr;
  for(Animation* anim : animationIds)
    if(anim!=held) { other=anim; break; }
  if(!other) return;

  FigureHoldDialog dialog(held->getNumberOfFrames(),held->getFrame(),this);
  if(dialog.exec()!=QDialog::Accepted) return;
  FigureHold::Options options=dialog.options();
  options.held=FigureHoldOpen::placementOf(held,FigureSpec::placeOffset(m_figurePlace.value(held,0)));
  options.other=FigureHoldOpen::placementOf(other,FigureSpec::placeOffset(m_figurePlace.value(other,0)));
  options.limits=FootLock::programLimits();

  // one step for Undo: what was changed before this is its own step
  if(m_undo) m_undo->recordPending();
  QApplication::setOverrideCursor(Qt::WaitCursor);
  const FigureHoldOpen::Outcome outcome=FigureHoldOpen::apply(*scene->bvh(),held,other,options);
  QApplication::restoreOverrideCursor();
  if(outcome.changed())
  {
    updateInputs();
    updateKeyBtn();
    timeline->repaint();
    ui->animationView->update();
  }
  statusBar()->showMessage(FigureHoldOpen::message(outcome),10000);
}
