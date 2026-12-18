/*
 * PinglyMotion - the main window's panels at 100, 150 and 200 percent text
 *
 * docs/UX_DECISIONS.md, 6c and charter P9: the text size goes from 100 to
 * 200 percent and the panels rearrange instead of scrolling sideways. This
 * test builds the real Joints, Selected joint and Timeline panels from the
 * designer file with the program's own code (src/panelcontent.h), applies
 * the program's text size and theme (tests/uirender), and for windows of
 * several widths does what the window does when it is resized
 * (PinglyMotionWindow::updateReflow): choose the layout, rearrange the
 * panels, break the timeline rows. Then it checks, exactly:
 *  - the layout that the rule gives for that width and text size;
 *  - the window can really be that narrow (no panel forces it wider), or,
 *    below the one column's least width, no wider than that;
 *  - no panel is wider than the room it is shown in (nothing to scroll
 *    sideways), and no control in a panel is smaller than its size hint
 *    or sticks out of its parent sideways (UiRender::clipping; a panel
 *    taller than its room scrolls down, which is allowed);
 *  - pop-out is greyed out with its reason in one column only.
 * The 3D view is a plain widget (stub/animationview.h). Set
 * PINGLYMOTION_UI_OUT to a folder to get a picture of every case.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#include <QApplication>
#include <QMainWindow>
#include <QToolButton>
#include <QFile>
#include <QtTest>

#include <QSlider>

#include "panelcontent.h"
#include "selectedjointpanel.h"
#include "panellayout.h"
#include "panelwindow.h"
#include "paneltitlebar.h"
#include "textsize.h"
#include "theme.h"
#include "uirender.h"

#include "ui_pinglymotionwindow.h"

using PanelLayout::Reflow;

namespace
{
  const int WindowHeight = 900;

  // the main window as the program builds it, without the 3D view and the menus' actions
  struct MainWindow
  {
    QMainWindow window;
    Ui::PinglyMotionWindow ui;
    MainPanels panels;
    PanelWindow::Reflower reflower;

    MainWindow()
    {
      ui.setupUi(&window);
      window.setDockOptions(QMainWindow::AnimatedDocks | QMainWindow::AllowTabbedDocks | QMainWindow::GroupedDragging);
      panels.build(&window, &ui);
      PanelWindow::applyDefaultLayout(&window, panels.jointsDock, panels.jointCardDock, panels.timelineDock);
      panels.fit(Reflow::Wide);
    }

    PanelWindow::Docks docks() const
    {
      PanelWindow::Docks d;
      d.joints = panels.jointsDock;
      d.jointCard = panels.jointCardDock;
      d.timeline = panels.timelineDock;
      return d;
    }

    QList<QDockWidget*> dockList() const { return {panels.jointsDock, panels.jointCardDock, panels.timelineDock}; }

    // what PinglyMotionWindow::updateReflow does for a window `width` wide
    Reflow arrange(int width)
    {
      const PanelLayout::ReflowNeeds needs = panels.needs(&window);
      const Reflow next = PanelLayout::chooseReflow(width, needs);
      panels.setTimelineWrapped(PanelLayout::wrapTimeline(next, width, needs));
      reflower.setMode(&window, docks(), next);
      panels.fit(next);
      window.resize(width, WindowHeight);
      window.show();
      settle();
      return next;
    }

    void settle()
    {
      for (int i = 0; i < 5; ++i)
      {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        QCoreApplication::processEvents();
      }
    }
  };

  // problems in one panel: wider than its room, or a control clipped
  QStringList panelProblems(QDockWidget* dock)
  {
    QStringList problems;
    QScrollArea* scroll = qobject_cast<QScrollArea*>(dock->widget());
    // the timeline: the scrolling tracks and the controls under them in a box (WP-29)
    if (!scroll && dock->widget())
    {
      scroll = dock->widget()->findChild<QScrollArea*>(QString(), Qt::FindDirectChildrenOnly);
      for (QWidget* part : dock->widget()->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly))
        if (part != scroll && part->isVisible())
          for (const QString& p : UiRender::clipping(part))
            problems << dock->objectName() + ": " + p;
    }
    if (!scroll)
      return {QStringLiteral("%1 has no scroll area").arg(dock->objectName())};
    QWidget* panel = scroll->widget();
    if (panel->width() > scroll->viewport()->width())
      problems << QStringLiteral("%1 is %2 wide in a room %3 wide").arg(dock->objectName())
                      .arg(panel->width()).arg(scroll->viewport()->width());
    for (const QString& p : UiRender::clipping(panel))
      problems << dock->objectName() + ": " + p;
    return problems;
  }
}

class TestMainPanels : public QObject
{
  Q_OBJECT

  private slots:
    void panelsRearrangeAndNothingIsClipped_data();
    void panelsRearrangeAndNothingIsClipped();
    void needsGrowWithTheTextSize();
    void timelineRowsBreakOnlyWhenTheyDoNotFit();
    void selectedJointPageFitsItsPanel();
    void expertModeMovesNothing();
    void beginnerViewFitsAtEverySize();
    void panelEdgesAreEasyToGrab();
    void jointsPanelCanBeMadeWider();
    void floatingPanelsFollowEveryEdge();
    void playRowIsAlwaysVisible_data();
    void playRowIsAlwaysVisible();
    void eachTimelineRowBreaksOnlyWhenItDoesNotFit_data();
    void eachTimelineRowBreaksOnlyWhenItDoesNotFit();
    void viewGetsTheBiggerPartAtTheStart_data();
    void viewGetsTheBiggerPartAtTheStart();
    void aWindowWiderThanItsScreenFitsItAfterwards();
};

void TestMainPanels::panelsRearrangeAndNothingIsClipped_data()
{
  QTest::addColumn<bool>("dark");
  QTest::addColumn<int>("percent");
  QTest::addColumn<int>("width");
  for (const UiRender::Variant& v : UiRender::variants())
    for (int width : {1920, 1366, 1100, 850, 700})
      QTest::newRow(qPrintable(QStringLiteral("%1, %2 wide").arg(v.name()).arg(width))) << v.dark << v.percent << width;
}

void TestMainPanels::panelsRearrangeAndNothingIsClipped()
{
  QFETCH(bool, dark);
  QFETCH(int, percent);
  QFETCH(int, width);
  const UiRender::Variant variant{dark, percent};
  UiRender::Scope scope(variant);
  MainWindow w;
  const PanelLayout::ReflowNeeds needs = w.panels.needs(&w.window);
  const Reflow expected = PanelLayout::chooseReflow(width, needs);
  const Reflow got = w.arrange(width);
  QCOMPARE(QString::fromLatin1(PanelLayout::reflowName(got)), QString::fromLatin1(PanelLayout::reflowName(expected)));
  QCOMPARE(w.reflower.mode(), expected);
  if (!UiRender::outDir().isEmpty())
    UiRender::save(w.window.grab().toImage(), QStringLiteral("mainpanels_%1").arg(width), variant);

  // the window can be this narrow: no panel forces it wider. Only below the
  // one column's least width (large text in a very small window) is it kept
  // that wide, never wider.
  const int expectedWidth = std::max(width, PanelLayout::narrowNeed(needs));
  QVERIFY2(w.window.width() <= expectedWidth && w.window.width() >= width,
           qPrintable(QStringLiteral("asked %1 wide, the window is %2 (%3 layout; wide needs %4, medium %5, one column %6)")
                          .arg(width).arg(w.window.width()).arg(PanelLayout::reflowName(got))
                          .arg(PanelLayout::wideNeed(needs)).arg(PanelLayout::mediumNeed(needs))
                          .arg(PanelLayout::narrowNeed(needs))));

  // the layout of each kind
  QMainWindow& win = w.window;
  if (got == Reflow::Wide)
  {
    QCOMPARE(win.dockWidgetArea(w.panels.jointsDock), Qt::LeftDockWidgetArea);
    QCOMPARE(win.dockWidgetArea(w.panels.jointCardDock), Qt::RightDockWidgetArea);
  }
  else if (got == Reflow::Medium)
  {
    QCOMPARE(win.dockWidgetArea(w.panels.jointsDock), Qt::RightDockWidgetArea);
    QCOMPARE(win.tabifiedDockWidgets(w.panels.jointCardDock), QList<QDockWidget*>({w.panels.jointsDock}));
  }
  else
  {
    for (QDockWidget* dock : w.dockList())
      QCOMPARE(win.dockWidgetArea(dock), Qt::BottomDockWidgetArea);
  }
  QCOMPARE(win.dockWidgetArea(w.panels.timelineDock), Qt::BottomDockWidgetArea);

  // pop-out greyed out with its reason in one column only
  for (QDockWidget* dock : w.dockList())
  {
    QToolButton* pop = dock->titleBarWidget()->findChildren<QToolButton*>().value(0);
    QCOMPARE(pop->isEnabled(), got != Reflow::Narrow);
    if (got == Reflow::Narrow)
      QCOMPARE(pop->toolTip(), PanelTitleBar::noRoomToFloatText());
  }

  // nothing wider than its room, no control clipped, in every panel that is shown
  QStringList problems;
  for (QDockWidget* dock : w.dockList())
    if (dock->isVisible() && !dock->visibleRegion().isEmpty())
      problems << panelProblems(dock);
  QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
}

void TestMainPanels::needsGrowWithTheTextSize()
{
  int wide[3] = {0, 0, 0};
  int medium[3] = {0, 0, 0};
  const int sizes[3] = {100, 150, 200};
  for (int i = 0; i < 3; ++i)
  {
    UiRender::Scope scope({true, sizes[i]});
    MainWindow w;
    const PanelLayout::ReflowNeeds needs = w.panels.needs(&w.window);
    wide[i] = PanelLayout::wideNeed(needs);
    medium[i] = PanelLayout::mediumNeed(needs);
    QVERIFY(needs.timelineWrapped < needs.timeline);
    QVERIFY(needs.joints > 0 && needs.jointCard > 0);
  }
  QVERIFY2(wide[0] < wide[1] && wide[1] < wide[2], qPrintable(QStringLiteral("%1 %2 %3").arg(wide[0]).arg(wide[1]).arg(wide[2])));
  QVERIFY2(medium[0] < medium[1] && medium[1] < medium[2], qPrintable(QStringLiteral("%1 %2 %3").arg(medium[0]).arg(medium[1]).arg(medium[2])));
}

void TestMainPanels::timelineRowsBreakOnlyWhenTheyDoNotFit()
{
  UiRender::Scope scope({true, 100});
  MainWindow w;
  const PanelLayout::ReflowNeeds needs = w.panels.needs(&w.window);
  // so wide that the rows fit on one line beside both side panels
  const int roomy = needs.joints + needs.jointCard + 2 * needs.separator + needs.timeline + 10;
  QCOMPARE(w.arrange(roomy), Reflow::Wide);
  QVERIFY(!w.panels.isTimelineWrapped());
  QVERIFY(!w.panels.transport->isWrapped());
  QVERIFY(!w.panels.timelineView->easingTiles()->isWrapped());
  // one column, narrower than the rows on one line
  const int narrow = std::max(needs.joints, std::max(needs.jointCard, needs.timelineWrapped)) + 10;
  QVERIFY(narrow < needs.timeline);
  MainWindow n;
  QCOMPARE(n.arrange(narrow), Reflow::Narrow);
  QVERIFY(n.panels.isTimelineWrapped());
  // each row breaks only when it does not fit in the panel's width (the owner's wish, 5 Dec 2026)
  const MainPanels::TimelineRowWidths rows = n.panels.timelineRowWidths();
  const int room = n.panels.timelineBox->width();
  QCOMPARE(n.panels.transport->isWrapped(), room < rows.transport);
  QCOMPARE(n.panels.timelineView->easingTiles()->isWrapped(), room < rows.tiles);
  QCOMPARE(WrapRow::isWrapped(n.panels.rangeRow), room < rows.range);
  QVERIFY(room < rows.transport);
  // wrapped, Start, Stop and Replay from start stand above Frame back, Frame forward and Loop
  TransportBar* bar = n.panels.transport;
  QCOMPARE(bar->startButton()->y(), bar->replayButton()->y());
  QVERIFY(bar->backButton()->y() > bar->startButton()->y());
  QCOMPARE(bar->backButton()->y(), bar->forwardButton()->y());
}

// The Selected joint panel's joint page (UX phase 2b) with the limit warning
// and More options open, in the program's own panel with the designer file's
// sliders and fields: nothing clipped, at every text size and theme.
void TestMainPanels::selectedJointPageFitsItsPanel()
{
  for (const UiRender::Variant& v : UiRender::variants())
  {
    UiRender::Scope scope(v);
    MainWindow w;
    SelectedJointPanel* panel = w.panels.selectedJoint;
    QVERIFY(panel);
    QCOMPARE(panel->slider(SelectedJointPanel::Mode::Turn, 0), w.ui.xRotationSlider);
    QCOMPARE(panel->valueField(SelectedJointPanel::Mode::Move, 2), static_cast<QLineEdit*>(w.ui.zPositionEdit));
    QVERIFY(!w.ui.rotationGroupBox->isVisibleTo(&w.window));
    SelectedJointPanel::Joint joint;
    joint.name = QStringLiteral("Right Arm: Shoulder");
    joint.slName = QStringLiteral("mShoulderRight");
    joint.keys = 2;
    joint.changed = true;
    panel->setMoreOpen(true);
    panel->showJoint(joint);
    for (QSlider* slider : {w.ui.xRotationSlider, w.ui.yRotationSlider, w.ui.zRotationSlider})
      slider->setRange(-9000, 9000);
    w.ui.xRotationSlider->setValue(8900);
    QVERIFY(panel->warning()->isVisibleTo(panel));
    w.panels.fit(Reflow::Wide);
    QCOMPARE(w.arrange(1920), Reflow::Wide);
    if (!UiRender::outDir().isEmpty())
      UiRender::save(w.window.grab().toImage(), QStringLiteral("mainpanels_selectedjoint"), v);
    const QStringList problems = panelProblems(w.panels.jointCardDock);
    QVERIFY2(problems.isEmpty(), qPrintable(v.name() + QStringLiteral(": ") + problems.join('\n')));
  }
}

// Beginner or Expert mode shows or hides Paste mirrored and moves no other control (charter P12,
// UX phase 6a): the window makes it visible or hidden exactly like this (PinglyMotionWindow)
void TestMainPanels::expertModeMovesNothing()
{
  for (const UiRender::Variant& v : UiRender::variants())
    for (int width : {1920, 1100, 700})
    {
      UiRender::Scope scope(v);
      MainWindow w;
      w.arrange(width);
      QWidget* timeline = w.panels.timelineDock->widget();
      auto geometries = [&]()
      {
        QHash<QString, QRect> found;
        int unnamed = 0;
        for (QWidget* child : timeline->findChildren<QWidget*>())
        {
          if (child == w.panels.pasteMirrored || !child->isVisibleTo(&w.window)) continue;
          if (child->objectName().startsWith(QLatin1String("qt_"))) continue;
          const QString key = child->objectName().isEmpty() ? QStringLiteral("#%1").arg(unnamed++) : child->objectName();
          found.insert(key + QLatin1Char(':') + QString::fromLatin1(child->metaObject()->className()),
                       QRect(child->mapTo(&w.window, QPoint(0, 0)), child->size()));
        }
        return found;
      };
      w.panels.pasteMirrored->setVisible(false);
      w.settle();
      const QHash<QString, QRect> beginner = geometries();
      QVERIFY(!beginner.isEmpty());
      QVERIFY(!w.panels.pasteMirrored->isVisibleTo(&w.window));
      w.panels.pasteMirrored->setVisible(true);
      w.settle();
      QVERIFY(w.panels.pasteMirrored->isVisibleTo(&w.window));
      const QHash<QString, QRect> expert = geometries();
      QCOMPARE(expert.keys().size(), beginner.keys().size());
      for (auto it = beginner.cbegin(); it != beginner.cend(); ++it)
        QVERIFY2(expert.value(it.key()) == it.value(),
                 qPrintable(QStringLiteral("%1 (%2 wide, %3) moved when Expert mode was switched").arg(it.key()).arg(width).arg(v.name())));
    }
}

// UX-E: Beginner mode closes the Joints list; Show all joints and Show curves and finger grid
// stand above the Selected joint panel and are not clipped, in both themes at 100 and 200 percent
void TestMainPanels::beginnerViewFitsAtEverySize()
{
  for (const UiRender::Variant& v : UiRender::variants())
    for (int width : {1920, 1100, 700})
    {
      UiRender::Scope scope(v);
      MainWindow w;
      PanelWindow::applyModeLayout(&w.window, w.panels.jointsDock, w.panels.jointCardDock, w.panels.timelineDock, false);
      w.arrange(width);
      const QString where = QStringLiteral("%1 wide, %2").arg(width).arg(v.name());
      QVERIFY2(w.panels.jointsDock->isHidden(), qPrintable(where));
      QVERIFY2(w.panels.beginnerRow->isVisibleTo(&w.window), qPrintable(where));
      for (QPushButton* button : {w.panels.showJointsButton, w.panels.showMoreButton})
      {
        QVERIFY2(button->isVisibleTo(&w.window) && !button->text().isEmpty(), qPrintable(where));
        QVERIFY2(button->width() >= button->minimumSizeHint().width(), qPrintable(where + QStringLiteral(": ") + button->text()));
      }
      if (!UiRender::outDir().isEmpty())
        UiRender::save(w.window.grab().toImage(), QStringLiteral("beginner_%1").arg(width), v);
      QStringList problems;
      for (QDockWidget* dock : {w.panels.jointCardDock, w.panels.timelineDock})
        if (dock->isVisible() && !dock->visibleRegion().isEmpty())
          problems << panelProblems(dock);
      QVERIFY2(problems.isEmpty(), qPrintable(where + QLatin1Char('\n') + problems.join('\n')));
    }
}

// UX fixes 1 (the project owner's test notes, 23 November 2026): the line between panels was
// hard to hit. The line between docked panels (and any splitter) is spacing s (8 pixels at
// 100 percent) wide and the edge of a floating panel spacing xs (4), both grow with the text size
void TestMainPanels::panelEdgesAreEasyToGrab()
{
  QCOMPARE(Theme::Size::panelGrab, 8);
  QCOMPARE(Theme::Size::floatingEdge, 4);
  const int expected[][3] = {{100, 8, 4}, {150, 12, 6}, {200, 16, 8}};
  for (const auto& row : expected)
  {
    UiRender::Scope scope({true, row[0]});
    MainWindow w;
    QStyle* style = w.window.style();
    QCOMPARE(style->pixelMetric(QStyle::PM_DockWidgetSeparatorExtent, nullptr, &w.window), row[1]);
    QCOMPARE(style->pixelMetric(QStyle::PM_SplitterWidth, nullptr, &w.window), row[1]);
    QCOMPARE(style->pixelMetric(QStyle::PM_DockWidgetFrameWidth, nullptr, w.panels.jointsDock), row[2]);
    // the panel layout counts the same width between the panels
    QCOMPARE(w.panels.needs(&w.window).separator, row[1]);
  }
}

// UX fixes 1: in Expert mode the Joints panel could not be made wider (the wide layout fixed
// its width). It starts as wide as its contents need and the line beside it makes it wider,
// in every layout; it never gets narrower than its contents
void TestMainPanels::jointsPanelCanBeMadeWider()
{
  UiRender::Scope scope({true, 100});
  // a window with room for 120 more pixels beside the 3D view and the timeline (at 1366 the
  // room left depends on the system font: Windows had only 7 pixels to spare)
  for (const int width : {1920})
  {
    MainWindow w;
    const Reflow got = w.arrange(width);
    QScrollArea* scroll = w.panels.jointsScroll;
    const int least = scroll->minimumWidth();
    QVERIFY(least > 0);
    QCOMPARE(scroll->maximumWidth(), QWIDGETSIZE_MAX);
    QCOMPARE(w.panels.jointCardScroll->maximumWidth(), QWIDGETSIZE_MAX);
    if (got != Reflow::Wide) continue;
    // starts at its least width
    QCOMPARE(scroll->width(), least);
    const int before = w.panels.jointsDock->width();
    w.window.resizeDocks({w.panels.jointsDock}, {before + 120}, Qt::Horizontal);
    w.settle();
    QCOMPARE(w.panels.jointsDock->width(), before + 120);
    // and a fit after that (text size or theme change) keeps the width the user gave it
    w.panels.fit(got);
    w.settle();
    QCOMPARE(w.panels.jointsDock->width(), before + 120);
    // never narrower than its contents
    w.window.resizeDocks({w.panels.jointsDock}, {10}, Qt::Horizontal);
    w.settle();
    QVERIFY(scroll->width() >= least);
  }
}


// WP-29: the Start button and the rest of the playback controls are always in view, in every
// window size from small to large, at 100, 150 and 200 percent text, with the timeline at the
// height the program gives it and at the low height of a layout saved by an older version, and
// after the window is made bigger and smaller again (the owner, 5 Dec: Play fell below the edge).
void TestMainPanels::playRowIsAlwaysVisible_data()
{
  QTest::addColumn<int>("percent");
  QTest::addColumn<QSize>("size");
  for (int percent : {100, 150, 200})
    for (QSize size : {QSize(800, 600), QSize(1024, 768), QSize(1366, 728), QSize(1920, 1040), QSize(2560, 1400), QSize(3840, 2100)})
      QTest::newRow(qPrintable(QStringLiteral("%1%, %2x%3").arg(percent).arg(size.width()).arg(size.height()))) << percent << size;
}

void TestMainPanels::playRowIsAlwaysVisible()
{
  QFETCH(int, percent);
  QFETCH(QSize, size);
  UiRender::Scope scope(UiRender::Variant{false, percent});
  MainWindow w;
  const auto arrangeAt = [&w](QSize s)
  {
    const PanelLayout::ReflowNeeds needs = w.panels.needs(&w.window);
    const Reflow next = PanelLayout::chooseReflow(s.width(), needs);
    w.panels.setTimelineWrapped(PanelLayout::wrapTimeline(next, s.width(), needs));
    w.reflower.setMode(&w.window, w.docks(), next);
    w.panels.fit(next);
    w.window.resize(s);
    w.window.show();
    w.settle();
  };
  const auto check = [&w](const QString& what)
  {
    QDockWidget* dock = w.panels.timelineDock;
    for (QWidget* control : {static_cast<QWidget*>(w.panels.transport->startButton()), static_cast<QWidget*>(w.panels.setKey),
                             static_cast<QWidget*>(w.panels.timelineControls)})
    {
      QVERIFY2(control->isVisible(), qPrintable(what + ": " + control->objectName() + " is not visible"));
      const QRect inDock(control->mapTo(dock, QPoint(0, 0)), control->size());
      QVERIFY2(dock->rect().contains(inDock),
               qPrintable(QStringLiteral("%1: %2 at %3,%4 %5x%6 is not inside the timeline panel %7x%8").arg(what, control->objectName())
                              .arg(inDock.x()).arg(inDock.y()).arg(inDock.width()).arg(inDock.height())
                              .arg(dock->width()).arg(dock->height())));
      const QRect inWindow(control->mapTo(&w.window, QPoint(0, 0)), control->size());
      QVERIFY2(w.window.rect().contains(inWindow), qPrintable(what + ": " + control->objectName() + " is outside the window"));
    }
    // the controls get the height they ask for: nothing squeezed
    QVERIFY2(w.panels.timelineControls->height() >= w.panels.timelineControls->minimumSizeHint().height(),
             qPrintable(what + ": the controls are squeezed"));
    QStringList problems = panelProblems(dock);
    // every panel and the window itself follow the window's size (WP-29)
    for (const QString& p : UiRender::followProblems(&w.window)) problems << QStringLiteral("window: ") + p;
    for (const QString& p : problems) qWarning("%s: %s", qPrintable(what), qPrintable(p));
    QVERIFY2(problems.isEmpty(), qPrintable(QStringLiteral("%1: %2 problems, listed above").arg(what).arg(problems.size())));
  };

  arrangeAt(size);
  PanelWindow::fitTimelineHeight(&w.window, w.panels.timelineDock);
  w.settle();
  check(QStringLiteral("at the fitted height"));
  // a layout saved by an older version: the timeline much lower than its controls need
  for (int saved : {40, 150, 250})
  {
    w.window.resizeDocks({w.panels.timelineDock}, {saved}, Qt::Vertical);
    w.settle();
    check(QStringLiteral("timeline saved %1 high").arg(saved));
  }
  // the window made smaller, then bigger again
  arrangeAt(QSize(std::max(640, size.width() / 2), std::max(480, size.height() / 2)));
  check(QStringLiteral("window made smaller"));
  // the controls that never scroll away do not make the window taller than a small screen:
  // 1366 x 768 with a 40 pixel taskbar and a 40 pixel title bar leaves 688
  QVERIFY2(w.window.minimumSizeHint().height() <= 688,
           qPrintable(QStringLiteral("the window cannot get lower than %1").arg(w.window.minimumSizeHint().height())));
  arrangeAt(size);
  check(QStringLiteral("window made bigger again"));
}

// WP-29: each panel popped out as a window of its own, at 100 and 200 percent text, dragged at
// each edge and corner from its smallest size to a large one: its content follows
void TestMainPanels::floatingPanelsFollowEveryEdge()
{
  for (int percent : {100, 200})
  {
    UiRender::Scope scope(UiRender::Variant{true, percent});
    MainWindow w;
    w.arrange(1600);
    for (QDockWidget* dock : w.dockList())
    {
      dock->setFloating(true);
      dock->resize(dock->sizeHint().expandedTo(QSize(400, 300)));
      dock->show();
      w.settle();
      QStringList problems = UiRender::edgeDragProblems(dock, QSize(2400, 1600), [&w]() { w.settle(); });
      for (const QString& p : problems) qWarning("%d%% %s: %s", percent, qPrintable(dock->objectName()), qPrintable(p));
      QVERIFY2(problems.isEmpty(), qPrintable(QStringLiteral("%1 at %2%: %3 problems, listed above").arg(dock->objectName()).arg(percent).arg(problems.size())));
      dock->setFloating(false);
    }
  }
}


// The owner's wish (5 Dec 2026, a screen recording of the web program): the player's buttons and
// the easing tiles follow the window. In the Beginner layout of a wide window the Joints panel is
// closed, so the timeline is much wider than the window's choice counts on: every row that fits in
// the panel's real width stands on one line, the others break, at every text size; and when the
// window gets narrow again the rows break again.
void TestMainPanels::eachTimelineRowBreaksOnlyWhenItDoesNotFit_data()
{
  QTest::addColumn<int>("percent");
  QTest::addColumn<int>("width");
  for (int percent : {100, 150, 200})
    for (int width : {1918, 1366, 1100, 800})
      QTest::newRow(qPrintable(QStringLiteral("%1%, %2 wide").arg(percent).arg(width))) << percent << width;
}

void TestMainPanels::eachTimelineRowBreaksOnlyWhenItDoesNotFit()
{
  QFETCH(int, percent);
  QFETCH(int, width);
  UiRender::Scope scope(UiRender::Variant{false, percent});
  MainWindow w;
  PanelWindow::applyModeLayout(&w.window, w.panels.jointsDock, w.panels.jointCardDock, w.panels.timelineDock, false);
  w.arrange(width);
  const auto check = [&w](const QString& what)
  {
    const MainPanels::TimelineRowWidths rows = w.panels.timelineRowWidths();
    const int room = w.panels.timelineBox->width();
    const bool may = w.panels.isTimelineWrapped();
    const QString where = QStringLiteral("%1: panel %2 wide, tiles need %3, play row %4, loop and frames %5")
                              .arg(what).arg(room).arg(rows.tiles).arg(rows.transport).arg(rows.range);
    QVERIFY2(w.panels.timelineView->easingTiles()->isWrapped() == (may && room < rows.tiles), qPrintable(where));
    QVERIFY2(w.panels.transport->isWrapped() == (may && room < rows.transport), qPrintable(where));
    QVERIFY2(WrapRow::isWrapped(w.panels.rangeRow) == (may && room < rows.range), qPrintable(where));
    // a row on one line really fits: nothing is clipped or wider than the panel
    QStringList problems = panelProblems(w.panels.timelineDock);
    for (const QString& p : problems) qWarning("%s: %s", qPrintable(what), qPrintable(p));
    QVERIFY2(problems.isEmpty(), qPrintable(where));
  };
  check(QStringLiteral("first size"));
  if (width == 1918 && percent == 100)
  {
    // the size of the owner's recording: the six tiles stand on one line
    QVERIFY(!w.panels.timelineView->easingTiles()->isWrapped());
    QVERIFY(!w.panels.transport->isWrapped());
  }
  if (!UiRender::outDir().isEmpty())
    UiRender::save(w.window.grab().toImage(), QStringLiteral("rows_%1").arg(width), UiRender::Variant{false, percent});
  // narrower, then wide again: the rows follow
  w.arrange(std::max(700, width / 2));
  check(QStringLiteral("made narrower"));
  w.arrange(width);
  check(QStringLiteral("wide again"));
}

// The owner's wish (5 Dec 2026): on opening, the 3D view and its tools were a thin strip under a
// tall timeline. At the start (the default layout, PanelWindow::fitTimelineHeight) the 3D view gets
// at least StartViewShare of the height it shares with the timeline, while Start and the controls
// stay in view, in windows from 1024 x 768 to 3840 x 2100 at every text size. In a low window the
// controls come first.
void TestMainPanels::viewGetsTheBiggerPartAtTheStart_data()
{
  QTest::addColumn<int>("percent");
  QTest::addColumn<QSize>("size");
  for (int percent : {100, 150, 200})
    for (QSize size : {QSize(1024, 768), QSize(1366, 728), QSize(1918, 890), QSize(1920, 1040), QSize(3840, 2100)})
      QTest::newRow(qPrintable(QStringLiteral("%1%, %2x%3").arg(percent).arg(size.width()).arg(size.height()))) << percent << size;
}

void TestMainPanels::viewGetsTheBiggerPartAtTheStart()
{
  QFETCH(int, percent);
  QFETCH(QSize, size);
  UiRender::Scope scope(UiRender::Variant{false, percent});
  MainWindow w;
  PanelWindow::applyModeLayout(&w.window, w.panels.jointsDock, w.panels.jointCardDock, w.panels.timelineDock, false);
  const PanelLayout::ReflowNeeds needs = w.panels.needs(&w.window);
  const Reflow next = PanelLayout::chooseReflow(size.width(), needs);
  w.panels.setTimelineWrapped(PanelLayout::wrapTimeline(next, size.width(), needs));
  w.reflower.setMode(&w.window, w.docks(), next);
  w.panels.fit(next);
  w.window.resize(size);
  w.window.show();
  w.settle();
  // what the program does in the first seconds: fit, settle, fit again
  for (int i = 0; i < 3; ++i)
  {
    PanelWindow::fitTimelineHeight(&w.window, w.panels.timelineDock);
    w.settle();
  }
  QDockWidget* dock = w.panels.timelineDock;
  const int view = w.window.centralWidget()->height();
  const int shared = view + dock->height();
  const int controls = w.panels.timelineControls->height();
  const QString where = QStringLiteral("3D view %1 high, timeline %2 (controls %3) of %4")
                            .arg(view).arg(dock->height()).arg(controls).arg(shared);
  if (!UiRender::outDir().isEmpty())
    UiRender::save(w.window.grab().toImage(), QStringLiteral("start_%1x%2").arg(size.width()).arg(size.height()),
                   UiRender::Variant{false, percent});
  // the timeline is never taller than its share, unless its controls and a few track lines need more
  const int least = w.panels.timelineControls->sizeHint().height() + 6 * w.panels.timelineScroll->fontMetrics().height() + 40;
  QVERIFY2(view >= shared * PanelWindow::StartViewShare - 2 || dock->height() <= least, qPrintable(where));
  // Start, Set key and the controls are in view and not squeezed
  for (QWidget* control : {static_cast<QWidget*>(w.panels.transport->startButton()), static_cast<QWidget*>(w.panels.setKey)})
  {
    const QRect inDock(control->mapTo(dock, QPoint(0, 0)), control->size());
    QVERIFY2(control->isVisible() && dock->rect().contains(inDock), qPrintable(where));
  }
  QVERIFY2(controls >= w.panels.timelineControls->minimumSizeHint().height(), qPrintable(where));
}

// 200 percent on a 1920 x 1080 screen leaves 960 pixels; the window was held at the least width of
// the wide layout (1077 at 100 percent text), so Setup and the Selected joint panel were off the
// screen. Laid out for the screen (PanelLayout::roomForPanels), it fits (audit 18 Dec 2026).
void TestMainPanels::aWindowWiderThanItsScreenFitsItAfterwards()
{
  UiRender::Scope scope(UiRender::Variant{true, 100});
  MainWindow w;
  const PanelLayout::ReflowNeeds needs = w.panels.needs(&w.window);
  const int held = PanelLayout::wideNeed(needs);
  w.arrange(held);
  const int screen = 960;
  QVERIFY2(w.window.minimumSizeHint().width() > screen,
           qPrintable(QStringLiteral("the wide layout needs only %1").arg(w.window.minimumSizeHint().width())));
  const int room = PanelLayout::roomForPanels(w.window.width(), w.window.minimumSizeHint().width(), screen);
  QCOMPARE(room, screen);
  w.arrange(room);
  // like the window: shrink once the new layout has settled (a singleShot in updateReflow)
  w.window.resize(room, w.window.height());
  w.settle();
  QVERIFY2(w.window.minimumSizeHint().width() <= screen,
           qPrintable(QStringLiteral("still needs %1").arg(w.window.minimumSizeHint().width())));
  QCOMPARE(w.window.width(), screen);
  for (QDockWidget* dock : w.dockList())
  {
    if (!dock->isVisible()) continue;
    const QRect box(dock->mapTo(&w.window, QPoint(0, 0)), dock->size());
    QVERIFY2(box.right() < screen, qPrintable(dock->objectName()));
    QVERIFY2(panelProblems(dock).isEmpty(), qPrintable(panelProblems(dock).join(QStringLiteral("; "))));
  }
  // the window does the same with the width the screen leaves
  QFile view(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/src/pinglymotionwindowview.cpp"));
  QVERIFY(view.open(QIODevice::ReadOnly));
  const QString source = QString::fromUtf8(view.readAll());
  QVERIFY(source.contains(QStringLiteral("PanelLayout::roomForPanels(width(),minimumSizeHint().width(),screenWidth)")));
  // never a maximised or full-screen window
  QVERIFY(source.contains(QStringLiteral("const bool own=!isMaximized() && !isFullScreen();")));
  QVERIFY(source.contains(QStringLiteral("PanelLayout::chooseReflow(room,needs)")));
}


QTEST_MAIN(TestMainPanels)
#include "tst_mainpanels.moc"
