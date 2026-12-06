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

// Part of AnimationView (the 3D view): the camera, choosing a joint or prop, zooming to it, pulling a key, chain lines, figure tags and the prop gizmo.
// Split out of animationview.cpp, which has the set-up, painting and the body; nothing here changes what the view does.

Camera* AnimationView::camera() const
{
  return m_scene->camera();
}

BVHNode* AnimationView::getSelectedPart()
{
  Animation* current=m_scene->getAnimation();
  return current ? current->getNode(partSelected % static_cast<int>(OpenGlIds::AnimationIncrement)) : nullptr;
}

unsigned int AnimationView::getSelectedPartIndex()
{
  return partSelected % static_cast<int>(OpenGlIds::AnimationIncrement);
}

void AnimationView::setMeshModels(QSharedPointer<Mesh> cubeMesh, QSharedPointer<Mesh> sphereMesh, QSharedPointer<Mesh> coneMesh)
{
  m_cubeMeshModel.reset(new MeshModel(cubeMesh));
  m_sphereMeshModel.reset(new MeshModel(sphereMesh));
  m_coneMeshModel.reset(new MeshModel(coneMesh));

  // Scale cube to an edge length of 2 instead of 1
  m_cubeMeshModel->scale(2.0f, 2.0f, 2.0f);
  // Scale cone to a height of 3 instead of 2
  m_coneMeshModel->scale(1.0f, 1.0f, 1.5f);
}
void AnimationView::selectPart(int partNum)
{
  Animation* current=m_scene->getAnimation();
  BVHNode* node=current ? current->getNode(partNum) : nullptr;

  if(!node)
  {
    qCWarning(lcView,"selectPart(%d): node==0!",partNum);
    return;
  }

  if(node->type==BVH_END)
  {
    partSelected=0;
    mirrorSelected=0;
    propManager()->selectProp(0);
    emit backgroundClicked();
    updatePropCard();
    update();
  }
  else selectPart(node);
}

void AnimationView::selectPart(BVHNode* node)
{
  if(!node)
  {
    qCWarning(lcView,"selectPart(node): node==0!");
    return;
  }

  // make sure no prop is selected anymore
  propManager()->selectProp(0);
  updatePropCard();

  // find out the index count of the animation we're working with currently
  int animationIndex=m_scene->getIndexOfAnimation(m_scene->getAnimation());

  // get the part index to be selected, including the proper animation increment
  // FIXME: when we are adding support for removing animations we need to remember
  //        the increment for each animation so they don't get confused
  partSelected = m_scene->getAnimation()->getPartIndex(node) + static_cast<int>(OpenGlIds::AnimationIncrement) * animationIndex;
  emit partClicked(node,
                   QVector3D(m_scene->getAnimation()->getRotation(node)),
                   m_scene->getAnimation()->getRotationLimits(node),
                   QVector3D(m_scene->getAnimation()->getPosition())
                  );
  update();
}

void AnimationView::selectProp()
{
  // make sure no part is selected anymore
  partSelected=0;
  mirrorSelected=0;
  updatePropCard();
  update();
}

// F key, number pad . or double-click: move the camera close to the selected
// part (closer for face bones); the camera then turns around it
bool AnimationView::focusOnPickedJoint()
{
  if(!partSelected || partSelected>=static_cast<unsigned int>(OpenGlIds::ObjectStart) ||
     !m_jointPositions.contains(partSelected)) return false;
  zoomToSelectedPart();
  return true;
}

void AnimationView::zoomToSelectedPart()
{
  if(!partSelected) return;
  focusOnJoint(partSelected,Camera::focusDistance(selectionName(partSelected)));
}

bool AnimationView::drawnJointPosition(const QString& joint,QVector3D* position)
{
  // a tiny picture off screen fills m_jointPositions for the pose as it is now; the camera
  // and the picture on screen do not change
  renderImage(64,48);
  for(auto it=m_jointPositions.constBegin();it!=m_jointPositions.constEnd();++it)
  {
    if(it.key()>=static_cast<unsigned int>(OpenGlIds::AnimationIncrement)) continue;
    if(selectionName(it.key())!=joint) continue;
    if(position) *position=it.value();
    return true;
  }
  return false;
}

