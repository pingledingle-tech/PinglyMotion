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
 * Body shape (WP-26): View > Body > Take the body shape from Aurora asks Aurora
 * (our own fork, "shape-read") for the shape of the user's own avatar; Open a
 * shape file... reads the same text from a file a viewer saved with Appearance
 * to XML. The figure gets that shape's bone lengths and sizes (src/bodyshape.h)
 * until Default body shape; the animation does not change. Part 2: the body
 * measuring commands of the control API use the same shape (bodyShapeProfile),
 * and it is kept on the computer for the next start (BodyShape::remember).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QStatusBar>

#include <algorithm>

#include "animation.h"
#include "animationview.h"
#include "auroralink.h"
#include "aurorajoints.h"
#include "aurorapose.h"
#include "avatarprofile.h"
#include "bodyshape.h"
#include "dialogguard.h"
#include "jointlist.h"
#include "pinglymotionwindow.h"
#include "scene.h"
#include "selectedjointpanel.h"
#include "timeline.h"
#include "ui_pinglymotionwindow.h"
#include "undohistory.h"
#include "startfolder.h"
#include "usersettings.h"
#include "viewmenuspec.h"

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

// ---- WP-26: the body shape of your own avatar on the figure ----

namespace
{
  // the view takes the joints by Second Life name
  QHash<QString,AvatarSkin::ShapeJoint> skinJoints(const BodyShape::Shape& shape)
  {
    QHash<QString,AvatarSkin::ShapeJoint> joints;
    for(auto it=shape.joints.constBegin(); it!=shape.joints.constEnd(); ++it)
      joints.insert(it.key(),AvatarSkin::ShapeJoint{it.value().scale,it.value().shift});
    return joints;
  }
}

void PinglyMotionWindow::updateBodyShapeActions()
{
  auto set=[](QAction* action,const QString& reason,const char* tip)
  {
    if(!action) return;
    action->setEnabled(reason.isEmpty());
    const QString text=reason.isEmpty() ? ViewMenuSpec::tr(tip) : reason;
    action->setToolTip(text);
    action->setStatusTip(text);
  };
  const bool connected=m_auroraLink && m_auroraLink->connected();
  set(m_bodyShapeFromAuroraAction,
      MenuSpec::bodyShapeFromAuroraBlocked(connected,connected && m_auroraLink->canReadShape()),
      MenuSpec::bodyShapeFromAuroraTip);
  set(m_bodyShapeFileAction,QString(),MenuSpec::bodyShapeFileTip);
  set(m_bodyShapeDefaultAction,
      ui->animationView->hasBodyShape() || m_bodyShapeProfile ? QString() : ViewMenuSpec::tr(MenuSpec::bodyShapeIsDefault),
      MenuSpec::bodyShapeDefaultTip);
  updateBodyList();
}

void PinglyMotionWindow::bodyShapeFromAuroraFromMenu()
{
  updateBodyShapeActions();
  if(!m_bodyShapeFromAuroraAction || !m_bodyShapeFromAuroraAction->isEnabled() || !m_auroraLink) return;
  m_auroraLink->requestShape();
  statusBar()->showMessage(ViewMenuSpec::tr(MenuSpec::bodyShapeAsking),5000);
}

void PinglyMotionWindow::bodyShapeFromAuroraReceived(const QByteArray& xml,int leftOut)
{
  BodyShape::Shape shape;
  const QString error=BodyShape::read(xml,BodyShape::Source::Aurora,QString(),shape);
  if(!error.isEmpty())
  {
    statusBar()->showMessage(tr("Aurora link: %1").arg(error),10000);
    return;
  }
  shape.leftOut=leftOut;
  applyBodyShape(shape);
  // kept for the next start; if that fails the shape still works now, and the status line says so
  const QString kept=BodyShape::remember(xml,BodyShape::Source::Aurora,QString(),leftOut);
  statusBar()->showMessage(BodyShape::message(shape)+(kept.isEmpty() ? QString() : QLatin1Char(' ')+kept),10000);
}

void PinglyMotionWindow::bodyShapeFileFromMenu()
{
  const QString title=ViewMenuSpec::tr(MenuSpec::bodyShapeFileTitle);
  const QString filter=ViewMenuSpec::tr(MenuSpec::bodyShapeFileFilter);
#ifdef Q_OS_WASM
  // web build: the browser's file picker (src/webfiles.h)
  pickWebFile(title,filter,[this](const QString& path){ openBodyShapeFile(path); });
  return;
#endif
  QString file;
  {
    const DialogGuard open;
    file=QFileDialog::getOpenFileName(this,title,StartFolder::forDialogs(UserSettings::lastPath()),filter);
  }
  if(file.isEmpty()) return;
  UserSettings::setLastPath(QFileInfo(file).path());
  openBodyShapeFile(file);
}

// reads the picked file (on the desktop a file of the user, in the web build an upload)
void PinglyMotionWindow::openBodyShapeFile(const QString& path)
{
  QFile input(path);
  if(!input.open(QIODevice::ReadOnly))
  {
    statusBar()->showMessage(tr("This file could not be opened: %1").arg(input.errorString()),10000);
    return;
  }
  if(input.size()>AvatarProfile::MAX_SHAPE_BYTES)
  {
    statusBar()->showMessage(tr("%1: the file is too big to be a shape XML.").arg(QFileInfo(path).fileName()),10000);
    return;
  }
  BodyShape::Shape shape;
  const QByteArray xml=input.read(AvatarProfile::MAX_SHAPE_BYTES+1);
  const QString error=BodyShape::read(xml,BodyShape::Source::File,path,shape);
  if(!error.isEmpty())
  {
    statusBar()->showMessage(error,10000);
    return;
  }
  applyBodyShape(shape);
  const QString kept=BodyShape::remember(xml,BodyShape::Source::File,path,0);
  statusBar()->showMessage(BodyShape::message(shape)+(kept.isEmpty() ? QString() : QLatin1Char(' ')+kept),10000);
}

void PinglyMotionWindow::applyBodyShape(const BodyShape::Shape& shape)
{
  if(shape.isEmpty()) ui->animationView->clearBodyShape();
  else ui->animationView->setBodyShape(skinJoints(shape));
  m_bodyShapeProfile=shape.profile;
  m_currentBodyShape=shape;
  syncActiveBody();
  updateBodyShapeActions();
}

void PinglyMotionWindow::restoreBodyShape()
{
  BodyShape::Shape shape;
  QString error;
  if(BodyShape::recall(shape,&error))
  {
    applyBodyShape(shape);
    statusBar()->showMessage(BodyShape::recalledMessage(shape),10000);
  }
  else if(!error.isEmpty())
    statusBar()->showMessage(error,10000);
  // a body chosen last time stays marked only when its shape came back
  syncActiveBody();
}

void PinglyMotionWindow::bodyShapeDefaultFromMenu()
{
  if(!ui->animationView->hasBodyShape() && !m_bodyShapeProfile) { updateBodyShapeActions(); return; }
  ui->animationView->clearBodyShape();
  m_bodyShapeProfile.reset();
  m_currentBodyShape=BodyShape::Shape();
  syncActiveBody();
  // not kept for the next start any more
  BodyShape::forget();
  updateBodyShapeActions();
  statusBar()->showMessage(ViewMenuSpec::tr(MenuSpec::bodyShapeDefaultDone),5000);
}
