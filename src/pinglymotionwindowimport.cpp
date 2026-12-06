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
#include <QListWidget>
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
#include "propsinscene.h"
#include "constants.h"
#include "controlapi.h"
#include "controlserver.h"
#include "controlindicator.h"
#include "auroralink.h"
#include "webfiles.h"
#include "sliderscale.h"
#include <QStatusBar>
#include "prop.h"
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
#include "undohistory.h"
#include "playback.h"
#include "theme.h"
#include "ui_pinglymotionwindow.h"
#include "whatsnewdialog.h"
#include "figures.h"
#include "librarypanel.h"
#include "libraryindex.h"
#include "wheelguard.h"
#include "dialogguard.h"
#include "documentwatch.h"

// What the remote control commands do in the window: the same steps as clicking.

// Part of PinglyMotionWindow: File > Import (Second Life .anim, BVH and glTF).
// (Split out of pinglymotionwindowfile.cpp; nothing here changes what the window does.)

// Menu Action: File / Import Second Life .anim...
void PinglyMotionWindow::fileImportAnim()
{
#ifdef Q_OS_WASM
  // web build: the browser's file picker (src/webfiles.h)
  pickWebFile(tr("Import Second Life .anim"),tr("Second Life animation (*.anim)"),[this](const QString& path){ importAnimFile(path); });
  return;
#endif
  const QString title=tr("Import Second Life .anim");
  QString file;
  {
    const DialogGuard open;
    file=QFileDialog::getOpenFileName(this,title,StartFolder::forDialogs(UserSettings::lastPath()),tr("Second Life animation (*.anim)"));
  }
  if(file.isEmpty()) return;
  UserSettings::setLastPath(QFileInfo(file).path());
  importAnimFile(file);
}

// reads and imports the picked file (on the desktop a file of the user, in the web build an upload)
void PinglyMotionWindow::importAnimFile(const QString& file)
{
  const QString title=tr("Import Second Life .anim");

  QFile input(file);
  if(!input.open(QIODevice::ReadOnly))
  {
    QMessageBox::warning(this,title,tr("This file could not be opened.\n%1\nCheck that the file is still there, then try again.").arg(input.errorString()));
    return;
  }
  if(input.size()>AnimImport::MAX_FILE_BYTES)
  {
    QMessageBox::warning(this,title,tr("This file is too big for an animation.\nPick a Second Life .anim file, then try again."));
    return;
  }
  const QByteArray bytes=input.read(AnimImport::MAX_FILE_BYTES+1);

  AnimFile::Animation skeleton;
  if(!loadSkeleton(skeleton,title)) return;

  const AnimImportConvert::Result result=AnimImportConvert::fromBytes(bytes,skeleton);
  if(!result.ok())
  {
    QMessageBox::warning(this,title,result.error);
    return;
  }
  if(!openConvertedAnimation(*result.animation,QFileInfo(file).completeBaseName(),result.loopIn,result.loopOut,title)) return;

  QString message=tr("Opened %1.").arg(QFileInfo(file).fileName());
  if(!result.notes.isEmpty())
    message+=QStringLiteral("\n\n")+tr("What could not be imported:")+QStringLiteral("\n- ")+result.notes.join(QStringLiteral("\n- "));
  QMessageBox::information(this,title,message);
}

// Menu Action: File / Import BVH from another skeleton...
void PinglyMotionWindow::fileImportBvh()
{
#ifdef Q_OS_WASM
  // web build: the browser's file picker (src/webfiles.h)
  pickWebFile(tr("Import a BVH from another skeleton"),tr("BVH files (*.bvh)"),[this](const QString& path){ importBvhFile(path); });
  return;
#endif
  const QString title=tr("Import a BVH from another skeleton");
  QString file;
  {
    const DialogGuard open;
    file=QFileDialog::getOpenFileName(this,title,StartFolder::forDialogs(UserSettings::lastPath()),tr("BVH files (*.bvh)"));
  }
  if(file.isEmpty()) return;
  UserSettings::setLastPath(QFileInfo(file).path());
  importBvhFile(file);
}