bool AnimationView::focusOnJoint(unsigned int selected,float distance)
{
  // positions from the last time the figure was drawn
  if(!m_jointPositions.contains(selected)) return false;
  const QVector3D position=m_jointPositions.value(selected);
  if(distance<0) distance=camera()->distance();
  camera()->lookAt(position.x(),position.y(),position.z(),distance);
  update();
  return true;
}

void AnimationView::resetCamera()
{
  camera()->reset();
  update();
}

bool AnimationView::frameWholeFigure()
{
  bool any=false;
  QVector3D low,high;
  for(auto it=m_jointPositions.constBegin();it!=m_jointPositions.constEnd();++it)
  {
    if(it.key()>=static_cast<unsigned int>(OpenGlIds::ObjectStart)) continue;
    const QVector3D& p=it.value();
    if(!any) { low=high=p; any=true; continue; }
    low=QVector3D(qMin(low.x(),p.x()),qMin(low.y(),p.y()),qMin(low.z(),p.z()));
    high=QVector3D(qMax(high.x(),p.x()),qMax(high.y(),p.y()),qMax(high.z(),p.z()));
  }
  if(!any) return false;
  camera()->frameBox(low,high,height()>0 ? float(width())/float(height()) : 1.0f);
  update();
  return true;
}


// ---------- dragging a joint: pull the limb, or turn only that joint (UX phase 4b part 2) ----------

QPointF AnimationView::toScreen(const QVector3D& world,float* depth) const
{
  return ViewProjection::toWidget(m_lastProjection*m_viewMatrix*QVector4D(world,1.0f),width(),height(),depth);
}

QVector3D AnimationView::fromScreen(const QPointF& point,float depth) const
{
  const QVector4D ndc(float(point.x()/qMax(1,width())*2.0-1.0),float(1.0-point.y()/qMax(1,height())*2.0),depth,1.0f);
  const QVector4D world=(m_lastProjection*m_viewMatrix).inverted()*ndc;
  return world.w()!=0.0f ? world.toVector3D()/world.w() : world.toVector3D();
}

QString AnimationView::jointName(const BVHNode* node) const
{
  if(!node) return QString();
  const QString name=m_jointNamer ? m_jointNamer(node->name()) : QString();
  return name.isEmpty() ? node->name() : name;
}

QStringList AnimationView::pullLabelLines() const
{
  if(!m_pull.active) return QStringList();
  return ViewToolSpec::pullLines(jointName(m_pull.pull.pulled),m_pull.pull.chain.turnOnly,m_pull.pull.held,m_pull.viaKeys);
}

void AnimationView::startKeyPull(bool otherWay)
{
  if(m_pull.active || m_mouseDrag!=MouseDrag::None) return;
  const QString why=m_pullGuard ? m_pullGuard() : QString();
  if(!why.isEmpty())
  {
    emit statusMessage(ViewToolSpec::tr(ViewToolSpec::keysBlocked).arg(why));
    return;
  }
  if(!partSelected || partSelected>=static_cast<unsigned int>(OpenGlIds::ObjectStart))
  {
    emit statusMessage(ViewToolSpec::tr(ViewToolSpec::keysNoJoint));
    return;
  }
  setFocus();
  startPull(partSelected,UserSettings::pullLimbOnDrag()==otherWay,true);
}

bool AnimationView::startPull(unsigned int selected,bool turnOnly,bool viaKeys)
{
  const QString why=m_pullGuard ? m_pullGuard() : QString();
  if(!why.isEmpty())
  {
    emit statusMessage(ViewToolSpec::tr(viaKeys ? ViewToolSpec::keysBlocked : ViewToolSpec::pullBlocked).arg(why));
    return false;
  }
  Animation* anim=m_scene->getAnimation(selected/static_cast<int>(OpenGlIds::AnimationIncrement));
  if(!anim) return false;
  BVHNode* node=anim->getNode(selected%static_cast<int>(OpenGlIds::AnimationIncrement));
  const LimbPull::FrameOf frameOf=[this](BVHNode* joint,QMatrix4x4& frame)
  {
    const auto found=m_jointFrames.constFind(joint);
    if(found==m_jointFrames.constEnd()) return false;
    frame=found.value();
    return true;
  };
  const LimbPull::TurnOf turnOf=[anim](BVHNode* joint) { return anim->getRotation(joint); };
  const LimbPull::LimitsOf limitsOf=[anim](BVHNode* joint,QVector3D& minimum,QVector3D& maximum)
  {
    const RotationLimits limits=anim->getRotationLimits(joint);
    minimum=limits.minimum;
    maximum=limits.maximum;
  };
  if(!LimbPull::setUp(m_pull.pull,anim->getMotion(),node,turnOnly,frameOf,turnOf,limitsOf)) return false;

  m_pull.active=true;
  m_pull.viaKeys=viaKeys;
  m_pull.selectName=selected;
  m_pull.start=toScreen(LimbPull::tipPosition(m_pull.pull.chain),&m_pull.depth);
  m_pull.target=m_pull.start;
  m_pullPreview.clear();
  for(const auto& turn : LimbPull::drivenTurns(m_pull.pull)) m_pullPreview.insert(turn.first,turn.second);

  QToolTip::hideText();
  setCursor(QCursor(Qt::ClosedHandCursor));
  showPullLabel();
  update();
  return true;
}

