/***************************************************************************
 *   Copyright (C) 2006 by Zi Ree                                          *
 *   Zi Ree @ SecondLife                                                   *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.             *
 ***************************************************************************/

#include <QScopedValueRollback>
#include <QActionGroup>
#include <cstdlib>
#include <QCursor>
#include <QButtonGroup>
#include <QMap>
#include <QMenu>
#include <QRegularExpression>
#include <QDockWidget>
#include <QScrollArea>
#include <QStackedWidget>
#include <QScrollBar>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QCloseEvent>
#include <QResizeEvent>
#include <QStyle>
#include <QDir>
#include <QFileInfo>
#include <QFileDialog>
#include "framespeech.h"
#include "startfolder.h"
#include "logging.h"
#include "applog.h"
#include <QDesktopServices>
#include <QUrl>
#include <QMessageBox>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QScopedPointer>
#include <QSignalBlocker>
#include <QSharedPointer>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QToolButton>
#include <QSlider>
#include <QCheckBox>
#include <QHeaderView>
#include <QLineEdit>
#include <QTabBar>
#include <QTableWidget>

#include "aboutdialog.h"
#include "animexportdialog.h"
#include "animimportconvert.h"
#include "dinglesave.h"
#include "gltfimport.h"
#include "gltfimportdialog.h"
#include "retargetdialog.h"
#include "animationview.h"
#include "bvh.h"
#include "dingle.h"
#include "easingtiles.h"
#include "figures.h"
#include "propfile.h"
#include "constants.h"
#include "controlapi.h"
#include "controlserver.h"
#include "controlindicator.h"
#include "aiassistant.h"
#include "aiconnectdialog.h"
#include "auroralink.h"
#include "sliderscale.h"
#include <QStatusBar>
#include "prop.h"
#include "jointgroups.h"
#include "jointinfo.h"
#include "handaxes.h"
#include "handmotion.h"
#include "handpose.h"
#include "libraryindex.h"
#include "librarypanel.h"
#include "handstab.h"
#include "facetab.h"
#include "facepose.h"
#include "jointlist.h"
#include "lucideicons.h"
#include "textsize.h"
#include "dialogfit.h"
#include "panelcontent.h"
#include "selectedjointpanel.h"
#include "beginnerview.h"
#include "panellayout.h"
#include "panelwindow.h"
#include "paneltitlebar.h"
#include "pinglymotion.h"
#include "scene.h"
#include "timeline.h"
#include "timelinenotes.h"
#include "timelinerows.h"
#include "timelineview.h"
#include "updatersettings.h"
#include "usersettings.h"
#include "usersettingsdialog.h"

#include "panelvisibility.h"
#include "propmanager.h"
#include "pinglymotionwindow.h"
#include "undohistory.h"
#include "playback.h"
#include "scriptlab/scriptlabpanel.h"
#include "scriptlabcontroller.h"
#include "librarypanel.h"
#include "theme.h"
#include "menuspec.h"
#include "viewmenuspec.h"
#include "emptystate.h"
#include "guidancespec.h"
#include "hintcard.h"
#include "helpermode.h"
#include "helperspec.h"
#include "welcomedialog.h"
#include "topbar.h"
#include "reasonline.h"
#include "setupdialog.h"
#include "camera.h"
#include "camerahabitspec.h"
#include "camerakeysdialog.h"
#include "keysmousedialog.h"
#include "transportbar.h"
#include "ui_pinglymotionwindow.h"
#include "whatsnewdialog.h"
#include "wheelguard.h"
#include "viewtoolbar.h"

// Part of PinglyMotionWindow: the rotation and position fields of the Selected joint panel, and the designer auto-connected slots.
// (Split out of pinglymotionwindowjoints.cpp; nothing here changes what the window does.)

// gets called whenever a body part rotation slider is moved
void PinglyMotionWindow::rotationSlider(const QObject* slider)
{
  Animation* anim=scene->getAnimation();
  QVector3D rotation = anim->getRotation(currentPart);

  double x = rotation.x();
  double y = rotation.y();
  double z = rotation.z();

  if(slider==ui->xRotationSlider)
  {
    x=getX();
    setX(x);
  }
  else if(slider==ui->yRotationSlider)
  {
    y=getY();
    setY(y);
  }
  else if(slider==ui->zRotationSlider)
  {
    z=getZ();
    setZ(z);
  }

  if(ui->animationView->getSelectedPart())
  {
    anim->setRotation(ui->animationView->getSelectedPart(),x,y,z);
    ui->animationView->update();
  }

  updateKeyBtn();
}