// reads and imports the picked file (on the desktop a file of the user, in the web build an upload)
void PinglyMotionWindow::importBvhFile(const QString& file)
{
  const QString title=tr("Import a BVH from another skeleton");

  QFile input(file);
  if(!input.open(QIODevice::ReadOnly))
  {
    QMessageBox::warning(this,title,tr("This file could not be opened.\n%1\nCheck that the file is still there, then try again.").arg(input.errorString()));
    return;
  }
  if(input.size()>AnimFile::MAX_FILE_BYTES)
  {
    QMessageBox::warning(this,title,tr("This file is too big for an animation.\nPick a smaller BVH file, then try again."));
    return;
  }
  const AnimFile::Result parsed=AnimFile::parseBvh(input.read(AnimFile::MAX_FILE_BYTES+1));
  if(!parsed.ok())
  {
    const QString where=parsed.line>0 ? tr("Line %1: %2").arg(parsed.line).arg(parsed.error) : parsed.error;
    QMessageBox::warning(this,title,tr("This file could not be read.\n%1\nCheck that it is a BVH file, then try again.").arg(where));
    return;
  }

  AnimFile::Animation skeleton;
  if(!loadSkeleton(skeleton,title)) return;

  RetargetDialog dialog(*parsed.animation,skeleton,QFileInfo(file).fileName(),
                        [this](const QString& name){ return m_jointInfo ? m_jointInfo->friendlyName(name) : QString(); },this);
  if(dialog.exec()!=QDialog::Accepted || !dialog.result().ok()) return;

  openConvertedAnimation(*dialog.result().animation,QFileInfo(file).completeBaseName(),-1,-1,title);
}

// Menu Action: File / Import glTF animation...
void PinglyMotionWindow::fileImportGltf()
{
#ifdef Q_OS_WASM
  // web build: the browser's file picker (src/webfiles.h)
  pickWebFile(tr("Import glTF animation"),tr("glTF files (*.glb *.gltf)"),[this](const QString& path){ importGltfFile(path); });
  return;
#endif
  const QString title=tr("Import glTF animation");
  QString file;
  {
    const DialogGuard open;
    file=QFileDialog::getOpenFileName(this,title,StartFolder::forDialogs(UserSettings::lastPath()),tr("glTF files (*.glb *.gltf)"));
  }
  if(file.isEmpty()) return;
  UserSettings::setLastPath(QFileInfo(file).path());
  importGltfFile(file);
}

// reads and imports the picked file (on the desktop a file of the user, in the web build an upload)
void PinglyMotionWindow::importGltfFile(const QString& file)
{
  const QString title=tr("Import glTF animation");

  QFile input(file);
  if(!input.open(QIODevice::ReadOnly))
  {
    QMessageBox::warning(this,title,tr("This file could not be opened.\n%1\nCheck that the file is still there, then try again.").arg(input.errorString()));
    return;
  }
  if(input.size()>GltfImport::MAX_FILE_BYTES)
  {
    QMessageBox::warning(this,title,tr("This file is too big for an animation.\nPick a smaller file, then try again."));
    return;
  }
  const GltfImport::ReadResult read=GltfImport::read(input.read(GltfImport::MAX_FILE_BYTES+1));
  if(!read.ok())
  {
    QMessageBox::warning(this,title,GltfUi::readProblem(read.error));
    return;
  }

  GltfImport::Options options;
  if(GltfUi::needsChoice(*read.document))
  {
    GltfImportDialog choose(*read.document,this);
    if(choose.exec()!=QDialog::Accepted) return;
    options.animation=choose.animation();
    options.skin=choose.skeleton();
  }

  const GltfImport::SourceResult source=GltfImport::toSource(*read.document,options);
  if(!source.ok())
  {
    QMessageBox::warning(this,title,GltfUi::animationProblem(source.error));
    return;
  }

  AnimFile::Animation skeleton;
  if(!loadSkeleton(skeleton,title)) return;

  RetargetDialog dialog(*source.animation,skeleton,QFileInfo(file).fileName(),
                        [this](const QString& name){ return m_jointInfo ? m_jointInfo->friendlyName(name) : QString(); },this);
  dialog.setNotes(source.notes);
  if(dialog.exec()!=QDialog::Accepted || !dialog.result().ok()) return;

  QString name=QFileInfo(file).completeBaseName();
  if(read.document->animations.size()>1 && options.animation<read.document->animations.size() && !read.document->animations[options.animation].name.isEmpty())
    name+=QStringLiteral(" - ")+read.document->animations[options.animation].name;
  openConvertedAnimation(*dialog.result().animation,name,-1,-1,title);
}
