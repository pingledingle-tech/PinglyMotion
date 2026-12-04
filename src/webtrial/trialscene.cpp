/*
 * PinglyMotion - web 3D trial (WP-05 part 1): one avatar and one animation
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "trialscene.h"

#include "animation.h"
#include "bvh.h"
#include "bvhnode.h"

#include <QFileInfo>
#include <QHash>
#include <QOpenGLContext>
#include <QOpenGLExtraFunctions>

TrialScene::TrialScene() : m_bvh(new BVH())
{
}

TrialScene::~TrialScene()
{
  m_animation.reset();
  for (BVHNode*& root : m_skeleton)
  {
    delete root;
    root = nullptr;
  }
}

bool TrialScene::load(const QString& dataPath, const QString& animationFile, QString* error)
{
  const QString limits = dataPath + "/SL.lim";
  const QString figures[2] = {dataPath + "/SLMale.bvh", dataPath + "/SLFemale.bvh"};
  BVH reader;
  for (int i = 0; i < 2; i++)
  {
    if (!QFileInfo(figures[i]).isFile())
    {
      *error = "missing skeleton " + figures[i];
      return false;
    }
    m_skeleton[i] = reader.animOpen(figures[i], limits).root.release();
    if (!m_skeleton[i])
    {
      *error = "cannot read skeleton " + figures[i];
      return false;
    }
  }
  const AvatarSkin::Result skin = m_skin.load(dataPath);
  if (!skin.ok())
  {
    *error = "no avatar body: " + skin.error;
    return false;
  }
  if (!QFileInfo(animationFile).isFile())
  {
    *error = "missing animation " + animationFile;
    return false;
  }
  m_animation.reset(new Animation(m_bvh.get(), animationFile));
  if (!m_animation->getMotion() || m_animation->getNumberOfFrames() < 1)
  {
    *error = "cannot read animation " + animationFile;
    return false;
  }
  return true;
}

bool TrialScene::initGL()
{
  SkinRenderer::Look look;
  m_renderer.setLook(look);
  return m_renderer.init();
}

void TrialScene::cleanupGL()
{
  m_renderer.cleanup();
}

int TrialScene::frameCount() const
{
  return m_animation ? m_animation->getNumberOfFrames() : 0;
}

int TrialScene::frameAt(qint64 msec) const
{
  const int frames = frameCount();
  if (frames < 1) return 0;
  const double frameTime = m_animation->frameTime() > 0.0 ? m_animation->frameTime() : 1.0 / 30.0;
  return int(qint64(double(msec) / 1000.0 / frameTime) % frames);
}

// the same walk as AnimationView::drawPart(..., MODE_COLLECT): where every joint is in eye space
void TrialScene::collect(BVHNode* motion, BVHNode* jointRoot, const QMatrix4x4& parent,
                         const QVector3D& parentScale, int frame, QHash<QString, QMatrix4x4>& out) const
{
  if (!motion || !jointRoot) return;
  const QVector3D offset = QVector3D(float(jointRoot->offset[0]), float(jointRoot->offset[1]),
                                     float(jointRoot->offset[2])) * parentScale
                           + m_skin.jointShift(jointRoot->name());
  const QVector3D ownScale = m_skin.jointScale(jointRoot->name());
  QMatrix4x4 matrix = parent;
  matrix.translate(offset);
  if (motion->type == BVH_NO_SL) motion = motion->child(0);
  if (!motion) return;
  const QVector3D rotation = motion->frameData(frame).rotation();
  const QVector3D ik = motion->ikOn ? motion->ikRotation : QVector3D();
  for (int i = 0; i < motion->numChannels; i++)
  {
    switch (motion->channelType[i])
    {
      case BVH_XROT: matrix.rotate(rotation.x() + ik.x(), 1, 0, 0); break;
      case BVH_YROT: matrix.rotate(rotation.y() + ik.y(), 0, 1, 0); break;
      case BVH_ZROT: matrix.rotate(rotation.z() + ik.z(), 0, 0, 1); break;
      default: break;
    }
  }
  out.insert(motion->name(), matrix);
  for (int i = 0; i < motion->numChildren(); i++)
    collect(motion->child(i), jointRoot->child(i), matrix, ownScale, frame, out);
}

void TrialScene::draw(const QSize& pixels, int frame)
{
  QOpenGLExtraFunctions* gl = QOpenGLContext::currentContext()->extraFunctions();
  gl->glViewport(0, 0, pixels.width(), pixels.height());
  // the program's dark view background
  gl->glClearColor(0.11f, 0.12f, 0.14f, 1.0f);
  gl->glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  if (!m_renderer.isReady() || !m_animation) return;
  gl->glEnable(GL_BLEND);
  gl->glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  gl->glEnable(GL_DEPTH_TEST);

  QMatrix4x4 projection;
  projection.perspective(40.0f, float(pixels.width()) / float(qMax(1, pixels.height())), 1.0f, 2000.0f);
  QMatrix4x4 view;
  view.lookAt(QVector3D(60.0f, 55.0f, 150.0f), QVector3D(0.0f, 36.0f, 0.0f), QVector3D(0.0f, 1.0f, 0.0f));
  const SkinRenderer::Fog fog;

  // the floor: a square of 200 inches around the figure, a little lighter than the background
  const float size = 100.0f;
  const QVector<QVector3D> floor = {{-size, 0, -size}, {size, 0, -size}, {size, 0, size},
                                    {-size, 0, -size}, {size, 0, size}, {-size, 0, size}};
  m_renderer.drawGeometry(GL_TRIANGLES, floor, QVector<QVector3D>(),
                          QVector<QVector4D>(floor.size(), QVector4D(0.22f, 0.24f, 0.27f, 1.0f)),
                          view, projection, fog);

  // the figure as AnimationView::drawFigure() places it: Avatar Position, feet on the floor
  Animation* anim = m_animation.get();
  const bool male = anim->getFigureType() == Animation::FIGURE_MALE;
  m_skin.setMale(male);
  QMatrix4x4 model = view;
  const float scale = anim->getAvatarScale();
  model.scale(scale, scale, scale);
  model.translate(anim->getPosition());
  model.translate(0.0f, anim->standingLift(), 0.0f);
  model.translate(0.0f, -1.27f + m_skin.footDrop(), 0.0f);

  QHash<QString, QMatrix4x4> joints;
  collect(anim->getMotion(), m_skeleton[male ? 0 : 1], model, QVector3D(1, 1, 1), frame, joints);

  QVector<QMatrix4x4> matrices;
  for (const QString& name : m_skin.jointNames())
  {
    const auto found = joints.constFind(name);
    if (found == joints.constEnd()) return;   // skeleton without this joint
    matrices << found.value();
  }
  QVector<QMatrix4x4> positions;
  QVector<QMatrix3x3> normals;
  m_skin.skinMatrices(matrices, &positions, &normals);
  const QVector<QVector4D> colors(matrices.size(), QVector4D(0.80f, 0.74f, 0.68f, 1.0f));
  const QVector<unsigned int> pickNames(matrices.size(), 0u);
  m_renderer.draw(m_skin, positions, normals, colors, pickNames, false, projection, fog);
  m_renderer.drawShadow(m_skin, positions, normals, view, projection, fog);
}
