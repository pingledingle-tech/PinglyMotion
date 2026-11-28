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
#include <QDir>
#include <QFileDialog>
#include "startfolder.h"
#include "logging.h"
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
#include <QSlider>
#include <QCheckBox>
#include <QHeaderView>
#include <QLineEdit>
#include <QTabBar>
#include <QTableWidget>
#include <QListWidget>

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
#include "propfile.h"
#include "constants.h"
#include "controlapi.h"
#include "controlserver.h"
#include "controlindicator.h"
#include "auroralink.h"
#include "sliderscale.h"
#include <QStatusBar>
#include "prop.h"
#include "librarypanel.h"
#include "propdelete.h"
#include "propedit.h"
#include "propmanager.h"
#include "panelcontent.h"
#include "selectedproppanel.h"
#include "undohistory.h"
#include "jointgroups.h"
#include "jointinfo.h"
#include "jointlist.h"
#include "panellayout.h"
#include "panelwindow.h"
#include "paneltitlebar.h"
#include "pinglymotion.h"
#include "scene.h"
#include "timeline.h"
#include "timelineview.h"
#include "updatersettings.h"
#include "usersettings.h"
#include "usersettingsdialog.h"

#include "panelvisibility.h"
#include "pinglymotionwindow.h"
#include "selectedjointpanel.h"
#include "playback.h"
#include "theme.h"
#include "workmode.h"
#include "scriptlab/scriptlabpanel.h"
#include "scriptlabcontroller.h"
#include "ui_pinglymotionwindow.h"
#include "whatsnewdialog.h"
#include "wheelguard.h"

// What the remote control commands do in the window: the same steps as clicking.

// Part of PinglyMotionWindow: the prop panel and the avatar rotation and position switches.
// (Split out of pinglymotionwindow.cpp; nothing here changes what the window does.)

void PinglyMotionWindow::enableProps(bool state)
{
  if(m_selectedProp) m_selectedProp->setEnabled(state);
  ui->propPositionGroup->setEnabled(state);
  ui->propScaleGroup->setEnabled(state);
  ui->propRotationGroup->setEnabled(state);
  ui->attachToLabel->setEnabled(state);
  ui->attachToComboBox->setEnabled(state);
}

// the Selected joint panel greys its sliders with the reason (UX phase 2b)
void PinglyMotionWindow::enableAvatarRotation(bool state)
{
  if(m_selectedJoint) m_selectedJoint->setTurnBlocked(state ? QString() : jointBlockedReason());
}

void PinglyMotionWindow::enableAvatarPosition(bool state)
{
  if(m_selectedJoint) m_selectedJoint->setMoveBlocked(state ? QString() : jointBlockedReason());
}

// the prop's place, turn and size changed somewhere (a click, a script, Undo): the Selected prop
// page follows (Mockup 2; the designer file's old prop boxes are no longer shown)
void PinglyMotionWindow::updatePropSpins(const QVector3D&, const QVector3D&, const QVector3D&)
{
  showSelectedProp();
}

void PinglyMotionWindow::onNewProp(const QString& propName)
{
  ui->propNameCombo->addItem(propName);
  ui->propNameCombo->setCurrentIndex(ui->propNameCombo->count() - 1);
  selectProp();
  ui->attachToComboBox->setCurrentIndex(0);
}

void PinglyMotionWindow::onSelectProp(bool isSelected, int attachmentPoint)
{
  ui->propNameCombo->setEnabled(isSelected);
  ui->deletePropButton->setEnabled(isSelected);
  if (isSelected)
  {
    ui->attachToComboBox->setCurrentIndex(attachmentPoint);
  }
  ui->animationView->selectProp();
  showSelectedProp();
}

void PinglyMotionWindow::onDeleteProp(const QString propName)
{
  for (int index = 0; index < ui->propNameCombo->count(); index++)
  {
    if (ui->propNameCombo->itemText(index) == propName)
    {
      ui->propNameCombo->removeItem(index);
      selectProp();
    }
  }
  showSelectedProp();
}

void PinglyMotionWindow::onClearProps()
{
  ui->propNameCombo->clear();
  // the props are gone, and so are their Undo steps
  if(m_undo) m_undo->clearSteps();
  showSelectedProp();
}

void PinglyMotionWindow::selectProp()
{
  emit selectProp(ui->propNameCombo->currentIndex());
}

void PinglyMotionWindow::on_newBoxPropButton_clicked()
{
  emit newProp(Prop::Box, cubeMesh);
}

void PinglyMotionWindow::on_newSpherePropButton_clicked()
{
  emit newProp(Prop::Sphere, sphereMesh);
}

void PinglyMotionWindow::on_newConePropButton_clicked()
{
  emit newProp(Prop::Cone, coneMesh);
}

void PinglyMotionWindow::on_newTorusPropButton_clicked()
{
  emit newProp(Prop::Torus, torusMesh);
}

void PinglyMotionWindow::on_propNameCombo_activated(int)
{
  selectProp();
}

