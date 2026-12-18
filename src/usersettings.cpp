/***************************************************************************
 *   Copyright (C) 2006 by Zi Ree   *
 *   Zi Ree @ SecondLife   *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.             *
 ***************************************************************************/

#include "panellayout.h"
#include "settings.h"

#include "usersettings.h"

#include <QMap>
#include <QPointer>

#include <algorithm>
#include <utility>
#include <vector>

namespace
{
  // the values the program uses now; before the settings are read, these are the defaults
  struct Stored
  {
    bool loop = true;
    bool jointLimits = true;
    bool protectFirstFrame = true;
    bool darkTheme = true;
    QString body = QStringLiteral("ruth2");
    QString language = QStringLiteral("system");
    int lightBrightness = 50;
    int lightShine = 50;
    int lightWarmth = 50;
    bool floorShadow = true;
    int hiddenJointGroups = 7;   // JointGroups::DEFAULT_HIDDEN: wings, tail, hind limbs
    bool hideJointsInLists = false;
    bool tipsOn = true;
    QString scriptLabParts;
    QString scriptLabTipsClosed;
    bool scriptLabFollowSelection = true;
    QString scriptLabWindows;
    int scriptLabSized = 0;
    QString scriptLabSubTabs;
    bool pullLimbOnDrag = true;
    bool jointMoreOptions = false;
    bool welcomeSeen = false;
    int hintCard = 0;
    bool expertMode = false;
    bool suggestOnRequestOnly = false;
    bool luaSwitch = false;
    QString scriptLanguage = QStringLiteral("lsl");
    QMap<QString, QRect> windowPlaces;
    QString cameraHabit = QStringLiteral("pinglymotion");
    QString viewTool = QStringLiteral("pick");
    bool showFloor = true;
    bool showRings = true;
    bool viewToolNames = true;
    bool showJointDots = true;
    bool clickAndBend = true;
    QString timelineArea = QStringLiteral("all");
    bool timelineChangedOnly = true;
    int textSizePercent = 100;
    QByteArray panelLayout;
    QByteArray panelLayoutBeginner;
    QByteArray panelLayoutScript;
    int panelLayoutVersion = 0;
    QByteArray mainWindowGeometry;
    int mainWindowWidth = 0;    // retired keys, read only (docs/archive/PANELS_PLAN.md, section 7)
    int mainWindowHeight = 0;
    QString lastPath;
    // fog is off at the start (the project owner, 24 Nov 2026, 22:26: "Av som standard")
    bool fog = false;
    int floorTranslucency = 33;
    // a new key starts smooth, slow in and out (docs/DECISIONS.md, 24 Nov 2026)
    bool easeIn = true;
    bool easeOut = true;
  } stored;

  const QString UserSettingsGroup = QStringLiteral("user_settings");
  const QString VersionGroup = QStringLiteral("1.0");
  const QString WindowPlacesGroup = QStringLiteral("window_places");
  const QString BodyKey = QStringLiteral("body");
  const QString BentoBodyKey = QStringLiteral("bento_body");   // read from files of older versions
  const QString ExpertModeKey = QStringLiteral("expert_mode");
  const QString WelcomeSeenKey = QStringLiteral("welcome_seen");

