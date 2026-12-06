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

// Part of AnimationView (the 3D view): drawing a figure, its joint rings, worn meshes and the rotation rings, and starting a ring drag.
// Split out of animationview.cpp, which has the set-up, painting and the body; nothing here changes what the view does.

// NOTE: joints == motion for now
void AnimationView::drawPart(Animation* anim,unsigned int currentAnimationIndex,int frame,BVHNode* motion,BVHNode* jointRoot,int mode)
{
  const bool selecting=isPicking();
  if(motion && jointRoot)
  {
    selectName++;
    SceneState::pushMatrix();
    // the male skeleton moves jointRoot further from bigger parents
    const QVector3D offset=QVector3D(jointRoot->offset[0],jointRoot->offset[1],jointRoot->offset[2])*m_parentScale
                          +m_avatarSkin.jointShift(jointRoot->name());
    const QVector3D ownScale=m_avatarSkin.jointScale(jointRoot->name());
    SceneState::translate(offset.x(),offset.y(),offset.z());
    if(motion->type==BVH_NO_SL)
    {
      selectName++;
      motion=motion->child(0);
    }
    // the line from the parent joint to this one (src/jointrings.h): always
    // drawn, not to the hip from the floor, not to joints of hidden groups
    // and to face joints only while the face is in focus
    if(mode==MODE_SKELETON && !selecting &&
       JointRings::hasBone(jointRoot->type==BVH_ROOT,motion->type==BVH_END,JointGroups::shown(motion->name()),
                           isFaceBone(motion->name()),faceFocus(),m_hideMarkers))
    {
      // the bones of a pulled limb and the bone to the selected joint in accent_text
      const bool pulledBone=m_pull.active && (m_pullPreview.contains(motion) || motion==m_pull.pull.pulled);
      const bool selectedBone=(partSelected==selectName);
      const qreal ratio=m_renderSize.isValid() ? 1.0 : devicePixelRatioF();
      SceneState::setLineWidth(float(JointRings::boneWidth(selectedBone,pulledBone)*ratio));
      const bool lighting=SceneState::lighting();
      SceneState::setLighting(false);
      drawWithShader(GL_LINES,{-offset,QVector3D(0,0,0)},
                     ViewColours::vector(JointRings::boneColour(pulledBone || selectedBone,Theme::isDark())));
      SceneState::setLighting(lighting);
      SceneState::setLineWidth(1);
    }
    // View > Joint dots off: not drawn, but still there while picking (UX job U2)
    if(mode==MODE_RINGS && ViewMenuSpec::dotsDrawn(m_showJointDots,selecting) &&
       JointRings::hasRing(motion->type==BVH_END,JointGroups::shown(motion->name()),
                           isFaceBone(motion->name()),faceFocus(),m_hideMarkers))
      drawJointRing(anim,motion);

    // where this joint's frame is before its own turn, for pulling a joint (UX phase 4b part 2)
    if(mode==MODE_PARTS && !selecting)
      m_jointFrames.insert(motion,m_viewMatrix.inverted()*SceneState::modelview());
    // a pull shows its turns before it is released
    const auto previewed=m_pullPreview.constFind(motion);
    QVector3D rotation = previewed!=m_pullPreview.constEnd() ? previewed.value() : motion->frameData(frame).rotation();
    // a joint the layer does not move plays the dance under it (WP-11)
    if(m_drawDance && previewed==m_pullPreview.constEnd() && !m_layerMoved.contains(motion))
    {
      const BVHNode* danceJoint=m_danceNodes.value(motion->name());
      if(danceJoint) rotation=danceJoint->frameData(m_danceFrame).rotation();
    }
    for(int i=0;i<motion->numChannels;i++)
    {
/*
      float value;
      if(motion->ikOn)
        value = motion->frame[frame][i] + motion->ikRot[i];
      else
        value = motion->frame[frame][i];

      switch(motion->channelType[i]) {
        case BVH_XROT: SceneState::rotate(value, 1, 0, 0); break;
        case BVH_YROT: SceneState::rotate(value, 0, 1, 0); break;
        case BVH_ZROT: SceneState::rotate(value, 0, 0, 1); break;
        default: break;
      } */

      QVector3D ikRotation;
      if(motion->ikOn) ikRotation = motion->ikRotation;

      // need to do rotations in the right order
      switch(motion->channelType[i])
      {
        case BVH_XROT: SceneState::rotate(rotation.x() + ikRotation.x(), 1, 0, 0); break;
        case BVH_YROT: SceneState::rotate(rotation.y() + ikRotation.y(), 0, 1, 0); break;
        case BVH_ZROT: SceneState::rotate(rotation.z() + ikRotation.z(), 0, 0, 1); break;
        default: break;
      }

      // rotation rings: also drawn while picking, so they can be grabbed
      if(mode==MODE_ROT_AXES && partSelected==selectName && ViewMenuSpec::ringsShown(m_showRings,m_clickAndBend))
      {
        const int ringX=static_cast<int>(OpenGlIds::RotateRingX);
        const int hovered=static_cast<int>(partHighlighted)-ringX;
        switch(motion->channelType[i])
        {
          case BVH_XROT: drawCircle(0,m_ringRadius,hovered==0 || m_ringDragging==0); break;
          case BVH_YROT: drawCircle(1,m_ringRadius,hovered==1 || m_ringDragging==1); break;
          case BVH_ZROT: drawCircle(2,m_ringRadius,hovered==2 || m_ringDragging==2); break;
          default: break;
        }
      }
    }
    // jointRoot of a hidden group take the name of the nearest shown joint
    // above them, so clicking or hovering the body there picks that joint
    const unsigned int shownAncestor=m_shownAncestor;
    const bool jointShown=JointGroups::shown(motion->name());
    if(jointShown) m_shownAncestor=selectName;
    const unsigned int colorName=jointShown ? selectName : m_shownAncestor;

    if(mode==MODE_PARTS || mode==MODE_COLLECT)
    {
      const QMatrix4x4 current=SceneState::modelview();

      // remember where the selected part is in the world, for "zoom to part"
      if(mode==MODE_PARTS && !selecting)
      {
        const QVector3D position=(m_viewMatrix.inverted()*current).map(QVector3D(0,0,0));
        m_jointPositions.insert(selectName,position);
        if(partSelected==selectName)
        {
          m_selectedPosition=position;
          m_haveSelectedPosition=true;
        }
      }
      if(selecting) pickName(selectName);
      // the body's colour from the tokens of the current theme (src/viewcolours.h)
      using ViewColours::BodyPart;
      BodyPart bodyPart=BodyPart::Normal;
      if(partSelected==colorName)
        bodyPart=BodyPart::Selected;
      else if(anim->getMirrored() && mirrorSelected==colorName)
        bodyPart=BodyPart::MirrorPartner;
      else if(m_pull.active && m_pullPreview.contains(motion))
        bodyPart=BodyPart::Pulled;   // as the mockup's pulled bones
      else if(partHighlighted==colorName)
        bodyPart=BodyPart::Hovered;
      const QVector4D bodyColour=ViewColours::vector(ViewColours::body(bodyPart,anim->getIK(motion)));
      SceneState::setColor(bodyColour.x(),bodyColour.y(),bodyColour.z(),bodyColour.w());

      if(mode==MODE_COLLECT)
      {
        // the avatar mesh is drawn in one go after this walk, see drawSkin()
        SkinJointState state;
        state.matrix=current;
        const QVector4D color=SceneState::color();
        state.color[0]=color.x();
        state.color[1]=color.y();
        state.color[2]=color.z();
        state.color[3]=color.w();
        state.selectName=colorName;
        m_skinJointStates.insert(motion->name(),state);
      }
      else
      {
      // Bento bones have no body mesh: they are clicked by their ring (MODE_RINGS)

      for(unsigned int index=0;index< (unsigned int) propManager()->count();index++)
      {
        Prop* prop=propManager()->at(index);
        if(prop->isAttached()==selectName) drawProp(prop);
      } // for
      } // MODE_PARTS
    }
    const QVector3D parentScale=m_parentScale;
    m_parentScale=ownScale;
    for(int i=0;i<motion->numChildren();i++)
    {
      drawPart(anim,currentAnimationIndex,frame,motion->child(i),jointRoot->child(i),mode);
    }
    m_parentScale=parentScale;
    m_shownAncestor=shownAncestor;
    SceneState::popMatrix();
  }
}