void AnimationView::movePullTo(const QPointF& target)
{
  if(!m_pull.active) return;
  m_pull.target=QPointF(qBound(0.0,target.x(),double(width())),qBound(0.0,target.y(),double(height())));
  LimbPull::solve(m_pull.pull.chain,fromScreen(m_pull.target,m_pull.depth),true);
  for(const auto& turn : LimbPull::drivenTurns(m_pull.pull)) m_pullPreview.insert(turn.first,turn.second);
  update();
}

void AnimationView::finishPull()
{
  if(!m_pull.active) return;
  const LimbPull::Pull pull=m_pull.pull;
  endPull();
  // the window sets the keys; the picture keeps the pull's turns until then
  emit pullFinished(pull.pulled,LimbPull::drivenTurns(pull),pull.chain.turnOnly);
  m_pullPreview.clear();
  update();
}

void AnimationView::cancelPull()
{
  if(!m_pull.active) return;
  endPull();
  m_pullPreview.clear();
  update();
  emit pullCancelled();
}

void AnimationView::endPull()
{
  m_pull.active=false;
  m_pull.viaKeys=false;
  m_pullLabel->hide();
  setCursor(Qt::ArrowCursor);
  setHoverHint(QString());
}

void AnimationView::showPullLabel()
{
  if(!m_pull.active)
  {
    m_pullLabel->hide();
    return;
  }
  const QStringList lines=pullLabelLines();
  // the hint line says the same as the label
  setHoverHint(lines.join(QStringLiteral(" · ")));
  QString html=QStringLiteral("<b>%1</b>").arg(lines.value(0).toHtmlEscaped());
  for(int i=1;i<lines.size();i++) html+=QStringLiteral("<br>%1").arg(lines.at(i).toHtmlEscaped());
  m_pullLabel->setText(html);
  m_pullLabel->setStyleSheet(QStringLiteral("QLabel { background: %1; color: %2; border: 1px solid %3; border-radius: %4px; padding: %5px %6px; }")
                             .arg(Theme::color(Theme::Token::Surface).name(),Theme::color(Theme::Token::Text).name(),
                                  Theme::color(Theme::Token::Border).name())
                             .arg(Theme::Size::radiusControl).arg(Theme::Size::spacingXs).arg(Theme::Size::spacingS));
  m_pullLabel->adjustSize();
  // next to the pointer (mouse) or next to where the joint goes (keys), always inside the view
  const QPointF anchor=m_pull.viaKeys ? m_pull.target+QPointF(24,24) : QPointF(mapFromGlobal(QCursor::pos()))+QPointF(18,18);
  const int x=qBound(8,int(anchor.x()),qMax(8,width()-m_pullLabel->width()-8));
  const int y=qBound(8,int(anchor.y()),qMax(8,height()-m_pullLabel->height()-8));
  m_pullLabel->move(x,y);
  m_pullLabel->show();
  m_pullLabel->raise();
}

