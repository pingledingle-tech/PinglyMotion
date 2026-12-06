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

AnimationView::AnimationView(QWidget* parent, const char* /* name */)
 : GlSurfaceWidget(parent),
   m_cubeMeshModel(nullptr),
   m_sphereMeshModel(nullptr),
   m_coneMeshModel(nullptr)
{
  figureFiles << Constants::maleBvhPath() << Constants::femaleBvhPath();

  // init
  partHighlighted=0;
  partSelected=0;
  mirrorSelected=0;
  dragX=0;
  dragY=0;
  changeX=0;
  changeY=0;
  changeZ=0;

  QString limFile = Constants::limitsFilePath();
  qCDebug(lcView,"AnimationView(): using limits file '%s'",limFile.toLatin1().constData());

  // read SL reference models to restore joint positions, in case another model has joints
  // we do not support (e.g. the SL example bvh files); the animations use the
  // scene's reader (Scene::bvh), this one only reads the reference skeletons
  BVH reader;
  for(int i=0;i<Animation::NUM_FIGURES;i++)
  {
    QString model(figureFiles[i]);
    qCDebug(lcView,"Reading reference model '%s'",model.toLatin1().constData());
    // the reference skeletons need no position node: the result drops it
    joints[i]=reader.animOpen(model,limFile).root.release();
  }

  // WP-01 C2: the blink of a clicked prop draws the view again until it is over
  m_blinkClock.start();
  m_blinkTimer=new QTimer(this);
  m_blinkTimer->setInterval(30);
  connect(m_blinkTimer,&QTimer::timeout,this,[this]()
  {
    if(!m_blink.running(m_blinkClock.elapsed()))
    {
      m_blink.stop();
      m_blinkTimer->stop();
    }
    update();
  });

  m_wornMeshes.setDataPath(Constants::pinglyMotionDataPath());
  const AvatarSkin::Result skinResult=m_avatarSkin.load(Constants::pinglyMotionDataPath());
  if(!skinResult.ok())
    qWarning("AnimationView::AnimationView(): no avatar body: %s",skinResult.error.toLatin1().constData());

  // the reference skeleton decides how many tracks the timeline has
  Constants::setNumParts(BVH::countNodes(joints[0])+1);
  m_partNames=partNames();
  JointGroups::setTracks(m_partNames);

  modifier=Qt::NoModifier;
  setMouseTracking(true);
  setFocusPolicy(Qt::StrongFocus);

  // the label next to the pointer while a joint is pulled (the mockup's dragtip)
  m_pullLabel=new QLabel(this);
  m_pullLabel->setObjectName(QStringLiteral("pullLabel"));
  m_pullLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
  m_pullLabel->setTextFormat(Qt::RichText);
  m_pullLabel->hide();
  // the letters on the rotation rings
  for(int axis=0;axis<3;axis++)
  {
    m_ringLabel[axis]=new QLabel(QString(QChar('X'+axis)),this);
    m_ringLabel[axis]->setObjectName(QStringLiteral("ringLabel%1").arg(QChar('X'+axis)));
    m_ringLabel[axis]->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_ringLabel[axis]->setAlignment(Qt::AlignCenter);
    m_ringLabel[axis]->hide();
  }
  // editing a picked prop (Mockup 2): the card in the top right corner
  m_propCard=new PropEditCard(this);
  m_propCard->hide();
  connect(m_propCard,&PropEditCard::modeChosen,this,&AnimationView::setPropEditMode);
}

AnimationView::~AnimationView()
{
  // the body's buffers live in this view's context
  Mesh::setDrawHook(nullptr);
  Floor::setDrawHook(nullptr);
  makeCurrent();
  m_skinRenderer.cleanup();
  m_pickBuffer.reset();
  if(m_sphereBlitter) m_sphereBlitter->destroy();
  m_sphereBlitter.reset();
  if(m_sphereTexture && QOpenGLContext::currentContext())
    QOpenGLContext::currentContext()->functions()->glDeleteTextures(1,&m_sphereTexture);
  m_sphereTexture=0;
  doneCurrent();
}

// Bento bones are named like mHandIndex1Left; classic joints like lHand
bool AnimationView::isBentoBone(const QString& name)
{
  return name.length()>1 && name[0]=='m' && name[1].isUpper();
}

// bones of the face area, shown only while the head or a face bone is selected
bool AnimationView::isFaceBone(const QString& name)
{
  return name.startsWith("mFace") || name.startsWith("mEye") || name=="mSkull";
}

// joint name for an OpenGL selection id (0 or a prop id give an empty name)
QString AnimationView::selectionName(unsigned int selection) const
{
  if(selection==0 || selection>=static_cast<unsigned int>(OpenGlIds::ObjectStart)) return QString();
  return m_partNames.value(selection % static_cast<unsigned int>(OpenGlIds::AnimationIncrement));
}

bool AnimationView::faceFocus() const
{
  const QString name=selectionName(partSelected);
  return name=="head" || isFaceBone(name);
}

// names of all timeline tracks: "position", then every node of the skeleton
// in the order they are drawn ("Site" for End Sites)
QStringList AnimationView::partNames() const
{
  QStringList names;
  names << "position";
  QList<BVHNode*> nodes;
  SkeletonWalk::collect(joints[0],nodes,true);
  for(BVHNode* node : nodes) names << node->name();
  return names;
}

