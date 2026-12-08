/*
 * PinglyMotion - the window side of the named body list (src/bodylist.h)
 *
 * View > Body ends with the user's own bodies by name: one click puts that
 * body's shape on the figure, as Open a shape file... would, and it is kept
 * for the next start the same way (BodyShape::remember). Keep this shape as a
 * body... adds the shape on the figure to the list (or marks the body that has
 * it already) and opens Bodies and hover... (src/bodylistdialog.h), where the
 * body gets its name and its own hover table. The body whose shape is on the
 * figure is ticked; a shape from a file or from Aurora that is in no body
 * leaves every body unticked. The list is kept in bodies.json next to the
 * settings file.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QAction>
#include <QActionGroup>
#include <QMenu>
#include <QStatusBar>

#include "bodylistdialog.h"
#include "dialogguard.h"
#include "menuspec.h"
#include "pinglymotionwindow.h"
#include "viewmenuspec.h"

void PinglyMotionWindow::restoreBodies()
{
  QString error;
  BodyList::List list;
  if(BodyList::load(list,&error)) m_bodies=list;
  else if(!error.isEmpty()) statusBar()->showMessage(error,10000);
  updateBodyList();
}

void PinglyMotionWindow::syncActiveBody()
{
  const QByteArray& xml=m_currentBodyShape.xml;
  QString active;
  if(!xml.isEmpty())
  {
    const int now=m_bodies.activeIndex();
    // the body ticked now keeps the tick while its shape is on the figure (two bodies may share one)
    if(now>=0 && m_bodies.bodies[now].xml==xml) active=m_bodies.bodies[now].name;
    else if(const int same=BodyList::indexOfShape(m_bodies,xml); same>=0) active=m_bodies.bodies[same].name;
  }
  if(active!=m_bodies.active)
  {
    m_bodies.active=active;
    const QString error=BodyList::save(m_bodies);
    if(!error.isEmpty()) statusBar()->showMessage(error,10000);
  }
  updateBodyList();
}

void PinglyMotionWindow::updateBodyList()
{
  if(!m_bodyMenu || !m_bodyKeepAction || !m_bodyListAction || !m_bodyNoneAction) return;
  for(QAction* action : std::as_const(m_bodyPickActions))
  {
    // the menu may be calling one of them right now (its triggered), so it goes later, out of sight
    m_bodyMenu->removeAction(action);
    action->setObjectName(QString());
    action->setParent(nullptr);
    action->deleteLater();
  }
  m_bodyPickActions.clear();
  QActionGroup* group=nullptr;
  for(int i=0; i<m_bodies.bodies.size(); ++i)
  {
    const BodyList::Body& body=m_bodies.bodies[i];
    QAction* action=new QAction(body.name,m_bodyMenu);
    action->setObjectName(QStringLiteral("viewBodyPickAction%1").arg(i+1));
    action->setCheckable(true);
    action->setChecked(i==m_bodies.activeIndex());
    action->setData(body.name);
    const QString tip=ViewMenuSpec::tr(MenuSpec::bodyPickTip);
    action->setToolTip(tip);
    action->setStatusTip(tip);
    if(!group)
    {
      group=new QActionGroup(action);
      group->setExclusionPolicy(QActionGroup::ExclusionPolicy::ExclusiveOptional);
    }
    group->addAction(action);
    const QString name=body.name;
    connect(action,&QAction::triggered,this,[this,name]() { pickBody(name); });
    m_bodyMenu->insertAction(m_bodyNoneAction,action);
    m_bodyPickActions << action;
  }
  // the empty list says what to do instead (charter P4, P6)
  m_bodyNoneAction->setVisible(m_bodies.bodies.isEmpty());
  m_bodyNoneAction->setEnabled(false);
  m_bodyNoneAction->setToolTip(ViewMenuSpec::tr(MenuSpec::bodyNoneTip));
  m_bodyNoneAction->setStatusTip(m_bodyNoneAction->toolTip());

  auto set=[](QAction* action,const QString& reason,const char* tip)
  {
    action->setEnabled(reason.isEmpty());
    const QString text=reason.isEmpty() ? ViewMenuSpec::tr(tip) : reason;
    action->setToolTip(text);
    action->setStatusTip(text);
  };
  const bool hasShape=!m_currentBodyShape.xml.isEmpty();
  set(m_bodyKeepAction,
      MenuSpec::bodyKeepBlocked(hasShape,BodyList::indexOfShape(m_bodies,m_currentBodyShape.xml)>=0,m_bodies.isFull()),
      MenuSpec::bodyKeepTip);
  set(m_bodyListAction,m_bodies.bodies.isEmpty() ? ViewMenuSpec::tr(MenuSpec::bodyListEmpty) : QString(),MenuSpec::bodyListTip);
}

bool PinglyMotionWindow::pickBody(const QString& name)
{
  const int index=m_bodies.indexOf(name);
  if(index<0) { updateBodyList(); return false; }
  const BodyList::Body body=m_bodies.bodies[index];
  BodyShape::Shape shape;
  const QString error=BodyList::shapeOf(body,shape);
  if(!error.isEmpty())
  {
    statusBar()->showMessage(tr("The body %1 could not be put on the figure: %2").arg(body.name,error),10000);
    updateBodyList();
    return false;
  }
  m_bodies.active=body.name;
  applyBodyShape(shape);
  // kept for the next start as any other shape; the list keeps which body it is
  const QString kept=BodyShape::remember(body.xml,body.source,body.fileName,body.leftOut);
  const QString saved=BodyList::save(m_bodies);
  const QString height=QString::number(shape.heightCm/100.0,'f',2);
  QString text=tr("The figure now has the body %1: %2 m tall.").arg(body.name,height);
  text+=QLatin1Char(' ')+(body.hover.size()==1 ? tr("Its hover table has 1 pose.")
                                                : tr("Its hover table has %1 poses.").arg(body.hover.size()));
  if(!kept.isEmpty()) text+=QLatin1Char(' ')+kept;
  if(!saved.isEmpty()) text+=QLatin1Char(' ')+saved;
  statusBar()->showMessage(text,10000);
  return true;
}

int PinglyMotionWindow::keepBodyShapeAsBody()
{
  const bool hasShape=!m_currentBodyShape.xml.isEmpty();
  int index=BodyList::indexOfShape(m_bodies,m_currentBodyShape.xml);
  const QString blocked=MenuSpec::bodyKeepBlocked(hasShape,index>=0,m_bodies.isFull());
  if(!blocked.isEmpty())
  {
    statusBar()->showMessage(blocked,8000);
    updateBodyList();
    return -1;
  }
  const bool isNew=index<0;
  if(isNew)
  {
    QString error;
    index=BodyList::add(m_bodies,BodyList::suggestedName(m_bodies,m_currentBodyShape),m_currentBodyShape,&error);
    if(index<0)
    {
      statusBar()->showMessage(error,8000);
      return -1;
    }
  }
  m_bodies.active=m_bodies.bodies[index].name;
  const QString saved=BodyList::save(m_bodies);
  updateBodyList();
  const QString name=m_bodies.bodies[index].name;
  QString text=isNew ? tr("The shape on the figure is kept as the body %1.").arg(name)
                     : tr("The shape on the figure is the body %1 already.").arg(name);
  if(!saved.isEmpty()) text+=QLatin1Char(' ')+saved;
  statusBar()->showMessage(text,10000);
  return index;
}

void PinglyMotionWindow::setBodies(const BodyList::List& list)
{
  m_bodies=list;
  const QString saved=BodyList::save(m_bodies);
  syncActiveBody();
  statusBar()->showMessage(saved.isEmpty() ? tr("Your bodies and their hover tables are kept.") : saved,8000);
}

void PinglyMotionWindow::bodyKeepFromMenu()
{
  const int index=keepBodyShapeAsBody();
  if(index>=0) openBodyList(index);
}

void PinglyMotionWindow::bodyListFromMenu()
{
  updateBodyList();
  if(!m_bodyListAction->isEnabled()) return;
  openBodyList(-1);
}

void PinglyMotionWindow::openBodyList(int selected)
{
  BodyListDialog dialog(m_bodies,selected,this);
  int answer=QDialog::Rejected;
  {
    const DialogGuard open;
    answer=dialog.exec();
  }
  if(answer!=QDialog::Accepted) return;
  setBodies(dialog.list());
}
