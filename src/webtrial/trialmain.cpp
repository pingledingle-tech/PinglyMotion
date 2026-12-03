/*
 * PinglyMotion - web 3D trial (WP-05 part 1): one avatar and one animation
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

// A small program of its own (docs/DEV.md, "The web 3D trial"), built only with
// PINGLYMOTION_WEB (or PINGLYMOTION_WEB3D_TRIAL on the desktop, to try it there).
// It answers one question before the main window is changed: can the program's
// own renderer draw the avatar in a browser? Two ways, picked by "?mode=" in the
// page address (or the first argument on the desktop):
//   window: a QOpenGLWindow that fills the page (the plan's way A2)
//   image:  a plain widget window that shows pictures drawn offscreen by its own
//           context (QOffscreenSurface and a framebuffer object, read back), the
//           plan's way A1: the 3D view could then stay a widget among the panels
// It writes "TRIAL ..." lines to the log, which the smoke test reads: the mode, the
// renderer's status, and after a few frames how many pixels show the figure.

#include "trialscene.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QImage>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLExtraFunctions>
#include <QOpenGLFramebufferObject>
#include <QOpenGLWindow>
#include <QPainter>
#include <QSurfaceFormat>
#include <QTimer>
#include <QWidget>

#ifdef Q_OS_WASM
#include <emscripten/val.h>
#endif

#include <memory>

namespace
{
  // pixels clearly lighter than the background and the floor: the figure (RGBA, rows of width)
  int figurePixels(const QImage& image)
  {
    int count = 0;
    for (int y = 0; y < image.height(); y++)
    {
      const QRgb* row = reinterpret_cast<const QRgb*>(image.constScanLine(y));
      for (int x = 0; x < image.width(); x++)
        if (qRed(row[x]) + qGreen(row[x]) + qBlue(row[x]) > 3 * 110) count++;
    }
    return count;
  }

  QString pageMode(const QStringList& arguments)
  {
#ifdef Q_OS_WASM
    const std::string search = emscripten::val::global("location")["search"].as<std::string>();
    const QString query = QString::fromStdString(search);
    if (query.contains("mode=image")) return "image";
    Q_UNUSED(arguments)
    return "window";
#else
    return arguments.size() > 1 && arguments.at(1) == "image" ? "image" : "window";
#endif
  }

  QString animationFile()
  {
#ifdef Q_OS_WASM
    return "/examples/wave.dingle";
#else
    return QStringLiteral(PINGLYMOTION_TRIAL_EXAMPLES) + "/wave.dingle";
#endif
  }

  QString dataPath()
  {
    return QStringLiteral(PINGLYMOTION_SOURCE_DATAPATH);
  }

  // after this many drawn frames the picture is counted once
  constexpr int CHECK_FRAME = 20;

  void report(const QImage& picture, int frame)
  {
    const int figure = figurePixels(picture);
    qInfo("TRIAL pixels figure=%d of %d (frame %d)", figure, picture.width() * picture.height(), frame);
    qInfo(figure > 500 ? "TRIAL result drawn" : "TRIAL result empty");
  }

  // way A2: the 3D view as a window of its own
  class TrialWindow : public QOpenGLWindow
  {
    public:
      explicit TrialWindow(TrialScene* scene) : m_scene(scene) {}

    protected:
      void initializeGL() override
      {
        const bool ok = m_scene->initGL();
        qInfo("TRIAL renderer %s: %s", ok ? "ready" : "failed", qPrintable(m_scene->status()));
        m_clock.start();
      }

      void paintGL() override
      {
        const QSize pixels = size() * devicePixelRatio();
        const int frame = m_scene->frameAt(m_clock.elapsed());
        m_scene->draw(pixels, frame);
        if (++m_painted == CHECK_FRAME)
        {
          // read the default framebuffer before it is shown (WebGL keeps it only until then)
          QImage picture(pixels, QImage::Format_RGBA8888);
          context()->extraFunctions()->glReadPixels(0, 0, pixels.width(), pixels.height(), GL_RGBA,
                                                    GL_UNSIGNED_BYTE, picture.bits());
          report(picture.convertToFormat(QImage::Format_RGB32), frame);
        }
        update();   // next frame
      }

    private:
      TrialScene* m_scene;
      QElapsedTimer m_clock;
      int m_painted = 0;
  };

  // way A1: a plain widget that paints pictures drawn offscreen by its own context
  class TrialImageView : public QWidget
  {
    public:
      explicit TrialImageView(TrialScene* scene) : m_scene(scene)
      {
        m_surface.setFormat(QSurfaceFormat::defaultFormat());
        m_surface.create();
        m_context.setFormat(QSurfaceFormat::defaultFormat());
        if (!m_context.create() || !m_context.makeCurrent(&m_surface))
        {
          qInfo("TRIAL renderer failed: no offscreen context");
          return;
        }
        const bool ok = m_scene->initGL();
        qInfo("TRIAL renderer %s: %s", ok ? "ready" : "failed", qPrintable(m_scene->status()));
        m_context.doneCurrent();
        m_clock.start();
        connect(&m_timer, &QTimer::timeout, this, [this]() { update(); });
        m_timer.start(33);
      }

    protected:
      void paintEvent(QPaintEvent*) override
      {
        QPainter painter(this);
        const QSize pixels = size() * devicePixelRatio();
        if (pixels.isEmpty() || !m_context.makeCurrent(&m_surface)) return;
        if (!m_buffer || m_buffer->size() != pixels)
        {
          QOpenGLFramebufferObjectFormat format;
          format.setAttachment(QOpenGLFramebufferObject::CombinedDepthStencil);
          m_buffer.reset(new QOpenGLFramebufferObject(pixels, format));
        }
        m_buffer->bind();
        const int frame = m_scene->frameAt(m_clock.elapsed());
        m_scene->draw(pixels, frame);
        QImage picture = m_buffer->toImage();   // turned the right way up
        m_buffer->release();
        m_context.doneCurrent();
        picture.setDevicePixelRatio(devicePixelRatio());
        painter.drawImage(QPoint(0, 0), picture);
        if (++m_painted == CHECK_FRAME) report(picture.convertToFormat(QImage::Format_RGB32), frame);
      }

    private:
      TrialScene* m_scene;
      QOffscreenSurface m_surface;
      QOpenGLContext m_context;
      std::unique_ptr<QOpenGLFramebufferObject> m_buffer;
      QElapsedTimer m_clock;
      QTimer m_timer;
      int m_painted = 0;
  };
}

int main(int argc, char** argv)
{
  QSurfaceFormat format;
#ifdef Q_OS_WASM
  // WebGL 2 is OpenGL ES 3.0 (the renderer takes the GLSL ES 3.00 shaders)
  format.setRenderableType(QSurfaceFormat::OpenGLES);
  format.setVersion(3, 0);
#else
  format.setVersion(3, 3);
  format.setProfile(QSurfaceFormat::CoreProfile);
#endif
  format.setDepthBufferSize(24);
  QSurfaceFormat::setDefaultFormat(format);

  QApplication app(argc, argv);
  const QString mode = pageMode(app.arguments());
  qInfo("TRIAL start mode=%s", qPrintable(mode));

  TrialScene scene;
  QString error;
  if (!scene.load(dataPath(), animationFile(), &error))
  {
    qInfo("TRIAL load failed: %s", qPrintable(error));
    return 1;
  }
  qInfo("TRIAL loaded %d frames", scene.frameCount());

  std::unique_ptr<TrialWindow> window;
  std::unique_ptr<TrialImageView> imageView;
  if (mode == "image")
  {
    imageView.reset(new TrialImageView(&scene));
    imageView->setWindowTitle("PinglyMotion web 3D trial (image)");   // tr-ok: a test program, English only
    imageView->resize(800, 600);
    imageView->showMaximized();
  }
  else
  {
    window.reset(new TrialWindow(&scene));
    window->setTitle("PinglyMotion web 3D trial (window)");   // tr-ok: a test program, English only
    window->resize(800, 600);
    window->showMaximized();
  }
  return app.exec();
}