int AnimationView::firstObjectId()
{
  return static_cast<int>(OpenGlIds::ObjectStart);
}

void AnimationView::setScene(Scene* scene)
{
  m_scene = scene;
}

void AnimationView::setEffectsPreview(EffectsPreview* preview)
{
  if(m_effects) disconnect(m_effects,nullptr,this,nullptr);
  m_effects=preview;
  if(preview) connect(preview,&EffectsPreview::changed,this,[this]() { update(); });
  update();
}

void AnimationView::setCameraOverride(CameraOverride* cameraOverride)
{
  if(m_cameraOverride) disconnect(m_cameraOverride,nullptr,this,nullptr);
  m_cameraOverride=cameraOverride;
  if(cameraOverride) connect(cameraOverride,&CameraOverride::changed,this,&AnimationView::applyCameraOverride);
  applyCameraOverride();
}

void AnimationView::setEnvironmentOverride(EnvironmentOverride* environmentOverride)
{
  if(m_environmentOverride) disconnect(m_environmentOverride,nullptr,this,nullptr);
  m_environmentOverride=environmentOverride;
  if(environmentOverride) connect(environmentOverride,&EnvironmentOverride::changed,this,[this]() { update(); });
  update();
}

void AnimationView::setViewModesOverride(ViewModesOverride* viewModesOverride)
{
  if(m_viewModesOverride) disconnect(m_viewModesOverride,nullptr,this,nullptr);
  m_viewModesOverride=viewModesOverride;
  if(viewModesOverride) connect(viewModesOverride,&ViewModesOverride::changed,this,[this]() { update(); });
  update();
}

void AnimationView::drawOverlay()
{
  if(!m_viewModesOverride || !m_viewModesOverride->overlay() || isPicking() || !m_skinRenderer.isReady()) return;
  // two triangles over the whole view in clip space, no depth, no fog, blended over the picture
  const QVector<QVector3D> quad{QVector3D(-1,-1,0),QVector3D(1,-1,0),QVector3D(1,1,0),
                                QVector3D(-1,-1,0),QVector3D(1,1,0),QVector3D(-1,1,0)};
  const QVector4D colour=m_viewModesOverride->modes().overlayColour();
  glDisable(GL_DEPTH_TEST);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  m_skinRenderer.drawGeometry(GL_TRIANGLES,quad,QVector<QVector3D>(),QVector<QVector4D>(quad.size(),colour),
                              QMatrix4x4(),QMatrix4x4(),SceneState::Fog(),1.0f);
  glEnable(GL_DEPTH_TEST);
}

void AnimationView::drawSphere()
{
#ifdef Q_OS_WASM
  // the sphere needs the depth buffer read back, which WebGL cannot do: not drawn in the web build
  return;
#endif
  if(!m_environmentOverride || !m_environmentOverride->sphereActive() || isPicking() || !m_skinRenderer.isReady()) return;
  QOpenGLContext* context=QOpenGLContext::currentContext();
  if(!context) return;
  QOpenGLFunctions* f=context->functions();
  GLint viewport[4]={0,0,0,0};
  f->glGetIntegerv(GL_VIEWPORT,viewport);
  const int w=viewport[2],h=viewport[3];
  if(w<=0 || h<=0) return;

  // the picture and its depth, rows from the bottom up as OpenGL keeps them
  QImage image(w,h,QImage::Format_RGBA8888);
  std::vector<float> depth(size_t(w)*size_t(h));
  f->glPixelStorei(GL_PACK_ALIGNMENT,1);
  f->glReadPixels(viewport[0],viewport[1],w,h,GL_RGBA,GL_UNSIGNED_BYTE,image.bits());
  f->glReadPixels(viewport[0],viewport[1],w,h,GL_DEPTH_COMPONENT,GL_FLOAT,depth.data());

  // each pixel's distance from the sphere's centre, in metres (world units are inches)
  const EnvironmentOverride::Sphere sphere=m_environmentOverride->sphere();
  const QMatrix4x4 toWorld=(SceneState::projection()*m_viewMatrix).inverted();
  const QVector3D origin=sphere.origin==EnvironmentOverride::Sphere::Camera ? m_viewMatrix.inverted().map(QVector3D(0,0,0))
                                                                           : m_sphereOrigin;
  std::vector<float> metres(depth.size());
  for(int y=0;y<h;y++)
  {
    const float ny=2.0f*(float(y)+0.5f)/float(h)-1.0f;
    for(int x=0;x<w;x++)
    {
      const size_t i=size_t(y)*size_t(w)+size_t(x);
      if(depth[i]>=1.0f)
      {
        // nothing drawn here: as far away as the sky
        metres[i]=std::numeric_limits<float>::infinity();
        continue;
      }
      const QVector4D p=toWorld.map(QVector4D(2.0f*(float(x)+0.5f)/float(w)-1.0f,ny,2.0f*depth[i]-1.0f,1.0f));
      metres[i]=p.w()!=0.0f ? (p.toVector3DAffine()-origin).length()/EnvironmentOverride::InchesPerMetre
                            : std::numeric_limits<float>::infinity();
    }
  }
  m_environmentOverride->processPicture(image,metres);

  // and back over the whole view, as it is: no depth test, no blending
  if(!m_sphereBlitter)
  {
    m_sphereBlitter=std::make_unique<QOpenGLTextureBlitter>();
    if(!m_sphereBlitter->create())
    {
      qWarning("3D view: the vision sphere cannot be drawn back");
      return;
    }
  }
  if(!m_sphereTexture) f->glGenTextures(1,&m_sphereTexture);
  f->glBindTexture(GL_TEXTURE_2D,m_sphereTexture);
  f->glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
  f->glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
  f->glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
  f->glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
  f->glPixelStorei(GL_UNPACK_ALIGNMENT,1);
  f->glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,image.constBits());
  f->glBindTexture(GL_TEXTURE_2D,0);

  const GLboolean depthWasOn=f->glIsEnabled(GL_DEPTH_TEST);
  const GLboolean blendWasOn=f->glIsEnabled(GL_BLEND);
  f->glDisable(GL_DEPTH_TEST);
  f->glDisable(GL_BLEND);
  m_sphereBlitter->bind();
  m_sphereBlitter->blit(m_sphereTexture,QOpenGLTextureBlitter::targetTransform(QRectF(0,0,w,h),QRect(0,0,w,h)),
                        QOpenGLTextureBlitter::OriginBottomLeft);
  m_sphereBlitter->release();
  if(depthWasOn) f->glEnable(GL_DEPTH_TEST);
  if(blendWasOn) f->glEnable(GL_BLEND);
}

