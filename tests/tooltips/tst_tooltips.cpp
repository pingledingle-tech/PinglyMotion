/*
 * PinglyMotion - every control has a plain tip (WP-33)
 *
 * The real main window (the library pinglymotion_app, as tests/mainwindow) is walked: every button,
 * slider, field, choice list and tab of every panel on both sides, the Script Lab and the Library
 * included, also those hidden behind another tab or page, and every dialog of the program (the same
 * list as tests/keyboardfocus). OK, Cancel, Close, Done and Apply need no tip. Each one must have a tip (the short help
 * that shows when the mouse rests on it), and the tip must follow the voice guide in
 * docs/TEACHING_TEXTS.md (rule 9): not empty, at most two short lines, and no short form or
 * Second Life word without its explanation in the same tip.
 *
 * Set PINGLYMOTION_TIPS_OUT to a file name to get the list of every control and its tip.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QAbstractButton>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QAbstractItemView>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <functional>
#include <QFile>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollBar>
#include <QStandardPaths>
#include <QSurfaceFormat>
#include <QTabBar>
#include <QTemporaryDir>
#include <QTextStream>
#include <QtTest>

#include <memory>

#include "figures.h"
#include "aboutdialog.h"
#include "aiconnectdialog.h"
#include "animexportdialog.h"
#include "animfile.h"
#include "beatgriddialog.h"
#include "bodylistdialog.h"
#include "camerakeysdialog.h"
#include "easingtiles.h"
#include "easing.h"
#include "gltfimport.h"
#include "gltfimportdialog.h"
#include "keysmousedialog.h"
#include "labguideview.h"
#include "labhelpview.h"
#include "pinglymotionwindow.h"
#include "retargetdialog.h"
#include "setupdialog.h"
#include "updatenotificationdialog.h"
#include "usersettingsdialog.h"
#include "welcomedialog.h"
#include "whatsnewdialog.h"
#include "tipcheck.h"
#include "usersettings.h"

namespace
{
  bool isControl(const QWidget* w)
  {
    if (qobject_cast<const QScrollBar*>(w)) return false;
    return qobject_cast<const QAbstractButton*>(w) || qobject_cast<const QAbstractSlider*>(w) || qobject_cast<const QComboBox*>(w) ||
           qobject_cast<const QAbstractSpinBox*>(w) || qobject_cast<const QLineEdit*>(w);
  }

  // a part of a bigger control (the field inside a spin box or a choice list, the arrows of a tab bar,
  // the buttons Qt puts into a tool bar or a panel's title), not a control of its own
  bool isPartOfAnother(const QWidget* w)
  {
    // OK, Cancel, Close and the other standard buttons of a dialog say all there is to say
    if (const QAbstractButton* b = qobject_cast<const QAbstractButton*>(w))
      if (const QDialogButtonBox* box = qobject_cast<const QDialogButtonBox*>(w->parentWidget()))
        if (box->standardButton(const_cast<QAbstractButton*>(b)) != QDialogButtonBox::NoButton) return true;
    // the same words on a button of a dialog's own: they need no tip either
    if (const QAbstractButton* b = qobject_cast<const QAbstractButton*>(w))
    {
      static const QStringList plain = {QStringLiteral("OK"), QStringLiteral("Cancel"), QStringLiteral("Close"), QStringLiteral("Done"),
                                        QStringLiteral("Apply")};
      if (w->window() != w && qobject_cast<const QDialog*>(w->window()) && plain.contains(QString(b->text()).remove(QLatin1Char('&')).trimmed()))
        return true;
    }
    const QByteArray name = w->metaObject()->className();
    if (name == "QToolBarExtension" || name == "QDockWidgetTitleButton" || name == "QTabBarScrollButton" || name == "QLineEditIconButton" ||
        name == "QToolBarLayout" || name == "QMenu")
      return true;
    if (w->objectName().startsWith(QLatin1String("qt_"))) return true;
    for (const QWidget* p = w->parentWidget(); p; p = p->parentWidget())
      if (qobject_cast<const QAbstractSpinBox*>(p) || qobject_cast<const QComboBox*>(p) || qobject_cast<const QTabBar*>(p) ||
          qobject_cast<const QScrollBar*>(p) || qobject_cast<const QMenu*>(p) || qobject_cast<const QAbstractItemView*>(p))
        return true;
    return false;
  }

  // the words a control shows by itself: its text or, for an icon, its name for a screen reader
  QString ownWords(const QWidget* w)
  {
    QString text;
    if (const QAbstractButton* b = qobject_cast<const QAbstractButton*>(w)) text = b->text();
    text.remove(QLatin1Char('&'));
    if (text.trimmed().isEmpty()) text = w->accessibleName();
    return text;
  }

  // a tip that only says again what the control already shows explains nothing
  bool onlyRepeats(const QString& tip, const QString& words)
  {
    auto plain = [](QString s) {
      s.remove(QRegularExpression(QStringLiteral("\\([^)]*\\)")));   // a shortcut in brackets
      s.remove(QRegularExpression(QStringLiteral("[^\\w ]")));
      return s.simplified().toLower();
    };
    const QString a = plain(tip);
    // a long name can say it all ("Close this panel (bring it back from the View menu)"); a short one cannot
    return !a.isEmpty() && a == plain(words) && words.simplified().split(QLatin1Char(' ')).size() <= 3;
  }

  QStringList problemsOf(const QString& tip, const QString& words)
  {
    QStringList out = TipCheck::problems(tip);
    if (out.isEmpty() && onlyRepeats(tip, words)) out << QStringLiteral("the tip only repeats the name: %1").arg(tip.simplified());
    return out;
  }

  QString nameOf(const QWidget* w)
  {
    QString text;
    if (const QAbstractButton* b = qobject_cast<const QAbstractButton*>(w)) text = b->text();
    text.remove(QLatin1Char('&'));
    if (text.isEmpty()) text = w->accessibleName();
    QString where = w->objectName();
    if (where.isEmpty())
      for (const QWidget* p = w->parentWidget(); p; p = p->parentWidget())
        if (!p->objectName().isEmpty() && !p->objectName().startsWith(QLatin1String("qt_")))
        {
          where = QStringLiteral("in ") + p->objectName();
          break;
        }
    return QStringLiteral("%1 \"%2\" (%3)").arg(QLatin1String(w->metaObject()->className()), text, where);
  }
}

namespace
{
  // WP-33 is done area by area: the parts not done yet are listed here and left out until their
  // pull request. Take a line out when its part is done; none is left now.
  bool notDoneYet(const QWidget* w)
  {
    Q_UNUSED(w);
    return false;
  }
}

class TestTooltips : public QObject
{
  Q_OBJECT

  private slots:
    void initTestCase();
    void theCheckItselfWorks();
    void everyControlOfTheMainWindowHasAPlainTip();
    void everyControlOfEveryDialogHasAPlainTip();

  private:
    QTemporaryDir m_work;
};

void TestTooltips::initTestCase()
{
  QStandardPaths::setTestModeEnabled(true);
  QVERIFY(m_work.isValid());
  UserSettings::readSettings();
}

void TestTooltips::theCheckItselfWorks()
{
  QVERIFY(!TipCheck::problems(QString()).isEmpty());
  QVERIFY(!TipCheck::problems(QStringLiteral("   ")).isEmpty());
  QVERIFY(TipCheck::problems(QStringLiteral("Play the animation from the start (Space)")).isEmpty());
  // too long: more than two short lines
  QVERIFY(!TipCheck::problems(QString(QStringLiteral("word ")).repeated(40)).isEmpty());
  // the colour key of a status lamp is not counted
  QVERIFY(TipCheck::problems(QStringLiteral("Live link. Click to turn it on or off.\nGrey: off\nYellow: waiting for the other program to answer you now\n"
                                            "Green: live, the pose shows on your avatar as you change it here")).isEmpty());
  // a short form without its explanation, and with it
  QVERIFY(!TipCheck::problems(QStringLiteral("Save as BVH")).isEmpty());
  QVERIFY(TipCheck::problems(QStringLiteral("Save as BVH, a motion file most 3D programs read")).isEmpty());
  // a word never shown to the user
  QVERIFY(!TipCheck::problems(QStringLiteral("Set the quaternion")).isEmpty());
}

void TestTooltips::everyControlOfTheMainWindowHasAPlainTip()
{
  std::unique_ptr<PinglyMotionWindow> window = std::make_unique<PinglyMotionWindow>();
  window->resize(1280, 900);
  QCoreApplication::processEvents();

  QStringList problems;
  QStringList all;
  // walks the whole window as it stands now; "when" says which state, in each line
  const auto walk = [&](const QString& when)
  {
    for (QWidget* w : window->findChildren<QWidget*>())
    {
      if (!isControl(w) || isPartOfAnother(w) || notDoneYet(w)) continue;
      const QString tip = w->toolTip();
      all << QStringLiteral("%1 %2\t%3").arg(when, nameOf(w), QString(tip).replace(QLatin1Char('\n'), QLatin1String(" / ")));
      for (const QString& p : problemsOf(tip, ownWords(w))) problems << QStringLiteral("%1 %2: %3").arg(when, nameOf(w), p);
    }
    for (QTabBar* bar : window->findChildren<QTabBar*>())
    {
      if (isPartOfAnother(bar) || notDoneYet(bar)) continue;
      // the tab bars Qt makes for panels stacked on each other show the panels' own names
      if (qobject_cast<QMainWindow*>(bar->parentWidget())) continue;
      for (int i = 0; i < bar->count(); ++i)
      {
        const QString text = bar->tabText(i).remove(QLatin1Char('&'));
        const QString name = QStringLiteral("tab \"%1\" (%2)").arg(text, bar->parentWidget() ? bar->parentWidget()->objectName() : QString());
        all << QStringLiteral("%1 %2\t%3").arg(when, name, bar->tabToolTip(i));
        for (const QString& p : problemsOf(bar->tabToolTip(i), text)) problems << QStringLiteral("%1 %2: %3").arg(when, name, p);
      }
    }
  };
  // at the start (no joint picked: greyed controls say why), then with a joint picked (the
  // controls work and say what they do)
  walk(QStringLiteral("[start]"));
  QPushButton* pick = window->findChild<QPushButton*>(QStringLiteral("pickDemoButton"));
  QVERIFY(pick);
  pick->click();
  QCoreApplication::processEvents();
  walk(QStringLiteral("[joint picked]"));
  problems.removeDuplicates();
  const QString out = qEnvironmentVariable("PINGLYMOTION_TIPS_OUT");
  if (!out.isEmpty())
  {
    QFile file(out);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) QTextStream(&file) << all.join(QLatin1Char('\n')) << '\n';
  }
  problems.sort();
  for (const QString& p : problems) fprintf(stderr, "PROBLEM %s\n", qPrintable(p));
  QVERIFY2(problems.isEmpty(), qPrintable(QStringLiteral("%1 controls without a plain tip, listed above").arg(problems.size())));
}

namespace
{
  AnimFile::Animation readBvh(const QString& path)
  {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return AnimFile::Animation();
    const AnimFile::Result result = AnimFile::parseBvh(file.readAll());
    return result.ok() ? *result.animation : AnimFile::Animation();
  }

  // every dialog of the program, as tests/keyboardfocus opens them (keep the two lists the same)
  QList<QPair<QString, std::function<QDialog*()>>> dialogs()
  {
    static const AnimFile::Animation source = readBvh(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/tests/motions/mixamo_style_wave.bvh"));
    static const AnimFile::Animation target = readBvh(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/bin/data/SLFemale.bvh"));
    return {
      {"setup", []() -> QDialog* { return new SetupDialog; }},
      {"camerakeys", []() -> QDialog* { return new CameraKeysDialog; }},
      {"keysmouse", []() -> QDialog* { return new KeysMouseDialog; }},
      {"retarget", []() -> QDialog* { return new RetargetDialog(source, target, "wave.bvh", nullptr); }},
      {"gltfimport", []() -> QDialog*
       {
         GltfImport::Document document;
         GltfImport::Clip clip;
         clip.name = "Wave";
         clip.end = 2.0;
         document.animations = {clip, clip};
         return new GltfImportDialog(document);
       }},
      {"animexport", []() -> QDialog* { return new AnimExportDialog(2.0); }},
      {"usersettings", []() -> QDialog* { return new UserSettingsDialog; }},
      {"about", []() -> QDialog* { return new AboutDialog; }},
      {"whatsnew", []() -> QDialog* { return new WhatsNewDialog(QStringLiteral("What is new in this version.\n")); }},
      {"updatenotification", []() -> QDialog* { return new UpdateNotificationDialog; }},
      {"curveeditor", []() -> QDialog* { return new CurveEditorDialog(Easing::Bezier()); }},
      {"welcome", []() -> QDialog* { return new WelcomeDialog; }},
      {"addfigure", []() -> QDialog* { return new AddFigureDialog; }},
      {"labhelp", []() -> QDialog* { return new LabHelpView(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/examples/objects")); }},
      {"labguide", []() -> QDialog* { return new LabGuideView(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/examples/objects")); }},
      {"aiconnect", []() -> QDialog* { return new AiConnectDialog(false); }},
      {"aiconnect_claude", []() -> QDialog* { AiConnectDialog* d = new AiConnectDialog(false); d->showPage(AiConnectDialog::Claude); return d; }},
      {"aiconnect_chatgpt", []() -> QDialog* { AiConnectDialog* d = new AiConnectDialog(false); d->showPage(AiConnectDialog::ChatGpt); return d; }},
      {"aiconnect_other", []() -> QDialog* { AiConnectDialog* d = new AiConnectDialog(false); d->showPage(AiConnectDialog::Other); return d; }},
      {"beatgrid", []() -> QDialog* { return new BeatGridDialog(BeatGrid::Grid(), 30, 120); }},
      {"beatgrid_on", []() -> QDialog* { BeatGrid::Grid g; g.bpm = 128.0; return new BeatGridDialog(g, 30, 120); }},
      // View > Body > Bodies and hover..., with one body and a hover row (the shape is not read here)
      {"bodylist", []() -> QDialog*
       {
         BodyList::List list;
         BodyList::Body body;
         body.name = QStringLiteral("Body A");
         body.fileName = QStringLiteral("shape.xml");
         body.xml = "<linden_genepool/>";
         body.hover = {{QStringLiteral("Stand"), -1.9, false}};
         list.bodies << body;
         list.active = body.name;
         return new BodyListDialog(list);
       }},
    };
  }
}

void TestTooltips::everyControlOfEveryDialogHasAPlainTip()
{
  QStringList problems;
  for (const auto& maker : dialogs())
  {
    std::unique_ptr<QDialog> dialog(maker.second());
    QCoreApplication::processEvents();
    for (QWidget* w : dialog->findChildren<QWidget*>())
    {
      if (!isControl(w) || isPartOfAnother(w)) continue;
      for (const QString& p : problemsOf(w->toolTip(), ownWords(w))) problems << QStringLiteral("%1: %2: %3").arg(maker.first, nameOf(w), p);
    }
    for (QTabBar* bar : dialog->findChildren<QTabBar*>())
    {
      if (isPartOfAnother(bar)) continue;
      for (int i = 0; i < bar->count(); ++i)
      {
        const QString text = bar->tabText(i).remove(QLatin1Char('&'));
        for (const QString& p : problemsOf(bar->tabToolTip(i), text))
          problems << QStringLiteral("%1: tab \"%2\": %3").arg(maker.first, text, p);
      }
    }
  }
  problems.removeDuplicates();
  problems.sort();
  for (const QString& p : problems) fprintf(stderr, "PROBLEM %s\n", qPrintable(p));
  QVERIFY2(problems.isEmpty(), qPrintable(QStringLiteral("%1 controls without a plain tip, listed above").arg(problems.size())));
}

int main(int argc, char** argv)
{
  // as main.cpp and tests/mainwindow: the 3D view asks for an OpenGL 3.3 core context
  QSurfaceFormat format;
  format.setVersion(3, 3);
  format.setProfile(QSurfaceFormat::CoreProfile);
  format.setDepthBufferSize(24);
  format.setStencilBufferSize(8);
  QSurfaceFormat::setDefaultFormat(format);
  // the window opens a file named on the command line: the application only gets the program name
  static int appArgc = 1;
  QApplication app(appArgc, argv);
  TestTooltips test;
  return QTest::qExec(&test, argc, argv);
}

#include "tst_tooltips.moc"