// which joints of this animation have changed (TimelineRows::jointChanged),
// by track, for the colour of their rings; the hip also counts as changed
// when the Avatar Position moved
void AnimationView::updateRingChanged(Animation* anim)
{
  m_ringChanged.fill(false,m_partNames.count());
  for(int track=0;track<m_partNames.count();track++)
    m_ringChanged[track]=TimelineRows::jointChanged(anim,track);
  if(m_ringChanged.count()>1 && m_ringChanged.at(0)) m_ringChanged[1]=true;
}

// the ring of the joint being walked (selectName), at the origin of the
// current matrix: a flat ring facing the camera, of a fixed size on the screen,
// moved toward the camera by the body's depth there (src/jointrings.h)
void AnimationView::drawJointRing(Animation* anim,const BVHNode* joint)
{
  const unsigned int track=selectName % static_cast<unsigned int>(OpenGlIds::AnimationIncrement);
  JointRings::State state;
  state.selected=(partSelected==selectName);
  state.hovered=(partHighlighted==selectName);
  state.changed=track<static_cast<unsigned int>(m_ringChanged.count()) && m_ringChanged.at(int(track));
  state.area=TimelineRows::areaOf(joint->name());

  const qreal ratio=m_renderSize.isValid() ? 1.0 : devicePixelRatioF();
  const QSize viewport=m_renderSize.isValid() ? m_renderSize
                                              : QSize(qMax(1,int(width()*ratio)),qMax(1,int(height()*ratio)));
  const QMatrix4x4 projection=SceneState::projection();
  const QVector3D eye=SceneState::modelview().map(QVector3D(0,0,0));
  const QVector3D centre=JointRings::lifted(projection,eye,JointRings::lift(joint->name())*anim->getAvatarScale());
  const QVector2D pixel=JointRings::pixelSize(projection,centre,viewport);
  const float outer=float(JointRings::radius*ratio);

  SceneState::pushMatrix();
  SceneState::loadIdentity();
  const bool lighting=SceneState::lighting();
  SceneState::setLighting(false);
  if(isPicking())
  {
    // the whole disc can be clicked, also inside a hollow ring
    pickName(selectName);
    drawWithShader(GL_TRIANGLES,JointRings::ringTriangles(centre,pixel,outer,0.0f),QVector4D());
  }
  else
  {
    const bool dark=Theme::isDark();
    const float inner=outer-float(JointRings::edgeWidth(state)*ratio);
    const QColor fill=JointRings::fillColour(state,dark);
    if(fill.isValid())
      drawWithShader(GL_TRIANGLES,JointRings::ringTriangles(centre,pixel,inner,0.0f),ViewColours::vector(fill));
    drawWithShader(GL_TRIANGLES,JointRings::ringTriangles(centre,pixel,outer,inner),
                   ViewColours::vector(JointRings::edgeColour(state,dark)));
  }
  SceneState::setLighting(lighting);
  SceneState::popMatrix();
}