  // The settings that are read and written the same way, each with its key in the file and the
  // value used when the key is missing (not always the default above: a file that has the group
  // but not joint_limits or protect_first_frame turns them off, as it always did). Reading goes
  // through the setter, so its rules (a range, a list of names) apply to stored values too.
  // "fog_on", "new_key_ease_in" and "new_key_ease_out" are new key names, so the "fog", "ease_in"
  // and "ease_out" that the old Settings window wrote for everybody do not decide any more.
  struct Switch { const char* key; bool missing; bool (*get)(); void (*set)(bool); };
  const Switch Switches[] = {
    { "loop", true, &UserSettings::loop, &UserSettings::setLoop },   // docs/UX_DECISIONS.md section 1
    { "joint_limits", false, &UserSettings::jointLimits, &UserSettings::setJointLimits },
    { "protect_first_frame", false, &UserSettings::protectFirstFrame, &UserSettings::setProtectFirstFrame },
    { "dark_theme", true, &UserSettings::darkTheme, &UserSettings::setDarkTheme },
    { "floor_shadow", true, &UserSettings::floorShadow, &UserSettings::setFloorShadow },
    { "hide_joints_in_lists", false, &UserSettings::hideJointsInLists, &UserSettings::setHideJointsInLists },
    { "tips_on", true, &UserSettings::tipsOn, &UserSettings::setTipsOn },
    { "scriptlab_follow_selection", true, &UserSettings::scriptLabFollowSelection, &UserSettings::setScriptLabFollowSelection },
    { "pull_limb_on_drag", true, &UserSettings::pullLimbOnDrag, &UserSettings::setPullLimbOnDrag },
    { "joint_more_options", false, &UserSettings::jointMoreOptions, &UserSettings::setJointMoreOptions },
    { "scriptlab_suggest_on_request", false, &UserSettings::suggestOnRequestOnly, &UserSettings::setSuggestOnRequestOnly },
    { "scriptlab_lua_switch", false, &UserSettings::luaSwitch, &UserSettings::setLuaSwitch },
    { "show_floor", true, &UserSettings::showFloor, &UserSettings::setShowFloor },
    { "show_rings", true, &UserSettings::showRings, &UserSettings::setShowRings },
    { "view_tool_names", true, &UserSettings::viewToolNames, &UserSettings::setViewToolNames },
    { "show_joint_dots", true, &UserSettings::showJointDots, &UserSettings::setShowJointDots },
    { "click_and_bend", true, &UserSettings::clickAndBend, &UserSettings::setClickAndBend },
    { "timeline_changed_only", true, &UserSettings::timelineChangedOnly, &UserSettings::setTimelineChangedOnly },
    { "fog_on", false, &UserSettings::fog, &UserSettings::setFog },
    { "new_key_ease_in", true, &UserSettings::easeIn, &UserSettings::setEaseIn },
    { "new_key_ease_out", true, &UserSettings::easeOut, &UserSettings::setEaseOut },
  };

  // a stored value that is not a whole number reads as 0, which each setter then cuts to its range
  struct Number { const char* key; int missing; int (*get)(); void (*set)(int); };
  const Number Numbers[] = {
    { "light_brightness", 50, &UserSettings::lightBrightness, &UserSettings::setLightBrightness },
    { "light_shine", 50, &UserSettings::lightShine, &UserSettings::setLightShine },
    { "light_warmth", 50, &UserSettings::lightWarmth, &UserSettings::setLightWarmth },
    { "hidden_joint_groups", 7, &UserSettings::hiddenJointGroups, &UserSettings::setHiddenJointGroups },
    { "scriptlab_sized", 0, &UserSettings::scriptLabSized, &UserSettings::setScriptLabSized },
    { "hint_card", 0, &UserSettings::hintCard, &UserSettings::setHintCard },
    { "text_size_percent", 100, &UserSettings::textSizePercent, &UserSettings::setTextSizePercent },
    { "floor_translucency", 33, &UserSettings::floorTranslucency, &UserSettings::setFloorTranslucency },
  };

  struct Text { const char* key; const char* missing; QString (*get)(); void (*set)(const QString&); };
  const Text Texts[] = {
    { "language", "system", &UserSettings::language, &UserSettings::setLanguage },
    { "scriptlab_parts", "", &UserSettings::scriptLabParts, &UserSettings::setScriptLabParts },
    { "scriptlab_tips_closed", "", &UserSettings::scriptLabTipsClosed, &UserSettings::setScriptLabTipsClosed },
    { "scriptlab_windows", "", &UserSettings::scriptLabWindows, &UserSettings::setScriptLabWindows },
    { "scriptlab_subtabs", "", &UserSettings::scriptLabSubTabs, &UserSettings::setScriptLabSubTabs },
    { "scriptlab_language", "lsl", &UserSettings::scriptLanguage, &UserSettings::setScriptLanguage },
    { "camera_habit", "pinglymotion", &UserSettings::cameraHabit, &UserSettings::setCameraHabit },
    { "view_tool", "pick", &UserSettings::viewTool, &UserSettings::setViewTool },
    { "timeline_area", "all", &UserSettings::timelineArea, &UserSettings::setTimelineArea },
    { "last_path", "", &UserSettings::lastPath, &UserSettings::setLastPath },
  };