void AnimationView::applyCameraOverride()
{
  if(!m_scene) return;
  if(m_cameraOverride && m_cameraOverride->active())
    camera()->setConstraint(m_cameraOverride->constraint());
  else
    camera()->clearConstraint();
  update();
}

QSharedPointer<AvatarSkin> AnimationView::wornSkin(const Prop* prop) const
{
  if(!prop || !prop->worn() || prop->propType()!=Prop::MeshShape || prop->meshFile().isEmpty()) return {};
  return m_wornMeshes.load(prop->meshFile()).skin;
}

void AnimationView::drawProp(const Prop* prop) const
{
  // a worn mesh is drawn bent with the figure (drawWornMeshes), not here
  if(wornSkin(prop)) return;
  Prop::State state=Prop::Normal;
  if(propManager()->getSelectedPropId() == prop->id())
    state=Prop::Selected;
  else if(partHighlighted==prop->id()) state=Prop::Highlighted;
  if(isPicking()) pickName(prop->id());
  // WP-01 C2: a prop that was just clicked blinks briefly in the blink colour
  if(!isPicking() && m_blink.lit(prop->id(),m_blinkClock.elapsed())) prop->draw(state,ViewColours::propBlink());
  else prop->draw(state);
  // job A4: where the prop's centre was drawn, for a chain line to it
  if(!isPicking()) m_propEye.insert(prop->name(),(SceneState::modelview()*QVector4D(prop->position(),1.0f)).toVector3D());
  // the picked prop's handles are drawn over the picture later, with the camera of this picture
  // (an attached prop is drawn in its joint's space: the handles use that space too)
  if(!isPicking() && !m_renderSize.isValid() && propManager()->getSelectedPropId()==prop->id())
  {
    m_propClip=SceneState::projection()*SceneState::modelview();
    m_havePropClip=true;
  }
}

void AnimationView::drawProps()
{
  for(unsigned int index=0;index<(unsigned int) propManager()->count();index++)
  {
    Prop* prop=propManager()->at(index);
    if(!prop->isAttached()) drawProp(prop);
  }
}

// a floating panel that lies over the view, in widget-local pixels, found by
// looking at the dock widgets of the top-level window (not by a method on
// it, so this view needs no change there, and other panel jobs can run
// beside this one without touching the same file; docs/archive/PANELS_PLAN.md, P5)
QList<QRect> AnimationView::coveringPanelRects() const
{
  QList<QRect> panels;
  const QWidget* top=window();
  if(!top) return panels;
  const QRect viewRect(QPoint(0,0),size());
  const QList<QDockWidget*> docks=top->findChildren<QDockWidget*>();
  for(const QDockWidget* dock : docks)
  {
    if(!dock->isFloating() || dock->isHidden()) continue;
    const QRect local(mapFromGlobal(dock->mapToGlobal(QPoint(0,0))),dock->frameGeometry().size());
    if(local.intersects(viewRect)) panels << local;
  }
  return panels;
}

// keeps the figure about the same size on screen when the view's height
// changes: the vertical field of view is fixed, so a shorter (or taller)
// view would otherwise shrink (or grow) the figure (docs/archive/PANELS_PLAN.md, P5,
// section 5 "Camera centring")
void AnimationView::keepFigureSizeOnHeightChange(int newHeight)
{
  if(newHeight>0 && m_lastViewHeight>0 && newHeight!=m_lastViewHeight)
    camera()->zoom(float(newHeight)/float(m_lastViewHeight));
  if(newHeight>0) m_lastViewHeight=newHeight;
}