// gets called whenever a body part rotation value field gets changed
void PinglyMotionWindow::rotationValue()
{
  double x=ui->xRotationEdit->text().toDouble();
  double y=ui->yRotationEdit->text().toDouble();
  double z=ui->zRotationEdit->text().toDouble();

  double min_x = SliderScale::toValue(ui->xRotationSlider->minimum());
  double min_y = SliderScale::toValue(ui->yRotationSlider->minimum());
  double min_z = SliderScale::toValue(ui->zRotationSlider->minimum());

  double max_x = SliderScale::toValue(ui->xRotationSlider->maximum());
  double max_y = SliderScale::toValue(ui->yRotationSlider->maximum());
  double max_z = SliderScale::toValue(ui->zRotationSlider->maximum());

  if(x<min_x) x=min_x;
  if(y<min_y) y=min_y;
  if(z<min_z) z=min_z;

  if(x>max_x) x=max_x;
  if(y>max_y) y=max_y;
  if(z>max_z) z=max_z;

  setX(x);
  setY(y);
  setZ(z);

  Animation* anim=scene->getAnimation();
  if(ui->animationView->getSelectedPart())
  {
    anim->setRotation(ui->animationView->getSelectedPart(), x, y, z);
    ui->animationView->update();
  }

  updateKeyBtn();
}

void PinglyMotionWindow::positionSlider(const QObject* slider)
{
  Animation* anim=scene->getAnimation();
  QVector3D position = anim->getPosition();

  double x = position.x();
  double y = position.y();
  double z = position.z();

  if(slider==ui->xPositionSlider)
  {
    x=getXPos();
    setXPos(x);
  }
  else if(slider==ui->yPositionSlider)
  {
    y=getYPos();
    setYPos(y);
  }
  else if(slider==ui->zPositionSlider)
  {
    z=getZPos();
    setZPos(z);
  }

  scene->getAnimation()->setPosition(x,y,z);
  ui->animationView->update();

  updateKeyBtn();
}

void PinglyMotionWindow::positionValue()
{

  double x=ui->xPositionEdit->text().toDouble();
  double y=ui->yPositionEdit->text().toDouble();
  double z=ui->zPositionEdit->text().toDouble();

  double min_x = SliderScale::toValue(ui->xPositionSlider->minimum());
  double min_y = SliderScale::toValue(ui->yPositionSlider->minimum());
  double min_z = SliderScale::toValue(ui->zPositionSlider->minimum());

  double max_x = SliderScale::toValue(ui->xPositionSlider->maximum());
  double max_y = SliderScale::toValue(ui->yPositionSlider->maximum());
  double max_z = SliderScale::toValue(ui->zPositionSlider->maximum());

  if(x<min_x) x=min_x;
  if(y<min_y) y=min_y;
  if(z<min_z) z=min_z;

  if(x>max_x) x=max_x;
  if(y>max_y) y=max_y;
  if(z>max_z) z= max_z;

  setXPos(x);
  setYPos(y);
  setZPos(z);

  scene->getAnimation()->setPosition(x,y,z);
  ui->animationView->update();

  updateKeyBtn();
}