// Draws the avatar body, bent to fit the joints found by the last
// MODE_COLLECT walk. In picking mode every triangle carries the name of the
// joint it mostly belongs to, so clicking the body selects that joint.
void AnimationView::drawSkin()
{
  if(!m_avatarSkin.isLoaded()) return;

  const QStringList& names=m_avatarSkin.jointNames();
  QVector<QMatrix4x4> matrices;
  QVector<const SkinJointState*> states;
  for(const QString& name : names)
  {
    auto found=m_skinJointStates.constFind(name);
    if(found==m_skinJointStates.constEnd()) return;   // skeleton without this joint
    matrices << found->matrix;
    states << &found.value();
  }
  // the graphics card bends the mesh; same projection and fog as the rest
  // of the scene. Also used for picking by colour.
  if(m_skinRenderer.isReady())
  {
    QVector<QMatrix4x4> positions;
    QVector<QMatrix3x3> normals;
    m_avatarSkin.skinMatrices(matrices,&positions,&normals);
    QVector<QVector4D> colors;
    colors.reserve(states.size());
    QVector<unsigned int> pickNames;
    pickNames.reserve(states.size());
    // the figure that is not active is drawn in text_disabled (6m)
    const QVector4D otherColour=ViewColours::vector(Theme::color(Theme::Token::TextDisabled));
    for(const SkinJointState* state : states)
    {
      if(m_otherFigure && !m_colorPicking) colors << otherColour;
      else colors << QVector4D(state->color[0],state->color[1],state->color[2],state->color[3]);
      pickNames << state->selectName;
    }

    m_skinRenderer.draw(m_avatarSkin,positions,normals,colors,pickNames,m_colorPicking,
                        SceneState::projection(),currentFog());
    drawWornMeshes();
    // its shadow is drawn after the floor
    if(!m_colorPicking)
    {
      ShadowCaster caster;
      caster.positions=positions;
      caster.normals=normals;
      caster.male=m_avatarSkin.isMale();
      m_shadowCasters << caster;
    }
    return;
  }
}

