/***************************************************************************
 *   Copyright (C) 2006 by Zi Ree   *
 *   Zi Ree @ SecondLife   *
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

#ifdef __APPLE__
#include <OpenGL/gl.h>
#include <QApplication.h>
#else
#include <GL/gl.h>
#endif

#include <QDockWidget>
#include <QMatrix4x4>
#include <QOpenGLFramebufferObject>
#include <QOpenGLShaderProgram>
#include <QOpenGLContext>
#include <limits>
#include <vector>
#include <QOpenGLFunctions>
#include <QOpenGLTextureBlitter>
#include <QTimer>
#include <QMessageBox>
#include <climits>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QScopedPointer>
#include <QToolTip>

#include "animation.h"
#include "logging.h"
#include "animationview.h"
#include "bvh.h"
#include "constants.h"
#include "jointgroups.h"
#include "panellayout.h"
#include "propmanager.h"
#include "scene.h"
#include "floor.h"
#include "skeletonwalk.h"
#include "animlayer.h"
#include "jointrings.h"
#include "viewprojection.h"
#include "timelinerows.h"
#include "skinrenderer.h"

#include "usersettings.h"
#include "scenestate.h"
#include "textsize.h"
#include "theme.h"
#include "screenshotsheet.h"
#include "scriptlab/cameraoverride.h"
#include "scriptlab/environmentoverride.h"
#include "scriptlab/viewmodesoverride.h"
#include "scriptlab/effectspreview.h"
#include "viewcolours.h"
#include "viewmenuspec.h"
#include "viewtoolspec.h"
#include "propeditcard.h"

// Part of AnimationView (the 3D view): the mouse, the keys, the wheel, the hover hint and the ring and dot switches.
// Split out of animationview.cpp, which has the set-up, painting and the body; nothing here changes what the view does.

// Mouse and keys: see docs/UX_DECISIONS.md (6c, UX phase 4a) and
// Camera::gestureFor(): the camera habit decides which buttons move the camera.
// A left click selects; in the PinglyMotion habit a left drag on empty space (or
// on the body) turns the camera; rings turn joints.
void AnimationView::mouseMoveEvent(QMouseEvent* event)
{
  // pressed on a joint: once the mouse moves 5 pixels, the drag pulls it (UX phase 4b part 2)
  if(m_mouseDrag==MouseDrag::Joint)
  {
    if((event->pos()-m_pull.pressPos).manhattanLength()<5) return;
    const unsigned int selected=m_pressSelected;
    // pressing an unpicked joint picks it and pulls it in one gesture
    if(selected!=partSelected) clickSelect(selected);
    // the drag choice in the Selected joint panel; Shift when pressing does the other one
    const bool turnOnly=UserSettings::pullLimbOnDrag()==m_pull.shiftAtPress;
    if(!startPull(selected,turnOnly,false))
    {
      // it cannot be pulled now (the reason is in the status line): the rest of the drag does nothing
      m_mouseDrag=MouseDrag::Pull;
      return;
    }
    m_mouseDrag=MouseDrag::Pull;
  }
  if(m_mouseDrag==MouseDrag::Pull)
  {
    if(m_pull.active && !m_pull.viaKeys)
    {
      movePullTo(m_pull.start+QPointF(event->pos()-m_pull.pressPos));
      showPullLabel();
    }
    return;
  }

  if(m_mouseDrag==MouseDrag::Ring && m_ringDragging>=0)
  {
    // turn the joint as far as the mouse moved along the ring
    const QPoint moved=event->pos()-m_ringLastPos;
    m_ringLastPos=event->pos();
    const double lengthSquared=m_ringTangent.x()*m_ringTangent.x()+m_ringTangent.y()*m_ringTangent.y();
    double degrees=(moved.x()*m_ringTangent.x()+moved.y()*m_ringTangent.y())/lengthSquared;
    // Shift: finer control
    if(event->modifiers() & Qt::ShiftModifier) degrees*=0.2;
    emit partDragged(getSelectedPart(),
                     m_ringDragging==0 ? degrees : 0,
                     m_ringDragging==1 ? degrees : 0,
                     m_ringDragging==2 ? degrees : 0);
    update();
    return;
  }

  // a prop handle: the prop follows the mouse (src/propedit.h)
  if(m_mouseDrag==MouseDrag::Prop)
  {
    Prop* prop=selectedProp();
    if(prop && m_propDrag.active())
    {
      applyPropState(prop,m_propDrag.moveTo(event->position()));
      emit propChanged(prop);
      showPropDragLabel();
      update();
    }
    return;
  }

  if(m_mouseDrag==MouseDrag::None && m_gizmo.valid())
  {
    // over a handle of the picked prop: it lights up, and nothing under it does
    const int hover=m_gizmo.hit(event->position());
    if(hover!=m_gizmoHover)
    {
      m_gizmoHover=hover;
      update();
    }
    if(hover>=0)
    {
      setCursor(QCursor(m_gizmo.mode()==PropEdit::Mode::Size ? Qt::SizeFDiagCursor : Qt::OpenHandCursor));
      if(partHighlighted)
      {
        partHighlighted=0;
        QToolTip::hideText();
      }
      updateHoverHint();
      return;
    }
    setCursor(Qt::ArrowCursor);
  }

  if(m_mouseDrag==MouseDrag::None || m_mouseDrag==MouseDrag::Ring)
  {
    unsigned int oldPart=partHighlighted;
    partHighlighted=pickPart(event->position().toPoint().x(),event->position().toPoint().y());
    updateHoverHint();
    if(oldPart!=partHighlighted)
    {
      update();
      // the name of the joint under the mouse, next to the pointer
      const QString name=selectionName(partHighlighted);
      if(name.isEmpty() || name=="Site")
        QToolTip::hideText();
      else
        QToolTip::showText(mapToGlobal(event->pos()),name,this);
    }
    return;
  }

  // a click becomes a camera drag once the mouse has moved a little
  if(m_mouseDrag==MouseDrag::Click)
  {
    // in the Maya, Blender and Second Life habits a left drag only picks
    if(m_cameraDrag==CameraDrag::None) return;
    if((event->pos()-m_pressPos).manhattanLength()<4) return;
    m_mouseDrag=MouseDrag::Camera;
    QToolTip::hideText();
    setCursor(QCursor(Qt::BlankCursor));
  }

  QPoint dragPos=QCursor::pos();

  // since MacOSX doesn't like the old "drag and snap back" solution, we're going for a
  // more elaborate solution

  // calculate drag distance from last dragging point
  dragX=dragPos.x()-oldDragX;
  dragY=dragPos.y()-oldDragY;

  // remember the current position as last dragging point
  oldDragX=dragPos.x();
  oldDragY=dragPos.y();

  // if mouse has moved sufficiently far enough from first clicking position ...
  if(abs(clickPos.x()-dragPos.x())>100 || abs(clickPos.y()-dragPos.y())>100)
  {
    // set remembered drag position back to first click position
    oldDragX=clickPos.x();
    oldDragY=clickPos.y();
    // set mouse cursor back to first click position
    QCursor::setPos(clickPos);
  }

  if(m_mouseDrag==MouseDrag::Camera)
  {
    moveCamera(m_cameraDrag,dragX,dragY);
    update();
  }
}

void AnimationView::moveCamera(CameraDrag how,int dx,int dy)
{
  // degrees per pixel when turning
  const float turn=0.5f;
  // zoom: 1% per pixel, down = further away
  const float zoom=std::pow(1.01f,(float) dy);
  // pan: the point the camera turns around follows the mouse
  const float perPixel=2.0f*std::tan(camera()->fieldOfView()*0.5f*M_PI/180.0f)*camera()->distance()/qMax(1,height());

  switch(how)
  {
    case CameraDrag::Orbit:
      camera()->rotate(dy*turn,dx*turn);
      break;
    case CameraDrag::OrbitAndZoom:
      camera()->rotate(0,dx*turn);
      camera()->zoom(zoom);
      break;
    case CameraDrag::Pan:
      camera()->panBy(-dx*perPixel,dy*perPixel);
      break;
    case CameraDrag::Zoom:
      camera()->zoom(zoom);
      break;
    case CameraDrag::None:
      break;
  }
}

void AnimationView::mousePressEvent(QMouseEvent* event)
{
  // one drag at a time; other buttons are ignored until it ends, and so is the mouse while a
  // joint is pulled with the keys
  if(m_mouseDrag!=MouseDrag::None || m_pull.active) return;

  const Qt::KeyboardModifiers keys=event->modifiers();
  modifier=keys;
  m_dragButton=event->button();
  m_pressPos=event->pos();
  m_pressSelected=0;
  m_pressBlocked=false;

  // remember mouse position for dragging (screen pixels, see mouseMoveEvent())
  returnPos=QCursor::pos();
  clickPos=QCursor::pos();
  oldDragX=clickPos.x();
  oldDragY=clickPos.y();
  dragX=dragY=0;

  const CameraGesture gesture=Camera::gestureFor(m_cameraHabit,m_viewTool,event->button(),keys);
  m_cameraDrag=gesture.drag;

  // a camera-only gesture of the habit (right-drag, middle-drag, Alt + drag ...)
  if(!gesture.picks)
  {
    if(m_cameraDrag==CameraDrag::None) return;
    // Alt + click on a joint: turn around that joint from here (Second Life habit)
    if(event->button()==Qt::LeftButton && Camera::focusesOnAltClick(m_cameraHabit))
    {
      const unsigned int selected=pickPart(event->position().toPoint().x(),event->position().toPoint().y());
      if(selected && selected<static_cast<unsigned int>(OpenGlIds::ObjectStart))
        focusOnJoint(selected,-1);
    }
    m_mouseDrag=MouseDrag::Camera;
    QToolTip::hideText();
    setCursor(QCursor(Qt::BlankCursor));
    update();
    return;
  }

  // a handle of the picked prop (Move arrows, Turn rings, Size squares; Ctrl and Ctrl+Shift choose
  // which ones, as in Second Life): drag it to edit the prop
  if(event->button()==Qt::LeftButton && selectedProp())
  {
    rebuildGizmo();
    const int handle=m_gizmo.hit(event->position());
    if(handle>=0 && m_propDrag.start(m_gizmo,handle,event->position(),propState(selectedProp())))
    {
      m_mouseDrag=MouseDrag::Prop;
      m_gizmoHover=handle;
      QToolTip::hideText();
      setCursor(QCursor(m_propDrag.mode()==PropEdit::Mode::Size ? Qt::SizeFDiagCursor : Qt::ClosedHandCursor));
      showPropDragLabel();
      update();
      return;
    }
  }

  // left button: check out which part or prop has been clicked
  const unsigned int selected=pickPart(event->position().toPoint().x(),event->position().toPoint().y());

  // View > Click and bend on the figure is off (UX job U2): a joint or a rotation ring does
  // nothing; a click says so on release, a drag still turns the camera where the habit does
  {
    const int ringHit=static_cast<int>(selected)-static_cast<int>(OpenGlIds::RotateRingX);
    const bool onRing=ringHit>=0 && ringHit<=2 && partSelected && m_ringVisible[ringHit];
    const bool onJoint=selected && selected<static_cast<unsigned int>(OpenGlIds::ObjectStart);
    if(ViewMenuSpec::pressBlocked(m_clickAndBend,onJoint,onRing))
    {
      m_mouseDrag=MouseDrag::Click;
      m_pressBlocked=true;
      return;
    }
  }

  // a rotation ring of the selected part was grabbed: drag it to turn the joint
  const int ring=static_cast<int>(selected)-static_cast<int>(OpenGlIds::RotateRingX);
  if(ring>=0 && ring<=2 && partSelected && m_ringVisible[ring])
  {
    m_mouseDrag=MouseDrag::Ring;
    setCursor(QCursor(Qt::ClosedHandCursor));
    startRingDrag(ring,event->pos());
    update();
    return;
  }


  // a joint: a click picks it, a drag pulls the limb (UX phase 4b part 2, 6a); a joint of a
  // figure that is not active only takes a click, which makes that figure active (6m)
  if(selected && selected<static_cast<unsigned int>(OpenGlIds::ObjectStart) &&
     m_scene->getAnimation(selected/static_cast<int>(OpenGlIds::AnimationIncrement)) &&
     m_scene->getAnimation(selected/static_cast<int>(OpenGlIds::AnimationIncrement))==m_scene->getAnimation())
  {
    m_mouseDrag=MouseDrag::Joint;
    m_pressSelected=selected;
    m_pull.pressPos=event->pos();
    m_pull.shiftAtPress=keys & Qt::ShiftModifier;
    return;
  }

  // a prop or empty space: select on release, unless the mouse
  // moves first - then it turns the camera
  m_mouseDrag=MouseDrag::Click;
  m_pressSelected=selected;
}

void AnimationView::clickSelect(unsigned int selected)
{
  m_lastClicked=selected;
  // if another part than the current one has been clicked, switch off mirror mode
  if(selected!=partSelected && m_scene->getAnimation()) m_scene->getAnimation()->setMirrored(false);

  // background clicked, reset all
  if(!selected)
  {
    partSelected=0;
    mirrorSelected=0;
    propManager()->selectProp(0);
    emit backgroundClicked();
  }
  // body part clicked
  else if (selected < static_cast<unsigned int>(OpenGlIds::ObjectStart))
  {
    // another figure: the window may say no (Beginner mode, 6m), then nothing changes
    const int figure=static_cast<int>(selected/static_cast<unsigned int>(OpenGlIds::AnimationIncrement));
    if(figure<m_scene->getCountOfAnimations() && m_scene->getAnimation(figure)!=m_scene->getAnimation() &&
       m_figureGuard && !m_figureGuard(figure)) return;
    partSelected=selected;
    m_scene->selectAnimation(selected / static_cast<int>(OpenGlIds::AnimationIncrement));
    propManager()->selectProp(0);

    BVHNode* part=getSelectedPart();
    changeX = changeY = changeZ = 0;
    dragX = dragY = 0;

    emit partClicked(part,
                     QVector3D(m_scene->getAnimation()->getRotation(part)),
                     m_scene->getAnimation()->getRotationLimits(part),
                     QVector3D(m_scene->getAnimation()->getPosition())
                    );
    emit partClicked(partSelected % static_cast<int>(OpenGlIds::AnimationIncrement));
  }
  else if (selected < static_cast<unsigned int>(OpenGlIds::DragHandlStart))
  {
    // WP-01 C2: the clicked prop blinks briefly, so the user sees which one was hit
    m_blink.start(selected,m_blinkClock.elapsed());
    m_blinkTimer->start();
    emit propClicked(m_scene->getPropById(selected));
    propManager()->selectProp(selected);
  }
  updatePropCard();
  update();
}

void AnimationView::mouseReleaseEvent(QMouseEvent* event)
{
  if(event->button()!=m_dragButton || m_mouseDrag==MouseDrag::None) return;

  const MouseDrag ended=m_mouseDrag;
  m_mouseDrag=MouseDrag::None;
  m_dragButton=Qt::NoButton;
  m_cameraDrag=CameraDrag::None;
  // show mouse cursor again
  setCursor(Qt::ArrowCursor);

  if(ended==MouseDrag::Prop)
  {
    // release keeps it: one Undo step, and the status line says what happened
    m_pullLabel->hide();
    Prop* prop=selectedProp();
    const bool changed=m_propDrag.active() && m_propDrag.changed();
    const PropEdit::State before=m_propDrag.before(), after=m_propDrag.now();
    const PropEdit::Mode mode=m_propDrag.mode();
    m_propDrag.finish();
    m_gizmoHover=-1;
    propModeChanged();
    if(prop && changed) emit propEdited(prop,before,after,mode);
    update();
    return;
  }

  if(ended==MouseDrag::Click && m_pressBlocked)
  {
    m_pressBlocked=false;
    emit statusMessage(ViewMenuSpec::tr(ViewMenuSpec::clickAndBendBlocked));
  }
  else if(ended==MouseDrag::Click || ended==MouseDrag::Joint)
    clickSelect(m_pressSelected);
  else if(ended==MouseDrag::Pull)
  {
    // release sets the key; after Esc the pull is already gone
    if(m_pull.active && !m_pull.viaKeys) finishPull();
  }
  else if(ended==MouseDrag::Ring)
  {
    m_ringDragging=-1;
    update();
  }
}

void AnimationView::mouseDoubleClickEvent(QMouseEvent* event)
{
  // a camera gesture of the habit (Alt in Second Life: the press already focused)
  if(!Camera::gestureFor(m_cameraHabit,m_viewTool,event->button(),event->modifiers()).picks)
  {
    mousePressEvent(event);
    return;
  }

  // Click and bend off (UX job U2): a double click is two blocked clicks
  if(!m_clickAndBend)
  {
    mousePressEvent(event);
    return;
  }

  unsigned int selected=pickPart(event->position().toPoint().x(),event->position().toPoint().y());

  // the first click selected a joint, and its rings now lie over it (the
  // ring seen edge-on is a line through the joint): it is still that joint
  const int ring=static_cast<int>(selected)-static_cast<int>(OpenGlIds::RotateRingX);
  if(ring>=0 && ring<=2 && partSelected && m_lastClicked==partSelected)
    selected=partSelected;

  // no double clicks for props, drag handles or rings
  if (!selected || selected >= static_cast<unsigned int>(OpenGlIds::ObjectStart))
  {
    mousePressEvent(event);
    return;
  }

  // FIXME: With multiple avatars, double-clicking
  //  other avatars may require a different
  //  animation than what getAnimation() returns
  if (!m_scene->getAnimation() || m_scene->getAnimation()->getNode(selected) == 0) return;

  // the first click of the double click selected the joint already
  if(partSelected!=selected) clickSelect(selected);

  if (event->modifiers() & Qt::ShiftModifier)
  {
    // Shift + double-click: the mirrored joint moves along
    mirrorSelected=getSelectedPart()->getMirrorIndex() + (selected / static_cast<int>(OpenGlIds::AnimationIncrement)) * static_cast<int>(OpenGlIds::AnimationIncrement);
    if (mirrorSelected)
    {
      m_scene->getAnimation()->setMirrored(true);
    }
  }
  else if (event->modifiers() & Qt::ControlModifier)
  {
    // Ctrl + double-click: IK on/off (until the joint card has an IK switch, #88)
    m_scene->getAnimation()->setIK(m_scene->getAnimation()->getNode(selected),
                     !m_scene->getAnimation()->getIK(m_scene->getAnimation()->getNode(selected)));
  }
  else if(Camera::focusesOnDoubleClick(m_cameraHabit))
  {
    // double-click: look at the joint and turn around it (PinglyMotion habit)
    zoomToSelectedPart();
  }
  update();
}

void AnimationView::wheelEvent(QWheelEvent* event)
{
  // one notch (120) moves 15% closer or further; touchpads send smaller steps
  camera()->zoom(std::pow(0.85f,event->angleDelta().y()/120.0f));
  update();
}

// Tab hides and shows the panels (docs/archive/PANELS_PLAN.md, job P4). Qt's own
// handling in QWidget::event would move the keyboard focus to the next
// field instead, so Tab is taken here first. Only a plain Tab: Shift+Tab
// and the others go on as before. Tab in a panel's field or in the search
// box never comes here, because the 3D view does not have the keys then.
bool AnimationView::event(QEvent* event)
{
  if(event->type()==QEvent::KeyPress)
  {
    QKeyEvent* key=static_cast<QKeyEvent*>(event);
    // while a joint is pulled every key goes to the pull (keyPressEvent())
    if((m_pull.active || m_propDrag.active()) && (key->key()==Qt::Key_Tab || key->key()==Qt::Key_Backtab))
    {
      keyPressEvent(key);
      return true;
    }
    if(key->key()==Qt::Key_Tab && key->modifiers()==Qt::NoModifier)
    {
      key->accept();
      emit tabPressed();
      return true;
    }
  }
  // while a joint is pulled no menu key may act: the key comes to keyPressEvent(), which says
  // "Finish or cancel the pull first: Esc cancels."
  if(event->type()==QEvent::ShortcutOverride && m_pull.active)
  {
    event->accept();
    return true;
  }
  // the same while a prop handle is dragged: Esc goes to the drag
  if(event->type()==QEvent::ShortcutOverride && m_propDrag.active())
  {
    event->accept();
    return true;
  }
  return GlSurfaceWidget::event(event);
}

void AnimationView::keyPressEvent(QKeyEvent* event)
{
  int num=-1;
  float height,angle;

  // a prop handle is dragged: Esc cancels and puts the prop back; other keys wait for the release
  if(m_propDrag.active())
  {
    event->accept();
    if(event->key()==Qt::Key_Escape) cancelPropDrag();
    else if(modifier!=event->modifiers()) modifier=event->modifiers();
    return;
  }

  // pulling a joint (UX phase 4b part 2): Esc cancels; with the keys the arrow keys move it and
  // Enter sets the key; every other key waits until the pull ends (the mockup's keydown handler)
  if(m_pull.active)
  {
    const int key=event->key();
    event->accept();
    if(key==Qt::Key_Escape)
    {
      cancelPull();
      return;
    }
    if(m_pull.viaKeys)
    {
      const int step=(event->modifiers() & Qt::ShiftModifier) ? ViewToolSpec::keyStepSmall : ViewToolSpec::keyStep;
      QPointF move;
      if(key==Qt::Key_Left) move=QPointF(-step,0);
      else if(key==Qt::Key_Right) move=QPointF(step,0);
      else if(key==Qt::Key_Up) move=QPointF(0,-step);
      else if(key==Qt::Key_Down) move=QPointF(0,step);
      if(!move.isNull())
      {
        movePullTo(m_pull.target+move);
        showPullLabel();
        return;
      }
      if(key==Qt::Key_Return || key==Qt::Key_Enter || key==Qt::Key_Space)
      {
        finishPull();
        return;
      }
    }
    if(key!=Qt::Key_Shift && key!=Qt::Key_Control && key!=Qt::Key_Alt && key!=Qt::Key_Meta &&
       (event->modifiers() & (Qt::ControlModifier | Qt::MetaModifier)))
      emit statusMessage(ViewToolSpec::tr(ViewToolSpec::finishFirst));
    return;
  }
  // Enter or G picks the picked joint up (Shift + Enter: the other way than the drag choice)
  if((event->key()==Qt::Key_Return || event->key()==Qt::Key_Enter || event->key()==Qt::Key_G) &&
     !(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)))
  {
    event->accept();
    startKeyPull(event->key()!=Qt::Key_G && (event->modifiers() & Qt::ShiftModifier));
    return;
  }

  // Ctrl / Ctrl+Shift show the Turn / Size handles of a picked prop (as in Second Life)
  if(modifier!=event->modifiers())
  {
    modifier=event->modifiers();
    propModeChanged();
    update();
  }

  // a picked prop with the keys only (charter P8): arrows along X and Y, comma and period along Z
  if(Prop* prop=selectedProp())
  {
    PropEdit::Mode mode;
    const PropEdit::State before=propState(prop);
    if(const std::optional<PropEdit::State> after=PropEdit::keyStep(m_propChosenMode,event->key(),event->modifiers(),before,&mode))
    {
      event->accept();
      if(*after!=before)
      {
        applyPropState(prop,*after);
        emit propChanged(prop);
        emit propEdited(prop,before,*after,mode);
        update();
      }
      return;
    }
  }

  // WP-01 C1: Delete or Backspace removes the picked prop (the window asks first when a script uses it)
  if(PropEdit::isDeleteKey(event->key(),event->modifiers()))
  {
    if(Prop* prop=selectedProp())
    {
      event->accept();
      emit propDeleteRequested(prop);
      return;
    }
  }

  ViewTool tool;
  if(Camera::toolForKey(event->key(),event->modifiers(),&tool))
  {
    // V, O, M, Z: the tool of the left mouse button (the window chooses it, UX phase 4b)
    emit viewToolRequested(tool);
    return;
  }

  float up,around;
  if(Camera::turnForKey(event->key(),event->modifiers(),&up,&around))
  {
    // Alt + arrow keys: look around in steps
    camera()->rotate(up,around);
    update();
    return;
  }
  if(Camera::viewForKey(event->key(),event->modifiers(),&height,&angle))
  {
    // number pad (or 1, 3, 7 in the 3D view): front / side / top
    camera()->setView(height,angle);
    update();
    return;
  }
  if(Camera::isHomeKey(event->key(),event->modifiers()))
  {
    // number pad 0: home view
    resetCamera();
    return;
  }
  if(Camera::isWholeFigureKey(event->key(),event->modifiers()))
  {
    frameWholeFigure();
    return;
  }
  if(Camera::isFocusKey(m_cameraHabit,event->key(),event->modifiers()))
  {
    // F, or number pad . in the Blender habit
    zoomToSelectedPart();
    return;
  }

  switch(event->key())
  {
    case Qt::Key_PageUp:
      camera()->zoom(0.9f);
      update();
      break;
    case Qt::Key_PageDown:
      camera()->zoom(1.0f/0.9f);
      update();
      break;
    case Qt::Key_F9:
      num=0;
      break;
    case Qt::Key_F10:
      num=1;
      break;
    case Qt::Key_F11:
      num=2;
      break;
    case Qt::Key_F12:
      num=3;
      break;
    case Qt::Key_Escape:
      resetCamera();
      break;
    default:
      event->ignore();
      return;
  }

  if(num>=0)
  {
    Qt::KeyboardModifiers keyModifiers=event->modifiers();
    if(keyModifiers==Qt::ShiftModifier)
      emit storeCameraPosition(num);
    else if(keyModifiers==Qt::NoModifier)
    {
      emit restoreCameraPosition(num);
      update();
    }
  }
  event->ignore();
}

void AnimationView::keyReleaseEvent(QKeyEvent* event)
{
  if(modifier!=event->modifiers())
  {
    modifier=event->modifiers();
    propModeChanged();
    update();
  }
  event->ignore();
}

void AnimationView::leaveEvent(QEvent* event)
{
  setHoverHint(QString());
  GlSurfaceWidget::leaveEvent(event);
}

void AnimationView::setViewTool(ViewTool tool)
{
  m_viewTool=tool;
  if(underMouse()) updateHoverHint();
}

void AnimationView::setShowRings(bool on)
{
  m_showRings=on;
  update();
}

void AnimationView::setShowFloor(bool on)
{
  m_showFloor=on;
  update();
}

void AnimationView::setShowJointDots(bool on)
{
  m_showJointDots=on;
  update();
}

void AnimationView::setClickAndBend(bool on)
{
  m_clickAndBend=on;
  if(underMouse()) updateHoverHint();
  update();
}

void AnimationView::updateHoverHint()
{
  if(m_viewTool!=ViewTool::Pick)
  {
    setHoverHint(ViewToolSpec::toolHoverHint(m_viewTool));
    return;
  }
  if(m_pull.active) return;
  // a picked prop: what a drag does in the mode in use (PROPED-20 to PROPED-22), unless a joint
  // is under the mouse
  if(selectedProp() && (m_gizmoHover>=0 || !partHighlighted || partHighlighted>=static_cast<unsigned int>(OpenGlIds::ObjectStart)))
  {
    setHoverHint(PropEdit::hintText(currentPropEditMode()));
    return;
  }
  const int ring=static_cast<int>(partHighlighted)-static_cast<int>(OpenGlIds::RotateRingX);
  if(ring>=0 && ring<=2 && partSelected && ViewMenuSpec::ringsShown(m_showRings,m_clickAndBend))
  {
    setHoverHint(ViewToolSpec::ringHoverHint(ring));
    return;
  }
  // over a joint: a click picks it, a drag pulls it (the mockup's HINT-02); with Click and
  // bend off it says how to turn that on (UX job U2)
  const QString name=selectionName(partHighlighted);
  const bool overJoint=!name.isEmpty() && name!=QLatin1String("Site");
  if(overJoint && !m_clickAndBend)
  {
    setHoverHint(ViewMenuSpec::tr(ViewMenuSpec::clickAndBendBlocked));
    return;
  }
  setHoverHint(overJoint ? ViewToolSpec::tr(ViewToolSpec::jointHover) : QString());
}

void AnimationView::setHoverHint(const QString& hint)
{
  if(hint==m_hoverHint) return;
  m_hoverHint=hint;
  emit hoverHintChanged(hint);
}

void AnimationView::jointGroupsChanged()
{
  JointGroups::update();
  update();
}

void AnimationView::setBodyLight(int brightness, int shine, int warmth, bool floorShadow)
{
  SkinRenderer::Look look;
  look.brightness=qBound(0,brightness,100)/100.0f;
  look.shine=qBound(0,shine,100)/100.0f;
  look.warmth=qBound(0,warmth,100)/100.0f;
  look.shadow=floorShadow;
  m_skinRenderer.setLook(look);
  update();
}