void PinglyMotionWindow::updateInputs()
{
  // deactivate redraw to reduce interface "jitter" during updating
  setUpdatesEnabled(false);

  Animation* anim=scene->getAnimation();
  if (anim)
  {
    if(currentPart != NULL)
    {
      QVector3D rotation = anim->getRotation(currentPart);

      double x = rotation.x();
      double y = rotation.y();
      double z = rotation.z();

      RotationLimits rotLimits=anim->getRotationLimits(currentPart);

      double xMin=rotLimits.minimum.x();
      double yMin=rotLimits.minimum.y();
      double zMin=rotLimits.minimum.z();
      double xMax=rotLimits.maximum.x();
      double yMax=rotLimits.maximum.y();
      double zMax=rotLimits.maximum.z();

      if(currentPart->type==BVH_ROOT)
      {
        ui->xRotationSlider->setRange(-359 * m_precision, 359 * m_precision);
        ui->yRotationSlider->setRange(-359 * m_precision, 359 * m_precision);
        ui->zRotationSlider->setRange(-359 * m_precision, 359 * m_precision);
      }
      else
      {
        ui->xRotationSlider->setRange(SliderScale::toSlider(xMin), SliderScale::toSlider(xMax));
        ui->yRotationSlider->setRange(SliderScale::toSlider(yMin), SliderScale::toSlider(yMax));
        ui->zRotationSlider->setRange(SliderScale::toSlider(zMin), SliderScale::toSlider(zMax));
      }

      setX(x);
      setY(y);
      setZ(z);
    }
    else
    {
      enableAvatarRotation(false);
    }

    enableAvatarPosition(!protect);
    QVector3D position = anim->getPosition();

    setXPos(position.x());
    setYPos(position.y());
    setZPos(position.z());

    // we do that in nextPlaystate() now

    // showing the animation's own frame count and speed must not write them back: with two
    // figures that marked the figure that became active as changed (docs/UX_DECISIONS.md 6m)
    {
      const QSignalBlocker blockFrames(ui->framesSpin);
      ui->framesSpin->setValue(anim->getNumberOfFrames());
    }
    ui->currentFrameSlider->setMaximum(anim->getNumberOfFrames()-1);
    // a new frame count renames the frame for a screen reader, silently (src/framespeech.h)
    FrameSpeech::update(ui->currentFrameLabel,ui->currentFrameSlider,anim->getNumberOfFrames(),false);
    // Frame back / Frame forward: not past the first or the last frame
    if(m_transport) m_transport->setFrame(anim->getFrame(),anim->getNumberOfFrames());
    {
      const QSignalBlocker blockFps(ui->fpsSpin);
      ui->fpsSpin->setValue(anim->fps());
    }

    // prevent feedback loop
    ui->scaleSpin->blockSignals(true);
    ui->scaleSpin->setValue(anim->getAvatarScale()*100.0+0.1);  // +0.1 to overcome rounding errors
    ui->scaleSpin->blockSignals(false);

    updateKeyBtn();
  }

  if(playstate==PLAYSTATE_STOPPED)
    emit enableInputs(true);
  else
    emit enableInputs(false);

  if(ui->propNameCombo->count())
    enableProps(true);
  else
    enableProps(false);

  // reactivate redraw
  setUpdatesEnabled(true);
}

void PinglyMotionWindow::updateKeyBtn()
{
  Animation* anim=scene->getAnimation();

  int frame=anim->getFrame();
  int partIndex=ui->animationView->getSelectedPartIndex();
  bool hasKeyframe=anim->isKeyFrame(partIndex,frame);

  // the easing tiles show the choice of the pose change that ends at this key
  EasingTiles* tiles=ui->timelineView->easingTiles();
  int startFrame=0;
  if(hasKeyframe && currentPart != NULL && EasingChoice::segmentEndingAt(currentPart,frame,startFrame))
    tiles->setChoice(EasingChoice::choiceOf(currentPart,startFrame,frame));
  else
    tiles->setNoKey();

  updateEditActions();
}

void PinglyMotionWindow::enableInputs(bool state)
{
  // protection overrides state for keyframe button (updateEditActions below
  // greys Set key with its reason)
  if(protect) state=false;

  // do not enable rotation if we have no part selected
  if(currentPart == NULL) state=false;
  enableAvatarRotation(state);
  updateEditActions();
}





void PinglyMotionWindow::setAvatarShape(int shape)
{
  Animation* anim=scene->getAnimation();
  if(!anim) return;

  if(shape==0)
    anim->setFigureType(Animation::FIGURE_FEMALE);
  else
    anim->setFigureType(Animation::FIGURE_MALE);
  ui->animationView->update();
}

void PinglyMotionWindow::setAvatarScale(int percent)
{
  scene->getAnimation()->setAvatarScale(percent/100.0);
  ui->animationView->update();
}





void PinglyMotionWindow::setX(float x)
{
  setSliderValue(ui->xRotationSlider,ui->xRotationEdit,x);
}

void PinglyMotionWindow::setY(float y)
{
  setSliderValue(ui->yRotationSlider,ui->yRotationEdit,y);
}

void PinglyMotionWindow::setZ(float z)
{
  setSliderValue(ui->zRotationSlider,ui->zRotationEdit,z);
}

float PinglyMotionWindow::getX()
{
  return SliderScale::toValue(ui->xRotationSlider->value());
}

float PinglyMotionWindow::getY()
{
  return SliderScale::toValue(ui->yRotationSlider->value());
}

float PinglyMotionWindow::getZ()
{
  return SliderScale::toValue(ui->zRotationSlider->value());
}

void PinglyMotionWindow::setXPos(float x)
{
  setSliderValue(ui->xPositionSlider,ui->xPositionEdit,x);
}

void PinglyMotionWindow::setYPos(float y)
{
  setSliderValue(ui->yPositionSlider,ui->yPositionEdit,y);
}

void PinglyMotionWindow::setZPos(float z)
{
  setSliderValue(ui->zPositionSlider,ui->zPositionEdit,z);
}

float PinglyMotionWindow::getXPos()
{
  return SliderScale::toValue(ui->xPositionSlider->value());
}