void AnimationView::setProjection()
{
  const QSize size=m_renderSize.isValid() ? m_renderSize : QSize(width(),height());
  const QRect viewRect(QPoint(0,0),size);
  QPointF center=viewRect.center();
  // renderImage() draws at a size of its own (exporting a picture): neither
  // the panels nor the live widget's height apply to that image
  if(!m_renderSize.isValid())
  {
    keepFigureSizeOnHeightChange(size.height());
    const QList<QRect> panels=coveringPanelRects();
    if(!panels.isEmpty())
      center=PanelLayout::freeArea(viewRect,panels).center();
  }
  // 60 degrees, or what the Script Lab camera limits set (job 7b)
  const QMatrix4x4 perspective=shiftedPerspective(camera()->fieldOfView(),QRectF(viewRect),center,1.0f,2000.0f);
  SceneState::setProjection(perspective);
}

void AnimationView::paintGL()
{
  // QOpenGLWidget draws into its own buffer, sized in device pixels
  // (more than the widget size on high-DPI screens)
  const qreal ratio=devicePixelRatioF();
  if(m_renderSize.isValid())
    glViewport(0,0,m_renderSize.width(),m_renderSize.height());
  else
    glViewport(0,0,(GLint)(width()*ratio),(GLint)(height()*ratio));
  setProjection();
  SceneState::loadIdentity();

  draw();
  // only the picture on screen, not one renderImage() draws from another side
  if(!m_renderSize.isValid())
  {
    // the chain words (job A4) and the ring letters are widgets over the picture: moved after it is drawn
    QMetaObject::invokeMethod(this,&AnimationView::placeChainLabels,Qt::QueuedConnection);
    QMetaObject::invokeMethod(this,&AnimationView::placeGizmoLabels,Qt::QueuedConnection);
    QMetaObject::invokeMethod(this,&AnimationView::placeRingLabels,Qt::QueuedConnection);
    emit viewDrawn();
  }
}

QImage AnimationView::renderImage(int imageWidth,int imageHeight)
{
  makeCurrent();
  QOpenGLFramebufferObjectFormat format;
  format.setAttachment(QOpenGLFramebufferObject::CombinedDepthStencil);
  QOpenGLFramebufferObject buffer(imageWidth,imageHeight,format);

  // a control command may ask for this one picture from another side, without
  // the Bento markers, and for where the joints are (src/screenshotsheet.h);
  // the camera is put back exactly afterwards, so the window does not change
  ScreenshotSheet::Request* request=ScreenshotSheet::current();
  const CameraPosition savedCamera=camera()->state();
  if(request && request->overrideCamera)
    camera()->orbit(request->height,request->angle,request->distance);
  m_hideMarkers=request && request->hideMarkers;

  m_renderSize=QSize(imageWidth,imageHeight);
  buffer.bind();
  paintGL();
  buffer.release();

  if(request && request->wantMarks)
  {
    // the joints of the first animation, where they were drawn
    QList<QPair<QString,QVector3D>> world;
    for(auto it=m_jointPositions.constBegin();it!=m_jointPositions.constEnd();++it)
    {
      if(it.key()>=static_cast<unsigned int>(OpenGlIds::AnimationIncrement)) continue;
      const QString name=selectionName(it.key());
      if(!name.isEmpty()) world.append(qMakePair(name,it.value()));
    }
    request->marks=ScreenshotSheet::project(world,SceneState::projection()*m_viewMatrix,m_renderSize);
  }
  if(request) request->drawn=true;

  m_renderSize=QSize();
  m_hideMarkers=false;
  camera()->setState(savedCamera);

  const QImage image=buffer.toImage();
  doneCurrent();
  // the window shows its own picture again
  update();
  return image;
}

void AnimationView::resizeGL(int,int)
{
  // viewport and projection are set at the start of every paintGL()
}

void AnimationView::initializeGL()
{
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  setProjection();

  if(m_skinRenderer.init())
    qInfo("3D view drawn with %s",qPrintable(m_skinRenderer.status()));
  else
  {
    // PinglyMotion draws everything with OpenGL 3.3 shaders (Second Life itself
    // needs OpenGL 3.2 or newer). Say so once, after the window is up.
    qWarning("3D view cannot be drawn: %s",qPrintable(m_skinRenderer.status()));
    if(!m_glMessageShown)
    {
      m_glMessageShown=true;
      const QString reason=m_skinRenderer.status();
      QTimer::singleShot(0,this,[this,reason]()
      {
        QMessageBox::critical(this,tr("OpenGL 3.3 needed"),
          tr("PinglyMotion needs a graphics card and driver with OpenGL 3.3 or newer "
             "to show the 3D view.\n\nPlease update the graphics driver.\n\n(%1)").arg(reason));
      });
    }
  }

  // meshes (props, handles, markers): drawn by the shader with the same light
  // as the body; while picking in their pick colour
  Mesh::setDrawHook([this](const Mesh& mesh)
  {
    if(!m_skinRenderer.isReady()) return true;
    if(m_colorPicking)
      m_skinRenderer.drawMesh(mesh,m_pickColor,SceneState::modelview(),SceneState::projection(),
                              currentFog(),false);
    else
      m_skinRenderer.drawMesh(mesh,SceneState::color(),SceneState::modelview(),SceneState::projection(),
                              currentFog(),SceneState::lighting());
    return true;
  });
  Floor::setDrawHook([this](const QVector<QVector3D>& positions,const QVector<QVector3D>& normals,
                            const QVector<QVector4D>& colors)
  {
    // Script Lab setcam_textures (job 7c): the checkerboard in one plain colour
    if(m_viewModesOverride && m_viewModesOverride->plainFloor())
    {
      QVector<QVector4D> plain(colors.size());
      // the plain colour keeps its own two answers: a protected-frame tile or an ordinary one
      const QVector4D protectedTile=ViewColours::vector(ViewColours::floorTile(false,true));
      const QVector4D protectedTileStrong=ViewColours::vector(ViewColours::floorTile(true,true));
      for(int i=0;i<colors.size();i++)
      {
        const QVector4D tile=colors.at(i);
        const QVector4D rgb(tile.x(),tile.y(),tile.z(),1.0f);
        const bool isProtected=(rgb==protectedTile || rgb==protectedTileStrong);
        plain[i]=ViewModesOverride::plainFloorColour(isProtected ? QVector4D(0.3f,0.0f,0.0f,tile.w())
                                                                 : QVector4D(0.1f,0.1f,0.1f,tile.w()));
      }
      return drawWithShader(GL_TRIANGLES,positions,normals,plain);
    }
    return drawWithShader(GL_TRIANGLES,positions,normals,colors);
  });
  m_pickBuffer.reset();
}