void AnimationView::drawPullLine()
{
  if(!m_pull.active || isPicking() || !m_skinRenderer.isReady()) return;
  // in clip space: a dashed line (6 on, 4 off) from where the joint was to where it goes, and a
  // ring of 12 pixels with a dot of 3 at the end, in accent_text (the mockup's pullline, pulltarget)
  auto clip=[this](const QPointF& p) { return QVector3D(float(p.x()/qMax(1,width())*2.0-1.0),float(1.0-p.y()/qMax(1,height())*2.0),0.0f); };
  const QVector4D colour=ViewColours::vector(Theme::color(Theme::Token::AccentText));
  const qreal scale=TextSize::scaled(100)/100.0;
  QVector<QVector3D> lines;
  const QPointF from=m_pull.start, to=m_pull.target;
  const qreal length=std::hypot(to.x()-from.x(),to.y()-from.y());
  const qreal on=6*scale, off=4*scale;
  for(qreal at=0;at<length;at+=on+off)
  {
    const qreal end=qMin(length,at+on);
    lines << clip(from+(to-from)*(at/length)) << clip(from+(to-from)*(end/length));
  }
  const int segments=32;
  for(int i=0;i<segments;i++)
  {
    const double a=2*M_PI*i/segments, b=2*M_PI*(i+1)/segments;
    lines << clip(to+QPointF(std::cos(a),std::sin(a))*12*scale) << clip(to+QPointF(std::cos(b),std::sin(b))*12*scale);
  }
  QVector<QVector3D> dot;
  for(int i=0;i<segments;i++)
  {
    const double a=2*M_PI*i/segments, b=2*M_PI*(i+1)/segments;
    dot << clip(to) << clip(to+QPointF(std::cos(a),std::sin(a))*3*scale) << clip(to+QPointF(std::cos(b),std::sin(b))*3*scale);
  }
  glDisable(GL_DEPTH_TEST);
  m_skinRenderer.drawGeometry(GL_LINES,lines,QVector<QVector3D>(),QVector<QVector4D>(lines.size(),colour),
                              QMatrix4x4(),QMatrix4x4(),SceneState::Fog(),float(2*devicePixelRatioF()));
  m_skinRenderer.drawGeometry(GL_TRIANGLES,dot,QVector<QVector3D>(),QVector<QVector4D>(dot.size(),colour),
                              QMatrix4x4(),QMatrix4x4(),SceneState::Fog(),1.0f);
  glEnable(GL_DEPTH_TEST);
}

void AnimationView::setChainLines(const QList<ChainLines::Line>& lines)
{
  m_chainLines=lines;
  update();
}

void AnimationView::drawChainLines()
{
  if(isPicking()) return;
  m_chainMiddles.clear();
  if(m_chainLines.isEmpty() || !m_skinRenderer.isReady()) return;
  // in clip space, as the pull line: a straight line between the two props' centres, solid when
  // locked and dashed when free, in the danger or success colour (src/chainlines.h)
  const double w=qMax(1,width()), h=qMax(1,height());
  const auto screen=[&](const QVector3D& eye,QPointF* out)
  {
    const QVector4D clip=SceneState::projection()*QVector4D(eye,1.0f);
    if(clip.w()<=0.0f) return false;
    *out=QPointF((double(clip.x()/clip.w())+1.0)/2.0*w,(1.0-double(clip.y()/clip.w()))/2.0*h);
    return true;
  };
  const auto clip=[&](const QPointF& p) { return QVector3D(float(p.x()/w*2.0-1.0),float(1.0-p.y()/h*2.0),0.0f); };
  const qreal scale=TextSize::scaled(100)/100.0;
  const bool dark=Theme::isDark();
  glDisable(GL_DEPTH_TEST);
  for(const ChainLines::Line& line : m_chainLines)
  {
    QPointF a,b;
    const auto from=m_propEye.constFind(line.from);
    // WP-07: a chain to a key outside the object ends at its anchor point in the scene, marked by a small square
    const auto to=line.outside ? m_propEye.constEnd() : m_propEye.constFind(line.to);
    const bool toFound=line.outside ? screen((m_viewMatrix*QVector4D(line.anchor,1.0f)).toVector3D(),&b)
                                    : (to!=m_propEye.constEnd() && screen(to.value(),&b));
    if(from==m_propEye.constEnd() || !toFound || !screen(from.value(),&a))
    {
      m_chainMiddles << QPointF(-1,-1);
      continue;
    }
    QVector<QVector3D> pieces;
    for(const QPointF& p : ChainLines::pieces(a,b,line.locked,scale)) pieces << clip(p);
    if(line.outside) for(const QPointF& p : ChainLines::anchorSquare(b,scale)) pieces << clip(p);
    const QVector4D colour=ViewColours::vector(ChainLines::colour(line.locked,dark));
    m_skinRenderer.drawGeometry(GL_LINES,pieces,QVector<QVector3D>(),QVector<QVector4D>(pieces.size(),colour),
                                QMatrix4x4(),QMatrix4x4(),SceneState::Fog(),float(ChainLines::Width*devicePixelRatioF()*scale));
    m_chainMiddles << ChainLines::middle(a,b);
  }
  glEnable(GL_DEPTH_TEST);
}

