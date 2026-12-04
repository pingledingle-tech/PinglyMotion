/*
 * PinglyMotion - test of the widget the 3D view draws on in the web build
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

// src/glsurfacewidget.h with PINGLYMOTION_GL_IMAGE: the plain widget that the web build's
// 3D view draws on (WP-05 part 2). It must call initializeGL once, resizeGL when the size
// changes, paintGL for every paint, show what paintGL drew, and give a current context
// with its own framebuffer bound in makeCurrent(), as QOpenGLWidget does.

#include "glsurfacewidget.h"

#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QSurfaceFormat>
#include <QtTest>

namespace
{
  class Probe : public GlSurfaceWidget
  {
    public:
      int initialized = 0;
      int resized = 0;
      int painted = 0;
      QSize lastResize;
      QColor colour = Qt::red;

    protected:
      void initializeGL() override { initialized++; }
      void resizeGL(int w, int h) override
      {
        resized++;
        lastResize = QSize(w, h);
      }
      void paintGL() override
      {
        painted++;
        QOpenGLFunctions* gl = QOpenGLContext::currentContext()->functions();
        gl->glClearColor(colour.redF(), colour.greenF(), colour.blueF(), 1.0f);
        gl->glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
      }
  };
}

class TestGlSurface : public QObject
{
  Q_OBJECT

  private slots:
    void initTestCase();
    void paintsWhatPaintGlDrew();
    void initializesOnceAndResizesOnChange();
    void makeCurrentBindsOwnFramebuffer();

  private:
    bool m_haveGl = false;
};

void TestGlSurface::initTestCase()
{
  QSurfaceFormat format;
  format.setVersion(3, 3);
  format.setProfile(QSurfaceFormat::CoreProfile);
  format.setDepthBufferSize(24);
  QSurfaceFormat::setDefaultFormat(format);
  QOffscreenSurface surface;
  surface.setFormat(format);
  surface.create();
  QOpenGLContext context;
  context.setFormat(format);
  m_haveGl = surface.isValid() && context.create() && context.makeCurrent(&surface);
  if (m_haveGl) context.doneCurrent();
}

void TestGlSurface::paintsWhatPaintGlDrew()
{
  if (!m_haveGl) QSKIP("no OpenGL context on this platform");
  Probe probe;
  probe.resize(64, 48);
  const QImage first = probe.grab().toImage();
  QCOMPARE(probe.painted, 1);
  QCOMPARE(first.pixelColor(32, 24), QColor(Qt::red));
  QCOMPARE(probe.grabFramebuffer().pixelColor(5, 5), QColor(Qt::red));

  probe.colour = Qt::blue;
  const QImage second = probe.grab().toImage();
  QCOMPARE(probe.painted, 2);
  QCOMPARE(second.pixelColor(0, 0), QColor(Qt::blue));
  QCOMPARE(second.pixelColor(63, 47), QColor(Qt::blue));
}

void TestGlSurface::initializesOnceAndResizesOnChange()
{
  if (!m_haveGl) QSKIP("no OpenGL context on this platform");
  Probe probe;
  QVERIFY(!probe.isValid());
  probe.resize(40, 30);
  probe.grab();
  probe.grab();
  QVERIFY(probe.isValid());
  QCOMPARE(probe.initialized, 1);
  QCOMPARE(probe.resized, 1);
  QCOMPARE(probe.lastResize, QSize(40, 30) * probe.devicePixelRatioF());

  probe.resize(50, 20);
  probe.grab();
  QCOMPARE(probe.initialized, 1);
  QCOMPARE(probe.resized, 2);
  QCOMPARE(probe.lastResize, QSize(50, 20) * probe.devicePixelRatioF());
}

void TestGlSurface::makeCurrentBindsOwnFramebuffer()
{
  if (!m_haveGl) QSKIP("no OpenGL context on this platform");
  Probe probe;
  probe.resize(32, 32);
  probe.grab();
  QVERIFY(probe.context());
  QVERIFY(probe.defaultFramebufferObject() != 0);

  probe.makeCurrent();
  QCOMPARE(QOpenGLContext::currentContext(), probe.context());
  GLint bound = 0;
  probe.context()->functions()->glGetIntegerv(GL_FRAMEBUFFER_BINDING, &bound);
  QCOMPARE(GLuint(bound), probe.defaultFramebufferObject());
  probe.doneCurrent();
  QVERIFY(QOpenGLContext::currentContext() == nullptr);
}

QTEST_MAIN(TestGlSurface)
#include "tst_glsurface.moc"
