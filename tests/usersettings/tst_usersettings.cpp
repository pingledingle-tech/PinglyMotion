/*
 * PinglyMotion - tests for the remembered settings of UX phase 0b:
 * Beginner/Expert mode, hints, camera habit, text size and theme.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QRect>
#include <QtTest>

#include "constants.h"
#include "usersettings.h"

class TestUserSettings : public QObject
{
  Q_OBJECT

  private slots:
    void initTestCase();
    void init();

    void defaultsOnFirstStart();
    void defaultsWhenKeysAreMissing();
    void valuesSurviveSaveAndReload();
    void textSizeIsCutToTheRange();
    void badStoredValuesFallBack();
    void unknownCameraHabitBecomesDefault();
    void windowPlacesSurviveSaveAndReload();
    void badWindowPlacesAreLeftOut();
    void eachModeKeepsItsOwnPanelLayout();
    void theScriptSideKeepsItsOwnPanelLayout();
    void expertModeWatchers();
    void welcomeAndHintCardAreRemembered();
    void fogAndNewKeyEaseStartAsDecided();
    void fogAndFloorStateRoundTrips();
    void everyKeyAfterAnOldFile();
    void everyKeyRoundTrips();

  private:
    QMap<QString, QString> savedGroup();
    void writeVersionGroup(const QVariantMap& values);
    void changeEverything();

    QTemporaryDir m_dir;
};

static const QString group = QStringLiteral("user_settings/1.0/");

void TestUserSettings::initTestCase()
{
  QVERIFY(m_dir.isValid());
  // never touch the real settings of the person running the tests
  QStandardPaths::setTestModeEnabled(true);
  QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.path());
}

void TestUserSettings::init()
{
  QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                     Constants::organizationName(), Constants::applicationName());
  settings.clear();
  settings.sync();
  changeEverything();
}

void TestUserSettings::changeEverything()
{
  UserSettings::setExpertMode(true);
  UserSettings::setTipsOn(false);
  UserSettings::setCameraHabit(QStringLiteral("blender"));
  UserSettings::setTextSizePercent(150);
  UserSettings::setDarkTheme(false);
}

void TestUserSettings::writeVersionGroup(const QVariantMap& values)
{
  QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                     Constants::organizationName(), Constants::applicationName());
  settings.setValue(group + QStringLiteral("loop"), true);   // makes the group exist
  for (auto it = values.begin(); it != values.end(); ++it)
    settings.setValue(group + it.key(), it.value());
  settings.sync();
}

void TestUserSettings::defaultsOnFirstStart()
{
  // the values a new program has before anything is read or saved
  UserSettings::setExpertMode(false);
  UserSettings::setTipsOn(true);
  UserSettings::setCameraHabit(QString());
  UserSettings::setTextSizePercent(0);
  UserSettings::setDarkTheme(true);
  QCOMPARE(UserSettings::expertMode(), false);   // Beginner mode
  QCOMPARE(UserSettings::tipsOn(), true);
  QCOMPARE(UserSettings::cameraHabit(), QStringLiteral("pinglymotion"));
  QCOMPARE(UserSettings::textSizePercent(), 100);
  QCOMPARE(UserSettings::darkTheme(), true);
  // fog is off, the floor is 33 percent see-through, and a new key is smooth (slow in and out);
  // nothing has read or changed them yet in this program
  QCOMPARE(UserSettings::fog(), false);
  QCOMPARE(UserSettings::floorTranslucency(), 33);
  QCOMPARE(UserSettings::easeIn(), true);
  QCOMPARE(UserSettings::easeOut(), true);
}

void TestUserSettings::defaultsWhenKeysAreMissing()
{
  // a settings file of an older version has none of the new keys
  writeVersionGroup({});
  UserSettings::readSettings();
  QCOMPARE(UserSettings::expertMode(), false);
  QCOMPARE(UserSettings::tipsOn(), true);
  QCOMPARE(UserSettings::cameraHabit(), QStringLiteral("pinglymotion"));
  QCOMPARE(UserSettings::textSizePercent(), 100);
  QCOMPARE(UserSettings::darkTheme(), true);
}

void TestUserSettings::valuesSurviveSaveAndReload()
{
  const QStringList habits = UserSettings::cameraHabits();
  QCOMPARE(habits, (QStringList{ "pinglymotion", "maya", "blender", "sl" }));
  for (const QString& habit : habits)
  {
    UserSettings::setCameraHabit(habit);
    UserSettings::writeSettings();
    // restart-like: put other values in memory, then read the file
    UserSettings::setExpertMode(false);
    UserSettings::setTipsOn(true);
    UserSettings::setCameraHabit(QStringLiteral("maya"));
    UserSettings::setTextSizePercent(100);
    UserSettings::setDarkTheme(true);
    UserSettings::readSettings();
    QCOMPARE(UserSettings::expertMode(), true);
    QCOMPARE(UserSettings::tipsOn(), false);
    QCOMPARE(UserSettings::cameraHabit(), habit);
    QCOMPARE(UserSettings::textSizePercent(), 150);
    QCOMPARE(UserSettings::darkTheme(), false);
    changeEverything();
  }
}

void TestUserSettings::textSizeIsCutToTheRange()
{
  UserSettings::setTextSizePercent(99);
  QCOMPARE(UserSettings::textSizePercent(), 100);
  UserSettings::setTextSizePercent(-5);
  QCOMPARE(UserSettings::textSizePercent(), 100);
  UserSettings::setTextSizePercent(100);
  QCOMPARE(UserSettings::textSizePercent(), 100);
  UserSettings::setTextSizePercent(200);
  QCOMPARE(UserSettings::textSizePercent(), 200);
  UserSettings::setTextSizePercent(201);
  QCOMPARE(UserSettings::textSizePercent(), 200);
  UserSettings::setTextSizePercent(100000);
  QCOMPARE(UserSettings::textSizePercent(), 200);
}

void TestUserSettings::badStoredValuesFallBack()
{
  // out of range is cut; not a number and unknown names give the default
  writeVersionGroup({ { "text_size_percent", 500 }, { "camera_habit", "photoshop" },
                      { "expert_mode", "maybe" } });
  UserSettings::readSettings();
  QCOMPARE(UserSettings::textSizePercent(), 200);
  QCOMPARE(UserSettings::cameraHabit(), QStringLiteral("pinglymotion"));
  QCOMPARE(UserSettings::expertMode(), false);

  writeVersionGroup({ { "text_size_percent", "big" }, { "camera_habit", "" },
                      { "expert_mode", "" } });
  changeEverything();
  UserSettings::readSettings();
  QCOMPARE(UserSettings::textSizePercent(), 100);
  QCOMPARE(UserSettings::cameraHabit(), QStringLiteral("pinglymotion"));
  QCOMPARE(UserSettings::expertMode(), false);

  writeVersionGroup({ { "text_size_percent", 10 }, { "expert_mode", "true" } });
  UserSettings::readSettings();
  QCOMPARE(UserSettings::textSizePercent(), 100);
  QCOMPARE(UserSettings::expertMode(), true);
}

void TestUserSettings::unknownCameraHabitBecomesDefault()
{
  UserSettings::setCameraHabit(QStringLiteral("Maya"));   // names are exact
  QCOMPARE(UserSettings::cameraHabit(), QStringLiteral("pinglymotion"));
  UserSettings::setCameraHabit(QStringLiteral("maya"));
  QCOMPARE(UserSettings::cameraHabit(), QStringLiteral("maya"));
}

// UX phase 5: the place of the Edit curve window is kept between sessions
void TestUserSettings::windowPlacesSurviveSaveAndReload()
{
  QCOMPARE(UserSettings::windowPlace(QStringLiteral("edit_curve_window")), QRect());
  UserSettings::setWindowPlace(QStringLiteral("edit_curve_window"), QRect(1930, 120, 420, 360));
  UserSettings::writeSettings();
  UserSettings::setWindowPlace(QStringLiteral("edit_curve_window"), QRect(1, 2, 3, 4));
  UserSettings::readSettings();
  QCOMPARE(UserSettings::windowPlace(QStringLiteral("edit_curve_window")), QRect(1930, 120, 420, 360));
  // a negative place (a screen left of the main one) is a place too
  UserSettings::setWindowPlace(QStringLiteral("edit_curve_window"), QRect(-1200, -40, 500, 400));
  UserSettings::writeSettings();
  UserSettings::readSettings();
  QCOMPARE(UserSettings::windowPlace(QStringLiteral("edit_curve_window")), QRect(-1200, -40, 500, 400));
  // an empty rect forgets it
  UserSettings::setWindowPlace(QStringLiteral("edit_curve_window"), QRect());
  UserSettings::writeSettings();
  UserSettings::readSettings();
  QCOMPARE(UserSettings::windowPlace(QStringLiteral("edit_curve_window")), QRect());
}

// UX-E: Beginner and Expert mode each remember their own panel layout through a restart; the
// Expert layout is the key every earlier version wrote, the Beginner layout is empty until used
void TestUserSettings::eachModeKeepsItsOwnPanelLayout()
{
  UserSettings::readSettings();
  QVERIFY(UserSettings::panelLayoutBeginner().isEmpty());
  UserSettings::setPanelLayoutFor(true, QByteArray("expert-layout"));
  UserSettings::setPanelLayoutFor(false, QByteArray("beginner-layout"));
  QCOMPARE(UserSettings::panelLayout(), QByteArray("expert-layout"));
  QCOMPARE(UserSettings::panelLayoutBeginner(), QByteArray("beginner-layout"));
  UserSettings::writeSettings();
  UserSettings::setPanelLayoutFor(true, QByteArray("other"));
  UserSettings::setPanelLayoutFor(false, QByteArray("other"));
  UserSettings::readSettings();
  QCOMPARE(UserSettings::panelLayoutFor(true), QByteArray("expert-layout"));
  QCOMPARE(UserSettings::panelLayoutFor(false), QByteArray("beginner-layout"));
  // the old key (panel_layout) is the Expert layout
  QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                     Constants::organizationName(), Constants::applicationName());
  QVERIFY(settings.allKeys().contains(QStringLiteral("user_settings/1.0/panel_layout")) ||
          settings.allKeys().join(QLatin1Char(' ')).contains(QStringLiteral("panel_layout")));
  QVERIFY(settings.allKeys().join(QLatin1Char(' ')).contains(QStringLiteral("panel_layout_beginner")));
}

// UX-F: the Script side of the Animate / Script switch has a layout slot of its own, empty until
// used, saved under panel_layout_script, and independent of the two mode slots
void TestUserSettings::theScriptSideKeepsItsOwnPanelLayout()
{
  UserSettings::setPanelLayoutScript(QByteArray());
  UserSettings::setPanelLayoutFor(true, QByteArray("expert-layout"));
  UserSettings::setPanelLayoutFor(false, QByteArray("beginner-layout"));
  UserSettings::readSettings();
  UserSettings::setPanelLayoutScript(QByteArray("script-layout"));
  QCOMPARE(UserSettings::panelLayoutFor(true), QByteArray("expert-layout"));
  QCOMPARE(UserSettings::panelLayoutFor(false), QByteArray("beginner-layout"));
  UserSettings::writeSettings();
  UserSettings::setPanelLayoutScript(QByteArray("other"));
  UserSettings::readSettings();
  QCOMPARE(UserSettings::panelLayoutScript(), QByteArray("script-layout"));
  QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                     Constants::organizationName(), Constants::applicationName());
  QVERIFY(settings.allKeys().join(QLatin1Char(' ')).contains(QStringLiteral("panel_layout_script")));
  // forgetting it (Reset layout) is saved too
  UserSettings::setPanelLayoutScript(QByteArray());
  UserSettings::writeSettings();
  UserSettings::setPanelLayoutScript(QByteArray("other"));
  UserSettings::readSettings();
  QVERIFY(UserSettings::panelLayoutScript().isEmpty());
}

void TestUserSettings::badWindowPlacesAreLeftOut()
{
  writeVersionGroup({ { "window_places/edit_curve_window", "big" },
                      { "window_places/zero", QRect(10, 10, 0, 0) },
                      { "window_places/huge", QRect(0, 0, 900000, 500) },
                      { "window_places/good", QRect(5, 6, 300, 200) } });
  UserSettings::readSettings();
  QCOMPARE(UserSettings::windowPlace(QStringLiteral("edit_curve_window")), QRect());
  QCOMPARE(UserSettings::windowPlace(QStringLiteral("zero")), QRect());
  QCOMPARE(UserSettings::windowPlace(QStringLiteral("huge")), QRect());
  QCOMPARE(UserSettings::windowPlace(QStringLiteral("good")), QRect(5, 6, 300, 200));
}

void TestUserSettings::expertModeWatchers()
{
  UserSettings::setExpertMode(false);
  QList<bool> seen;
  {
    QObject context;
    UserSettings::watchExpertMode(&context, [&seen](bool on) { seen.append(on); });
    UserSettings::setExpertMode(true);
    UserSettings::setExpertMode(true);    // no change: no call
    UserSettings::setExpertMode(false);
    QCOMPARE(seen, (QList<bool>{ true, false }));
  }
  // the context is gone: no more calls
  UserSettings::setExpertMode(true);
  QCOMPARE(seen, (QList<bool>{ true, false }));
}

// UX phase 6a: the welcome card shows once, the hint card is remembered
void TestUserSettings::welcomeAndHintCardAreRemembered()
{
  // nothing stored: the card was not answered and the first hint card is next
  writeVersionGroup({});
  UserSettings::setWelcomeSeen(true);
  UserSettings::setHintCard(7);
  UserSettings::readSettings();
  QCOMPARE(UserSettings::welcomeSeen(), false);
  QCOMPARE(UserSettings::hintCard(), 0);

  UserSettings::setWelcomeSeen(true);
  UserSettings::setHintCard(4);
  UserSettings::writeSettings();
  UserSettings::setWelcomeSeen(false);
  UserSettings::setHintCard(0);
  UserSettings::readSettings();
  QCOMPARE(UserSettings::welcomeSeen(), true);
  QCOMPARE(UserSettings::hintCard(), 4);

  // the key names in the file
  QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                     Constants::organizationName(), Constants::applicationName());
  QCOMPARE(settings.value(group + QStringLiteral("welcome_seen")).toString(), QStringLiteral("true"));
  QCOMPARE(settings.value(group + QStringLiteral("hint_card")).toInt(), 4);

  // 1 counts as true; anything else does not; a card number is cut to 0 to 99 and a word gives 0
  writeVersionGroup({{QStringLiteral("welcome_seen"), QStringLiteral("1")}, {QStringLiteral("hint_card"), QStringLiteral("500")}});
  UserSettings::readSettings();
  QCOMPARE(UserSettings::welcomeSeen(), true);
  QCOMPARE(UserSettings::hintCard(), 99);
  writeVersionGroup({{QStringLiteral("welcome_seen"), QStringLiteral("yes please")}, {QStringLiteral("hint_card"), QStringLiteral("abc")}});
  UserSettings::readSettings();
  QCOMPARE(UserSettings::welcomeSeen(), false);
  QCOMPARE(UserSettings::hintCard(), 0);
  writeVersionGroup({{QStringLiteral("hint_card"), QStringLiteral("-3")}});
  UserSettings::readSettings();
  QCOMPARE(UserSettings::hintCard(), 0);
}

// the project owner, 24 Nov 2026: fog off at the start, new keys smooth. The old Settings window wrote
// "fog", "ease_in" and "ease_out" for everybody; those old values must not decide any more.
void TestUserSettings::fogAndNewKeyEaseStartAsDecided()
{
  writeVersionGroup({});
  UserSettings::setFog(true);
  UserSettings::setFloorTranslucency(0);
  UserSettings::setEaseIn(false);
  UserSettings::setEaseOut(false);
  UserSettings::readSettings();
  QCOMPARE(UserSettings::fog(), false);
  QCOMPARE(UserSettings::floorTranslucency(), 33);
  QCOMPARE(UserSettings::easeIn(), true);
  QCOMPARE(UserSettings::easeOut(), true);

  writeVersionGroup({{QStringLiteral("fog"), true}, {QStringLiteral("ease_in"), false}, {QStringLiteral("ease_out"), false}});
  UserSettings::readSettings();
  QCOMPARE(UserSettings::fog(), false);
  QCOMPARE(UserSettings::easeIn(), true);
  QCOMPARE(UserSettings::easeOut(), true);
}

void TestUserSettings::fogAndFloorStateRoundTrips()
{
  UserSettings::setFog(true);
  UserSettings::setFloorTranslucency(75);
  UserSettings::setEaseIn(false);
  UserSettings::setEaseOut(true);
  UserSettings::writeSettings();
  UserSettings::setFog(false);
  UserSettings::setFloorTranslucency(33);
  UserSettings::setEaseIn(true);
  UserSettings::setEaseOut(false);
  UserSettings::readSettings();
  QCOMPARE(UserSettings::fog(), true);
  QCOMPARE(UserSettings::floorTranslucency(), 75);
  QCOMPARE(UserSettings::easeIn(), false);
  QCOMPARE(UserSettings::easeOut(), true);

  QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                     Constants::organizationName(), Constants::applicationName());
  QCOMPARE(settings.value(group + QStringLiteral("fog_on")).toString(), QStringLiteral("true"));
  QCOMPARE(settings.value(group + QStringLiteral("floor_translucency")).toInt(), 75);
}

// Characterization (audit 18 Dec 2026): every key the program writes, with its name and value,
// so a change to how UserSettings reads and writes cannot rename, drop or change a key unseen.
// A QRect is written as "rect x y w h", everything else as its text.
QMap<QString, QString> TestUserSettings::savedGroup()
{
  QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                     Constants::organizationName(), Constants::applicationName());
  settings.beginGroup(group);
  QMap<QString, QString> out;
  for (const QString& key : settings.allKeys())
  {
    const QVariant v = settings.value(key);
    if (v.typeId() == QMetaType::QRect)
    {
      const QRect r = v.toRect();
      out.insert(key, QStringLiteral("rect %1 %2 %3 %4").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height()));
    }
    else out.insert(key, v.toString());
  }
  return out;
}

// a file of an old version (only "loop", and the keys that are not read or not kept any more):
// what is read, and written back, for each key
void TestUserSettings::everyKeyAfterAnOldFile()
{
  writeVersionGroup({ { "skeleton", true }, { "bento_body", true }, { "fog", true },
                      { "main_window_width", 1234 }, { "main_window_height", 567 } });
  UserSettings::setWindowPlace(QStringLiteral("edit_curve_window"), QRect());
  UserSettings::readSettings();
  QCOMPARE(UserSettings::body(), QStringLiteral("max"));   // from the old bento_body
  QCOMPARE(UserSettings::mainWindowWidth(), 1234);
  QCOMPARE(UserSettings::mainWindowHeight(), 567);
  UserSettings::writeSettings();
  const QMap<QString, QString> want{
    { "body", "max" }, { "camera_habit", "pinglymotion" }, { "click_and_bend", "true" },
    { "dark_theme", "true" }, { "expert_mode", "false" }, { "floor_shadow", "true" },
    { "floor_translucency", "33" }, { "fog", "true" }, { "fog_on", "false" },
    { "hidden_joint_groups", "7" }, { "hide_joints_in_lists", "false" }, { "hint_card", "0" },
    { "joint_limits", "false" }, { "joint_more_options", "false" }, { "language", "system" },
    { "last_path", "" }, { "light_brightness", "50" }, { "light_shine", "50" },
    { "light_warmth", "50" }, { "loop", "true" }, { "main_window_geometry", "" },
    { "main_window_height", "567" }, { "main_window_width", "1234" },
    { "new_key_ease_in", "true" }, { "new_key_ease_out", "true" }, { "panel_layout", "" },
    { "panel_layout_beginner", "" }, { "panel_layout_script", "" }, { "panel_layout_version", "0" },
    { "protect_first_frame", "false" }, { "pull_limb_on_drag", "true" },
    { "scriptlab_follow_selection", "true" }, { "scriptlab_language", "lsl" },
    { "scriptlab_lua_switch", "false" }, { "scriptlab_parts", "" }, { "scriptlab_sized", "0" },
    { "scriptlab_subtabs", "" }, { "scriptlab_suggest_on_request", "false" },
    { "scriptlab_tips_closed", "" }, { "scriptlab_windows", "" }, { "show_floor", "true" },
    { "show_joint_dots", "true" }, { "show_rings", "true" }, { "text_size_percent", "100" },
    { "timeline_area", "all" }, { "timeline_changed_only", "true" }, { "tips_on", "true" },
    { "view_tool", "pick" }, { "view_tool_names", "true" }, { "welcome_seen", "false" } };
  const QMap<QString, QString> got = savedGroup();
  for (auto it = want.cbegin(); it != want.cend(); ++it)
    QVERIFY2(got.value(it.key(), QStringLiteral("<missing>")) == it.value(),
             qPrintable(it.key() + QStringLiteral(" = ") + got.value(it.key(), QStringLiteral("<missing>"))));
  QCOMPARE(got.keys(), want.keys());
}

// every key with a value that is not its default survives read and write unchanged
void TestUserSettings::everyKeyRoundTrips()
{
  const QMap<QString, QString> values{
    { "body", "max" }, { "camera_habit", "sl" }, { "click_and_bend", "false" },
    { "dark_theme", "false" }, { "expert_mode", "true" }, { "floor_shadow", "false" },
    { "floor_translucency", "80" }, { "fog_on", "true" }, { "hidden_joint_groups", "21" },
    { "hide_joints_in_lists", "true" }, { "hint_card", "12" }, { "joint_limits", "true" },
    { "joint_more_options", "true" }, { "language", "ja" }, { "last_path", "/tmp/some where" },
    { "light_brightness", "10" }, { "light_shine", "90" }, { "light_warmth", "0" },
    { "loop", "false" }, { "main_window_geometry", "geometry" }, { "new_key_ease_in", "false" },
    { "new_key_ease_out", "false" }, { "panel_layout", "expert" },
    { "panel_layout_beginner", "beginner" }, { "panel_layout_script", "script" },
    { "panel_layout_version", "9" }, { "protect_first_frame", "true" },
    { "pull_limb_on_drag", "false" }, { "scriptlab_follow_selection", "false" },
    { "scriptlab_language", "slua" }, { "scriptlab_lua_switch", "true" },
    { "scriptlab_parts", "a=open" }, { "scriptlab_sized", "3" }, { "scriptlab_subtabs", "sub" },
    { "scriptlab_suggest_on_request", "true" }, { "scriptlab_tips_closed", "prim,rlv" },
    { "scriptlab_windows", "win" }, { "show_floor", "false" }, { "show_joint_dots", "false" },
    { "show_rings", "false" }, { "text_size_percent", "175" }, { "timeline_area", "hands" },
    { "timeline_changed_only", "false" }, { "tips_on", "false" }, { "view_tool", "zoom" },
    { "view_tool_names", "false" }, { "welcome_seen", "true" },
    { "window_places/edit_curve_window", "rect -20 30 400 300" } };
  QVariantMap stored;
  for (auto it = values.cbegin(); it != values.cend(); ++it)
  {
    if (it.key().startsWith(QStringLiteral("window_places/"))) stored.insert(it.key(), QRect(-20, 30, 400, 300));
    else if (it.key().startsWith(QStringLiteral("panel_layout")) && it.key() != QStringLiteral("panel_layout_version"))
      stored.insert(it.key(), it.value().toUtf8());
    else if (it.key() == QStringLiteral("main_window_geometry")) stored.insert(it.key(), it.value().toUtf8());
    else stored.insert(it.key(), it.value());
  }
  writeVersionGroup(stored);
  UserSettings::readSettings();
  {
    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                       Constants::organizationName(), Constants::applicationName());
    settings.clear();
    settings.sync();
  }
  UserSettings::writeSettings();
  const QMap<QString, QString> got = savedGroup();
  for (auto it = values.cbegin(); it != values.cend(); ++it)
    QVERIFY2(got.value(it.key(), QStringLiteral("<missing>")) == it.value(),
             qPrintable(it.key() + QStringLiteral(" = ") + got.value(it.key(), QStringLiteral("<missing>"))));
  QCOMPARE(got.keys(), values.keys());
}

QTEST_MAIN(TestUserSettings)
#include "tst_usersettings.moc"