void AnimationView::placeChainLabels()
{
  // one word tag per line, in its middle: Locked or Free (charter P10: not colour alone)
  while(m_chainLabels.size()<m_chainLines.size())
  {
    QLabel* label=new QLabel(this);
    label->setObjectName(QStringLiteral("chainLabel%1").arg(m_chainLabels.size()));
    label->setAttribute(Qt::WA_TransparentForMouseEvents);
    label->setAlignment(Qt::AlignCenter);
    m_chainLabels << label;
  }
  const bool dark=Theme::isDark();
  for(int i=0;i<m_chainLabels.size();i++)
  {
    QLabel* label=m_chainLabels.at(i);
    const QPointF middle=i<m_chainMiddles.size() ? m_chainMiddles.at(i) : QPointF(-1,-1);
    if(i>=m_chainLines.size() || middle.x()<0)
    {
      if(label->isVisible()) label->hide();
      continue;
    }
    const ChainLines::Line& line=m_chainLines.at(i);
    if(label->text()!=line.word) label->setText(line.word);
    const QString style=ChainLines::tagStyle(line.locked,dark,TextSize::scaled(Theme::Size::radiusSmall));
    if(label->styleSheet()!=style) label->setStyleSheet(style);
    label->adjustSize();
    const QRect place(int(middle.x())-label->width()/2,int(middle.y())-label->height()/2,label->width(),label->height());
    if(label->geometry()!=place) label->setGeometry(place);
    if(!label->isVisible()) label->show();
  }
}

void AnimationView::placeRingLabels()
{
  const int side=TextSize::scaled(16);
  for(int axis=0;axis<3;axis++)
  {
    QLabel* label=m_ringLabel[axis];
    const bool shown=m_ringLabelShown[axis] && m_showRings && partSelected;
    if(!shown)
    {
      if(label->isVisible()) label->hide();
      continue;
    }
    const QString style=QStringLiteral("QLabel { background: %1; color: %2; border-radius: %3px; font-weight: 700; }")
                        .arg(ViewColours::axis(axis).name(),Theme::color(Theme::Token::OnAxis).name()).arg(TextSize::scaled(Theme::Size::radiusSmall));
    if(label->styleSheet()!=style) label->setStyleSheet(style);
    const QRect place(int(m_ringLabelPos[axis].x())-side/2,int(m_ringLabelPos[axis].y())-side/2,side,side);
    if(label->geometry()!=place) label->setGeometry(place);
    if(!label->isVisible()) label->show();
  }
}

void AnimationView::setFigureOffset(const Animation* anim,float x)
{
  if(x==0.0f) m_figureOffsets.remove(anim);
  else m_figureOffsets.insert(anim,x);
  update();
}

void AnimationView::setDanceBase(const Animation* layer,Animation* dance)
{
  m_layerAnim=dance ? layer : nullptr;
  m_dance=layer ? dance : nullptr;
  m_danceNodes.clear();
  m_drawDance=false;
  m_layerMoved.clear();
  if(m_dance)
  {
    QList<BVHNode*> nodes;
    SkeletonWalk::collect(m_dance->getMotion(),nodes);
    for(BVHNode* node : nodes) m_danceNodes.insert(node->name(),node);
  }
  update();
}

bool AnimationView::figureTagPoint(int index,QPoint* point) const
{
  const auto found=m_figureTops.constFind(index);
  if(found==m_figureTops.constEnd() || !point) return false;
  // a little over the head, then into widget pixels with the last picture's camera
  const QVector4D clip=m_lastProjection*m_viewMatrix*QVector4D(found.value()+QVector3D(0,6,0),1.0f);
  if(clip.w()<=0.0f) return false;
  const double x=(double(clip.x()/clip.w())+1.0)/2.0*width();
  const double y=(1.0-double(clip.y()/clip.w()))/2.0*height();
  *point=QPoint(int(qBound(-1.0e6,x,1.0e6)),int(qBound(-1.0e6,y,1.0e6)));
  return true;
}

