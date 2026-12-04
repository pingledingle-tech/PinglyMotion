/*
 * PinglyMotion - web 3D trial (WP-05 part 1): one avatar and one animation
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef TRIALSCENE_H
#define TRIALSCENE_H

#include <QMatrix4x4>
#include <QSize>
#include <QString>

#include <memory>

#include "avatarskin.h"
#include "skinrenderer.h"

class Animation;
class BVH;
class BVHNode;

// What the web 3D trial draws (docs/DEV.md, "The web 3D trial"): the program's
// own avatar body, bent by one animation and drawn by the program's own renderer
// (SkinRenderer), on a floor with the figure's shadow. No widgets and no global
// state of the main window, so the same scene can be drawn into a QOpenGLWindow
// or into an offscreen picture.
class TrialScene
{
  public:
    TrialScene();
    ~TrialScene();

    // reads the reference skeletons, the body and the animation; false and a reason when one is missing
    bool load(const QString& dataPath, const QString& animationFile, QString* error);
    // with the context current: builds the shaders; false when they do not build (status() says why)
    bool initGL();
    // with the context current: frees the graphics card's copies
    void cleanupGL();
    QString status() const { return m_renderer.status(); }

    int frameCount() const;
    // the frame shown at this time since the start (the animation loops)
    int frameAt(qint64 msec) const;
    // with the context current: draws the frame into the bound framebuffer of this size in pixels
    void draw(const QSize& pixels, int frame);

  private:
    void collect(BVHNode* motion, BVHNode* jointRoot, const QMatrix4x4& parent,
                 const QVector3D& parentScale, int frame, QHash<QString, QMatrix4x4>& out) const;

    std::unique_ptr<BVH> m_bvh;
    std::unique_ptr<Animation> m_animation;
    BVHNode* m_skeleton[2] = {nullptr, nullptr};
    AvatarSkin m_skin;
    SkinRenderer m_renderer;
};

#endif