// Worn mesh props (WP-10 A2) on the figure drawSkin() just drew: each bent with the same joint
// matrices as the body, in the prop's colour. Only the active figure wears them (the other figure
// of two is drawn plain, 6m). A click on a worn mesh picks the joint under it, as on the body.
void AnimationView::drawWornMeshes()
{
  if(m_otherFigure || !m_skinRenderer.isReady()) return;
  for(unsigned int index=0;index<(unsigned int) propManager()->count();index++)
  {
    const Prop* prop=propManager()->at(index);
    const QSharedPointer<AvatarSkin> skin=wornSkin(prop);
    if(!skin) continue;

    QVector<QMatrix4x4> matrices;
    QVector<unsigned int> pickNames;
    bool complete=true;
    for(const QString& name : skin->jointNames())
    {
      auto found=m_skinJointStates.constFind(name);
      if(found==m_skinJointStates.constEnd()) { complete=false; break; }   // skeleton without this joint
      matrices << found->matrix;
      pickNames << found->selectName;
    }
    if(!complete) continue;

    Prop::State state=Prop::Normal;
    if(propManager()->getSelectedPropId()==prop->id()) state=Prop::Selected;
    else if(partHighlighted==prop->id()) state=Prop::Highlighted;
    const QColor flash=(!isPicking() && m_blink.lit(prop->id(),m_blinkClock.elapsed())) ? ViewColours::propBlink() : QColor();
    const QColor colour=prop->stateColour(state,flash);
    const QVector4D tint(colour.redF(),colour.greenF(),colour.blueF(),prop->drawAlpha());

    QVector<QMatrix4x4> positions;
    QVector<QMatrix3x3> normals;
    skin->skinMatrices(matrices,&positions,&normals);
    const QVector<QVector4D> colors(matrices.size(),tint);
    m_skinRenderer.draw(*skin,positions,normals,colors,pickNames,m_colorPicking,SceneState::projection(),currentFog());
  }
}

// a point on a rotation ring; angle in radians
static QVector3D ringPoint(int axis,float radius,float angle)
{
  const float c=radius*cos(angle);
  const float s=radius*sin(angle);
  switch(axis)
  {
    case 0: return QVector3D(0,c,s);
    case 1: return QVector3D(c,0,s);
    default: return QVector3D(c,s,0);
  }
}