void AnimationView::draw()
{
  // picking draws too, but finds no positions: keep the last ones
  if(!isPicking())
  {
    m_haveSelectedPosition=false;
    m_jointPositions.clear();
    m_jointFrames.clear();
    m_ringLabelShown[0]=m_ringLabelShown[1]=m_ringLabelShown[2]=false;
    if(!m_renderSize.isValid()) m_havePropClip=false;
  }
  m_ringVisible[0]=m_ringVisible[1]=m_ringVisible[2]=false;
  if(!isValid()) initializeGL();

  // the background token of the current theme (src/viewcolours.h); asked for every picture,
  // so switching the theme shows at the next one
  const QVector3D background=ViewColours::vector(ViewColours::background()).toVector3D();
  if(!m_skinRenderer.isReady())
  {
    // no OpenGL 3.3: nothing can be drawn (the user got a message)
    glClearColor(background.x(),background.y(),background.z(),1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    return;
  }

  // fog towards the background colour, the shaders use it (exponential)
  EnvironmentOverride::Scene look;
  look.background=background;
  look.fogOn=UserSettings::fog();
  look.fogDensity=0.005f;
  look.fogColour=look.background;
  // Script Lab sky and draw distance (job 7c): only while its box is ticked; worked out for every picture,
  // so the view's own look comes back exactly when it is switched off
  if(m_environmentOverride) look=m_environmentOverride->scene(look);
  SceneState::Fog fog;
  fog.on=look.fogOn;
  fog.density=look.fogDensity;
  fog.color=look.fogColour;
  SceneState::setFog(fog);

  glClearColor(look.background.x(),look.background.y(),look.background.z(),0.3f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  SceneState::setLighting(false);
  glEnable(GL_DEPTH_TEST);

  camera()->setModelView();
  {
    // view matrix without any model transformation, to find world positions
    m_viewMatrix=SceneState::modelview();
    if(!m_renderSize.isValid() && !isPicking()) m_lastProjection=SceneState::projection();
  }
  m_shadowCasters.clear();
  drawAnimations();
  // the view toolbar's Show > Floor grid (UX phase 4b); the shadows lie on the floor
  if(m_showFloor)
  {
    m_scene->drawFloor();
    drawShadows();
  }
  drawProps();
  drawGizmo();
  drawChainLines();
  drawPullLine();
  drawSphere();
  drawOverlay();
}

// the shadows of the bodies drawn in this frame, on top of the floor
void AnimationView::drawShadows()
{
  if(m_shadowCasters.isEmpty() || !m_skinRenderer.isReady()) return;
  const QMatrix4x4 projectionMatrix=SceneState::projection();
  const SkinRenderer::Fog fog=currentFog();
  for(const ShadowCaster& caster : m_shadowCasters)
  {
    m_avatarSkin.setMale(caster.male);
    m_skinRenderer.drawShadow(m_avatarSkin,caster.positions,caster.normals,m_viewMatrix,projectionMatrix,fog);
  }
  m_shadowCasters.clear();
}

void AnimationView::drawAnimations()
{
  // Script Lab showself (job 7c): the figure, its shadow and its picking are left out
  if(m_viewModesOverride && m_viewModesOverride->hideFigure()) return;
  // Script Lab effects (issue 293): the preview figure takes the place of the user's animations,
  // which stay as they are; it is never picked, so a click cannot select or change anything in it
  Animation* effect=m_effects ? m_effects->animation() : nullptr;
  // the vision sphere's centre: the hip of the preview or the current animation, as it was drawn
  const auto sphereOrigin=[this](Animation* anim,unsigned int index)
  {
    const unsigned int base=index*static_cast<unsigned int>(OpenGlIds::AnimationIncrement);
    if(m_jointPositions.contains(base+1)) m_sphereOrigin=m_jointPositions.value(base+1);
    else if(m_jointPositions.contains(base+2)) m_sphereOrigin=m_jointPositions.value(base+2);
    else m_sphereOrigin=anim->getPosition();
  };
  if(effect)
  {
    if(isPicking()) return;
    // an index far above the scene's, so no joint of the preview counts as selected
    drawFigure(effect,EffectFigureIndex);
    sphereOrigin(effect,EffectFigureIndex);
    drawEffectMarkers();
    return;
  }

  Animation* current=m_scene->getAnimation();
  for(unsigned int index=0;index< (unsigned int) m_scene->getCountOfAnimations();index++)
  {
    drawFigure(m_scene->getAnimation(index),index);
    if(m_scene->getAnimation(index)==current)
    {
      drawEffectMarkers();
      if(!isPicking()) sphereOrigin(current,index);
    }
  }
}

void AnimationView::drawEffectMarkers()
{
  if(!m_effects || m_effects->markers().isEmpty() || isPicking() || !m_cubeMeshModel || !m_sphereMeshModel) return;
  // colour tokens accent and danger_fill in the current theme (src/viewcolours.h); the shape
  // tells them apart too: a box for an object, a ball for a lock
  const QVector4D objectColour=ViewColours::vector(ViewColours::objectMarker());
  const QVector4D lockColour=ViewColours::vector(ViewColours::lockMarker());
  QHash<QString,int> used;   // markers already drawn at a joint, so the next one sits beside them
  // on top of the body, so a marker inside the body can be seen
  const GLboolean depthWasOn=glIsEnabled(GL_DEPTH_TEST);
  glDisable(GL_DEPTH_TEST);
  SceneState::setLighting(true);
  for(const EffectsPreview::Marker& marker : m_effects->markers())
  {
    const SkinJointState* state=nullptr;
    QString joint;
    for(const QString& name : marker.joints)
    {
      auto found=m_skinJointStates.constFind(name);
      if(found!=m_skinJointStates.constEnd())
      {
        state=&found.value();
        joint=name;
        break;
      }
    }
    if(!state) continue;
    const int slot=used[joint]++;
    SceneState::pushMatrix();
    SceneState::modelview()=state->matrix;
    SceneState::translate(2.6f*slot,0,0);
    if(marker.kind==EffectsPreview::Marker::Lock)
    {
      SceneState::setColor(lockColour.x(),lockColour.y(),lockColour.z(),lockColour.w());
      SceneState::scale(1.2f,1.2f,1.2f);
      m_sphereMeshModel->draw();
    }
    else
    {
      SceneState::setColor(objectColour.x(),objectColour.y(),objectColour.z(),objectColour.w());
      SceneState::scale(2.4f,2.4f,2.4f);
      m_cubeMeshModel->draw();
    }
    SceneState::popMatrix();
  }
  if(depthWasOn) glEnable(GL_DEPTH_TEST);
}

bool AnimationView::drawWithShader(GLenum mode,const QVector<QVector3D>& positions,
                                   const QVector<QVector3D>& normals,const QVector<QVector4D>& colors) const
{
  if(!m_skinRenderer.isReady()) return false;
  static const QVector<QVector3D> noNormals;
  if(m_colorPicking)
  {
    // the pick colour, plain
    m_skinRenderer.drawGeometry(mode,positions,noNormals,QVector<QVector4D>(positions.size(),m_pickColor),
                                SceneState::modelview(),SceneState::projection(),currentFog(),
                                SceneState::lineWidth());
    return true;
  }
  // with lighting off: plain colours
  m_skinRenderer.drawGeometry(mode,positions,SceneState::lighting() ? normals : noNormals,colors,
                              SceneState::modelview(),SceneState::projection(),currentFog(),
                              SceneState::lineWidth());
  return true;
}

bool AnimationView::drawWithShader(GLenum mode,const QVector<QVector3D>& positions,const QVector4D& color) const
{
  // lines have no normals, so they are always plain colour
  return drawWithShader(mode,positions,QVector<QVector3D>(),QVector<QVector4D>(positions.size(),color));
}

SkinRenderer::Fog AnimationView::currentFog() const
{
  return SceneState::fog();
}

bool AnimationView::isPicking() const
{
  return m_colorPicking;
}

void AnimationView::pickName(unsigned int name) const
{
  if(m_colorPicking)
    m_pickColor=SkinRenderer::encodePickName(name);
}

int AnimationView::pickPart(int x, int y)
{
  return m_skinRenderer.isReady() ? pickPartByColor(x,y) : 0;
}

int AnimationView::pickPartByColor(int x, int y)
{
  // GL calls outside paintGL() need the widget's context
  makeCurrent();

  // mouse positions are in widget pixels, the GL buffer is in device pixels
  const qreal ratio=devicePixelRatioF();
  const int bufferWidth=qMax(1,(int)(width()*ratio));
  const int bufferHeight=qMax(1,(int)(height()*ratio));
  if(!m_pickBuffer || m_pickBuffer->size()!=QSize(bufferWidth,bufferHeight))
  {
    QOpenGLFramebufferObjectFormat format;
    format.setAttachment(QOpenGLFramebufferObject::Depth);
    format.setInternalTextureFormat(GL_RGBA8);
    m_pickBuffer=std::make_unique<QOpenGLFramebufferObject>(bufferWidth,bufferHeight,format);
  }

  // the same area around the mouse as the old selection picking: 5 pixels
  const int half=qMax(2,(int)(2.5*ratio));
  const int size=2*half+1;
  const int centerX=(int)(x*ratio);
  const int centerY=bufferHeight-1-(int)(y*ratio);
  const int left=qBound(0,centerX-half,bufferWidth-1);
  const int bottom=qBound(0,centerY-half,bufferHeight-1);
  const int areaWidth=qMin(size,bufferWidth-left);
  const int areaHeight=qMin(size,bufferHeight-bottom);

  m_pickBuffer->bind();
  glViewport(0,0,bufferWidth,bufferHeight);
  glEnable(GL_SCISSOR_TEST);
  glScissor(left,bottom,areaWidth,areaHeight);
  glClearColor(0,0,0,0);
  glClearDepth(1.0);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  // nothing may change the pick colours
  glDisable(GL_BLEND);
  glDisable(GL_DITHER);
  const SceneState::Fog savedFog=SceneState::fog();
  SceneState::setFog(SceneState::Fog());
  SceneState::setLighting(false);
  glEnable(GL_DEPTH_TEST);

  setProjection();
  camera()->setModelView();

  m_colorPicking=true;
  drawAnimations();
  drawProps();
  m_colorPicking=false;
  SceneState::setFog(savedFog);

  const qsizetype areaPixels=qsizetype(areaWidth)*areaHeight;
  QVector<unsigned char> colors(areaPixels*4);
  QVector<GLfloat> depths(areaPixels);
  glPixelStorei(GL_PACK_ALIGNMENT,1);
  glReadPixels(left,bottom,areaWidth,areaHeight,GL_RGBA,GL_UNSIGNED_BYTE,colors.data());
#ifdef Q_OS_WASM
  // WebGL cannot read the depth buffer: every hit counts as equally near, so what is under the mouse
  // wins, then a ring, handle or prop, then a Bento ring (the order below without the depth test)
  depths.fill(0.5f);
#else
  glReadPixels(left,bottom,areaWidth,areaHeight,GL_DEPTH_COMPONENT,GL_FLOAT,depths.data());
#endif

  glDisable(GL_SCISSOR_TEST);
  glEnable(GL_DITHER);
  glEnable(GL_BLEND);
  m_pickBuffer->release();

  // Which hit wins, in this order:
  // 1. the ring of a Bento joint anywhere in the area (they have no body
  //    part of their own; among them the one nearest the mouse)
  // 2. a ring, handle or prop in the area that is in front of what is under
  //    the mouse (the nearest one), so thin rings stay easy to grab
  // 3. what is right under the mouse
  // 4. the nearest thing in the area, so small things can be hit when the
  //    mouse is just beside them
  const int centerIndex=(centerY-bottom)*areaWidth+(centerX-left);
  const bool centerInside=centerX>=left && centerX<left+areaWidth && centerY>=bottom && centerY<bottom+areaHeight;
  const unsigned int centerName=centerInside ? SkinRenderer::decodePickName(colors.constData()+centerIndex*4) : 0;
  const float centerDepth=centerName ? depths[centerIndex] : 2.0f;
  const unsigned int objectStart=static_cast<unsigned int>(OpenGlIds::ObjectStart);

  unsigned int name=0, toolName=0, bentoName=0;
  float nearest=2.0f, toolDepth=2.0f;
  int bentoDistance=INT_MAX;
  for(int row=0;row<areaHeight;row++)
  {
    for(int column=0;column<areaWidth;column++)
    {
      const int i=row*areaWidth+column;
      const unsigned int hit=SkinRenderer::decodePickName(colors.constData()+i*4);
      if(!hit) continue;
      if(depths[i]<nearest)
      {
        nearest=depths[i];
        name=hit;
      }
      if(hit>=objectStart && depths[i]<=centerDepth && depths[i]<toolDepth)
      {
        toolDepth=depths[i];
        toolName=hit;
      }
      const int dx=left+column-centerX;
      const int dy=bottom+row-centerY;
      const int distance=dx*dx+dy*dy;
      if(distance<bentoDistance && isBentoBone(selectionName(hit)))
      {
        bentoDistance=distance;
        bentoName=hit;
      }
    }
  }
  if(centerName) name=centerName;
  if(toolName) name=toolName;
  if(bentoName) name=bentoName;
  doneCurrent();
  return name;
}

bool AnimationView::setBody(AvatarSkin::Body wanted)
{
  if(m_avatarSkin.isLoaded() && m_avatarSkin.body()==wanted) return true;

  const AvatarSkin::Result result=m_avatarSkin.load(Constants::pinglyMotionDataPath(),wanted);
  const bool ok=result.ok();
  if(!ok)
  {
    qWarning("AnimationView::setBody(): %s",result.error.toLatin1().constData());
    // fall back to the other body, so that something is shown if one file is damaged
    const AvatarSkin::Body other=wanted==AvatarSkin::RuthBody ? AvatarSkin::MaxBody : AvatarSkin::RuthBody;
    const AvatarSkin::Result fallback=m_avatarSkin.load(Constants::pinglyMotionDataPath(),other);
    if(!fallback.ok())
      qWarning("AnimationView::setBody(): no avatar body: %s",fallback.error.toLatin1().constData());
  }
  update();
  return ok;
}

void AnimationView::drawFigure(Animation* anim,unsigned int index)
{
    Animation::FigureType figType=anim->getFigureType();

    // lighting on: the shaders light what is drawn now
    SceneState::setLighting(true);

    // two figures (docs/UX_DECISIONS.md 6m): the figure that is not active is drawn in
    // text_disabled with no joint dots, and every figure stands at its own place
    m_otherFigure=index!=EffectFigureIndex && m_scene->getCountOfAnimations()>1 && anim!=m_scene->getAnimation();

    // layered animations (WP-11): the joints this figure does not move come from the dance
    m_drawDance=m_dance && anim==m_layerAnim && index!=EffectFigureIndex;
    m_layerMoved.clear();
    if(m_drawDance)
    {
      m_danceFrame=AnimLayer::danceFrame(anim->getFrame(),anim->frameTime(),m_dance->getNumberOfFrames(),m_dance->frameTime());
      QList<BVHNode*> nodes;
      SkeletonWalk::collect(anim->getMotion(),nodes);
      for(BVHNode* node : nodes)
        if(AnimLayer::moves(node)) m_layerMoved.insert(node);
    }

    // save current drawing matrix
    SceneState::pushMatrix();
    SceneState::translate(m_figureOffsets.value(anim,0.0f),0,0);

    // scale drawing matrix to avatar scale specified
    float scale=anim->getAvatarScale();
    SceneState::scale(scale,scale,scale);

    QVector3D position = anim->getPosition();
    float lift = anim->standingLift();
    // a layer that does not move the hip position takes the dance's (WP-11)
    if(m_drawDance && !AnimLayer::moves(anim->getNode(0),true) && m_dance->getNode(0))
    {
      position = m_dance->getNode(0)->frameData(m_danceFrame).position();
      lift = m_dance->standingLift();
    }
    SceneState::translate(position.x(), position.y(), position.z());

    // the feet on the floor, for every animation in this one place: frame 1's hip at
    // standing height, as Second Life plays it (Animation::standingLift)
    SceneState::translate(0, lift, 0);

    // male or female decides the skeleton too, so set it before walking it
    m_avatarSkin.setMale(anim->getFigureType()==Animation::FIGURE_MALE);

    // visual compensation: the hip of a new animation is at 43.53, the
    // pelvis of the avatar mesh is 42.26 above its soles; the male
    // skeleton has longer shins
    SceneState::translate(0, -1.27f+m_avatarSkin.footDrop(), 0);

    // the body: find out where every joint is, then bend the mesh to fit
    selectName = index * static_cast<int>(OpenGlIds::AnimationIncrement);
    glEnable(GL_DEPTH_TEST);
    m_skinJointStates.clear();
    m_parentScale=QVector3D(1,1,1);
    drawPart(anim,index,anim->getFrame(),anim->getMotion(),joints[figType],MODE_COLLECT);
    drawSkin();

    selectName = index * static_cast<int>(OpenGlIds::AnimationIncrement);
    drawPart(anim,index,anim->getFrame(),anim->getMotion(),joints[figType],MODE_PARTS);
    // the figure that is not active (two figures, 6m): no rings, no bone lines, no joint rings
    if(!m_otherFigure)
    {
      selectName = index * static_cast<int>(OpenGlIds::AnimationIncrement);
      drawPart(anim,index,anim->getFrame(),anim->getMotion(),joints[figType],MODE_ROT_AXES);
      // the bone lines between the joints, always on, over the body
      selectName = index * static_cast<int>(OpenGlIds::AnimationIncrement);
      glDisable(GL_DEPTH_TEST);
      drawPart(anim,index,anim->getFrame(),anim->getMotion(),joints[figType],MODE_SKELETON);
      // the joint rings, with depth test: the body hides the joints behind it
      // (src/jointrings.h); while picking they carry their joint's name
      if(!isPicking()) updateRingChanged(anim);
      selectName = index * static_cast<int>(OpenGlIds::AnimationIncrement);
      glEnable(GL_DEPTH_TEST);
      drawPart(anim,index,anim->getFrame(),anim->getMotion(),joints[figType],MODE_RINGS);
    }
    glDisable(GL_DEPTH_TEST);

    // restore drawing matrix
    SceneState::popMatrix();
    m_otherFigure=false;

    // the top of the figure, for its name tag (the highest joint as it was drawn)
    if(!isPicking() && index!=EffectFigureIndex)
    {
      const unsigned int base=index*static_cast<unsigned int>(OpenGlIds::AnimationIncrement);
      bool found=false;
      QVector3D top;
      for(auto it=m_jointPositions.constBegin();it!=m_jointPositions.constEnd();++it)
      {
        if(it.key()<=base || it.key()>=base+static_cast<unsigned int>(OpenGlIds::AnimationIncrement)) continue;
        if(!found || it.value().y()>top.y()) top=it.value();
        found=true;
      }
      if(found) m_figureTops.insert(index,top);
    }
}