// ------------------------------------------------- editing a picked prop (Mockup 2, src/propedit.h)

PropEdit::State AnimationView::propState(const Prop* prop)
{
  PropEdit::State state;
  if(!prop) return state;
  state.position=prop->position();
  state.rotation=prop->rotation();
  state.scale=prop->scale();
  return state;
}

void AnimationView::applyPropState(Prop* prop,const PropEdit::State& state)
{
  if(!prop) return;
  prop->setPosition(state.position.x(),state.position.y(),state.position.z());
  prop->setRotation(state.rotation.x(),state.rotation.y(),state.rotation.z());
  prop->setScale(state.scale.x(),state.scale.y(),state.scale.z());
}

Prop* AnimationView::selectedProp() const
{
  if(!m_scene) return nullptr;
  const unsigned int id=propManager()->getSelectedPropId();
  return id ? m_scene->getPropById(id) : nullptr;
}

void AnimationView::setPropEditMode(PropEdit::Mode mode)
{
  m_propChosenMode=mode;
  propModeChanged();
  update();
}

void AnimationView::rebuildGizmo()
{
  Prop* prop=selectedProp();
  if(!prop || !m_havePropClip || m_hideMarkers)
  {
    m_gizmo.clear();
    return;
  }
  // during a drag its handles stay, whatever the keys do
  const PropEdit::Mode mode=m_propDrag.active() ? m_propDrag.mode() : currentPropEditMode();
  m_gizmo.build(mode,propState(prop),m_propClip,size(),TextSize::scaled(100)/100.0);
}

// The handles over the picture, in clip space without depth (always seen, as in the mockup and in
// Second Life): triangles only, no wide lines (docs/DEV.md "Web-ready code")
void AnimationView::drawGizmo()
{
  if(isPicking() || m_renderSize.isValid()) return;
  rebuildGizmo();
  if(!m_gizmo.valid() || !m_skinRenderer.isReady()) return;
  const int active=m_propDrag.active() ? m_gizmoHover : -1;
  const double w=qMax(1,width()), h=qMax(1,height());
  QVector<QVector3D> positions;
  QVector<QVector4D> colours;
  for(const PropEdit::Piece& piece : m_gizmo.pieces(m_gizmoHover,active,Theme::isDark()))
  {
    const QVector4D colour=ViewColours::vector(piece.colour);
    for(const QPointF& p : piece.triangles)
    {
      positions << QVector3D(float(p.x()/w*2.0-1.0),float(1.0-p.y()/h*2.0),0.0f);
      colours << colour;
    }
  }
  if(positions.isEmpty()) return;
  glDisable(GL_DEPTH_TEST);
  m_skinRenderer.drawGeometry(GL_TRIANGLES,positions,QVector<QVector3D>(),colours,
                              QMatrix4x4(),QMatrix4x4(),SceneState::Fog(),1.0f);
  glEnable(GL_DEPTH_TEST);
}

// the letters on the handles' badges and squares: widgets over the picture, as the ring letters
void AnimationView::placeGizmoLabels()
{
  updatePropCard();
  const int count=(m_gizmo.valid() && selectedProp()) ? int(m_gizmo.handles().size()) : 0;
  while(m_gizmoLabels.size()<count)
  {
    QLabel* label=new QLabel(this);
    label->setObjectName(QStringLiteral("propHandleLabel%1").arg(m_gizmoLabels.size()));
    label->setAttribute(Qt::WA_TransparentForMouseEvents);
    label->setAlignment(Qt::AlignCenter);
    m_gizmoLabels << label;
  }
  const int side=TextSize::scaled(PropEdit::Look::badge);
  const QString style=QStringLiteral("QLabel { background: transparent; color: %1; font-weight: 700; }")
                      .arg(Theme::color(Theme::Token::OnAxis).name());
  for(int i=0;i<m_gizmoLabels.size();i++)
  {
    QLabel* label=m_gizmoLabels.at(i);
    if(i>=count)
    {
      if(label->isVisible()) label->hide();
      continue;
    }
    const PropEdit::Handle& handle=m_gizmo.handles().at(i);
    const QString letter=PropEdit::axisLetter(handle.axis);
    if(label->text()!=letter) label->setText(letter);
    if(label->styleSheet()!=style) label->setStyleSheet(style);
    const QRect place(int(handle.label.x())-side/2,int(handle.label.y())-side/2,side,side);
    if(label->geometry()!=place) label->setGeometry(place);
    if(!label->isVisible()) label->show();
  }
  if(m_propCard->isVisible()) m_propCard->raise();
}