  // the panel layouts and the window geometry (QMainWindow::saveState and saveGeometry)
  struct Bytes { const char* key; QByteArray (*get)(); void (*set)(const QByteArray&); };
  const Bytes ByteSettings[] = {
    { PanelLayout::SettingLayout, &UserSettings::panelLayout, &UserSettings::setPanelLayout },
    { PanelLayout::SettingLayoutBeginner, &UserSettings::panelLayoutBeginner, &UserSettings::setPanelLayoutBeginner },
    { PanelLayout::SettingLayoutScript, &UserSettings::panelLayoutScript, &UserSettings::setPanelLayoutScript },
    { PanelLayout::SettingWindowGeometry, &UserSettings::mainWindowGeometry, &UserSettings::setMainWindowGeometry },
  };

  // only true or 1 count; anything else is false
  bool strictlyTrue(Settings& settings, const QString& key)
  {
    const QString text = settings.value(key, false).toString();
    return text.toLower() == QLatin1String("true") || text == QLatin1String("1");
  }

  // the watchers of a setting; a watcher whose context is gone is dropped before each call
  template <class... Args>
  using Watchers = std::vector<std::pair<QPointer<QObject>, std::function<void(Args...)>>>;

  template <class... Args>
  void tell(Watchers<Args...>& watchers, Args... args)
  {
    watchers.erase(std::remove_if(watchers.begin(), watchers.end(),
                                  [](const auto& w) { return w.first.isNull(); }), watchers.end());
    // a copy: a watcher may add another one
    const auto now = watchers;
    for (const auto& w : now)
      if (w.first && w.second) w.second(args...);
  }

  Watchers<bool> expertWatchers;
  Watchers<> scriptEditorWatchers;
}

