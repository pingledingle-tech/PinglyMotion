/*
 * PinglyMotion - the widget the 3D view draws on
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef GLSURFACEWIDGET_H
#define GLSURFACEWIDGET_H

// On the desktop the 3D view is a QOpenGLWidget. Qt for WebAssembly cannot use one
// (it needs a shared context, which WebGL does not have), so the web build gets a
// plain widget with the same few functions instead: it draws with its own context
// on an offscreen surface into a framebuffer object and paints the picture
// (docs/DEV.md, "The web 3D trial", way "image"). PINGLYMOTION_GL_IMAGE gives the
// same widget on the desktop, to try it there.

// Q_OS_WASM comes from Qt's own headers: include one before asking for it
#include <QtGlobal>

#if defined(Q_OS_WASM) || defined(PINGLYMOTION_GL_IMAGE)

#include <QImage>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QWidget>

#include <memory>

class GlSurfaceWidget : public QWidget
{
  public:
    explicit GlSurfaceWidget(QWidget* parent = nullptr);
    ~GlSurfaceWidget() override;

    // as QOpenGLWidget: the context is current and the widget's framebuffer is bound
    void makeCurrent();
    void doneCurrent();
    QOpenGLContext* context() const;
    GLuint defaultFramebufferObject() const;
    bool isValid() const { return m_initialized; }
    // the last picture drawn
    QImage grabFramebuffer();

  protected:
    virtual void initializeGL() {}
    virtual void paintGL() {}
    virtual void resizeGL(int, int) {}
    void paintEvent(QPaintEvent* event) override;

  private:
    bool ensureContext();

    QOffscreenSurface m_surface;
    QOpenGLContext m_context;
    std::unique_ptr<QOpenGLFramebufferObject> m_buffer;
    bool m_contextTried = false;
    bool m_initialized = false;
    QImage m_picture;
};

#else

#include <QOpenGLWidget>
using GlSurfaceWidget = QOpenGLWidget;

#endif

#endif
