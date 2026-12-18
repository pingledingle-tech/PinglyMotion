/*
 * PinglyMotion - the window's side of keeping unsaved work in case the program stops
 * (src/recovery.h, audit 18 Dec 2026): a copy once a minute, and the question at the next
 * start when the program stopped without closing.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QStatusBar>

#include "animation.h"
#include "dialogguard.h"
#include "dingle.h"
#include "helpermode.h"
#include "pinglymotionwindow.h"

void PinglyMotionWindow::startRecovery()
{
#ifndef Q_OS_WASM
  // the web build keeps nothing on the computer: the browser has no folder for it
  auto recovery=std::make_unique<Recovery>();
  if(!recovery->start())
  {
    qWarning("PinglyMotionWindow: no folder for copies of unsaved work, they are not kept");
    return;
  }
  m_recovery=std::move(recovery);
  m_recoveryTimer.setInterval(Recovery::INTERVAL_MS);
  connect(&m_recoveryTimer,&QTimer::timeout,this,&PinglyMotionWindow::keepUnsavedWork);
  m_recoveryTimer.start();
#endif
}

void PinglyMotionWindow::keepUnsavedWork()
{
  if(!m_recovery || !m_recovery->started()) return;
  QList<Recovery::Entry> entries;
  for(int i=0;i<animationIds.count();i++)
  {
    Animation* anim=animationIds.at(i);
    if(!anim || !anim->dirty()) continue;
    const QString copy=m_recovery->copyPath(i);
    if(!anim->writeCopy(copy).ok()) continue;
    const QString name=openFiles.value(i);
    entries.append({name==m_untitledName ? QString() : name,copy});
  }
  const QString error=m_recovery->keep(entries);
  if(!error.isEmpty()) qWarning("PinglyMotionWindow: the copy of unsaved work could not be kept: %s",qUtf8Printable(error));
}

// the name a kept animation opens under: its own .dingle file, so Save writes there as it
// would have; anything else (a new animation, an opened .bvh) opens as a new animation, so
// Save asks for a name and never writes over a file on its own
QString PinglyMotionWindow::restoredName(const QString& keptName) const
{
  const QFileInfo info(keptName);
  if(!keptName.isEmpty() && info.isAbsolute() && info.suffix().toLower()==QLatin1String("dingle") && info.dir().exists())
    return keptName;
  return m_untitledName;
}

int PinglyMotionWindow::restoreLeftBehindWork(const Recovery::Session& session)
{
  int opened=0;
  for(const Recovery::Entry& entry : session.entries)
  {
    QFile file(entry.copy);
    if(file.size()>Dingle::MAX_FILE_BYTES || !file.open(QIODevice::ReadOnly)) continue;
    const QByteArray data=file.readAll();
    const QString name=restoredName(entry.name);
    if(!checkAnimationFile(name,&data)) continue;
    bool added=false;
    if(opened==0)
    {
      if(!clearOpenFiles()) return 0;
      emit clearProps();
      added=addAnimationFile(name,&data);
      showPropsOfOpenedFile();
    }
    else
      added=addFigureFile(name,&data);
    if(!added || animationIds.isEmpty()) continue;
    // it was not saved before the program stopped, and it is not saved now
    animationIds.last()->setDirty(true);
    opened++;
  }
  if(opened>0) partChoice();
  // nothing could be opened after the open animation was closed: an empty one, as at a start
  else if(animationIds.isEmpty()) fileNew();
  // what could not be opened stays for the next start; everything else is this program's work now
  if(opened==session.entries.count()) Recovery::discard(session);
  keepUnsavedWork();
  return opened;
}

void PinglyMotionWindow::offerLeftBehindWork()
{
  // started with a file or for scripts and tests (--control): nobody is asked, nothing is removed
  if(!m_recovery || m_startedWithFileOrControl) return;
  const QList<Recovery::Session> sessions=m_recovery->leftBehind();
  if(sessions.isEmpty()) return;
  const Recovery::Session& session=sessions.first();
  QStringList names;
  for(const Recovery::Entry& entry : session.entries)
    names << (entry.name.isEmpty() ? tr("A new animation") : QFileInfo(entry.name).fileName());

  QMessageBox box(QMessageBox::Question,tr("Unsaved work"),
                  tr("PinglyMotion stopped without closing last time (%1). It kept a copy of the work "
                     "that was not saved:\n\n%2\n\nDo you want to open it again?")
                    .arg(QLocale().toString(session.saved.toLocalTime(),QLocale::ShortFormat),names.join(QLatin1Char('\n'))),
                  QMessageBox::NoButton,this);
  QPushButton* openButton=box.addButton(tr("Open it"),QMessageBox::AcceptRole);
  openButton->setToolTip(tr("Opens the kept work as unsaved. Save it to keep it."));
  QPushButton* laterButton=box.addButton(tr("Not now"),QMessageBox::RejectRole);
  laterButton->setToolTip(tr("Keeps the copy and asks again at the next start."));
  QPushButton* dropButton=box.addButton(tr("Throw it away"),QMessageBox::DestructiveRole);
  dropButton->setToolTip(tr("Deletes the kept copy. This cannot be undone."));
  box.setDefaultButton(openButton);
  box.setEscapeButton(laterButton);
  {
    const DialogGuard open;
    // one guide at a time: the helper panel steps aside while the question is open
    if(m_helper) m_helper->setHeld(true);
    box.exec();
    if(m_helper) m_helper->setHeld(false);
  }
  if(box.clickedButton()==openButton)
  {
    const int opened=restoreLeftBehindWork(session);
    if(opened>0) statusBar()->showMessage(tr("The unsaved work is open again. Save it to keep it."),10000);
    else QMessageBox::warning(this,tr("Unsaved work"),tr("The kept work could not be opened. It stays for the next start."));
  }
  else if(box.clickedButton()==dropButton)
    Recovery::discard(session);
}