// Draws one rotation ring (0 = X red, 1 = Y green, 2 = Z blue) as a round
// band, thick enough to grab with the mouse. In picking mode the ring gets
// its own name, so a click on it can be told from a click on the body.
void AnimationView::drawCircle(int axis,float radius,bool strong)
{
  const bool picking=isPicking();

  const int segments=72;
  const int sides=8;
  // a little fatter while picking, so the ring is easy to hit
  const float tube=picking ? 0.5f : (strong ? 0.32f : 0.18f);
  QVector3D axisDirection(axis==0,axis==1,axis==2);

  const QVector4D ringColor=ViewColours::vector(ViewColours::ring(axis,strong));
  if(picking) pickName(static_cast<int>(OpenGlIds::RotateRingX)+axis);
  else
  {
    // remember where the ring is on screen, for dragging it
    m_ringMatrix[axis]=SceneState::projection()*SceneState::modelview();
    m_ringVisible[axis]=true;
    SceneState::setColor(ringColor.x(),ringColor.y(),ringColor.z(),ringColor.w());
  }

  // the tube as triangles
  QVector<QVector3D> positions,normals;
  positions.reserve(segments*sides*6);
  normals.reserve(segments*sides*6);
  auto corner=[&](int i,int j)
  {
    const float angle=2*M_PI*i/segments;
    const float around=2*M_PI*j/sides;
    const QVector3D outwards=ringPoint(axis,1.0f,angle);
    const QVector3D normal=outwards*cos(around)+axisDirection*sin(around);
    positions << outwards*radius+normal*tube;
    normals << normal;
  };
  // the back half of the ring (further away than the joint) is drawn faint, as in the mockup
  // (opacity 0.35, or 0.6 while hovered or dragged): mixed with the background
  QVector<QVector4D> colours;
  colours.reserve(segments*sides*6);
  const QVector4D backColour=picking ? ringColor :
    ViewColours::vector(Theme::mix(ViewColours::ring(axis,strong),Theme::color(Theme::Token::Background),strong ? 0.4 : 0.65));
  float centreDepth=0;
  if(!picking)
  {
    const QVector4D centreClip=m_ringMatrix[axis]*QVector4D(0,0,0,1);
    centreDepth=centreClip.w()!=0.0f ? centreClip.z()/centreClip.w() : centreClip.z();
  }
  for(int i=0;i<segments;i++)
  {
    bool back=false;
    if(!picking)
    {
      float depth=0;
      ringPointOnScreen(axis,2*M_PI*(i+0.5f)/segments,&depth);
      back=depth>centreDepth;
    }
    for(int j=0;j<sides;j++)
    {
      corner(i,j); corner(i+1,j); corner(i+1,j+1);
      corner(i,j); corner(i+1,j+1); corner(i,j+1);
    }
    for(int k=0;k<sides*6;k++) colours << (back ? backColour : ringColor);
  }
  drawWithShader(GL_TRIANGLES,positions,normals,colours);

  // where its letter goes: the ring point furthest along the mockup's direction for this
  // axis on the screen, front half first (renderRings(): DIRS and the bonus of 40)
  if(!picking)
  {
    static const float dirs[3][2]={{1.0f,-0.35f},{-1.0f,-0.35f},{0.25f,1.0f}};
    const QPointF centre=ViewProjection::toWidget(m_ringMatrix[axis]*QVector4D(0,0,0,1),width(),height());
    float bestValue=-1e9f;
    for(int i=0;i<=48;i++)
    {
      float depth=0;
      const QPointF point=ringPointOnScreen(axis,2*M_PI*i/48,&depth);
      const float value=(point.x()-centre.x())*dirs[axis][0]+(point.y()-centre.y())*dirs[axis][1]+(depth<=centreDepth ? 40.0f : 0.0f);
      if(value>bestValue)
      {
        bestValue=value;
        m_ringLabelPos[axis]=point;
      }
    }
    m_ringLabelShown[axis]=true;
  }

  // the axis itself, as a thin line (not pickable)
  if(!picking)
  {
    SceneState::setLineWidth(strong ? 3 : 1);
    drawWithShader(GL_LINES,{-axisDirection*radius,axisDirection*radius},ringColor);
  }
}

// where a point of a rotation ring is in the widget, in widget pixels
QPointF AnimationView::ringPointOnScreen(int axis,float angle,float* depth) const
{
  return ViewProjection::toWidget(m_ringMatrix[axis]*QVector4D(ringPoint(axis,m_ringRadius,angle),1.0f),width(),height(),depth);
}

// A ring was clicked: find the spot that was grabbed and which way on the
// screen it moves when the joint turns. Dragging along that direction then
// turns the joint, like pushing the rim of a wheel.
void AnimationView::startRingDrag(int axis,const QPoint& mouse)
{
  m_ringDragging=axis;
  m_ringLastPos=mouse;

  const int samples=360;
  // nearest ring point under the mouse; of near and far side take the near one
  float bestDistance=1e9f;
  for(int i=0;i<samples;i++)
  {
    const QPointF d=ringPointOnScreen(axis,2*M_PI*i/samples)-QPointF(mouse);
    bestDistance=qMin(bestDistance,(float) std::hypot(d.x(),d.y()));
  }
  float grabbed=0;
  float bestDepth=1e9f;
  for(int i=0;i<samples;i++)
  {
    float depth;
    const QPointF d=ringPointOnScreen(axis,2*M_PI*i/samples,&depth)-QPointF(mouse);
    if(std::hypot(d.x(),d.y())<=bestDistance+6.0f && depth<bestDepth)
    {
      bestDepth=depth;
      grabbed=2*M_PI*i/samples;
    }
  }

  // a positive turn moves ring points towards larger angles (X, Z) or smaller ones (Y)
  const float degree=M_PI/180.0f*(axis==1 ? -1.0f : 1.0f);
  QPointF tangent=ringPointOnScreen(axis,grabbed+degree)-ringPointOnScreen(axis,grabbed);
  // seen edge-on the grabbed spot hardly moves on screen: keep it usable
  const float length=std::hypot(tangent.x(),tangent.y());
  const float minimum=0.5f;
  if(length<0.001f) tangent=QPointF(minimum,0);
  else if(length<minimum) tangent*=minimum/length;
  m_ringTangent=tangent;
}

PropManager* AnimationView::propManager() const
{
  return m_scene->propManager();
}