float PinglyMotionWindow::getYPos()
{
  return SliderScale::toValue(ui->yPositionSlider->value());
}

float PinglyMotionWindow::getZPos()
{
  return SliderScale::toValue(ui->zPositionSlider->value());
}










// helper function to prevent feedback between the two widgets
void PinglyMotionWindow::setSliderValue(QSlider* slider,QLineEdit* edit,float value)
{
  slider->blockSignals(true);
  edit->blockSignals(true);
  slider->setValue(SliderScale::toSlider(value));
  edit->setText(QString::number(value));
  edit->blockSignals(false);
  slider->blockSignals(false);
}



// -------------------------------------------------------------------------
// autoconnection from designer UI

// ------- Menu Action Slots --------














void PinglyMotionWindow::on_editCutAction_triggered()
{
  editCut();
}

void PinglyMotionWindow::on_editCopyAction_triggered()
{
  editCopy();
}

void PinglyMotionWindow::on_editPasteAction_triggered()
{
  editPaste();
}

void PinglyMotionWindow::on_optionsJointLimitsAction_toggled(bool on)
{
  setJointLimits(on);
  if(m_selectedJoint) m_selectedJoint->setLimitsOn(on);
}

void PinglyMotionWindow::on_optionsLoopAction_toggled(bool on)
{
  setLoop(on);
}

void PinglyMotionWindow::on_optionsProtectFirstFrameAction_toggled(bool on)
{
  setProtectFirstFrame(on);
}

void PinglyMotionWindow::on_optionsShowTimelineAction_toggled(bool on)
{
  showTimeline(on);
}

void PinglyMotionWindow::on_helpAboutAction_triggered()
{
  helpAbout();
}

void PinglyMotionWindow::on_helpWhatsNewAction_triggered()
{
  helpWhatsNew();
}

// Help > Open log: the local error log (issue 239) in the system's text viewer
void PinglyMotionWindow::on_helpOpenLogAction_triggered()
{
#ifdef Q_OS_WASM
  // a web page cannot start the computer's text viewer (docs/DEV.md, "Web-ready code", rule 3)
  statusBar()->showMessage(tr("Opening the log needs the desktop program."), 5000);
  return;
#endif
  const QString path = AppLog::filePath();
  if (path.isEmpty() || !QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
    statusBar()->showMessage(tr("The log could not be opened."), 5000);
}

// Help > Clear log: empties the local error log
void PinglyMotionWindow::on_helpClearLogAction_triggered()
{
  statusBar()->showMessage(AppLog::clear() ? tr("The log is empty now.")
                                           : tr("The log could not be cleared."), 5000);
}

// ------- Additional Toolbar Element Slots --------

void PinglyMotionWindow::on_resetCameraAction_triggered()
{
  emit resetCamera();
}

// ------- UI Element Slots --------

void PinglyMotionWindow::on_selectAnimationCombo_activated(int which)
{
  animationChanged(which);
}

void PinglyMotionWindow::on_figureCombo_activated(int newShape)
{
  setAvatarShape(newShape);
}

void PinglyMotionWindow::on_scaleSpin_valueChanged(int newValue)
{
  setAvatarScale(newValue);
}

void PinglyMotionWindow::on_xRotationEdit_editingFinished()
{
  rotationValue();
}

void PinglyMotionWindow::on_xRotationSlider_valueChanged(int)
{
  rotationSlider(sender());
}

void PinglyMotionWindow::on_yRotationEdit_editingFinished()
{
  rotationValue();
}

void PinglyMotionWindow::on_yRotationSlider_valueChanged(int)
{
  rotationSlider(sender());
}

void PinglyMotionWindow::on_zRotationEdit_editingFinished()
{
  rotationValue();
}

void PinglyMotionWindow::on_zRotationSlider_valueChanged(int)
{
  rotationSlider(sender());
}

void PinglyMotionWindow::on_xPositionEdit_editingFinished()
{
  positionValue();
}

void PinglyMotionWindow::on_xPositionSlider_valueChanged(int)
{
  positionSlider(sender());
}

void PinglyMotionWindow::on_yPositionEdit_editingFinished()
{
  positionValue();
}

void PinglyMotionWindow::on_yPositionSlider_valueChanged(int)
{
  positionSlider(sender());
}

void PinglyMotionWindow::on_zPositionEdit_editingFinished()
{
  positionValue();
}

void PinglyMotionWindow::on_zPositionSlider_valueChanged(int)
{
  positionSlider(sender());
}
























// end autoconnection from designer UI
// -------------------------------------------------------------------------