void PinglyMotionWindow::on_deletePropButton_clicked()
{
  // the same as Delete in the 3D view: a question first when a script uses the prop (WP-01 C1)
  deletePickedProp();
}

void PinglyMotionWindow::on_attachToComboBox_activated(int attachmentPoint)
{
  // FIXME: find better solution for filtering endpoint for joints
  if (ui->attachToComboBox->currentText() == "-")
  {
    attachmentPoint = 0;
  }
  emit attachProp(attachmentPoint);
}

void PinglyMotionWindow::on_propXPosSpin_valueChanged(int)
{
  emit propPositionChanged(ui->propXPosSpin->value(), ui->propYPosSpin->value(), ui->propZPosSpin->value());
}

void PinglyMotionWindow::on_propYPosSpin_valueChanged(int)
{
  emit propPositionChanged(ui->propXPosSpin->value(), ui->propYPosSpin->value(), ui->propZPosSpin->value());
}

void PinglyMotionWindow::on_propZPosSpin_valueChanged(int)
{
  emit propPositionChanged(ui->propXPosSpin->value(), ui->propYPosSpin->value(), ui->propZPosSpin->value());
}

void PinglyMotionWindow::on_propXScaleSpin_valueChanged(int)
{
  emit propScaleChanged(ui->propXScaleSpin->value(), ui->propYScaleSpin->value(), ui->propZScaleSpin->value());
}

void PinglyMotionWindow::on_propYScaleSpin_valueChanged(int)
{
  emit propScaleChanged(ui->propXScaleSpin->value(), ui->propYScaleSpin->value(), ui->propZScaleSpin->value());
}

void PinglyMotionWindow::on_propZScaleSpin_valueChanged(int)
{
  emit propScaleChanged(ui->propXScaleSpin->value(), ui->propYScaleSpin->value(), ui->propZScaleSpin->value());
}

void PinglyMotionWindow::on_propXRotSpin_valueChanged(int)
{
  emit propRotationChanged(ui->propXRotSpin->value(), ui->propYRotSpin->value(), ui->propZRotSpin->value());
}

void PinglyMotionWindow::on_propYRotSpin_valueChanged(int)
{
  emit propRotationChanged(ui->propXRotSpin->value(), ui->propYRotSpin->value(), ui->propZRotSpin->value());
}

void PinglyMotionWindow::on_propZRotSpin_valueChanged(int)
{
  emit propRotationChanged(ui->propXRotSpin->value(), ui->propYRotSpin->value(), ui->propZRotSpin->value());
}

// ------------------------------------------------- editing a picked prop (Mockup 2, src/propedit.h)

void PinglyMotionWindow::setupPropEditing()
{
  m_selectedProp=m_panels->selectedProp;
  // while a handle is dragged the number fields follow
  connect(ui->animationView,&AnimationView::propChanged,this,[this](Prop* prop)
  {
    if(m_selectedProp && prop && scene && scene->propManager()->getSelectedPropId()==prop->id())
      m_selectedProp->setState(AnimationView::propState(prop));
  });
  // a drag or a key ended: one Undo step, and the status line says what happened (PROPED-07)
  connect(ui->animationView,&AnimationView::propEdited,this,
          [this](Prop* prop,const PropEdit::State& before,const PropEdit::State& after,PropEdit::Mode mode)
  {
    if(!prop) return;
    recordPropStep(prop->id(),before,after);
    showSelectedProp();
    statusBar()->showMessage(PropEdit::doneText(mode,prop->name()),5000);
  });
  // a number field: the prop and the 3D view follow, one Undo step
  connect(m_selectedProp,&SelectedPropPanel::stateEdited,this,[this](const PropEdit::State& before,const PropEdit::State& after)
  {
    Prop* prop=scene ? scene->getPropById(scene->propManager()->getSelectedPropId()) : nullptr;
    if(!prop) return;
    AnimationView::applyPropState(prop,after);
    recordPropStep(prop->id(),before,after);
    ui->animationView->update();
  });
  // the Shape choice: the prop gets the other shape, one Undo step
  connect(m_selectedProp,&SelectedPropPanel::shapeChosen,this,[this](int type)
  {
    Prop* prop=scene ? scene->getPropById(scene->propManager()->getSelectedPropId()) : nullptr;
    if(!prop) return;
    const unsigned int id=prop->id();
    const int old=int(prop->propType());
    auto apply=[this,id](int shape)
    {
      Prop* p=scene ? scene->getPropById(id) : nullptr;
      if(!p) return;
      QSharedPointer<Mesh> mesh=cubeMesh;
      if(shape==Prop::Sphere) mesh=sphereMesh;
      else if(shape==Prop::Cone) mesh=coneMesh;
      else if(shape==Prop::Torus) mesh=torusMesh;
      p->setShape(static_cast<Prop::PropType>(shape),mesh);
      showSelectedProp();
      ui->animationView->update();
    };
    apply(type);
    if(m_undo) m_undo->recordStep([apply,old]() { apply(old); },[apply,type]() { apply(type); });
  });
  // the page starts with its empty card; the scene does not exist yet here
}