void UserSettings::setLoop(bool on)                  { stored.loop = on; }
bool UserSettings::loop()                            { return stored.loop; }
void UserSettings::setJointLimits(bool on)           { stored.jointLimits = on; }
bool UserSettings::jointLimits()                     { return stored.jointLimits; }
void UserSettings::setProtectFirstFrame(bool on)     { stored.protectFirstFrame = on; }
bool UserSettings::protectFirstFrame()               { return stored.protectFirstFrame; }
void UserSettings::setDarkTheme(bool on)             { stored.darkTheme = on; }
bool UserSettings::darkTheme()                       { return stored.darkTheme; }
void UserSettings::setBody(const QString& value)     { stored.body = (value == "max") ? value : QString("ruth2"); }
QString UserSettings::body()                         { return stored.body; }
void UserSettings::setLanguage(const QString& value)
{
  const QString code = value.trimmed();
  stored.language = code.isEmpty() ? QString("system") : code;
}
QString UserSettings::language()                     { return stored.language; }
void UserSettings::setLightBrightness(int value)     { stored.lightBrightness = qBound(0, value, 100); }
int UserSettings::lightBrightness()                  { return stored.lightBrightness; }
void UserSettings::setLightShine(int value)          { stored.lightShine = qBound(0, value, 100); }
int UserSettings::lightShine()                       { return stored.lightShine; }
void UserSettings::setLightWarmth(int value)         { stored.lightWarmth = qBound(0, value, 100); }
int UserSettings::lightWarmth()                      { return stored.lightWarmth; }
void UserSettings::setFloorShadow(bool on)           { stored.floorShadow = on; }
bool UserSettings::floorShadow()                     { return stored.floorShadow; }
void UserSettings::setHiddenJointGroups(int groups)  { stored.hiddenJointGroups = groups & 31; }
int UserSettings::hiddenJointGroups()                { return stored.hiddenJointGroups; }
void UserSettings::setHideJointsInLists(bool on)     { stored.hideJointsInLists = on; }
bool UserSettings::hideJointsInLists()               { return stored.hideJointsInLists; }
void UserSettings::setTipsOn(bool on)                { stored.tipsOn = on; }
bool UserSettings::tipsOn()                          { return stored.tipsOn; }
void UserSettings::setScriptLabParts(const QString& value)      { stored.scriptLabParts = value.left(1000); }
QString UserSettings::scriptLabParts()                          { return stored.scriptLabParts; }
void UserSettings::setScriptLabTipsClosed(const QString& value) { stored.scriptLabTipsClosed = value.left(1000); }
QString UserSettings::scriptLabTipsClosed()                     { return stored.scriptLabTipsClosed; }
void UserSettings::setScriptLabFollowSelection(bool on)         { stored.scriptLabFollowSelection = on; }
bool UserSettings::scriptLabFollowSelection()                   { return stored.scriptLabFollowSelection; }
void UserSettings::setScriptLabWindows(const QString& value)    { stored.scriptLabWindows = value.left(1000); }
QString UserSettings::scriptLabWindows()                        { return stored.scriptLabWindows; }
void UserSettings::setScriptLabSized(int flags)                 { stored.scriptLabSized = flags & 3; }
int UserSettings::scriptLabSized()                              { return stored.scriptLabSized; }
void UserSettings::setScriptLabSubTabs(const QString& value)    { stored.scriptLabSubTabs = value.left(1000); }
QString UserSettings::scriptLabSubTabs()                        { return stored.scriptLabSubTabs; }
void UserSettings::setPullLimbOnDrag(bool on)        { stored.pullLimbOnDrag = on; }
bool UserSettings::pullLimbOnDrag()                  { return stored.pullLimbOnDrag; }
void UserSettings::setJointMoreOptions(bool open)    { stored.jointMoreOptions = open; }
bool UserSettings::jointMoreOptions()                { return stored.jointMoreOptions; }

void UserSettings::setExpertMode(bool on)
{
  if (stored.expertMode == on) return;
  stored.expertMode = on;
  tell(expertWatchers, on);
}
bool UserSettings::expertMode()                      { return stored.expertMode; }

void UserSettings::watchExpertMode(QObject* context, std::function<void(bool)> changed)
{
  if (!context || !changed) return;
  expertWatchers.emplace_back(QPointer<QObject>(context), std::move(changed));
}

void UserSettings::setSuggestOnRequestOnly(bool on)
{
  if (stored.suggestOnRequestOnly == on) return;
  stored.suggestOnRequestOnly = on;
  tell(scriptEditorWatchers);
}
bool UserSettings::suggestOnRequestOnly()            { return stored.suggestOnRequestOnly; }

void UserSettings::setLuaSwitch(bool on)
{
  if (stored.luaSwitch == on) return;
  stored.luaSwitch = on;
  tell(scriptEditorWatchers);
}
bool UserSettings::luaSwitch()                       { return stored.luaSwitch; }

void UserSettings::setScriptLanguage(const QString& language)
{
  const QString value = language == QLatin1String("slua") ? QStringLiteral("slua") : QStringLiteral("lsl");
  if (stored.scriptLanguage == value) return;
  stored.scriptLanguage = value;
  tell(scriptEditorWatchers);
}
QString UserSettings::scriptLanguage()               { return stored.scriptLanguage; }

void UserSettings::watchScriptEditor(QObject* context, std::function<void()> changed)
{
  if (!context || !changed) return;
  scriptEditorWatchers.emplace_back(QPointer<QObject>(context), std::move(changed));
}

