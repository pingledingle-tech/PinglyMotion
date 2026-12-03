/*
 * PinglyMotion - the window side of the two-way Aurora link (WP-13)
 *
 * Edit > Take the pose from Aurora asks Aurora (our own fork) for the pose
 * the user made in its Poser and puts it on this frame as one step that Undo
 * takes back (src/aurorapose.h). Start and Stop are followed in Aurora
 * through PinglyMotionWindow::setPlaystate() (src/auroralink.h, "anim").
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QStatusBar>

#include <algorithm>

#include "animation.h"
#include "animationview.h"
#include "auroralink.h"
#include "aurorapose.h"
#include "pinglymotionwindow.h"
#include "scene.h"
#include "timeline.h"
#include "ui_pinglymotionwindow.h"
#include "undohistory.h"

void PinglyMotionWindow::poseFromAuroraFromMenu()
{
  if(!m_poseFromAuroraAction || !m_poseFromAuroraAction->isEnabled() || !m_auroraLink) return;
  m_auroraLink->requestPose();
  statusBar()->showMessage(tr("Asking Aurora for the pose..."),5000);
}

void PinglyMotionWindow::poseFromAuroraReceived(const QByteArray& bvh)
{
  Animation* anim=scene ? scene->getAnimation() : nullptr;
  // the answer may come after the window changed: the same rules as the menu item
  if(m_empty || !anim || playstate!=PLAYSTATE_STOPPED || protect) return;
  const AuroraPose::Pose pose=AuroraPose::fromBvh(bvh);
  if(!pose.ok())
  {
    statusBar()->showMessage(pose.error,8000);
    return;
  }
  // one step for Undo: what was changed before this is its own step
  if(m_undo) m_undo->recordPending();
  const AuroraPose::Outcome outcome=AuroraPose::apply(anim,pose);
  if(outcome.changed>0)
  {
    updateInputs();
    updateKeyBtn();
    timeline->repaint();
    ui->animationView->update();
  }
  statusBar()->showMessage(AuroraPose::message(outcome),8000);
}

double PinglyMotionWindow::auroraPlaybackSeconds()
{
  Animation* anim=scene ? scene->getAnimation() : nullptr;
  if(!anim || anim->fps()<=0) return 0.0;
  // frame 1 is the first frame Second Life plays; frame 0 is the reference
  return std::max(0,anim->getFrame()-1)/double(anim->fps());
}
