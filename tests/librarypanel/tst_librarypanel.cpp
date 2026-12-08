/*
 * PinglyMotion - tests of the Library panel (roadmap item 6, issue 19; docs/UX_DECISIONS.md 6l)
 *
 * Exact results only: which clips a search and a kind of move show, every text
 * of the panel, Use this through load_reference (the right file is opened),
 * the empty states, the welcome card's three clips, the preview, the keyboard,
 * and the panel's place, float and size after a restart (saveState/restoreState,
 * as the window does).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QSizeGrip>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

#include "animation.h"
#include "bvh.h"
#include "controlapi.h"
#include "emptystate.h"
#include "libraryindex.h"
#include "librarypanel.h"
#include "librarypreview.h"
#include "menuspec.h"
#include "theme.h"
#include "textsize.h"
#include "uirender.h"

namespace
{
  const QString Library = QStringLiteral(PINGLYMOTION_SOURCE_DIR "/library");

  // the host of the control commands: opens the file load_reference hands over, from its bytes
  class OpenHost : public ControlHost
  {
    public:
      Animation* animation() override { return m_animation.get(); }
      void goToFrame(int) override {}
      void refresh() override {}
      void selectJoint(const QString&) override {}
      QImage screenshot(int, int) override { return QImage(); }
      ControlResult newAnimation() override { return {"Not in this test."}; }
      ControlResult openFile(const QString&) override { return {"Not in this test."}; }
      ControlResult openFileData(const QString& path, const QByteArray& data) override
      {
        openedPath = path;
        openedBytes = data.size();
        m_animation.reset(new Animation(&m_bvh, path, &data));
        return {};
      }
      ControlResult saveFile(const QString&) override { return {"Not in this test."}; }
      void setPlaying(bool) override {}
      bool playing() override { return false; }
      QString fileName() override { return openedPath; }
      bool unsavedChanges() override { return unsaved; }
      bool male() override { return false; }
      void setMale(bool) override {}
      void setCamera(float, float, float) override {}
      void resetCamera() override {}
      QVector3D camera() override { return QVector3D(); }

      QString openedPath;
      qint64 openedBytes = -1;
      bool unsaved = false;

    private:
      BVH m_bvh;
      std::unique_ptr<Animation> m_animation;
  };

  QString clipPath(const QString& file)
  {
    return QDir::cleanPath(QDir(Library).absoluteFilePath(file));
  }

  bool openRole(const LibraryPanel& panel, const QString& id)
  {
    for (int i = 0; i < panel.list()->count(); i++)
      if (panel.list()->item(i)->data(Qt::UserRole).toString() == id) return panel.list()->item(i)->data(Qt::UserRole + 2).toBool();
    return false;
  }
}

class TestLibraryPanel : public QObject
{
  Q_OBJECT

  private slots:
    // WP-29: the Library popped out as a window of its own, at 100 and 200 percent text, dragged at
    // each edge and corner from the smallest size to a large one: its content follows
    void floatingLibraryFollowsEveryEdge()
    {
      const auto settle = []()
      {
        for (int i = 0; i < 3; ++i)
        {
          QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
          QCoreApplication::processEvents();
        }
      };
      QStringList problems;
      for (int percent : {100, 200})
      {
        UiRender::Scope scope(UiRender::Variant{true, percent});
        QMainWindow window;
        window.setCentralWidget(new QWidget);
        QDockWidget* dock = LibraryPanel::makeDock(&window, new LibraryPanel);
        window.resize(1200, 800);
        window.show();
        dock->show();
        dock->setFloating(true);
        dock->setGeometry(200, 150, 360, 620);
        settle();
        for (const QString& why : UiRender::edgeDragProblems(dock, QSize(2400, 1600), settle))
          problems << QStringLiteral("%1%: %2").arg(percent).arg(why);
      }
      for (const QString& p : problems) qWarning("%s", qPrintable(p));
      QVERIFY2(problems.isEmpty(), qPrintable(QStringLiteral("%1 problems, listed above").arg(problems.size())));
    }

    void initTestCase()
    {
      qputenv("PINGLYMOTION_LIBRARY_FOLDER", Library.toUtf8());
      Theme::apply(true);
    }

    // ---- the index ----

    void indexCounts()
    {
      LibraryIndex index;
      QVERIFY(index.load(Library));
      QCOMPARE(index.size(), 631);
      // the kinds of move with their numbers, as the mockup shows them
      const QList<QPair<QString, int>> expected = {{"", 631}, {"walk", 144}, {"dance", 34}, {"sit", 22},
                                                   {"stand", 58}, {"gesture", 32}, {"idle", 46}, {"wave", 5}};
      QCOMPARE(int(sizeof(LibrarySpec::kinds) / sizeof(LibrarySpec::kinds[0])), int(expected.size()));
      for (int i = 0; i < expected.size(); i++)
      {
        QCOMPARE(QString::fromLatin1(LibrarySpec::kinds[i].id), expected.at(i).first);
        QCOMPARE(index.count(expected.at(i).first), expected.at(i).second);
      }
      QCOMPARE(LibrarySpec::tr(LibrarySpec::kinds[0].text), QStringLiteral("All"));
      QCOMPARE(LibrarySpec::tr(LibrarySpec::kinds[7].text), QStringLiteral("Wave"));
    }

    // an own library set with PINGLYMOTION_LIBRARY_FOLDER can hold thousands of clips with long
    // measured descriptions: a 6000-clip index of about 16 MB is read whole (it was refused over 8 MB)
    void bigOwnIndexLoads()
    {
      QFile bundled(QDir(Library).filePath(QStringLiteral("index.json")));
      QVERIFY(bundled.open(QIODevice::ReadOnly));
      QJsonObject root = QJsonDocument::fromJson(bundled.readAll()).object();
      const QJsonArray clips = root.value(QStringLiteral("clips")).toArray();
      QVERIFY(!clips.isEmpty());
      const QString measured = QString(2200, QLatin1Char('m'));
      QJsonArray many;
      const int copies = 12;
      for (int k = 0; k < copies; k++)
        for (const QJsonValue& value : clips)
        {
          QJsonObject c = value.toObject();
          c[QStringLiteral("id")] = c.value(QStringLiteral("id")).toString() + QStringLiteral("-copy%1").arg(k);
          c[QStringLiteral("description")] = c.value(QStringLiteral("description")).toString() + QStringLiteral(" ") + measured;
          many << c;
        }
      root[QStringLiteral("clips")] = many;
      QTemporaryDir own;
      QVERIFY(own.isValid());
      QFile out(own.filePath(QStringLiteral("index.json")));
      QVERIFY(out.open(QIODevice::WriteOnly));
      out.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
      out.close();
      QVERIFY2(out.size() > 12 * 1024 * 1024, qPrintable(QString::number(out.size())));

      LibraryIndex index;
      QVERIFY(index.load(own.path()));
      QCOMPARE(index.size(), copies * int(clips.size()));
      QCOMPARE(LibraryIndex::countText(index.size(), index.size()), QStringLiteral("%1 clips").arg(copies * int(clips.size())));
    }

    void indexSearchRule()
    {
      LibraryIndex index;
      QVERIFY(index.load(Library));
      auto ids = [&index](const QString& text, const QString& kind)
      {
        QStringList list;
        for (int i : index.search(text, kind)) list << index.clips().at(i).id;
        return list;
      };
      // each word must begin a word of the id, name, description or tags, case ignored
      QCOMPARE(ids("slow walk", ""), QStringList({"cmu-07-04", "cmu-37-01", "cmu-17-03", "cmu-20-08", "cmu-77-14", "cmu-77-15",
                                                  "cmu-77-29", "cmu-77-30", "cmu-77-32", "cmu-77-33", "cmu-77-34", "cmu-139-11",
                                                  "cmu-139-29", "cmu-139-31", "cmu-139-32", "cmu-139-33", "cmu-139-34", "cmu-21-08",
                                                  "cmu-120-22", "cmu-142-05", "cmu-142-07", "cmu-142-12", "cmu-91-10", "cmu-91-14",
                                                  "cmu-91-18", "cmu-91-21", "cmu-91-24", "cmu-91-25", "cmu-91-26", "cmu-132-45",
                                                  "cmu-77-19", "cmu-77-28", "cmu-77-31", "m2m-walk-cautious", "m2m-walk-injured", "m2m-tightrope-walk",
                                                  "m2m-walk-stealth", "m2m-zombie-walk", "m2m-zombie-walk-2", "m2m-zombie-walk-3"}));
      QCOMPARE(ids("SLOW Walk", ""), ids("slow walk", ""));
      QCOMPARE(ids("wave", ""), QStringList({"cmu-13-27", "cmu-14-24", "cmu-141-16", "cmu-143-25", "m2m-greeting"}));
      // "sit" finds "sitting", never the inside of a word like "position"
      QCOMPARE(ids("sit", "").size(), 22);
      QVERIFY(ids("sit", "").contains("m2m-sitting-idle"));
      QCOMPARE(ids("osition", ""), QStringList());
      QCOMPARE(ids("happy", "dance"), QStringList({"cmu-18-15", "cmu-19-15", "cmu-20-01", "cmu-21-01", "cmu-142-20", "m2m-dance-arm-pump"}));
      QCOMPARE(ids("", "").size(), 631);
    }

    void indexTexts()
    {
      LibraryIndex index;
      QVERIFY(index.load(Library));
      const LibraryClip* walk = index.find("cmu-07-04");
      QVERIFY(walk);
      QCOMPARE(walk->name, QStringLiteral("Slow walk"));
      QCOMPARE(LibraryIndex::rowLine(*walk), QString::fromUtf8("3.8 s · walk, slow, calm"));
      QCOMPARE(LibraryIndex::lengthText(*walk), QStringLiteral("3.8 s, 114 frames"));
      QCOMPARE(LibraryIndex::skeletonText(*walk), QStringLiteral("Second Life, 19 joints"));
      QCOMPARE(LibraryIndex::fromText(*walk), QStringLiteral("CMU motion capture database"));
      QCOMPARE(LibraryIndex::licenceText(*walk), QStringLiteral("No restrictions on use. No formal licence text."));
      const LibraryClip* idle = index.find("m2m-idle-a");
      QVERIFY(idle);
      QCOMPARE(LibraryIndex::fromText(*idle), QStringLiteral("Mesh2Motion"));
      QCOMPARE(LibraryIndex::licenceText(*idle), QStringLiteral("CC0 1.0: free to use for anything."));
      QCOMPARE(LibraryIndex::countText(631, 631), QStringLiteral("631 clips"));
      QCOMPARE(LibraryIndex::countText(12, 631), QStringLiteral("12 of 631 clips"));
      QCOMPARE(index.findByPath(clipPath(walk->file)), walk);
      QCOMPARE(index.findByPath(QStringLiteral("/somewhere/else.bvh")), nullptr);
    }

    // ---- the panel ----

    void panelTexts()
    {
      LibraryPanel panel;
      QVERIFY(panel.setLibraryFolder(Library));
      QCOMPARE(panel.explainLabel()->text(), QStringLiteral("Ready-made moves to start from. Pick one, then press Use this."));
      QCOMPARE(panel.searchField()->placeholderText(), QStringLiteral("Search the library"));
      QCOMPARE(panel.searchField()->toolTip(), QStringLiteral("Type words like walk, wave or sit."));
      QCOMPARE(panel.countLabel()->text(), QStringLiteral("631 clips"));
      QCOMPARE(panel.kindButton("")->text(), QStringLiteral("All  631"));
      QCOMPARE(panel.kindButton("walk")->text(), QStringLiteral("Walk  144"));
      QCOMPARE(panel.kindButton("wave")->accessibleName(), QStringLiteral("Wave: 5 clips"));
      QCOMPARE(panel.useButton()->text(), QStringLiteral("Use this"));
      QCOMPARE(panel.useButton()->toolTip(), QStringLiteral("Opens this move as your animation. Save it under your own name."));
      QCOMPARE(panel.previewButton()->text(), QStringLiteral("Play preview"));
      QCOMPARE(panel.shownClipIds().size(), 631);
      // the first clip in library order is picked, with its facts
      QCOMPARE(panel.selectedClipId(), QStringLiteral("cmu-07-04"));
      QCOMPARE(panel.nameLabel()->text(), QStringLiteral("Slow walk"));
      QCOMPARE(panel.descriptionLabel()->text(), QStringLiteral("A slow, relaxed walk forward."));
      QCOMPARE(panel.factValue(0)->text(), QStringLiteral("3.8 s, 114 frames"));
      QCOMPARE(panel.factValue(1)->text(), QStringLiteral("Second Life, 19 joints"));
      QCOMPARE(panel.factValue(2)->text(), QStringLiteral("CMU motion capture database"));
      QCOMPARE(panel.factValue(3)->text(), QStringLiteral("No restrictions on use. No formal licence text."));
      // the list row: name and "length · tags"
      QCOMPARE(panel.list()->item(0)->text(), QStringLiteral("Slow walk"));
      QCOMPARE(panel.list()->item(0)->data(Qt::UserRole + 1).toString(), QString::fromUtf8("3.8 s · walk, slow, calm"));
    }

    // a search looks for the start of a word; the index makes each clip's search text once when it
    // is read (an own library of 6000 clips with long descriptions took 0.7 s a key before)
    void searchLooksAtWordStarts()
    {
      LibraryClip c;
      c.id = QStringLiteral("x-1");
      c.name = QStringLiteral("Sit-down");
      c.description = QStringLiteral("A tired, slow WALK.");
      c.tags = {QStringLiteral("sit")};
      QCOMPARE(LibraryIndex::searchTextOf(c), QStringLiteral(" x 1 sit down a tired  slow walk  sit"));
      QVERIFY(LibraryIndex::matches(c, QStringLiteral("walk")));
      QVERIFY(LibraryIndex::matches(c, QStringLiteral("wa")));
      QVERIFY(!LibraryIndex::matches(c, QStringLiteral("alk")));
      QVERIFY(LibraryIndex::matches(c, QStringLiteral("sit down")));
      QVERIFY(LibraryIndex::matches(c, QStringLiteral("TIRED, slow")));
      QVERIFY(LibraryIndex::matches(c, QStringLiteral("x 1")));
      QVERIFY(!LibraryIndex::matches(c, QStringLiteral("walk run")));
      QVERIFY(LibraryIndex::matches(c, QString()));
      // the index made the text when it read the clips, and gives the same hits as a clip without it
      LibraryIndex index;
      QVERIFY(index.load(Library));
      for (const QString& query : {QStringLiteral("slow walk"), QStringLiteral("wave"), QStringLiteral("sit"), QStringLiteral("m2m zombie"),
                                   QStringLiteral("07 04"), QStringLiteral("dance"), QStringLiteral("nothing-like-this")})
      {
        QList<int> plain;
        for (int i = 0; i < index.size(); i++)
        {
          LibraryClip bare = index.clips().at(i);
          QVERIFY(!bare.searchText.isEmpty());
          bare.searchText.clear();
          if (LibraryIndex::matches(bare, query)) plain << i;
        }
        QCOMPARE(index.search(query, QString()), plain);
      }
    }

    void searchGivesTheRightHits()
    {
      LibraryPanel panel;
      QVERIFY(panel.setLibraryFolder(Library));
      // typed into the field like a user
      QTest::keyClicks(panel.searchField(), QStringLiteral("slow walk"));
      QCOMPARE(panel.shownClipIds(), QStringList({"cmu-07-04", "cmu-37-01", "cmu-17-03", "cmu-20-08", "cmu-77-14", "cmu-77-15",
                                                  "cmu-77-29", "cmu-77-30", "cmu-77-32", "cmu-77-33", "cmu-77-34", "cmu-139-11",
                                                  "cmu-139-29", "cmu-139-31", "cmu-139-32", "cmu-139-33", "cmu-139-34", "cmu-21-08",
                                                  "cmu-120-22", "cmu-142-05", "cmu-142-07", "cmu-142-12", "cmu-91-10", "cmu-91-14",
                                                  "cmu-91-18", "cmu-91-21", "cmu-91-24", "cmu-91-25", "cmu-91-26", "cmu-132-45",
                                                  "cmu-77-19", "cmu-77-28", "cmu-77-31", "m2m-walk-cautious", "m2m-walk-injured", "m2m-tightrope-walk",
                                                  "m2m-walk-stealth", "m2m-zombie-walk", "m2m-zombie-walk-2", "m2m-zombie-walk-3"}));
      QCOMPARE(panel.countLabel()->text(), QStringLiteral("40 of 631 clips"));
      panel.setSearchText(QStringLiteral("wave"));
      QCOMPARE(panel.shownClipIds(), QStringList({"cmu-13-27", "cmu-14-24", "cmu-141-16", "cmu-143-25", "m2m-greeting"}));
      QCOMPARE(panel.countLabel()->text(), QStringLiteral("5 of 631 clips"));
      // the picked clip follows the list: the first hit, its facts shown
      QCOMPARE(panel.selectedClipId(), QStringLiteral("cmu-13-27"));
      QVERIFY(!panel.noHitShown());
    }

    void kindFilter()
    {
      LibraryPanel panel;
      QVERIFY(panel.setLibraryFolder(Library));
      QTest::mouseClick(panel.kindButton("dance"), Qt::LeftButton);
      QCOMPARE(panel.kind(), QStringLiteral("dance"));
      QCOMPARE(panel.shownClipIds(), QStringList({"cmu-05-03", "cmu-05-06", "cmu-05-12", "cmu-60-01", "cmu-55-02", "cmu-18-15",
                                                  "cmu-05-02", "cmu-49-09", "cmu-19-15", "cmu-20-01", "cmu-21-01", "cmu-143-35",
                                                  "cmu-90-30", "cmu-90-31", "cmu-90-28", "cmu-85-14", "cmu-60-02", "cmu-61-01",
                                                  "cmu-120-05", "cmu-120-06", "cmu-120-07", "cmu-142-20", "cmu-141-12", "cmu-111-05",
                                                  "cmu-60-03", "cmu-61-02", "cmu-49-22", "m2m-dance-arm-pump", "m2m-dance-body-roll", "m2m-dance-charleston",
                                                  "m2m-dance-reach-hip", "m2m-dance-simple", "m2m-dab", "m2m-moonwalk"}));
      QCOMPARE(panel.countLabel()->text(), QStringLiteral("34 of 631 clips"));
      // the chosen kind is checked and bold (not colour alone); the others are not
      QVERIFY(panel.kindButton("dance")->isChecked());
      QCOMPARE(panel.kindButton("dance")->font().weight(), QFont::DemiBold);
      QVERIFY(!panel.kindButton("")->isChecked());
      QCOMPARE(panel.kindButton("")->font().weight(), QFont::Normal);
      // kind and search together
      panel.setSearchText(QStringLiteral("happy"));
      QCOMPARE(panel.shownClipIds(), QStringList({"cmu-18-15", "cmu-19-15", "cmu-20-01", "cmu-21-01", "cmu-142-20", "m2m-dance-arm-pump"}));
      // All again
      panel.setSearchText(QString());
      QTest::mouseClick(panel.kindButton(""), Qt::LeftButton);
      QCOMPARE(panel.shownClipIds().size(), 631);
      QCOMPARE(panel.countLabel()->text(), QStringLiteral("631 clips"));
    }

    void noHitEmptyState()
    {
      LibraryPanel panel;
      QVERIFY(panel.setLibraryFolder(Library));
      QSignalSpy status(&panel, &LibraryPanel::statusMessage);
      panel.setKind(QStringLiteral("sit"));
      panel.setSearchText(QStringLiteral("xyzzy"));
      QVERIFY(panel.noHitShown());
      QCOMPARE(panel.shownClipIds(), QStringList());
      QCOMPARE(panel.countLabel()->text(), QStringLiteral("0 of 631 clips"));
      QCOMPARE(panel.noHitTitle()->text(), QStringLiteral("No clip found"));
      QCOMPARE(panel.showAllButton()->text(), QStringLiteral("Show all clips"));
      // Use this does nothing without a hit
      QSignalSpy use(&panel, &LibraryPanel::useRequested);
      QVERIFY(!panel.useSelected());
      QCOMPARE(use.size(), 0);
      // Show all clips clears the search and the kind
      QTest::mouseClick(panel.showAllButton(), Qt::LeftButton);
      QVERIFY(!panel.noHitShown());
      QCOMPARE(panel.searchText(), QString());
      QCOMPARE(panel.kind(), QString());
      QCOMPARE(panel.shownClipIds().size(), 631);
      QCOMPARE(status.size(), 1);
      QCOMPARE(status.first().first().toString(), QStringLiteral("Showing all 631 clips."));
    }

    void missingLibraryEmptyState()
    {
      QTemporaryDir empty;
      LibraryPanel panel;
      QVERIFY(!panel.setLibraryFolder(empty.path()));
      QVERIFY(panel.missingShown());
      QVERIFY(!panel.noHitShown());
      QCOMPARE(panel.missingTitle()->text(), QStringLiteral("No library found"));
      QCOMPARE(panel.missingLine()->text(), QStringLiteral("The library folder next to PinglyMotion is missing. Install PinglyMotion again to get it back."));
      QCOMPARE(panel.shownClipIds(), QStringList());
      QVERIFY(panel.explainRow()->isHidden());
      // a folder with a broken index counts as missing too
      QFile broken(QDir(empty.path()).filePath("index.json"));
      QVERIFY(broken.open(QIODevice::WriteOnly));
      broken.write("{ not json");
      broken.close();
      QVERIFY(!panel.setLibraryFolder(empty.path()));
      QVERIFY(panel.missingShown());
      // and the library back
      QVERIFY(panel.setLibraryFolder(Library));
      QVERIFY(!panel.missingShown());
      QCOMPARE(panel.shownClipIds().size(), 631);
    }

    void useThisAsksForThePickedClip()
    {
      LibraryPanel panel;
      QVERIFY(panel.setLibraryFolder(Library));
      QSignalSpy use(&panel, &LibraryPanel::useRequested);
      QVERIFY(panel.selectClip(QStringLiteral("m2m-greeting")));
      QCOMPARE(panel.selectedClipId(), QStringLiteral("m2m-greeting"));
      QTest::mouseClick(panel.useButton(), Qt::LeftButton);
      QCOMPARE(use.size(), 1);
      QCOMPARE(use.last().first().toString(), QStringLiteral("m2m-greeting"));
      // Enter in the list is Use this
      QVERIFY(panel.selectClip(QStringLiteral("cmu-07-04")));
      QTest::keyClick(panel.list(), Qt::Key_Return);
      QCOMPARE(use.size(), 2);
      QCOMPARE(use.last().first().toString(), QStringLiteral("cmu-07-04"));
    }

    void openNowChipAndGreyedUse()
    {
      LibraryIndex index;
      QVERIFY(index.load(Library));
      LibraryPanel panel;
      QVERIFY(panel.setLibraryFolder(Library));
      QSignalSpy use(&panel, &LibraryPanel::useRequested);
      panel.setOpenFile(clipPath(index.find("cmu-07-04")->file));
      QCOMPARE(panel.openClipId(), QStringLiteral("cmu-07-04"));
      QVERIFY(openRole(panel, "cmu-07-04"));
      QVERIFY(!openRole(panel, "cmu-37-01"));
      QVERIFY(panel.selectClip(QStringLiteral("cmu-07-04")));
      QVERIFY(!panel.useButton()->isEnabled());
      QCOMPARE(panel.useButton()->toolTip(), QStringLiteral("This move is open now."));
      QVERIFY(!panel.useSelected());
      QCOMPARE(use.size(), 0);
      QCOMPARE(LibrarySpec::tr(LibrarySpec::openNowChip), QStringLiteral("Open now"));
      // the chip stays through a search
      panel.setSearchText(QStringLiteral("slow"));
      QVERIFY(openRole(panel, "cmu-07-04"));
      // another clip is not open
      QVERIFY(panel.selectClip(QStringLiteral("cmu-37-01")));
      QVERIFY(panel.useButton()->isEnabled());
      // saved under another name: no clip is open any more
      panel.setOpenFile(QStringLiteral("/tmp/my walk.dingle"));
      QCOMPARE(panel.openClipId(), QString());
      QVERIFY(!openRole(panel, "cmu-07-04"));
    }

    void openClipLoadsTheRightFile()
    {
      OpenHost host;
      ControlApi api(&host);
      api.setLibraryFolder(Library);
      api.setReferenceFolder(QDir::tempPath() + "/pinglymotion-no-reference-folder");
      QString message;
      QVERIFY(LibraryPanel::openClip(&api, QStringLiteral("m2m-dance-simple"), message));
      QCOMPARE(QDir::cleanPath(host.openedPath), clipPath(QStringLiteral("mesh2motion/m2m_dance-simple.bvh")));
      QCOMPARE(host.openedBytes, QFileInfo(clipPath(QStringLiteral("mesh2motion/m2m_dance-simple.bvh"))).size());
      QCOMPARE(message, QStringLiteral("Opened Dance, simple from the library. Save it under your own name."));
      // with unsaved changes load_reference refuses and nothing is opened
      host.unsaved = true;
      host.openedPath.clear();
      QVERIFY(!LibraryPanel::openClip(&api, QStringLiteral("cmu-07-04"), message));
      QCOMPARE(host.openedPath, QString());
      QVERIFY(message.startsWith(QStringLiteral("There are unsaved changes.")));
      // an unknown id is refused
      host.unsaved = false;
      QVERIFY(!LibraryPanel::openClip(&api, QStringLiteral("no-such-clip"), message));
      QCOMPARE(host.openedPath, QString());
    }

    void unsavedQuestion()
    {
      for (int which = 0; which < 3; which++)
      {
        std::unique_ptr<QMessageBox> box(LibraryPanel::unsavedBox(nullptr, QStringLiteral("Slow walk")));
        QCOMPARE(box->text(), QStringLiteral("Open Slow walk?"));
        QCOMPARE(box->informativeText(), QStringLiteral("Your animation has changes that are not saved."));
        QStringList texts;
        for (QAbstractButton* b : box->buttons()) texts << b->text();
        QCOMPARE(texts.size(), 3);
        QVERIFY(texts.contains(QStringLiteral("Cancel")));
        QVERIFY(texts.contains(QStringLiteral("Open without saving")));
        QVERIFY(texts.contains(QStringLiteral("Save, then open")));
        QCOMPARE(box->defaultButton()->text(), QStringLiteral("Save, then open"));
        QCOMPARE(box->escapeButton()->text(), QStringLiteral("Cancel"));
        // nothing clicked (closed) is Cancel
        if (which == 0) { QCOMPARE(LibraryPanel::choiceOf(box.get()), LibraryPanel::UnsavedChoice::Cancel); continue; }
        const char* name = which == 1 ? "libraryUnsavedDiscard" : "libraryUnsavedSave";
        QPushButton* button = box->findChild<QPushButton*>(QLatin1String(name));
        QVERIFY(button);
        button->click();
        QCOMPARE(LibraryPanel::choiceOf(box.get()), which == 1 ? LibraryPanel::UnsavedChoice::OpenWithoutSaving
                                                               : LibraryPanel::UnsavedChoice::SaveThenOpen);
      }
    }

    // the welcome card and the empty state open three of the library's clips
    void welcomeChoicesAreLibraryClips()
    {
      LibraryIndex index;
      QVERIFY(index.load(Library));
      const QStringList names = {"Stand, idle", "Sit, idle", "Dance, simple"};
      int i = 0;
      for (const EmptySpec::Choice* choice : EmptySpec::choices)
      {
        const LibraryClip* clip = index.find(QLatin1String(choice->clip));
        QVERIFY2(clip, choice->clip);
        QCOMPARE(clip->name, names.at(i++));
        // opened by the same route as Use this, it is the clip the panel marks "Open now"
        OpenHost host;
        ControlApi api(&host);
        api.setLibraryFolder(Library);
        QString message;
        QVERIFY(LibraryPanel::openClip(&api, clip->id, message));
        LibraryPanel panel;
        QVERIFY(panel.setLibraryFolder(Library));
        panel.setOpenFile(host.openedPath);
        QCOMPARE(panel.openClipId(), clip->id);
        QVERIFY(openRole(panel, clip->id));
      }
    }

    void hintsShowTheLineOnTop()
    {
      LibraryPanel panel;
      QVERIFY(panel.setLibraryFolder(Library));
      QVERIFY(!panel.explainRow()->isHidden());
      panel.setHintsOn(false);
      QVERIFY(panel.explainRow()->isHidden());
      panel.setHintsOn(true);
      QVERIFY(!panel.explainRow()->isHidden());
    }

    void keyboard()
    {
      QMainWindow window;
      LibraryPanel* panel = new LibraryPanel;
      QVERIFY(panel->setLibraryFolder(Library));
      window.setCentralWidget(panel);
      window.resize(400, 800);
      window.show();
      QVERIFY(QTest::qWaitForWindowExposed(&window));
      // PINGLYMOTION_UI_OUT=<folder> keeps a picture of the panel for a session to look at
      const QString out = qEnvironmentVariable("PINGLYMOTION_UI_OUT");
      if (!out.isEmpty()) window.grab().save(QDir(out).filePath(QStringLiteral("librarypanel_dark.png")));
      // opening puts the keyboard in the search field
      panel->focusSearch();
      QTRY_VERIFY(panel->searchField()->hasFocus());
      QTest::keyClicks(panel->searchField(), QStringLiteral("wave"));
      QCOMPARE(panel->shownClipIds().size(), 5);
      // Esc clears the field
      QTest::keyClick(panel->searchField(), Qt::Key_Escape);
      QCOMPARE(panel->searchText(), QString());
      QCOMPARE(panel->shownClipIds().size(), 631);
      // Down arrow goes to the list
      QTest::keyClick(panel->searchField(), Qt::Key_Down);
      QTRY_VERIFY(panel->list()->hasFocus());
      // the picked clip of the search (the first wave) stays picked; Down picks the next clip
      QCOMPARE(panel->selectedClipId(), QStringLiteral("cmu-13-27"));
      const int at = int(panel->shownClipIds().indexOf(QStringLiteral("cmu-13-27")));
      QTest::keyClick(panel->list(), Qt::Key_Down);
      QCOMPARE(panel->selectedClipId(), panel->shownClipIds().at(at + 1));
      // Space plays and stops the preview
      QVERIFY(!panel->preview()->playing());
      QTest::keyClick(panel->list(), Qt::Key_Space);
      QVERIFY(panel->preview()->playing());
      QCOMPARE(panel->previewButton()->text(), QStringLiteral("Stop preview"));
      QTest::keyClick(panel->list(), Qt::Key_Space);
      QVERIFY(!panel->preview()->playing());
      QCOMPARE(panel->previewButton()->text(), QStringLiteral("Play preview"));
      // the kinds are one Tab stop: only the chosen one takes Tab, arrows choose
      QCOMPARE(panel->kindButton("")->focusPolicy(), Qt::StrongFocus);
      QCOMPARE(panel->kindButton("walk")->focusPolicy(), Qt::ClickFocus);
      panel->kindButton("")->setFocus();
      QTest::keyClick(panel->kindButton(""), Qt::Key_Right);
      QCOMPARE(panel->kind(), QStringLiteral("walk"));
      QCOMPARE(panel->kindButton("walk")->focusPolicy(), Qt::StrongFocus);
      QCOMPARE(panel->kindButton("")->focusPolicy(), Qt::ClickFocus);
      // End goes to the last choice: Examples (WP-01 C3), one Left back to Wave
      QTest::keyClick(panel->kindButton("walk"), Qt::Key_End);
      QCOMPARE(panel->kind(), QStringLiteral("examples"));
      QTest::keyClick(panel->kindButton("examples"), Qt::Key_Left);
      QCOMPARE(panel->kind(), QStringLiteral("wave"));
      QTest::keyClick(panel->kindButton("wave"), Qt::Key_Home);
      QCOMPARE(panel->kind(), QString());
      // Tab order: search field, kind, list
      panel->searchField()->setFocus();
      QTest::keyClick(panel->searchField(), Qt::Key_Tab);
      QTRY_VERIFY(panel->kindButton("")->hasFocus());
      QTest::keyClick(panel->kindButton(""), Qt::Key_Tab);
      QTRY_VERIFY(panel->list()->hasFocus());
    }

    void previewPlaysTheClip()
    {
      LibraryIndex index;
      QVERIFY(index.load(Library));
      LibraryPreview preview;
      QVERIFY(preview.setClip(clipPath(index.find("cmu-07-04")->file)));
      // every frame of the clip, without the reference pose the program puts in front of it
      QCOMPARE(preview.frameCount(), index.find("cmu-07-04")->frames - 1);
      QCOMPARE(preview.frame(), 0);
      QSignalSpy changed(&preview, &LibraryPreview::playingChanged);
      preview.setPlaying(true);
      QVERIFY(preview.playing());
      QTRY_VERIFY(preview.frame() > 0);
      preview.setPlaying(false);
      QCOMPARE(preview.frame(), 0);
      QCOMPARE(changed.size(), 2);
      // a file that is not there shows an empty box and does not play
      QVERIFY(!preview.setClip(QStringLiteral("/no/such/clip.bvh")));
      QCOMPARE(preview.frameCount(), 0);
      preview.setPlaying(true);
      QVERIFY(!preview.playing());
    }

    // the panel's place, float and size are saved with the layout and come back after a restart
    void placeAndSizeRemembered()
    {
      QByteArray saved;
      QRect floatingGeometry;
      {
        QMainWindow window;
        window.setCentralWidget(new QWidget);
        QDockWidget* card = new QDockWidget(QStringLiteral("Selected joint"), &window);
        card->setObjectName(QStringLiteral("jointCardDock"));
        card->setWidget(new QWidget);
        window.addDockWidget(Qt::RightDockWidgetArea, card);
        LibraryPanel* panel = new LibraryPanel;
        QDockWidget* dock = LibraryPanel::makeDock(&window, panel);
        QCOMPARE(dock->objectName(), QStringLiteral("libraryDock"));
        QVERIFY(dock->isHidden());
        QCOMPARE(window.dockWidgetArea(dock), Qt::RightDockWidgetArea);
        // the menu item: name, key and tip
        QAction* toggle = dock->toggleViewAction();
        QCOMPARE(toggle->objectName(), QStringLiteral("viewLibraryAction"));
        QCOMPARE(toggle->text(), QStringLiteral("Library"));
        QCOMPARE(toggle->shortcut(), QKeySequence(QStringLiteral("Ctrl+Shift+B")));
        QCOMPARE(toggle->toolTip(), QStringLiteral("Library: ready-made moves to start from"));
        window.resize(1200, 800);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        toggle->trigger();
        QVERIFY(dock->isVisible());
        dock->setFloating(true);
        floatingGeometry = QRect(200, 150, 360, 620);
        dock->setGeometry(floatingGeometry);
        QTest::qWait(50);
        floatingGeometry = dock->geometry();
        QVERIFY(panel->sizeGrip()->isVisible());
        saved = window.saveState(1);
      }
      {
        QMainWindow window;
        window.setCentralWidget(new QWidget);
        QDockWidget* card = new QDockWidget(QStringLiteral("Selected joint"), &window);
        card->setObjectName(QStringLiteral("jointCardDock"));
        card->setWidget(new QWidget);
        window.addDockWidget(Qt::RightDockWidgetArea, card);
        QDockWidget* dock = LibraryPanel::makeDock(&window, new LibraryPanel);
        window.resize(1200, 800);
        QVERIFY(window.restoreState(saved, 1));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY(dock->isFloating());
        QVERIFY(dock->isVisible());
        QCOMPARE(dock->geometry().size(), floatingGeometry.size());
        QCOMPARE(dock->geometry().topLeft(), floatingGeometry.topLeft());
        // docked again and closed: comes back docked on the right and closed
        dock->setFloating(false);
        window.addDockWidget(Qt::LeftDockWidgetArea, dock);
        dock->hide();
        saved = window.saveState(1);
      }
      {
        QMainWindow window;
        window.setCentralWidget(new QWidget);
        QDockWidget* dock = LibraryPanel::makeDock(&window, new LibraryPanel);
        dock->show();
        QVERIFY(window.restoreState(saved, 1));
        QVERIFY(!dock->isFloating());
        QVERIFY(dock->isHidden());
        QCOMPARE(window.dockWidgetArea(dock), Qt::LeftDockWidgetArea);
      }
    }

    // the View menu item and the top bar button: names and keys as in the mockup
    void menuAndTopBar()
    {
      QCOMPARE(QString::fromLatin1(MenuSpec::viewLibrary.id), QStringLiteral("viewLibraryAction"));
      QCOMPARE(MenuSpec::text(MenuSpec::viewLibrary), QStringLiteral("Library"));
      QCOMPARE(QString::fromLatin1(MenuSpec::viewLibrary.key), QStringLiteral("Ctrl+Shift+B"));
      QCOMPARE(QString::fromLatin1(MenuSpec::topLibrary.key), QString::fromLatin1(MenuSpec::viewLibrary.key));
      QCOMPARE(QString::fromLatin1(LibrarySpec::key), QString::fromLatin1(MenuSpec::viewLibrary.key));
      QCOMPARE(QString::fromLatin1(MenuSpec::topLibrary.icon), QStringLiteral("library-big"));
      QCOMPARE(QCoreApplication::translate("MenuSpec", MenuSpec::topLibrary.name), QStringLiteral("Library: ready-made moves to start from"));
      // right of Script Lab
      int lab = -1, library = -1;
      for (int i = 0; i < int(sizeof(MenuSpec::topBar) / sizeof(MenuSpec::topBar[0])); i++)
      {
        if (MenuSpec::topBar[i] == &MenuSpec::topScriptLab) lab = i;
        if (MenuSpec::topBar[i] == &MenuSpec::topLibrary) library = i;
      }
      QCOMPARE(library, lab + 1);
      QCOMPARE(LibrarySpec::tr(LibrarySpec::openedPanel), QStringLiteral("Library open. It shares the right side with Selected joint: switch with the tabs."));
      QCOMPARE(LibrarySpec::tr(LibrarySpec::closedPanel), QStringLiteral("Library closed. View > Library opens it again."));
    }

    // colours only from the theme tokens: no colour written by hand in the panel's files
    // WP-01 C3 (the project owner, beta.2: "Examples in Library should show all RLV toys with props
    // too"): Examples lists every example toy with props from examples/objects and examples/scriptlab
    void examplesListEveryToyWithProps()
    {
      const QString examples = QStringLiteral(PINGLYMOTION_SOURCE_DIR "/examples");
      LibraryPanel panel;
      QVERIFY(panel.setLibraryFolder(Library));
      // without example folders: the choice is there, with 0
      QCOMPARE(panel.examplesButton()->text(), QStringLiteral("Examples  0"));
      panel.setExampleFolders({examples + QStringLiteral("/objects"), examples + QStringLiteral("/scriptlab")});
      // the expected list, read from the example files themselves: every example.json with props
      QStringList expected;
      QList<QPair<int, QString>> found;
      for (const QString& parent : {QStringLiteral("objects"), QStringLiteral("scriptlab")})
      {
        QDir dir(examples + QLatin1Char('/') + parent);
        for (const QString& name : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name))
        {
          const LabExample e = LabBeginner::readExample(dir.filePath(name));
          if (e.isValid() && !e.props.isEmpty()) found << qMakePair(e.order, e.object);
        }
      }
      std::sort(found.begin(), found.end());
      for (const auto& f : found) expected << QStringLiteral("example:") + f.second;
      QCOMPARE(expected.size(), 7);   // First colour, Button HUD, Gear set, Timed lock, RLV relay, Work system, Cuff set
      QCOMPARE(panel.examplesButton()->text(), QStringLiteral("Examples  7"));
      QCOMPARE(panel.examplesButton()->accessibleName(), QStringLiteral("Examples: 7 example toys with props"));
      QCOMPARE(panel.kindButton("examples"), panel.examplesButton());
      QTest::mouseClick(panel.examplesButton(), Qt::LeftButton);
      QVERIFY(panel.examplesShown());
      QVERIFY(panel.examplesButton()->isChecked());
      QCOMPARE(panel.shownClipIds(), expected);
      QCOMPARE(panel.shownClipIds().first(), QStringLiteral("example:First_colour"));
      QCOMPARE(panel.shownClipIds().last(), QStringLiteral("example:cuffs"));
      QCOMPARE(panel.countLabel()->text(), QStringLiteral("7 example toys"));
      QCOMPARE(panel.list()->accessibleName(), QStringLiteral("Example toys"));
      QCOMPARE(panel.list()->item(0)->data(Qt::UserRole + 1).toString(), QStringLiteral("1 props · works now"));
      // the first is picked: its words, its props, no preview, Make this example
      QCOMPARE(panel.selectedClipId(), QStringLiteral("example:First_colour"));
      QCOMPARE(panel.nameLabel()->text(), QStringLiteral("First colour"));
      QCOMPARE(panel.useButton()->text(), QStringLiteral("Make this example"));
      QVERIFY(panel.useButton()->isEnabled());
      QVERIFY(panel.previewButton()->isHidden());
      QVERIFY(panel.preview()->isHidden());
      QVERIFY(panel.factValue(2)->isHidden());
      // the cuff set: ten props
      QVERIFY(panel.selectClip(QStringLiteral("example:cuffs")));
      QCOMPARE(panel.nameLabel()->text(), QStringLiteral("Cuff set with chains"));
      QVERIFY(panel.factValue(0)->text().startsWith(QStringLiteral("10: Root, ")));
      QCOMPARE(panel.factValue(1)->text(), QStringLiteral("Yes. Every step works in the program today."));
      // Make this example asks the window for exactly that folder
      QSignalSpy made(&panel, &LibraryPanel::exampleRequested);
      QSignalSpy used(&panel, &LibraryPanel::useRequested);
      QTest::mouseClick(panel.useButton(), Qt::LeftButton);
      QCOMPARE(made.size(), 1);
      QCOMPARE(QDir::cleanPath(made.at(0).at(0).toString()), QDir::cleanPath(examples + QStringLiteral("/scriptlab/cuffs")));
      QCOMPARE(used.size(), 0);
      // the search works on the toys too
      panel.setSearchText(QStringLiteral("gear"));
      QCOMPARE(panel.shownClipIds(), QStringList{QStringLiteral("example:Gear_set")});
      QCOMPARE(panel.countLabel()->text(), QStringLiteral("1 of 7 example toys"));
      panel.setSearchText(QStringLiteral("collar"));   // a prop's name
      QCOMPARE(panel.shownClipIds(), QStringList{QStringLiteral("example:Gear_set")});
      panel.setSearchText(QString());
      // back to the moves: the clip, its preview and Use this come back
      panel.setKind(QString());
      QCOMPARE(panel.shownClipIds().size(), 631);
      QVERIFY(!panel.selectedClipId().startsWith(QStringLiteral("example:")));
      QCOMPARE(panel.useButton()->text(), QStringLiteral("Use this"));
      QVERIFY(!panel.previewButton()->isHidden());
      QVERIFY(!panel.factValue(2)->isHidden());
      QCOMPARE(panel.list()->accessibleName(), QStringLiteral("Clips"));
    }

    void noHardCodedColours()
    {
      const QRegularExpression hexColour(QStringLiteral("#[0-9A-Fa-f]{3,8}\\b"));
      const QRegularExpression namedColour(QStringLiteral("Qt::(red|green|blue|black|white|gray|grey|darkGray|lightGray|yellow|cyan|magenta)\\b|QColor\\(\\s*\\d"));
      for (const char* name : {"librarypanel.cpp", "librarypreview.cpp", "libraryindex.cpp"})
      {
        QFile file(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/src/") + QLatin1String(name));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QString text = QString::fromUtf8(file.readAll());
        QVERIFY2(!hexColour.match(text).hasMatch(), name);
        QVERIFY2(!namedColour.match(text).hasMatch(), name);
      }
    }
};

QTEST_MAIN(TestLibraryPanel)
#include "tst_librarypanel.moc"