void UserSettings::setWindowPlace(const QString& name, const QRect& place)
{
  if (name.isEmpty()) return;
  if (place.isValid()) stored.windowPlaces.insert(name, place);
  else stored.windowPlaces.remove(name);
}
QRect UserSettings::windowPlace(const QString& name) { return stored.windowPlaces.value(name); }
void UserSettings::setWelcomeSeen(bool seen)         { stored.welcomeSeen = seen; }
bool UserSettings::welcomeSeen()                     { return stored.welcomeSeen; }
void UserSettings::setHintCard(int index)            { stored.hintCard = std::clamp(index, 0, 99); }
int UserSettings::hintCard()                         { return stored.hintCard; }
QStringList UserSettings::cameraHabits()
{
  return { QStringLiteral("pinglymotion"), QStringLiteral("maya"), QStringLiteral("blender"), QStringLiteral("sl") };
}
void UserSettings::setCameraHabit(const QString& value)
{
  stored.cameraHabit = cameraHabits().contains(value) ? value : QString("pinglymotion");
}
QString UserSettings::cameraHabit()                  { return stored.cameraHabit; }
QStringList UserSettings::viewTools()                { return {"pick", "orbit", "pan", "zoom"}; }
void UserSettings::setViewTool(const QString& value) { stored.viewTool = viewTools().contains(value) ? value : QString("pick"); }
QString UserSettings::viewTool()                     { return stored.viewTool; }
void UserSettings::setShowFloor(bool on)             { stored.showFloor = on; }
bool UserSettings::showFloor()                       { return stored.showFloor; }
void UserSettings::setShowRings(bool on)             { stored.showRings = on; }
bool UserSettings::showRings()                       { return stored.showRings; }
void UserSettings::setViewToolNames(bool on)         { stored.viewToolNames = on; }
bool UserSettings::viewToolNames()                   { return stored.viewToolNames; }
void UserSettings::setShowJointDots(bool on)         { stored.showJointDots = on; }
bool UserSettings::showJointDots()                   { return stored.showJointDots; }
void UserSettings::setClickAndBend(bool on)          { stored.clickAndBend = on; }
bool UserSettings::clickAndBend()                    { return stored.clickAndBend; }
QStringList UserSettings::timelineAreas()            { return {"all", "body", "face", "hands", "other"}; }
void UserSettings::setTimelineArea(const QString& value)
{
  stored.timelineArea = timelineAreas().contains(value) ? value : QString("all");
}
QString UserSettings::timelineArea()                 { return stored.timelineArea; }
void UserSettings::setTimelineChangedOnly(bool on)   { stored.timelineChangedOnly = on; }
bool UserSettings::timelineChangedOnly()             { return stored.timelineChangedOnly; }
void UserSettings::setTextSizePercent(int value)     { stored.textSizePercent = qBound(100, value, 200); }
int UserSettings::textSizePercent()                  { return stored.textSizePercent; }
void UserSettings::setPanelLayout(const QByteArray& state)         { stored.panelLayout = state; }
QByteArray UserSettings::panelLayout()                             { return stored.panelLayout; }
void UserSettings::setPanelLayoutVersion(int value)                { stored.panelLayoutVersion = value; }
int UserSettings::panelLayoutVersion()                             { return stored.panelLayoutVersion; }
void UserSettings::setPanelLayoutBeginner(const QByteArray& state) { stored.panelLayoutBeginner = state; }
QByteArray UserSettings::panelLayoutBeginner()                     { return stored.panelLayoutBeginner; }
void UserSettings::setPanelLayoutScript(const QByteArray& state)   { stored.panelLayoutScript = state; }
QByteArray UserSettings::panelLayoutScript()                       { return stored.panelLayoutScript; }
void UserSettings::setMainWindowGeometry(const QByteArray& value)  { stored.mainWindowGeometry = value; }
QByteArray UserSettings::mainWindowGeometry()                      { return stored.mainWindowGeometry; }
int UserSettings::mainWindowWidth()                  { return stored.mainWindowWidth; }
int UserSettings::mainWindowHeight()                 { return stored.mainWindowHeight; }
void UserSettings::setLastPath(const QString& value) { stored.lastPath = value; }
QString UserSettings::lastPath()                     { return stored.lastPath; }
void UserSettings::setFog(bool on)                   { stored.fog = on; }
bool UserSettings::fog()                             { return stored.fog; }
void UserSettings::setFloorTranslucency(int value)   { stored.floorTranslucency = value; }
int UserSettings::floorTranslucency()                { return stored.floorTranslucency; }
void UserSettings::setEaseIn(bool on)                { stored.easeIn = on; }
bool UserSettings::easeIn()                          { return stored.easeIn; }
void UserSettings::setEaseOut(bool on)               { stored.easeOut = on; }
bool UserSettings::easeOut()                         { return stored.easeOut; }

