/*
 * PinglyMotion - test helper: draw a panel without a screen in the program's theme
 *
 * A widget drawn with Qt's offscreen platform comes out in Qt's plain light
 * style unless the program's own theme is applied first. This helper applies
 * the theme (src/theme.*, Theme::apply, dark and light) and the program's
 * text size (src/textsize.*, TextSize::apply: 100, 150 or 200 percent), draws the
 * widget, checks token colours at known points and checks that nothing is
 * clipped, and saves the pictures to the folder in the environment variable
 * PINGLYMOTION_UI_OUT (nothing is saved when it is not set).
 *
 * Use, in a test that runs with QT_QPA_PLATFORM=offscreen:
 *
 *   for (const UiRender::Variant& v : UiRender::variants())
 *   {
 *     UiRender::Scope scope(v);          // theme and text size; undone at the end
 *     MyPanel panel;                     // make the widget AFTER the scope
 *     const QImage image = UiRender::render(&panel);
 *     UiRender::save(image, "mypanel", v);
 *     QString why = UiRender::expectColour(image, panel, &button, QPoint(6, 12),
 *                                          Theme::color(Theme::Token::Accent, v.dark), "Start fill");
 *     QVERIFY2(why.isEmpty(), qPrintable(why));
 *     why = UiRender::clipping(&panel).join('\n');
 *     QVERIFY2(why.isEmpty(), qPrintable(why));
 *   }
 *
 * Tests only: nothing in the program uses this file. Link tests/uirender/
 * uirender.cpp and src/theme.cpp into the test program, and pinglymotion_core
 * (src/textsize.cpp).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#ifndef UIRENDER_H
#define UIRENDER_H

#include <QColor>
#include <QFont>
#include <QImage>
#include <QList>
#include <QPoint>
#include <QString>
#include <QStringList>

#include <functional>

class QWidget;

namespace UiRender
{
  // one way to draw: a theme and a text size
  struct Variant
  {
    bool dark;
    int percent; // text size, 100, 150 or 200

    // for file names and messages, for example "dark_200"
    QString name() const;
  };

  // dark and light, each at 100, 150 and 200 percent
  QList<Variant> variants();

  // applies the theme and the text size for as long as it lives, then puts
  // the old theme and the old text size back. Make the widgets after it.
  class Scope
  {
    public:
      explicit Scope(const Variant& variant);
      ~Scope();
      Scope(const Scope&) = delete;
      Scope& operator=(const Scope&) = delete;

    private:
      bool m_wasDark;
      int m_percent;
  };

  // shows the widget at its own size hint (at least its minimum size hint),
  // away from the mouse, and draws it. The picture is in device pixels.
  QImage render(QWidget* widget);

  // the folder in PINGLYMOTION_UI_OUT, empty when it is not set
  QString outDir();

  // saves <name>_<theme>_<percent>.png in outDir(); answers the path, or an
  // empty string when outDir() is empty or the file cannot be written
  QString save(const QImage& image, const QString& name, const Variant& variant);

  // the colour of the pixel at a logical point of the widget
  QColor colourAt(const QImage& image, QWidget* root, QWidget* widget, const QPoint& point);

  // empty when that pixel has the expected colour (each channel within
  // tolerance), else a sentence with both colours
  QString expectColour(const QImage& image, QWidget* root, QWidget* widget, const QPoint& point,
                       const QColor& expected, const QString& what, int tolerance = 0);

  // what is clipped in the widget and everything inside it, one sentence per
  // problem, empty when nothing is: a visible child smaller than its size
  // hint, or sticking out of its parent. Call after render().
  QStringList clipping(QWidget* root);

  // what does not follow the window at the size it has now, one sentence per problem, empty when
  // everything does (WP-29): the window's layout does not fill the window; a control sticks out of
  // its parent; a control that holds no other widgets is smaller than its minimum size hint (a
  // label that wraps: lower than its text needs at its width); or the content of a scroll area is
  // wider or taller than it on a side that does not scroll. Less strict than clipping(): any size
  // the user can drag a window to must pass.
  QStringList followProblems(QWidget* window);

  // drags each of the window's edges and corners (left, right, top, bottom and the four corners)
  // to the smallest size, to half and double its size and to `largest`, the side across from the
  // dragged one staying put, and answers what went wrong: the window that does not take the size
  // (other than stopping at its minimum or maximum size) and followProblems() at each size. The
  // window is put back at its old place and size at the end. `settle` lays the window out after
  // each drag (the window's own work on resize included).
  QStringList edgeDragProblems(QWidget* window, const QSize& largest, const std::function<void()>& settle);
}

#endif
