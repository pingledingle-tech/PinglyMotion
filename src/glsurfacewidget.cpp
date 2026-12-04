/*
 * PinglyMotion - the widget the 3D view draws on
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "glsurfacewidget.h"

#if defined(Q_OS_WASM) || defined(PINGLYMOTION_GL_IMAGE)

#include <QPainter>
#include <QSurfaceFormat>

GlSurfaceWidget::GlSurfaceWidget(QWidget* parent) : QWidget(parent)
{
  // the picture covers the whole widget: Qt need not paint a background first
  setAttribute(Qt::WA_OpaquePaintEvent);
}

GlSurfaceWidget::~GlSurfaceWidget()
{
  if (m_context.isValid() && m_context.makeCurrent(&m_surface))
  {
    m_buffer.reset();
    m_context.doneCurrent();
  }
}

bool GlSurfaceWidget::ensureContext()
{
  if (m_contextTried) return m_context.isValid();
  m_contextTried = true;
  m_surface.setFormat(QSurfaceFormat::defaultFormat());
  m_surface.create();
  m_context.setFormat(QSurfaceFormat::defaultFormat());
  if (!m_context.create())
  {
    qWarning("3D view: no OpenGL context for the offscreen picture");
    return false;
  }
  return true;
}

void GlSurfaceWidget::makeCurrent()
{
  if (!ensureContext() || !m_context.makeCurrent(&m_surface)) return;
  if (m_buffer) m_buffer->bind();
}

void GlSurfaceWidget::doneCurrent()
{
  if (m_context.isValid()) m_context.doneCurrent();
}

QOpenGLContext* GlSurfaceWidget::context() const
{
  return m_context.isValid() ? const_cast<QOpenGLContext*>(&m_context) : nullptr;
}

GLuint GlSurfaceWidget::defaultFramebufferObject() const
{
  return m_buffer ? m_buffer->handle() : 0;
}

QImage GlSurfaceWidget::grabFramebuffer()
{
  return m_picture;
}

void GlSurfaceWidget::paintEvent(QPaintEvent*)
{
  QPainter painter(this);
  const QSize pixels = size() * devicePixelRatioF();
  if (pixels.isEmpty() || !ensureContext() || !m_context.makeCurrent(&m_surface))
  {
    painter.fillRect(rect(), palette().window());
    return;
  }
  bool resized = false;
  if (!m_buffer || m_buffer->size() != pixels)
  {
    QOpenGLFramebufferObjectFormat format;
    format.setAttachment(QOpenGLFramebufferObject::CombinedDepthStencil);
    m_buffer.reset(new QOpenGLFramebufferObject(pixels, format));
    resized = true;
  }
  m_buffer->bind();
  if (!m_initialized)
  {
    m_initialized = true;
    initializeGL();
    m_buffer->bind();
  }
  if (resized) resizeGL(pixels.width(), pixels.height());
  m_buffer->bind();
  paintGL();
  // drawing may have bound another framebuffer (picking, renderImage): read the widget's own
  m_buffer->bind();
  m_picture = m_buffer->toImage();
  m_context.doneCurrent();
  m_picture.setDevicePixelRatio(devicePixelRatioF());
  painter.drawImage(QPoint(0, 0), m_picture);
}

#endif
