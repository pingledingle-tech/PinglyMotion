/*
 * PinglyMotion - layered animations: File > Preview on top of a dance... (WP-11)
 *
 * The window's part of src/animlayer.h: the two File menu items, reading the
 * dance (a .dingle, BVH, .avm or Second Life .anim file) into an animation of
 * its own that is neither in the scene nor in the timeline, and telling the 3D
 * view to draw the active animation on top of it. The texts are in
 * src/animlayer.h; tests/animlayer checks them and this wiring.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QAction>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QMenu>
#include <QMessageBox>
#include <QStatusBar>

#include <memory>

#include "pinglymotionwindow.h"
#include "ui_pinglymotionwindow.h"

#include "animation.h"
#include "animationview.h"
#include "animimport.h"
#include "animimportconvert.h"
#include "animlayer.h"
#include "bvh.h"
#include "constants.h"
#include "dialogguard.h"
#include "menuspec.h"
#include "scene.h"
#include "startfolder.h"
#include "usersettings.h"

void PinglyMotionWindow::setupDancePreview()
{
  m_dancePreviewAction=new QAction(AnimLayer::tr(AnimLayer::previewItem),this);
  m_dancePreviewAction->setObjectName(QStringLiteral("fileDancePreviewAction"));
  connect(m_dancePreviewAction,&QAction::triggered,this,&PinglyMotionWindow::previewOnDance);

  m_danceStopAction=new QAction(AnimLayer::tr(AnimLayer::stopItem),this);
  m_danceStopAction->setObjectName(QStringLiteral("fileDanceStopAction"));
  connect(m_danceStopAction,&QAction::triggered,this,[this]() { stopDancePreview(true); });

  // under Export, above Add a second figure... (the items counted from the bottom stay where they were)
  QAction* before=ui->fileAddAction;
  ui->menuFile->insertAction(before,m_dancePreviewAction);
  ui->menuFile->insertAction(before,m_danceStopAction);

  connect(ui->menuFile,&QMenu::aboutToShow,this,&PinglyMotionWindow::updateDanceActions);
  updateDanceActions();
}

void PinglyMotionWindow::updateDanceActions()
{
  if(!m_dancePreviewAction || !m_danceStopAction) return;
  const bool open=!m_empty && scene->getAnimation();
  const QString previewTip=open ? AnimLayer::tr(AnimLayer::previewTip)
                                : QCoreApplication::translate("MenuSpec",MenuSpec::openFirst);
  m_dancePreviewAction->setEnabled(open);
  m_dancePreviewAction->setToolTip(previewTip);
  m_dancePreviewAction->setStatusTip(previewTip);

  const bool playing=m_dance!=nullptr;
  const QString stopTip=AnimLayer::tr(playing ? AnimLayer::stopTip : AnimLayer::noDance);
  m_danceStopAction->setEnabled(playing);
  m_danceStopAction->setToolTip(stopTip);
  m_danceStopAction->setStatusTip(stopTip);
}

void PinglyMotionWindow::previewOnDance()
{
  if(m_empty || !scene->getAnimation())
  {
    statusBar()->showMessage(QCoreApplication::translate("MenuSpec",MenuSpec::openFirst),5000);
    return;
  }
  const QString title=AnimLayer::tr(AnimLayer::dialogTitle);
#ifdef Q_OS_WASM
  // web build: the browser's file picker (src/webfiles.h)
  pickWebFile(title,AnimLayer::tr(AnimLayer::fileTypes),[this,title](const QString& path)
  {
    const QString error=startDancePreview(path);
    if(!error.isEmpty() && !m_quietDialogs)
      QMessageBox::warning(this,title,AnimLayer::tr(AnimLayer::notRead).arg(error));
  });
  return;
#endif
  QString file;
  {
    const DialogGuard open;
    file=QFileDialog::getOpenFileName(this,title,StartFolder::forDialogs(UserSettings::lastPath()),
                                      AnimLayer::tr(AnimLayer::fileTypes));
  }
  if(file.isEmpty()) return;
  UserSettings::setLastPath(QFileInfo(file).path());
  const QString error=startDancePreview(file);
  if(!error.isEmpty() && !m_quietDialogs)
    QMessageBox::warning(this,title,AnimLayer::tr(AnimLayer::notRead).arg(error));
}

QString PinglyMotionWindow::startDancePreview(const QString& file)
{
  Animation* layer=m_empty ? nullptr : scene->getAnimation();
  if(!layer) return QCoreApplication::translate("MenuSpec",MenuSpec::openFirst);
  if(!QFile::exists(file)) return tr("Animation file not found.");

  // a Second Life .anim file is put on the program's skeleton first, as File > Import does
  QString name=file;
  QByteArray converted;
  const QByteArray* data=nullptr;
  if(QFileInfo(file).suffix().toLower()==QLatin1String("anim"))
  {
    QFile input(file);
    if(!input.open(QIODevice::ReadOnly)) return input.errorString();
    if(input.size()>AnimImport::MAX_FILE_BYTES) return tr("This file is too big for an animation.");
    const QByteArray bytes=input.read(AnimImport::MAX_FILE_BYTES+1);
    QFile skeletonFile(Constants::femaleBvhPath());
    AnimFile::Result skeleton;
    if(skeletonFile.open(QIODevice::ReadOnly) && skeletonFile.size()<=AnimFile::MAX_FILE_BYTES)
      skeleton=AnimFile::parseBvh(skeletonFile.readAll());
    if(!skeleton.ok()) return tr("The skeleton of the program could not be read.");
    const AnimImportConvert::Result result=AnimImportConvert::fromBytes(bytes,*skeleton.animation);
    if(!result.ok()) return result.error;
    converted=AnimFile::write(*result.animation);
    data=&converted;
    name=QStringLiteral("dance.bvh");
  }
  const QString problem=BVH::checkFile(name,data).error;
  if(!problem.isEmpty()) return problem;

  std::unique_ptr<Animation> dance(new Animation(scene->bvh(),name,data));
  if(!dance->loadProblems().isEmpty()) return dance->loadProblems().first().text;
  if(!dance->getMotion() || dance->getNumberOfFrames()<1) return tr("The file has no animation in it.");

  stopDancePreview(false);
  m_dance=dance.release();
  m_danceName=QFileInfo(file).fileName();
  // the preview ends with the animation it was put under (closed, replaced or removed)
  m_danceLayerGone=connect(layer,&QObject::destroyed,this,[this]() { stopDancePreview(false); });
  ui->animationView->setDanceBase(layer,m_dance);

  QStringList joints=AnimLayer::movingJoints(layer->getMotion());
  if(AnimLayer::moves(layer->getNode(0),true)) joints.prepend(tr("hip position"));
  statusBar()->showMessage(AnimLayer::statusText(m_danceName,joints),15000);
  updateDanceActions();
  return QString();
}

void PinglyMotionWindow::stopDancePreview(bool say)
{
  if(m_danceLayerGone) disconnect(m_danceLayerGone);
  m_danceLayerGone=QMetaObject::Connection();
  if(ui && ui->animationView) ui->animationView->setDanceBase(nullptr,nullptr);
  const bool had=m_dance!=nullptr;
  delete m_dance;
  m_dance=nullptr;
  m_danceName.clear();
  if(say && had) statusBar()->showMessage(AnimLayer::tr(AnimLayer::off),5000);
  updateDanceActions();
}