void PinglyMotionWindow::showSelectedProp()
{
  if(!m_selectedProp) return;
  const Prop* prop=scene ? scene->getPropById(scene->propManager()->getSelectedPropId()) : nullptr;
  if(!prop)
  {
    m_selectedProp->showNothing();
    return;
  }
  m_selectedProp->showProp(prop->name(),int(prop->propType()),AnimationView::propState(prop));
}

void PinglyMotionWindow::applyPropStep(unsigned int propId,const PropEdit::State& state)
{
  Prop* prop=scene ? scene->getPropById(propId) : nullptr;
  // the prop was deleted since: nothing to put back
  if(!prop) return;
  AnimationView::applyPropState(prop,state);
  showSelectedProp();
  ui->animationView->update();
}

void PinglyMotionWindow::recordPropStep(unsigned int propId,const PropEdit::State& before,const PropEdit::State& after)
{
  if(!m_undo || before==after) return;
  m_undo->recordStep([this,propId,before]() { applyPropStep(propId,before); },
                     [this,propId,after]() { applyPropStep(propId,after); });
}

// ------------------------------------------------- WP-01 Part C: props, 3D controls and examples

bool PinglyMotionWindow::deletePickedProp()
{
  Prop* prop=scene ? scene->getPropById(scene->propManager()->getSelectedPropId()) : nullptr;
  if(!prop) return false;
  const QString name=prop->name();
  // a part of the object Script Lab watches: the question first, nothing goes until it is confirmed
  const bool used=m_scriptLabPanel && m_scriptLabPanel->propUsedByScript(name);
  if(!PropDelete::mayDelete(this,name,used))
  {
    statusBar()->showMessage(PropDelete::tr(PropDelete::kept).arg(name),5000);
    return false;
  }
  emit deleteProp();
  statusBar()->showMessage(PropDelete::tr(PropDelete::deleted).arg(name),5000);
  ui->animationView->update();
  return true;
}

void PinglyMotionWindow::connectPropsAndExamples()
{
  // C1: Delete or Backspace in the 3D view with a prop picked
  connect(ui->animationView,&AnimationView::propDeleteRequested,this,[this](Prop*) { deletePickedProp(); });

  // C2: on the Script side the 3D view takes the Second Life (Firestorm) mouse and keys, whatever
  // camera habit is chosen; on the Animate side the chosen habit again
  if(m_workMode)
  {
    ui->animationView->setScriptLabControls(m_workMode->side()==WorkMode::Side::Script);
    connect(m_workMode->scriptAction(),&QAction::toggled,this,[this](bool on)
    {
      if(on==ui->animationView->scriptLabControls()) return;
      ui->animationView->setScriptLabControls(on);
      if(on) statusBar()->showMessage(tr("Script Lab: the 3D view uses the Second Life camera and edit keys. "
                                         "Alt + drag looks around, Alt + click focuses, Ctrl turns a prop."),8000);
    });
  }

  // C3: the Library lists the example toys under Examples; Make this example makes it in Script Lab
  if(m_libraryPanel && m_scriptLabPanel)
  {
    m_libraryPanel->setExampleFolders({m_scriptLabPanel->exampleObjectsFolder(),m_scriptLabPanel->exampleScriptsFolder()});
    connect(m_libraryPanel,&LibraryPanel::exampleRequested,this,[this](const QString& folder)
    {
      if(m_workMode) m_workMode->setSide(WorkMode::Side::Script);
      if(m_scriptLabPanel->makeExampleProjectFrom(folder))
        statusBar()->showMessage(tr("The example is in Script Lab now, with its props in the scene."),5000);
    });
    // More examples... in Script Lab opens the Library on Examples
    connect(m_scriptLabPanel,&ScriptLabPanel::moreExamplesRequested,this,[this]()
    {
      m_libraryDock->show();
      m_libraryDock->raise();
      m_libraryPanel->setKind(QLatin1String(LibrarySpec::examplesKind));
      if(m_libraryPanel->list()) m_libraryPanel->list()->setFocus();
      statusBar()->showMessage(LibrarySpec::tr(LibrarySpec::examplesExplain),5000);
    });
  }

  // C5: File > Open folder in Script Lab: a whole folder, its sub-folders the parts of one object
  QAction* openFolder=new QAction(tr("Open folder in Script Lab..."),this);
  openFolder->setObjectName(QStringLiteral("fileOpenScriptFolderAction"));
  openFolder->setToolTip(tr("Watch a whole folder of scripts in Script Lab. Its sub-folders are the parts of one object."));
  openFolder->setStatusTip(openFolder->toolTip());
  connect(openFolder,&QAction::triggered,this,[this]()
  {
    if(m_workMode) m_workMode->setSide(WorkMode::Side::Script);
    m_scriptLabPanel->chooseFolder();
  });
  QAction* after=ui->fileImportAnimAction;
  ui->menuFile->insertAction(after,openFolder);
}