void AnimationView::updatePropCard()
{
  Prop* prop=selectedProp();
  const bool shown=prop && !m_hideMarkers;
  const bool wasShown=m_propCard->isVisible();
  if(!shown)
  {
    if(wasShown)
    {
      m_propCard->hide();
      for(QLabel* label : m_gizmoLabels) label->hide();
      m_gizmo.clear();
      m_gizmoHover=-1;
      updateHoverHint();
    }
    return;
  }
  m_propCard->setPropName(prop->name());
  m_propCard->showMode(m_propDrag.active() ? m_propDrag.mode() : currentPropEditMode());
  m_propCard->adjustSize();
  const int margin=TextSize::scaled(Theme::Size::spacingS);
  const QPoint place(qMax(0,width()-m_propCard->width()-margin),margin);
  if(m_propCard->pos()!=place) m_propCard->move(place);
  if(!wasShown)
  {
    m_propCard->show();
    m_propCard->raise();
    updateHoverHint();
  }
}

void AnimationView::propModeChanged()
{
  if(!selectedProp()) return;
  if(m_propCard->isVisible()) m_propCard->showMode(m_propDrag.active() ? m_propDrag.mode() : currentPropEditMode());
  if(!m_propDrag.active()) updateHoverHint();
}

// the label next to the pointer while a handle is dragged (the mockup's dragtip, PROPED-04 to 06, 25)
void AnimationView::showPropDragLabel()
{
  Prop* prop=selectedProp();
  if(!prop || !m_propDrag.active())
  {
    m_pullLabel->hide();
    return;
  }
  const QString first=PropEdit::dragText(m_propDrag.mode(),prop->name(),m_propDrag.axis());
  const QString second=PropEdit::tr(PropEdit::dragKeys);
  setHoverHint(first+QStringLiteral(" · ")+second);
  m_pullLabel->setText(QStringLiteral("<b>%1</b><br>%2").arg(first.toHtmlEscaped(),second.toHtmlEscaped()));
  m_pullLabel->setStyleSheet(QStringLiteral("QLabel { background: %1; color: %2; border: 1px solid %3; border-radius: %4px; padding: %5px %6px; }")
                             .arg(Theme::color(Theme::Token::Surface).name(),Theme::color(Theme::Token::Text).name(),
                                  Theme::color(Theme::Token::Border).name())
                             .arg(Theme::Size::radiusControl).arg(Theme::Size::spacingXs).arg(Theme::Size::spacingS));
  m_pullLabel->adjustSize();
  const QPointF anchor=QPointF(mapFromGlobal(QCursor::pos()))+QPointF(16,16);
  const int x=qBound(8,int(anchor.x()),qMax(8,width()-m_pullLabel->width()-8));
  const int y=qBound(8,int(anchor.y()),qMax(8,height()-m_pullLabel->height()-8));
  m_pullLabel->move(x,y);
  m_pullLabel->show();
  m_pullLabel->raise();
}

// Esc during a drag: the prop goes back to where it was, nothing is kept (PROPED-24)
void AnimationView::cancelPropDrag()
{
  Prop* prop=selectedProp();
  const PropEdit::State before=m_propDrag.cancel();
  if(prop)
  {
    applyPropState(prop,before);
    emit propChanged(prop);
  }
  m_mouseDrag=MouseDrag::None;
  m_dragButton=Qt::NoButton;
  m_gizmoHover=-1;
  m_pullLabel->hide();
  setCursor(Qt::ArrowCursor);
  // the hint line first, then the status line says what happened (it would hide the message)
  propModeChanged();
  emit statusMessage(PropEdit::tr(PropEdit::cancelled));
  update();
}

void AnimationView::focusOutEvent(QFocusEvent* event)
{
  // the keys were let go somewhere else: Ctrl no longer counts (the mockup's blur)
  if(modifier!=Qt::NoModifier && !m_propDrag.active())
  {
    modifier=Qt::NoModifier;
    propModeChanged();
    update();
  }
  GlSurfaceWidget::focusOutEvent(event);
}