void UserSettings::readSettings()
{
  Settings settings;
  settings.beginGroup(UserSettingsGroup);
  if (!settings.childGroups().contains(VersionGroup, Qt::CaseInsensitive)) return;
  settings.beginGroup(VersionGroup);

  for (const Switch& s : Switches) s.set(settings.value(s.key, s.missing).toBool());
  for (const Number& n : Numbers) n.set(settings.value(n.key, n.missing).toInt());
  for (const Text& t : Texts) t.set(settings.value(t.key, t.missing).toString());
  for (const Bytes& b : ByteSettings) b.set(settings.value(b.key).toByteArray());
  setPanelLayoutVersion(settings.value(PanelLayout::SettingLayoutVersion, 0).toInt());

  // older versions saved only "Bento body (Max)" on or off
  if (settings.contains(BodyKey))
    setBody(settings.value(BodyKey).toString());
  else
    setBody(settings.value(BentoBodyKey, false).toBool() ? "max" : "ruth2");
  setExpertMode(strictlyTrue(settings, ExpertModeKey));   // anything else gives Beginner mode
  setWelcomeSeen(strictlyTrue(settings, WelcomeSeenKey)); // anything else: the card was not answered yet

  // the places of separate windows (UX phase 5); anything that is not a usable rect is left out
  stored.windowPlaces.clear();
  settings.beginGroup(WindowPlacesGroup);
  for (const QString& name : settings.childKeys())
  {
    const QRect place = settings.value(name).toRect();
    if (place.isValid() && place.width() <= 100000 && place.height() <= 100000) stored.windowPlaces.insert(name, place);
  }
  settings.endGroup();

  // the old width and height: read once, used only while main_window_geometry is empty;
  // the old window_state (with the Properties panel) is not read any more
  stored.mainWindowWidth = settings.value(PanelLayout::LegacyWidth, 0).toInt();
  stored.mainWindowHeight = settings.value(PanelLayout::LegacyHeight, 0).toInt();
}

void UserSettings::writeSettings()
{
  Settings settings;
  settings.beginGroup(UserSettingsGroup);
  settings.beginGroup(VersionGroup);

  for (const Switch& s : Switches) settings.setValue(s.key, s.get());
  for (const Number& n : Numbers) settings.setValue(n.key, n.get());
  for (const Text& t : Texts) settings.setValue(t.key, t.get());
  for (const Bytes& b : ByteSettings) settings.setValue(b.key, b.get());
  settings.setValue(PanelLayout::SettingLayoutVersion, panelLayoutVersion());
  settings.setValue(BodyKey, body());
  settings.setValue(ExpertModeKey, expertMode());
  settings.setValue(WelcomeSeenKey, welcomeSeen());

  settings.remove(WindowPlacesGroup);
  settings.beginGroup(WindowPlacesGroup);
  for (auto it = stored.windowPlaces.cbegin(); it != stored.windowPlaces.cend(); ++it)
    settings.setValue(it.key(), it.value());
  settings.endGroup();

  // retired keys: Options > Show skeleton is View > Joint dots now (UX job U2), and bento_body
  // became body. main_window_width and main_window_height are read once above and never written
  // again (docs/archive/PANELS_PLAN.md, section 7)
  settings.remove(QStringLiteral("skeleton"));
  settings.remove(BentoBodyKey);
}
