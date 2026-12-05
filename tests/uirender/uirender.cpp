/*
 * PinglyMotion - test helper: draw a panel without a screen in the program's theme
 *
 * See uirender.h.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#include "uirender.h"

#include <QAbstractScrollArea>
#include <QLabel>
#include <QBoxLayout>
#include <QFormLayout>
#include <QGridLayout>
#include <QLayout>
#include <QMainWindow>
#include <QTabBar>
#include <QApplication>
#include <QCursor>
#include <QDir>
#include <QFont>
#include <QtTest>

#include "textsize.h"
#include "theme.h"

QString UiRender::Variant::name() const
{
  return QStringLiteral("%1_%2").arg(dark ? "dark" : "light").arg(percent);
}

QList<UiRender::Variant> UiRender::variants()
{
  return {{true, 100}, {true, 150}, {true, 200}, {false, 100}, {false, 150}, {false, 200}};
}

UiRender::Scope::Scope(const Variant& variant) : m_wasDark(Theme::isDark()), m_percent(TextSize::percent())
{
  Theme::apply(variant.dark);
  // the program's own text size (src/textsize.h): the application font and
  // the sizes written as numbers, as in the program
  TextSize::apply(variant.percent);
  QCoreApplication::processEvents();
}

UiRender::Scope::~Scope()
{
  TextSize::apply(m_percent);
  Theme::apply(m_wasDark);
  QCoreApplication::processEvents();
}

QImage UiRender::render(QWidget* widget)
{
  // away from the mouse, so nothing shows its hover colour
  QCursor::setPos(0, 0);
  widget->ensurePolished();
  widget->resize(widget->sizeHint().expandedTo(widget->minimumSizeHint()));
  widget->move(400, 400);
  widget->show();
  if (!QTest::qWaitForWindowExposed(widget))
    qWarning("UiRender: the widget was not exposed");
  QCoreApplication::processEvents();
  return widget->grab().toImage();
}

QString UiRender::outDir()
{
  return qEnvironmentVariable("PINGLYMOTION_UI_OUT");
}

QString UiRender::save(const QImage& image, const QString& name, const Variant& variant)
{
  const QString dir = outDir();
  if (dir.isEmpty() || !QDir().mkpath(dir))
    return QString();
  const QString path = QDir(dir).filePath(QStringLiteral("%1_%2.png").arg(name, variant.name()));
  return image.save(path) ? path : QString();
}

QColor UiRender::colourAt(const QImage& image, QWidget* root, QWidget* widget, const QPoint& point)
{
  const QPoint p = widget->mapTo(root, point);
  const qreal ratio = image.devicePixelRatio();
  return image.pixelColor(int(p.x() * ratio), int(p.y() * ratio));
}

QString UiRender::expectColour(const QImage& image, QWidget* root, QWidget* widget, const QPoint& point,
                               const QColor& expected, const QString& what, int tolerance)
{
  const QColor got = colourAt(image, root, widget, point);
  if (qAbs(got.red() - expected.red()) <= tolerance && qAbs(got.green() - expected.green()) <= tolerance &&
      qAbs(got.blue() - expected.blue()) <= tolerance)
    return QString();
  return QStringLiteral("%1: pixel at (%2,%3) is %4, expected %5 (%6)")
      .arg(what).arg(point.x()).arg(point.y()).arg(got.name(), expected.name(), Theme::isDark() ? "dark" : "light");
}

QStringList UiRender::clipping(QWidget* root)
{
  QStringList problems;
  const QString rootName = QString::fromLatin1(root->metaObject()->className());
  const QSize rootMin = root->minimumSizeHint();
  if (root->width() < rootMin.width() || root->height() < rootMin.height())
    problems << QStringLiteral("%1 is %2x%3, smaller than its minimum size hint %4x%5")
                    .arg(rootName).arg(root->width()).arg(root->height()).arg(rootMin.width()).arg(rootMin.height());

  const QList<QWidget*> children = root->findChildren<QWidget*>();
  for (QWidget* child : children)
  {
    if (!child->isVisibleTo(root))
      continue;
    // the inner parts of Qt's own widgets (the text field of a spin box, the
    // viewport of a scroll area): their widget is checked instead
    if (child->objectName().startsWith(QLatin1String("qt_")))
      continue;
    const QString label = QStringLiteral("%1 '%2'").arg(QString::fromLatin1(child->metaObject()->className()),
                                                      child->objectName());
    // only widgets that hold no widgets of their own: a layout may squeeze
    // a container, but a button or a label must keep the room its text needs
    if (child->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly).isEmpty())
    {
      const QSize hint = child->sizeHint();
      if (hint.isValid() && (child->width() < hint.width() || child->height() < hint.height()))
        problems << QStringLiteral("%1 is %2x%3, smaller than its size hint %4x%5")
                        .arg(label).arg(child->width()).arg(child->height()).arg(hint.width()).arg(hint.height());
    }
    QWidget* parent = child->parentWidget();
    // the contents of a scroll area may be taller or wider than it: that is
    // what it scrolls; only a side that cannot be scrolled clips them
    const QAbstractScrollArea* scroll =
        parent ? qobject_cast<const QAbstractScrollArea*>(parent->parentWidget()) : nullptr;
    if (scroll && scroll->viewport() == parent)
    {
      const QRect g = child->geometry();
      if (scroll->horizontalScrollBarPolicy() == Qt::ScrollBarAlwaysOff && (g.left() < 0 || g.right() > parent->width() - 1))
        problems << QStringLiteral("%1 is wider than its scroll area, which does not scroll sideways (%2 in %3)")
                        .arg(label).arg(g.width()).arg(parent->width());
      if (scroll->verticalScrollBarPolicy() == Qt::ScrollBarAlwaysOff && (g.top() < 0 || g.bottom() > parent->height() - 1))
        problems << QStringLiteral("%1 is taller than its scroll area, which does not scroll up and down (%2 in %3)")
                        .arg(label).arg(g.height()).arg(parent->height());
    }
    else if (parent && !parent->rect().contains(child->geometry()))
      problems << QStringLiteral("%1 sticks out of its parent").arg(label);
  }
  return problems;
}

QStringList UiRender::followProblems(QWidget* window)
{
  QStringList problems;
  // the content grows and shrinks with the window: a box, grid or form layout takes the whole
  // window; a window without one (or with the special layouts of a main window or a panel) has the
  // widgets straight inside it reach from near its left edge to near its right edge and down to
  // near its bottom (margins allowed)
  QLayout* own = window->layout();
  const bool plain = qobject_cast<QBoxLayout*>(own) || qobject_cast<QGridLayout*>(own) || qobject_cast<QFormLayout*>(own);
  if (plain && own->geometry() != window->rect() && own->geometry() != window->contentsRect())
    problems << QStringLiteral("the content does not fill the window (%1x%2 in a window %3x%4)")
                    .arg(own->geometry().width()).arg(own->geometry().height()).arg(window->width()).arg(window->height());
  if (!plain)
  {
    QRect covered;
    for (QWidget* part : window->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly))
      if (!part->isWindow() && part->isVisibleTo(window) && window->rect().intersects(part->geometry()))
        covered |= part->geometry();
    const int margin = 40;
    if (!covered.isEmpty() && (covered.left() > margin || covered.right() < window->width() - 1 - margin
                               || covered.bottom() < window->height() - 1 - margin))
      problems << QStringLiteral("the content does not fill the window (%1x%2 at %3,%4 in a window %5x%6)")
                      .arg(covered.width()).arg(covered.height()).arg(covered.x()).arg(covered.y())
                      .arg(window->width()).arg(window->height());
  }
  const QList<QWidget*> children = window->findChildren<QWidget*>();
  for (QWidget* child : children)
  {
    if (child->isWindow() || !child->isVisibleTo(window)) continue;
    if (child->objectName().startsWith(QLatin1String("qt_"))) continue;
    // the parts inside Qt's own widgets are theirs to place
    bool insideQt = false;
    for (QWidget* up = child->parentWidget(); up && up != window; up = up->parentWidget())
      if (up->objectName().startsWith(QLatin1String("qt_")) && !qobject_cast<QAbstractScrollArea*>(up->parentWidget())) insideQt = true;
    // the scroll arrows of a tab bar are the tab bar's own parts, sized by Qt
    if (insideQt || qobject_cast<QTabBar*>(child->parentWidget())) continue;
    const QString label = QStringLiteral("%1 '%2'").arg(QString::fromLatin1(child->metaObject()->className()), child->objectName());
    QWidget* parent = child->parentWidget();
    const QAbstractScrollArea* scroll = parent ? qobject_cast<const QAbstractScrollArea*>(parent->parentWidget()) : nullptr;
    if (scroll && scroll->viewport() == parent)
    {
      const QRect g = child->geometry();
      if (scroll->horizontalScrollBarPolicy() == Qt::ScrollBarAlwaysOff && (g.left() < 0 || g.right() > parent->width() - 1))
        problems << QStringLiteral("%1 is wider than its scroll area, which does not scroll sideways (%2 in %3)")
                        .arg(label).arg(g.width()).arg(parent->width());
      if (scroll->verticalScrollBarPolicy() == Qt::ScrollBarAlwaysOff && (g.top() < 0 || g.bottom() > parent->height() - 1))
        problems << QStringLiteral("%1 is taller than its scroll area, which does not scroll up and down (%2 in %3)")
                        .arg(label).arg(g.height()).arg(parent->height());
      continue;
    }
    // the tab bar of panels that are tabs of each other is placed by the main window's own layout,
    // which may leave it at its old place for a moment after the window was made smaller (seen only
    // on Windows without a screen); the panels themselves are checked
    if (QString::fromLatin1(child->metaObject()->className()) == QLatin1String("QMainWindowTabBar")) continue;
    // a main window parks the panels that are tabs behind another one outside itself
    if (parent && qobject_cast<QMainWindow*>(parent) && !parent->rect().intersects(child->geometry())) continue;
    if (parent && !parent->rect().contains(child->geometry()))
      problems << QStringLiteral("%1 at %2,%3 %4x%5 sticks out of its parent %6x%7")
                      .arg(label).arg(child->x()).arg(child->y()).arg(child->width()).arg(child->height())
                      .arg(parent->width()).arg(parent->height());
    if (!child->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly).isEmpty()) continue;
    QSize least = child->minimumSizeHint().expandedTo(child->minimumSize());
    const QLabel* text = qobject_cast<const QLabel*>(child);
    if (text && text->wordWrap())
      least = QSize(0, child->heightForWidth(child->width()));
    if ((least.width() > 0 && child->width() < least.width()) || (least.height() > 0 && child->height() < least.height()))
      problems << QStringLiteral("%1 is %2x%3, smaller than it needs (%4x%5)")
                      .arg(label).arg(child->width()).arg(child->height()).arg(least.width()).arg(least.height());
  }
  return problems;
}

QStringList UiRender::edgeDragProblems(QWidget* window, const QSize& largest, const std::function<void()>& settle)
{
  QStringList problems;
  const QRect start = window->geometry();
  struct Edge { const char* name; bool left, top, right, bottom; };
  const Edge edges[] = {{"left", true, false, false, false}, {"right", false, false, true, false},
                        {"top", false, true, false, false}, {"bottom", false, false, false, true},
                        {"top left corner", true, true, false, false}, {"top right corner", false, true, true, false},
                        {"bottom left corner", true, false, false, true}, {"bottom right corner", false, false, true, true}};
  const QList<QSize> targets = {QSize(1, 1), start.size() / 2, start.size() * 2, largest};
  for (const Edge& edge : edges)
  {
    for (const QSize& target : targets)
    {
      window->setGeometry(start);
      settle();
      QSize want = start.size();
      if (edge.left || edge.right) want.setWidth(target.width());
      if (edge.top || edge.bottom) want.setHeight(target.height());
      const QSize expected = want.expandedTo(window->minimumSize()).boundedTo(window->maximumSize());
      // the side across from the dragged one stays put
      const int x = edge.left ? start.right() + 1 - expected.width() : start.x();
      const int y = edge.top ? start.bottom() + 1 - expected.height() : start.y();
      window->setGeometry(x, y, expected.width(), expected.height());
      settle();
      const QString what = QStringLiteral("%1 dragged to %2x%3").arg(QLatin1String(edge.name)).arg(want.width()).arg(want.height());
      if (window->size() != expected)
        problems << QStringLiteral("%1: the window is %2x%3, not %4x%5").arg(what)
                        .arg(window->width()).arg(window->height()).arg(expected.width()).arg(expected.height());
      for (const QString& p : followProblems(window)) problems << what + ": " + p;
    }
  }
  window->setGeometry(start);
  settle();
  problems.removeDuplicates();
  return problems;
}
