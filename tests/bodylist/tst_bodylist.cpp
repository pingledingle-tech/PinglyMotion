/*
 * PinglyMotion - tests of the named body list (src/bodylist.*, src/bodylistdialog.*)
 *
 * The list of the user's own bodies, each with its own shape and hover table:
 * names, adding a shape, reading a body's shape back, the AO notecard, keeping
 * the list in bodies.json and reading it back (also a damaged or too big
 * file), and the Bodies and hover window (rename, add and remove poses, copy
 * as notecard, remove a body, Cancel). The shapes are the synthetic files of
 * tests/data/shapes (nothing from a real avatar); the body names are neutral.
 *
 * Run from the bin/ folder, so the program finds ./data like it does normally.
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QtTest>
#include <QApplication>
#include <QClipboard>
#include <QDoubleSpinBox>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QTableWidget>
#include <QTemporaryDir>

#include "bodylist.h"
#include "bodylistdialog.h"
#include "bodyshape.h"
#include "theme.h"

namespace
{
  QByteArray readShape(const char* name)
  {
    QFile file(QStringLiteral(PINGLYMOTION_SHAPES "/") + QLatin1String(name));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
  }

  BodyShape::Shape shapeFromFile(const char* name)
  {
    BodyShape::Shape shape;
    const QString error = BodyShape::read(readShape(name), BodyShape::Source::File, QStringLiteral("/somewhere/") + QLatin1String(name), shape);
    if (!error.isEmpty()) qWarning("%s", qPrintable(error));
    return shape;
  }

  // two bodies: "Body A" from the standing shape with a hover table, "Body B" from the kneeling one
  BodyList::List twoBodies()
  {
    BodyList::List list;
    BodyList::add(list, QStringLiteral("Body A"), shapeFromFile("synthetic_stand.xml"));
    BodyList::add(list, QStringLiteral("Body B"), shapeFromFile("synthetic_kne.xml"));
    list.bodies[0].hover = {{QStringLiteral("Stand"), -1.9, false}, {QStringLiteral("Kneel"), -9.5, true}};
    list.active = QStringLiteral("Body B");
    return list;
  }
}

class TestBodyList : public QObject
{
  Q_OBJECT

  private slots:
    void initTestCase();
    void readShapeKeepsTheXml();
    void namesAreCleanAndUnique();
    void suggestedNameComesFromTheShape();
    void addKeepsTheShapeAndRefusesWhenFull();
    void bodyShapeReadsBack();
    void notecardHasOneLinePerPose();
    void keptListComesBack();
    void emptyListDeletesTheFile();
    void damagedListIsNotUsed();
    void dialogShowsTheBodies();
    void dialogRenamesAndEditsTheHoverTable();
    void dialogRefusesATakenName();
    void dialogCopiesTheNotecard();
    void dialogRemovesABody();
    void dialogTipsAndKeyboard();
    void dialogEditorsTakeOnlyWhatIsKept();
    void dialogRemoveBodyIsQuietAndEmptyTableSaysWhatToDo();

  private:
    // the settings folder of this test (bodies.json is kept next to the settings file)
    QTemporaryDir m_settings;
};

void TestBodyList::initTestCase()
{
  QVERIFY(m_settings.isValid());
  QStandardPaths::setTestModeEnabled(true);
  QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
  QVERIFY(BodyList::path().startsWith(m_settings.path()));
  QVERIFY(BodyList::path().endsWith(QStringLiteral("/bodies.json")));
}

void TestBodyList::readShapeKeepsTheXml()
{
  const QByteArray xml = readShape("synthetic_stand.xml");
  QVERIFY(!xml.isEmpty());
  QCOMPARE(shapeFromFile("synthetic_stand.xml").xml, xml);
}

void TestBodyList::namesAreCleanAndUnique()
{
  QCOMPARE(BodyList::cleanName(QStringLiteral("  Body\tA \n")), QStringLiteral("Body A"));
  QCOMPARE(BodyList::cleanName(QString(60, QLatin1Char('x'))).size(), BodyList::MAX_NAME);
  QCOMPARE(BodyList::cleanPose(QStringLiteral("Sit|ground")), QStringLiteral("Sit ground"));
  QCOMPARE(BodyList::cleanHover(-9.54), -9.5);
  QCOMPARE(BodyList::cleanHover(1000.0), BodyList::MAX_HOVER_CM);
  QCOMPARE(BodyList::cleanHover(std::nan("")), 0.0);
  const BodyList::List list = twoBodies();
  QCOMPARE(list.indexOf(QStringLiteral("body b")), 1);
  QCOMPARE(list.activeIndex(), 1);
  QCOMPARE(BodyList::nameProblem(list, QStringLiteral("   "), -1), QStringLiteral("Give the body a name."));
  QCOMPARE(BodyList::nameProblem(list, QStringLiteral("BODY A"), 1), QStringLiteral("Another body has this name already."));
  QCOMPARE(BodyList::nameProblem(list, QStringLiteral("Body A"), 0), QString());
  QCOMPARE(BodyList::nameProblem(list, QStringLiteral("Body C"), -1), QString());
}

void TestBodyList::suggestedNameComesFromTheShape()
{
  BodyList::List list;
  const BodyShape::Shape stand = shapeFromFile("synthetic_stand.xml");
  QCOMPARE(BodyList::suggestedName(list, stand), QStringLiteral("synthetic_stand"));
  BodyList::add(list, QStringLiteral("synthetic_stand"), stand);
  QCOMPARE(BodyList::suggestedName(list, stand), QStringLiteral("synthetic_stand (2)"));
  BodyShape::Shape aurora = stand;
  aurora.source = BodyShape::Source::Aurora;
  aurora.fileName.clear();
  QCOMPARE(BodyList::suggestedName(list, aurora), QStringLiteral("Aurora body"));
}

void TestBodyList::addKeepsTheShapeAndRefusesWhenFull()
{
  BodyList::List list;
  const BodyShape::Shape stand = shapeFromFile("synthetic_stand.xml");
  QString error;
  QCOMPARE(BodyList::add(list, QStringLiteral(" Body A "), stand, &error), 0);
  QCOMPARE(error, QString());
  QCOMPARE(list.bodies[0].name, QStringLiteral("Body A"));
  QCOMPARE(list.bodies[0].fileName, QStringLiteral("synthetic_stand.xml"));
  QCOMPARE(list.bodies[0].xml, stand.xml);
  QVERIFY(list.bodies[0].hover.isEmpty());
  QCOMPARE(BodyList::indexOfShape(list, stand.xml), 0);
  QCOMPARE(BodyList::indexOfShape(list, readShape("synthetic_kne.xml")), -1);
  QCOMPARE(BodyList::add(list, QStringLiteral("body a"), stand, &error), -1);
  QCOMPARE(error, QStringLiteral("Another body has this name already."));
  QCOMPARE(BodyList::add(list, QStringLiteral("Body Z"), BodyShape::Shape(), &error), -1);
  QCOMPARE(error, QStringLiteral("Open a shape file or take one from Aurora first."));
  for (int i = 1; i < BodyList::MAX_BODIES; ++i) QCOMPARE(BodyList::add(list, QStringLiteral("Body %1").arg(i), stand), i);
  QVERIFY(list.isFull());
  QCOMPARE(BodyList::add(list, QStringLiteral("One more"), stand, &error), -1);
  QCOMPARE(error, QStringLiteral("The list is full: remove a body first."));
}

void TestBodyList::bodyShapeReadsBack()
{
  const BodyList::List list = twoBodies();
  BodyShape::Shape shape;
  QCOMPARE(BodyList::shapeOf(list.bodies[1], shape), QString());
  QCOMPARE(shape.fileName, QStringLiteral("synthetic_kne.xml"));
  QCOMPARE(shape.xml, readShape("synthetic_kne.xml"));
  QCOMPARE(shape.heightCm, shapeFromFile("synthetic_kne.xml").heightCm);
  BodyList::Body broken = list.bodies[0];
  broken.xml = "not a shape";
  QVERIFY(!BodyList::shapeOf(broken, shape).isEmpty());
}

void TestBodyList::notecardHasOneLinePerPose()
{
  const QStringList lines = BodyList::notecard(twoBodies().bodies[0]).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
  QCOMPARE(lines.size(), 5);
  QVERIFY(lines[0].startsWith(QLatin1Char('#')));
  QCOMPARE(lines[3], QStringLiteral("Stand|-1.9|stand"));
  QCOMPARE(lines[4], QStringLiteral("Kneel|-9.5|ground"));
}

void TestBodyList::keptListComesBack()
{
  const BodyList::List list = twoBodies();
  QCOMPARE(BodyList::save(list), QString());
  QVERIFY(QFile::exists(BodyList::path()));
  BodyList::List back;
  QString error;
  QVERIFY(BodyList::load(back, &error));
  QCOMPARE(error, QString());
  QCOMPARE(back.bodies.size(), 2);
  QCOMPARE(back.active, QStringLiteral("Body B"));
  QCOMPARE(back.bodies[0].name, QStringLiteral("Body A"));
  QCOMPARE(back.bodies[0].xml, list.bodies[0].xml);
  QCOMPARE(back.bodies[0].fileName, QStringLiteral("synthetic_stand.xml"));
  QCOMPARE(back.bodies[0].hover.size(), 2);
  QCOMPARE(back.bodies[0].hover[1].pose, QStringLiteral("Kneel"));
  QCOMPARE(back.bodies[0].hover[1].cm, -9.5);
  QVERIFY(back.bodies[0].hover[1].ground);
  QVERIFY(back.bodies[1].hover.isEmpty());
  QCOMPARE(BodyList::toJson(back), BodyList::toJson(list));
  // an active name that is no body is no active body
  QJsonObject kept = QJsonDocument::fromJson(BodyList::toJson(list)).object();
  kept["active"] = QStringLiteral("Body Q");
  QVERIFY(BodyList::loadFrom(QJsonDocument(kept).toJson(), back));
  QCOMPARE(back.active, QString());
}

void TestBodyList::emptyListDeletesTheFile()
{
  QCOMPARE(BodyList::save(twoBodies()), QString());
  QVERIFY(QFile::exists(BodyList::path()));
  QCOMPARE(BodyList::save(BodyList::List()), QString());
  QVERIFY(!QFile::exists(BodyList::path()));
  BodyList::List back;
  QString error;
  QVERIFY(!BodyList::load(back, &error));
  QCOMPARE(error, QString());
}

void TestBodyList::damagedListIsNotUsed()
{
  const QByteArray good = BodyList::toJson(twoBodies());
  auto refused = [](const QByteArray& bytes, const QString& why) {
    BodyList::List out;
    out.active = QStringLiteral("untouched");
    QString error;
    if (BodyList::loadFrom(bytes, out, &error)) return false;
    return out.active == QLatin1String("untouched") && error == QStringLiteral("The body list kept from last time could not be used: ") + why;
  };
  QVERIFY(refused("{", QStringLiteral("the file is damaged.")));
  QVERIFY(refused("[]", QStringLiteral("the file is damaged.")));
  QJsonObject kept = QJsonDocument::fromJson(good).object();
  QJsonObject changed = kept;
  changed["version"] = 2;
  QVERIFY(refused(QJsonDocument(changed).toJson(), QStringLiteral("it was kept by another version of PinglyMotion.")));
  // two bodies with one name
  changed = kept;
  QJsonArray bodies = changed["bodies"].toArray();
  QJsonObject second = bodies[1].toObject();
  second["name"] = QStringLiteral("body a");
  bodies[1] = second;
  changed["bodies"] = bodies;
  QVERIFY(refused(QJsonDocument(changed).toJson(), QStringLiteral("the file is damaged.")));
  // a hover value that is no number
  changed = kept;
  bodies = changed["bodies"].toArray();
  QJsonObject first = bodies[0].toObject();
  first["hover"] = QJsonArray{QJsonObject{{"pose", "Stand"}, {"cm", "low"}}};
  bodies[0] = first;
  changed["bodies"] = bodies;
  QVERIFY(refused(QJsonDocument(changed).toJson(), QStringLiteral("the file is damaged.")));
  // no shape
  changed = kept;
  bodies = changed["bodies"].toArray();
  first = bodies[0].toObject();
  first["xml"] = QString();
  bodies[0] = first;
  changed["bodies"] = bodies;
  QVERIFY(refused(QJsonDocument(changed).toJson(), QStringLiteral("the file is damaged.")));
  // too many bodies
  changed = kept;
  bodies = QJsonArray();
  for (int i = 0; i <= BodyList::MAX_BODIES; ++i)
  {
    QJsonObject b = kept["bodies"].toArray()[0].toObject();
    b["name"] = QStringLiteral("Body %1").arg(i);
    bodies.append(b);
  }
  changed["bodies"] = bodies;
  QVERIFY(refused(QJsonDocument(changed).toJson(), QStringLiteral("the file is damaged.")));
  // a damaged file on disk is left alone
  QFile file(BodyList::path());
  QVERIFY(file.open(QIODevice::WriteOnly));
  file.write("{ damaged");
  file.close();
  BodyList::List out;
  QString error;
  QVERIFY(!BodyList::load(out, &error));
  QVERIFY(!error.isEmpty());
  QVERIFY(QFile::exists(BodyList::path()));
  QFile::remove(BodyList::path());
}

void TestBodyList::dialogShowsTheBodies()
{
  BodyListDialog dialog(twoBodies());
  QCOMPARE(dialog.windowTitle(), QStringLiteral("Bodies and hover"));
  QCOMPARE(dialog.bodyList()->count(), 2);
  QCOMPARE(dialog.bodyList()->item(0)->text(), QStringLiteral("Body A"));
  QCOMPARE(dialog.bodyList()->item(1)->text(), QStringLiteral("Body B (on the figure)"));
  // the body on the figure is shown first
  QCOMPARE(dialog.current(), 1);
  QCOMPARE(dialog.nameField()->text(), QStringLiteral("Body B"));
  QCOMPARE(dialog.shapeLabel()->text(), QStringLiteral("Shape from synthetic_kne.xml"));
  QCOMPARE(dialog.hoverTable()->rowCount(), 0);
  QVERIFY(!dialog.copyButton()->isEnabled());
  QCOMPARE(dialog.copyButton()->toolTip(), QStringLiteral("Add a pose to the table first."));
  QVERIFY(!dialog.removePoseButton()->isEnabled());
  QCOMPARE(dialog.removePoseButton()->toolTip(), QStringLiteral("Pick a pose in the table first."));
  dialog.select(0);
  QCOMPARE(dialog.nameField()->text(), QStringLiteral("Body A"));
  QCOMPARE(dialog.hoverTable()->rowCount(), 2);
  QCOMPARE(dialog.hoverTable()->item(0, 0)->text(), QStringLiteral("Stand"));
  QCOMPARE(dialog.hoverTable()->item(1, 1)->data(Qt::EditRole).toDouble(), -9.5);
  QCOMPARE(dialog.hoverTable()->item(1, 2)->checkState(), Qt::Checked);
  QVERIFY(dialog.copyButton()->isEnabled());
  QVERIFY(dialog.keepButton()->isEnabled());
  // a chosen body to start with
  BodyListDialog second(twoBodies(), 0);
  QCOMPARE(second.current(), 0);
}

void TestBodyList::dialogRenamesAndEditsTheHoverTable()
{
  BodyListDialog dialog(twoBodies(), 0);
  // rename Body A
  dialog.nameField()->selectAll();
  QTest::keyClicks(dialog.nameField(), QStringLiteral("Body Main"));
  QCOMPARE(dialog.bodyList()->item(0)->text(), QStringLiteral("Body Main"));
  // a new pose, its hover and ground tick
  dialog.addPoseButton()->click();
  QCOMPARE(dialog.hoverTable()->rowCount(), 3);
  QCOMPARE(dialog.hoverTable()->item(2, 0)->text(), QStringLiteral("New pose"));
  dialog.hoverTable()->item(2, 0)->setText(QStringLiteral("Crawl"));
  dialog.hoverTable()->item(2, 1)->setData(Qt::EditRole, -11.0);
  dialog.hoverTable()->item(2, 2)->setCheckState(Qt::Checked);
  // remove the first pose
  dialog.hoverTable()->selectRow(0);
  QVERIFY(dialog.removePoseButton()->isEnabled());
  dialog.removePoseButton()->click();
  QCOMPARE(dialog.hoverTable()->rowCount(), 2);
  // to Body B and back: the edits stay
  dialog.select(1);
  QCOMPARE(dialog.hoverTable()->rowCount(), 0);
  dialog.select(0);
  QCOMPARE(dialog.hoverTable()->rowCount(), 2);
  const BodyList::List list = dialog.list();
  QCOMPARE(list.bodies[0].name, QStringLiteral("Body Main"));
  QCOMPARE(list.bodies[0].hover.size(), 2);
  QCOMPARE(list.bodies[0].hover[0].pose, QStringLiteral("Kneel"));
  QCOMPARE(list.bodies[0].hover[1].pose, QStringLiteral("Crawl"));
  QCOMPARE(list.bodies[0].hover[1].cm, -11.0);
  QVERIFY(list.bodies[0].hover[1].ground);
  QCOMPARE(list.active, QStringLiteral("Body B"));
  // the body on the figure keeps its tick when renamed
  dialog.select(1);
  dialog.nameField()->selectAll();
  QTest::keyClicks(dialog.nameField(), QStringLiteral("Body Second"));
  QCOMPARE(dialog.bodyList()->item(1)->text(), QStringLiteral("Body Second (on the figure)"));
  QCOMPARE(dialog.list().active, QStringLiteral("Body Second"));
  // Keep these bodies accepts
  dialog.keepButton()->click();
  QCOMPARE(dialog.result(), int(QDialog::Accepted));
}

void TestBodyList::dialogRefusesATakenName()
{
  BodyListDialog dialog(twoBodies(), 1);
  QVERIFY(dialog.nameError()->isHidden());
  dialog.nameField()->selectAll();
  QTest::keyClicks(dialog.nameField(), QStringLiteral("body a"));
  QVERIFY(!dialog.nameError()->isHidden());
  QCOMPARE(dialog.nameError()->text(), QStringLiteral("Another body has this name already."));
  QVERIFY(!dialog.keepButton()->isEnabled());
  QCOMPARE(dialog.keepButton()->toolTip(), QStringLiteral("Fix the name first: Another body has this name already."));
  dialog.keepButton()->click();
  QCOMPARE(dialog.result(), 0);
  dialog.nameField()->clear();
  QTest::keyClicks(dialog.nameField(), QStringLiteral(" "));
  QCOMPARE(dialog.nameError()->text(), QStringLiteral("Give the body a name."));
  QTest::keyClicks(dialog.nameField(), QStringLiteral("Body C"));
  QVERIFY(dialog.nameError()->isHidden());
  QVERIFY(dialog.keepButton()->isEnabled());
  // Cancel leaves the list as it was: the window reads nothing from a rejected dialog
  dialog.cancelButton()->click();
  QCOMPARE(dialog.result(), int(QDialog::Rejected));
}

void TestBodyList::dialogCopiesTheNotecard()
{
  BodyListDialog dialog(twoBodies(), 0);
  QApplication::clipboard()->clear();
  dialog.copyButton()->click();
  QCOMPARE(QApplication::clipboard()->text(), BodyList::notecard(twoBodies().bodies[0]));
  QCOMPARE(dialog.statusLabel()->text(), QStringLiteral("Copied 2 poses as notecard text."));
  QCOMPARE(BodyListSpec::copiedLine(1), QStringLiteral("Copied 1 pose as notecard text."));
}

void TestBodyList::dialogRemovesABody()
{
  BodyListDialog dialog(twoBodies(), 1);
  dialog.removeBodyButton()->click();
  QCOMPARE(dialog.bodyList()->count(), 1);
  QCOMPARE(dialog.current(), 0);
  QCOMPARE(dialog.nameField()->text(), QStringLiteral("Body A"));
  BodyList::List list = dialog.list();
  QCOMPARE(list.bodies.size(), 1);
  QCOMPARE(list.active, QString());
  dialog.removeBodyButton()->click();
  QCOMPARE(dialog.bodyList()->count(), 0);
  QCOMPARE(dialog.current(), -1);
  QVERIFY(!dialog.nameField()->isEnabled());
  QVERIFY(!dialog.addPoseButton()->isEnabled());
  QCOMPARE(dialog.addPoseButton()->toolTip(), QStringLiteral("There is no body left in the list."));
  QCOMPARE(dialog.shapeLabel()->text(), QStringLiteral("No bodies left. Keep these bodies empties the list."));
  QVERIFY(dialog.keepButton()->isEnabled());
  QVERIFY(dialog.list().bodies.isEmpty());
}

void TestBodyList::dialogTipsAndKeyboard()
{
  BodyListDialog dialog(twoBodies(), 0);
  for (QWidget* w : QList<QWidget*>{dialog.bodyList(), dialog.nameField(), dialog.hoverTable(), dialog.addPoseButton(),
                                    dialog.removePoseButton(), dialog.copyButton(), dialog.removeBodyButton(), dialog.keepButton()})
    QVERIFY2(!w->toolTip().isEmpty(), qPrintable(w->objectName()));
  // the tab order follows the screen: list, name, table, the row buttons, Remove body, Cancel, Keep
  QWidget* w = dialog.bodyList();
  QList<QWidget*> order;
  for (int i = 0; i < 80 && order.size() < 8; ++i)
  {
    w = w->nextInFocusChain();
    if (w->focusPolicy() & Qt::TabFocus) order << w;
  }
  QCOMPARE(order, (QList<QWidget*>{dialog.nameField(), dialog.hoverTable(), dialog.addPoseButton(), dialog.removePoseButton(), dialog.copyButton(),
                                   dialog.removeBodyButton(), dialog.cancelButton(), dialog.keepButton()}));
  // Esc closes without keeping anything
  dialog.show();
  QTest::keyClick(&dialog, Qt::Key_Escape);
  QCOMPARE(dialog.result(), int(QDialog::Rejected));
}

void TestBodyList::dialogEditorsTakeOnlyWhatIsKept()
{
  // the hover editor cannot go past what the list keeps, so 999 is never shown and then kept as 200 without a word
  BodyListDialog dialog(twoBodies(), 0);
  QTableWidget* table = dialog.hoverTable();
  QAbstractItemDelegate* delegate = table->itemDelegate();
  QStyleOptionViewItem option;
  QWidget* hoverEditor = delegate->createEditor(table->viewport(), option, table->model()->index(0, 1));
  QDoubleSpinBox* box = qobject_cast<QDoubleSpinBox*>(hoverEditor);
  QVERIFY(box);
  QCOMPARE(box->minimum(), BodyList::MIN_HOVER_CM);
  QCOMPARE(box->maximum(), BodyList::MAX_HOVER_CM);
  QCOMPARE(box->decimals(), 1);
  box->setValue(999.0);
  delegate->setModelData(box, table->model(), table->model()->index(0, 1));
  QCOMPARE(table->item(0, 1)->data(Qt::EditRole).toDouble(), BodyList::MAX_HOVER_CM);
  QCOMPARE(dialog.list().bodies.at(0).hover.at(0).cm, BodyList::MAX_HOVER_CM);
  delete hoverEditor;
  // the pose name editor takes at most MAX_POSE_NAME characters and no | (the notecard's column mark)
  QWidget* poseEditor = delegate->createEditor(table->viewport(), option, table->model()->index(0, 0));
  QLineEdit* line = qobject_cast<QLineEdit*>(poseEditor);
  QVERIFY(line);
  QCOMPARE(line->maxLength(), BodyList::MAX_POSE_NAME);
  line->clear();
  QTest::keyClicks(line, QStringLiteral("Sit|Floor"));
  QCOMPARE(line->text(), QStringLiteral("SitFloor"));
  delete poseEditor;
}


// audit 8 Dec, M4: Remove body is a normal-sized button with danger text, not the most visible thing
// in the dialog, and the hover table says what to do when it is empty and how to change a cell
void TestBodyList::dialogRemoveBodyIsQuietAndEmptyTableSaysWhatToDo()
{
  BodyListDialog dialog(twoBodies(), 1);
  dialog.resize(900, 600);
  dialog.show();
  QVERIFY(QTest::qWaitForWindowExposed(&dialog));
  QPushButton* remove = dialog.removeBodyButton();
  // only as wide as its words, not the width of the body list
  QVERIFY2(remove->width() < dialog.bodyList()->width(),
           qPrintable(QString("Remove body %1 px, list %2 px").arg(remove->width()).arg(dialog.bodyList()->width())));
  const QString style = remove->styleSheet();
  QVERIFY2(style.contains(Theme::color(Theme::Token::Danger).name()), qPrintable(style));
  QVERIFY2(!style.contains(Theme::color(Theme::Token::DangerFill).name()), qPrintable(style));
  // Body B has no poses: the line says what to do
  QCOMPARE(dialog.hoverTable()->rowCount(), 0);
  QVERIFY(dialog.tableHint()->isVisible());
  QCOMPARE(dialog.tableHint()->text(), QStringLiteral("No poses yet. Press Add pose to start."));
  dialog.addPoseButton()->click();
  QCOMPARE(dialog.tableHint()->text(), QStringLiteral("Double-click a cell to change it."));
  dialog.removePoseButton()->click();
  QCOMPARE(dialog.tableHint()->text(), QStringLiteral("No poses yet. Press Add pose to start."));
  // Body A has poses
  dialog.select(0);
  QCOMPARE(dialog.tableHint()->text(), QStringLiteral("Double-click a cell to change it."));
  // no body left: no line
  dialog.removeBodyButton()->click();
  dialog.removeBodyButton()->click();
  QVERIFY(dialog.tableHint()->isHidden());
}

QTEST_MAIN(TestBodyList)
#include "tst_bodylist.moc"
