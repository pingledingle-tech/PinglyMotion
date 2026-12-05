/*
 * PinglyMotion - the window side of the two-way Aurora link (WP-13)
 *
 * Edit > Take the pose from Aurora asks Aurora (our own fork) for the pose
 * the user made in its Poser and puts it on this frame as one step that Undo
 * takes back (src/aurorapose.h). Start and Stop are followed in Aurora
 * through PinglyMotionWindow::setPlaystate() (src/auroralink.h, "anim").
 *
 * Joints on and off (WP-21): while the live link is on, the Selected joint
 * panel's section "On your avatar in Aurora" leaves joints out of what goes to
 * Aurora (src/aurorajoints.h), so the animation playing there moves them. The
 * choice lasts until PinglyMotion closes and is not saved in the file.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QStatusBar>

#include <algorithm>

#include "animation.h"
#include "animationview.h"
#include "auroralink.h"
#include "aurorajoints.h"
#include "aurorapose.h"
#include "jointlist.h"
#include "pinglymotionwindow.h"
#include "scene.h"
#include "selectedjointpanel.h"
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

QStringList PinglyMotionWindow::auroraJointNames() const
{
  QStringList names;
  for(const QString& name : ui->animationView->partNames())
    if(!name.isEmpty() && name!=QLatin1String("Site") && !names.contains(name)) names<<name;
  return names;
}

// the section follows the link, the picked joint and why nothing can change now;
// the Joints list marks the joints that are off
void PinglyMotionWindow::refreshAuroraJoints()
{
  if(!m_selectedJoint) return;
  SelectedJointPanel::Aurora state;
  state.on=m_auroraAction && m_auroraAction->isChecked();
  state.shown=!(currentPart && m_auroraLeftOut.contains(currentPart->name()));
  const QStringList names=auroraJointNames();
  for(const QString& name : names)
    if(m_auroraLeftOut.contains(name)) state.leftOut++;
  if(playstate!=PLAYSTATE_STOPPED) state.blocked=jointBlockedReason();
  m_selectedJoint->setAurora(state);
}

void PinglyMotionWindow::setAuroraJointShown(bool shown)
{
  if(!currentPart || playstate!=PLAYSTATE_STOPPED) { refreshAuroraJoints(); return; }
  const QString name=currentPart->name();
  if(shown) m_auroraLeftOut.remove(name);
  else m_auroraLeftOut.insert(name);
  refreshAuroraJoints();
  fillJointTable();
  statusBar()->showMessage(SelectedJointSpec::tr2(shown ? SelectedJointSpec::auroraOnDone : SelectedJointSpec::auroraOffDone)
                             .arg(jointDisplayName(name)),5000);
}

void PinglyMotionWindow::auroraOnlyLimb()
{
  if(!currentPart || playstate!=PLAYSTATE_STOPPED) { refreshAuroraJoints(); return; }
  const QStringList limb=AuroraJoints::limb(currentPart);
  m_auroraLeftOut.clear();
  for(const QString& name : auroraJointNames())
    if(!limb.contains(name)) m_auroraLeftOut.insert(name);
  refreshAuroraJoints();
  fillJointTable();
  statusBar()->showMessage(SelectedJointSpec::tr2(SelectedJointSpec::auroraOnlyDone).arg(jointDisplayName(currentPart->name())),5000);
}

void PinglyMotionWindow::auroraAllJoints()
{
  if(playstate!=PLAYSTATE_STOPPED) { refreshAuroraJoints(); return; }
  m_auroraLeftOut.clear();
  refreshAuroraJoints();
  fillJointTable();
  statusBar()->showMessage(SelectedJointSpec::tr2(SelectedJointSpec::auroraAllDone),5000);
}
