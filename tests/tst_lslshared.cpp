/*
 * PinglyMotion - tests for one shared world in the Script Lab sandbox (WP-08 task 29; code review of 8 Dec 2026, A1-A10).
 *
 * Several scripts in one object, several objects worn by one avatar, and several objects in one region must see the same
 * health, the same sky and the same parcel; damage must not get lost when a script changes state or resets; and wrong uses
 * of the damage functions must show the error Second Life shows on DEBUG_CHANNEL, so a "no_errors" test fails.
 *
 * Sources for what Second Life does (read 8 Dec 2026): the Second Life wiki pages llDamage, llAdjustDamage, llGetHealth,
 * PRIM_HEALTH, OBJECT_HEALTH, llDerezObject and the combat guide "Damageable Objects" (objects start with 0 health, llDamage
 * never changes an object's health, only an avatar's; no death for objects). Where the wiki says nothing, the test names the
 * sandbox's choice: those lines are guesses, not measured in Second Life.
 *
 * WP-08 task 30 (9 Dec 2026): healing with negative damage, several hits in one on_damage, the avatar's health coming back
 * (restore_health) and growing again (health_regen_rate), and the attach order; sources: the combat guide "LSL Combat2" and
 * the wiki pages llDamage, on_damage, on_death and llGetAttachedListFiltered (read 9 Dec 2026).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QJsonArray>
#include <QJsonDocument>
#include <QTest>

#include "scriptlab/lsl/control.h"

using namespace lsl;

class LslSharedTest : public QObject
{
  Q_OBJECT

  private slots:
    void twoScriptsOneObjectShareTheDamage();
    void twoAttachmentsShareTheAvatar();
    void avatarDiesOnceForAllAttachments();
    void oneHealthWhicheverWayAsked();
    void damageSurvivesAStateChange();
    void damageSurvivesAReset();
    void adjustDamageOutsideOnDamageIsAnError();
    void damageThrottle();
    void throttleSkipsOwnWearer();
    void skySharedByObjects();
    void gameControlShared();
    void derezFromAnotherScriptOfTheObject();
    void upperCaseKeysFindTheAvatar();
    void damageableSensor();
    // WP-08 task 30 (the rest of the code review of 8 Dec 2026)
    void negativeDamageHeals();
    void severalHitsInOneOnDamage();
    void avatarComesBackAfterDeath();
    void avatarRegainsHealth();
    void attachedListInAttachOrder();

  private:
    static QJsonObject runObjects(const QJsonArray& objects, double seconds = 2, const QJsonArray& inputs = QJsonArray());
    static QMap<QString, QStringList> said(const QJsonObject& answer);
    static QStringList debugTexts(const QJsonObject& answer);
};

QJsonObject LslSharedTest::runObjects(const QJsonArray& objects, double seconds, const QJsonArray& inputs)
{
  QJsonObject request{{"command", "lsl_run"}, {"seconds", seconds}, {"objects", objects}};
  if (!inputs.isEmpty()) request["inputs"] = inputs;
  return Control::run(request);
}

// what each object said with llOwnerSay, by object name ("Name/script" when the object has several scripts)
QMap<QString, QStringList> LslSharedTest::said(const QJsonObject& answer)
{
  QMap<QString, QStringList> out;
  if (!answer["ok"].toBool())
  {
    QString why = answer["error"].toString();
    for (const QJsonValue& e : answer["errors"].toArray()) why += " | " + e.toObject()["message"].toString();
    out["NOT OK"] << why;
    return out;
  }
  for (const QJsonValue& v : answer["log"].toArray())
  {
    const QJsonObject e = v.toObject();
    const QString type = e["type"].toString();
    if (type == "owner_say") out[e["object"].toString()] << e["text"].toString();
    else if (type == "error" || type == "limit") out["STOPPED"] << e["message"].toString();
  }
  return out;
}

QStringList LslSharedTest::debugTexts(const QJsonObject& answer)
{
  QStringList out;
  for (const QJsonValue& v : answer["log"].toArray())
    if (v.toObject()["type"].toString() == "debug") out << v.toObject()["text"].toString();
  return out;
}

static const char* const TARGET = "aaaaaaaa-0000-4000-8000-0000000000a2";

// a gun: one llDamage on the target at 0.5 s, then at 1 s it says what llGetHealth answers for the target
static QString gun(const QString& target, double amount)
{
  return QString(R"lsl(integer n;
    default { state_entry() { llSetTimerEvent(0.5); }
      timer() { if (++n == 1) llDamage(%1, %2, 0); else { llOwnerSay("gun sees " + (string)llGetHealth(%1)); llSetTimerEvent(0.0); } } })lsl")
      .arg(target, QString::number(amount));
}

// A1: one object, two scripts. The shield turns the damage down to 0 in on_damage; the plain one has no on_damage. The object
// gets one damage: both scripts get one final_damage with the same (adjusted) damage, and all three scripts read the same
// health. An object's health is its PRIM_HEALTH (wiki: llDamage does not change it), here set to 100 by the shield.
void LslSharedTest::twoScriptsOneObjectShareTheDamage()
{
  const QString shield = R"lsl(default { state_entry() { llSetPrimitiveParams([PRIM_HEALTH, 100.0]); }
    on_damage(integer n) { llAdjustDamage(0, 0.0); }
    final_damage(integer n) { llOwnerSay("shield final " + llList2CSV(llDetectedDamage(0)) + " health " + (string)llGetHealth(llGetKey())); } })lsl";
  const QString plain = R"lsl(default { final_damage(integer n) { llOwnerSay("plain final " + llList2CSV(llDetectedDamage(0)) + " health " + (string)llGetHealth(llGetKey())); } })lsl";
  const QJsonObject a = runObjects(QJsonArray{
      QJsonObject{{"name", "Gun"}, {"source", gun(QString("\"%1\"").arg(TARGET), 30)}},
      QJsonObject{{"name", "Target"}, {"key", TARGET}, {"scripts", QJsonArray{QJsonObject{{"name", "shield"}, {"source", shield}},
                                                                                  QJsonObject{{"name", "plain"}, {"source", plain}}}}}});
  const QMap<QString, QStringList> s = said(a);
  QCOMPARE(s.value("NOT OK"), QStringList());
  QStringList target = s.value("Target");
  target.sort();
  QCOMPARE(target, QStringList({"plain final 0.000000, 0, 30.000000 health 100.000000", "shield final 0.000000, 0, 30.000000 health 100.000000"}));
  QCOMPARE(s.value("Gun"), QStringList({"gun sees 100.000000"}));
}

// A2: an avatar wears armour (turns damage down to 0) and a HUD. The avatar takes one damage: nobody dies, all read 100.
void LslSharedTest::twoAttachmentsShareTheAvatar()
{
  const QString armor = R"lsl(default { on_damage(integer n) { llAdjustDamage(0, 0.0); }
    final_damage(integer n) { llOwnerSay("armor " + (string)llGetHealth(llGetOwner())); }
    on_death() { llOwnerSay("armor dead"); } })lsl";
  const QString hud = R"lsl(default { final_damage(integer n) { llOwnerSay("hud " + (string)llGetHealth(llGetOwner())); }
    on_death() { llOwnerSay("hud dead"); } })lsl";
  const QJsonObject a = runObjects(QJsonArray{
      QJsonObject{{"name", "Gun"}, {"source", gun("llGetOwner()", 200)}},
      QJsonObject{{"name", "Armor"}, {"attached", 2}, {"source", armor}},
      QJsonObject{{"name", "Hud"}, {"attached", 35}, {"source", hud}}});
  const QMap<QString, QStringList> s = said(a);
  QCOMPARE(s.value("NOT OK"), QStringList());
  QCOMPARE(s.value("Armor"), QStringList({"armor 100.000000"}));
  QCOMPARE(s.value("Hud"), QStringList({"hud 100.000000"}));
  QCOMPARE(s.value("Gun"), QStringList({"gun sees 100.000000"}));
}

// A2: without armour the same shot kills the avatar once: every attachment gets on_death, and all read 0
void LslSharedTest::avatarDiesOnceForAllAttachments()
{
  const QString worn = R"lsl(default { final_damage(integer n) { llOwnerSay("final " + (string)llGetHealth(llGetOwner())); }
    on_death() { llOwnerSay("dead"); } })lsl";
  const QJsonObject a = runObjects(QJsonArray{
      QJsonObject{{"name", "Gun"}, {"source", gun("llGetOwner()", 200)}},
      QJsonObject{{"name", "Hat"}, {"attached", 2}, {"source", worn}},
      QJsonObject{{"name", "Hud"}, {"attached", 35}, {"source", worn}}});
  const QMap<QString, QStringList> s = said(a);
  QCOMPARE(s.value("NOT OK"), QStringList());
  QCOMPARE(s.value("Hat"), QStringList({"final 0.000000", "dead"}));
  QCOMPARE(s.value("Hud"), QStringList({"final 0.000000", "dead"}));
  QCOMPARE(s.value("Gun"), QStringList({"gun sees 0.000000"}));
}

// A3: llGetHealth, PRIM_HEALTH and OBJECT_HEALTH give one value for an object; llDamage does not change it (the wiki);
// for an avatar llGetHealth and OBJECT_HEALTH give the avatar's health (OBJECT_HEALTH of an avatar: the sandbox's choice)
void LslSharedTest::oneHealthWhicheverWayAsked()
{
  const QString src = R"lsl(show(string when) {
      llOwnerSay(when + " " + (string)llGetHealth(llGetKey()) + " " + (string)llList2Float(llGetPrimitiveParams([PRIM_HEALTH]), 0) + " "
                 + (string)llList2Float(llGetObjectDetails(llGetKey(), [OBJECT_HEALTH]), 0));
    }
    default { state_entry() { show("start"); llSetPrimitiveParams([PRIM_HEALTH, 50.0]); show("set"); llDamage(llGetKey(), 25.0, 0); }
      final_damage(integer n) { show("hit");
        llDamage(llGetOwner(), 30.0, 0);
        llOwnerSay("avatar " + (string)llGetHealth(llGetOwner()) + " " + (string)llList2Float(llGetObjectDetails(llGetOwner(), [OBJECT_HEALTH]), 0)); } })lsl";
  const QJsonObject a = runObjects(QJsonArray{QJsonObject{{"name", "Box"}, {"source", src}}});
  QCOMPARE(said(a).value("Box"), QStringList({"start 0.000000 0.000000 0.000000", "set 50.000000 50.000000 50.000000",
                                              "hit 50.000000 50.000000 50.000000", "avatar 70.000000 70.000000"}));
}

// A4: a touch at 0.5 s makes the worn script change state; a damage input comes at the same moment and is still waiting in the
// queue (its on_damage is dropped with the state change). The simulator applies the damage anyway (the wiki: on_damage runs
// before the damage is applied; the state of the script does not stop it).
void LslSharedTest::damageSurvivesAStateChange()
{
  const QString src = R"lsl(default { touch_start(integer n) { state other; } on_damage(integer n) { llOwnerSay("on_damage"); } }
    state other { state_entry() { llSetTimerEvent(0.5); } timer() { llSetTimerEvent(0.0); llOwnerSay("health " + (string)llGetHealth(llGetOwner())); } })lsl";
  const QJsonObject a = runObjects(QJsonArray{QJsonObject{{"name", "Worn"}, {"attached", 2}, {"source", src}}}, 2,
                                   QJsonArray{QJsonObject{{"at", 0.5}, {"type", "touch"}, {"object", "Worn"}},
                                              QJsonObject{{"at", 0.5}, {"type", "damage"}, {"object", "Worn"}, {"damage", 40}}});
  // 60 plus half a second of health_regen_rate (WP-08 task 30)
  QCOMPARE(said(a).value("Worn"), QStringList({"health 60.083330"}));
}

// A4: on_damage resets the script: the damage (as adjusted before the reset) is still applied
void LslSharedTest::damageSurvivesAReset()
{
  const QString src = R"lsl(integer started;
    default { state_entry() { llOwnerSay("health " + (string)llGetHealth(llGetOwner())); }
      on_damage(integer n) { llAdjustDamage(0, 15.0); llResetScript(); } })lsl";
  const QJsonObject a = runObjects(QJsonArray{QJsonObject{{"name", "Worn"}, {"attached", 2}, {"source", src}}}, 2,
                                   QJsonArray{QJsonObject{{"at", 0.5}, {"type", "damage"}, {"object", "Worn"}, {"damage", 40}}});
  QCOMPARE(said(a).value("Worn"), QStringList({"health 100.000000", "health 85.000000"}));
}

// A5: llAdjustDamage outside on_damage shouts an error on DEBUG_CHANNEL (the wiki) and changes nothing
void LslSharedTest::adjustDamageOutsideOnDamageIsAnError()
{
  const QString src = R"lsl(default { state_entry() { llAdjustDamage(0, 0.0); llDamage(llGetOwner(), 10.0, 0); }
    final_damage(integer n) { llAdjustDamage(0, 0.0); llOwnerSay((string)llGetHealth(llGetOwner())); } })lsl";
  const QJsonObject a = runObjects(QJsonArray{QJsonObject{{"name", "Worn"}, {"attached", 2}, {"source", src}}});
  QCOMPARE(said(a).value("Worn"), QStringList({"90.000000"}));
  const QStringList debug = debugTexts(a);
  QCOMPARE(debug.size(), 2);
  QVERIFY2(debug[0].contains("llAdjustDamage") && debug[0].contains("on_damage"), qPrintable(debug.join(" | ")));
}

// A6: at most 10 llDamage calls in 30 seconds per receiver (the wiki); the rest shout an error on DEBUG_CHANNEL and do nothing.
// 31 s later the receiver can be damaged again.
void LslSharedTest::damageThrottle()
{
  const QString gunSrc = QString(R"lsl(integer i;
    default { state_entry() { for (i = 0; i < 15; ++i) llDamage("%1", 1.0, 0); llSetTimerEvent(31.0); }
      timer() { llSetTimerEvent(0.0); llDamage("%1", 1.0, 0); } })lsl").arg(TARGET);
  const QString target = R"lsl(integer hits; default { final_damage(integer n) { llOwnerSay("hit " + (string)(++hits)); } })lsl";
  const QJsonObject a = runObjects(QJsonArray{QJsonObject{{"name", "Gun"}, {"source", gunSrc}},
                                              QJsonObject{{"name", "Target"}, {"key", TARGET}, {"source", target}}}, 33);
  const QStringList hits = said(a).value("Target");
  QCOMPARE(hits.size(), 11);
  QCOMPARE(hits.last(), QString("hit 11"));
  const QStringList debug = debugTexts(a);
  QCOMPARE(debug.size(), 5);
  QVERIFY2(debug[0].startsWith("llDamage"), qPrintable(debug[0]));
}

// A6: the throttle does not count a worn object hurting its own wearer (the wiki)
void LslSharedTest::throttleSkipsOwnWearer()
{
  const QString src = R"lsl(integer i;
    default { state_entry() { for (i = 0; i < 12; ++i) llDamage(llGetOwner(), 1.0, 0); llOwnerSay((string)llGetHealth(llGetOwner())); } })lsl";
  const QJsonObject a = runObjects(QJsonArray{QJsonObject{{"name", "Worn"}, {"attached", 2}, {"source", src}}});
  QCOMPARE(said(a).value("Worn"), QStringList({"88.000000"}));
  QCOMPARE(debugTexts(a), QStringList());
}

// A7: the sky of the region is one: what object A sets, object B reads (and a second script of A too)
void LslSharedTest::skySharedByObjects()
{
  const QString setter = R"lsl(default { state_entry() { llSetEnvironment(ZERO_VECTOR, [SKY_GAMMA, 2.5]); } })lsl";
  const QString reader = R"lsl(default { state_entry() { llSetTimerEvent(0.5); }
    timer() { llSetTimerEvent(0.0); llOwnerSay(llList2CSV(llGetEnvironment(ZERO_VECTOR, [SKY_GAMMA]))); } })lsl";
  const QJsonObject a = runObjects(QJsonArray{
      QJsonObject{{"name", "A"}, {"scripts", QJsonArray{QJsonObject{{"name", "set"}, {"source", setter}}, QJsonObject{{"name", "read"}, {"source", reader}}}}},
      QJsonObject{{"name", "B"}, {"source", reader}}});
  const QMap<QString, QStringList> s = said(a);
  QCOMPARE(s.value("A"), QStringList({"2.500000"}));
  QCOMPARE(s.value("B"), QStringList({"2.500000"}));
}

// A7: the game controller state of an avatar is one: a HUD gets the input, a second worn object reads the same state
void LslSharedTest::gameControlShared()
{
  const QString hud = R"lsl(default { game_control(key id, integer b, list axes) { } })lsl";
  const QString reader = R"lsl(default { state_entry() { llSetTimerEvent(0.5); }
    timer() { llSetTimerEvent(0.0); llOwnerSay((string)llGetGameControlModeButtons(llGetOwner())); } })lsl";
  const QJsonObject a = runObjects(QJsonArray{QJsonObject{{"name", "Hud"}, {"attached", 35}, {"source", hud}},
                                              QJsonObject{{"name", "Hat"}, {"attached", 2}, {"source", reader}}}, 2,
      QJsonArray{QJsonObject{{"at", 0.2}, {"type", "game_control"}, {"object", "Hud"}, {"mode", 1}, {"buttons", 3}, {"axes", QJsonArray{0, 0, 0, 0, 0, 0}}}});
  QCOMPARE(said(a).value("Hat"), QStringList({"3"}));
}

// llDerezObject: the wiki says the object's rezzer must be the object hosting the script, so a second script of the same
// object may derez what the first one rezzed
void LslSharedTest::derezFromAnotherScriptOfTheObject()
{
  const QString rezzer = R"lsl(default { state_entry() { llRezObject("Ball", llGetPos() + <0, 0, 1>, ZERO_VECTOR, ZERO_ROTATION, 0); }
    object_rez(key id) { llMessageLinked(LINK_THIS, 0, "", id); } })lsl";
  const QString remover = R"lsl(default { link_message(integer s, integer n, string m, key id) { llOwnerSay("derez " + (string)llDerezObject(id, DEREZ_DIE)); } })lsl";
  const QJsonObject a = Control::run(QJsonObject{{"command", "lsl_run"}, {"seconds", 2},
      {"objects", QJsonArray{QJsonObject{{"name", "Rezzer"},
                                         {"scripts", QJsonArray{QJsonObject{{"name", "rez"}, {"source", rezzer}}, QJsonObject{{"name", "remove"}, {"source", remover}}}},
                                         {"inventory", QJsonArray{QJsonObject{{"name", "Ball"}, {"type", "object"},
                                                                              {"scripts", QJsonArray{QJsonObject{{"name", "s"}, {"source", "default { state_entry() { } }"}}}}}}}}}}});
  QCOMPARE(said(a).value("Rezzer"), QStringList({"derez 1"}));
}

// A8: a key in capital letters is the same avatar (Second Life reads keys as UUIDs; not measured there)
void LslSharedTest::upperCaseKeysFindTheAvatar()
{
  const QString src = R"lsl(default { state_entry() { key up = (key)llToUpper((string)llGetOwner());
      llOwnerSay(llList2CSV(llGetAttachedList(up)));
      llOwnerSay((string)llGetAgentSize(up));
      llDamage(up, 10.0, 0);
      llOwnerSay((string)llGetHealth(llGetOwner()) + " " + (string)llGetHealth(up)); } })lsl";
  const QJsonObject a = runObjects(QJsonArray{QJsonObject{{"name", "Hat"}, {"key", TARGET}, {"attached", 2}, {"source", src}}});
  QCOMPARE(said(a).value("Hat"), QStringList({TARGET, "<0.45000, 0.60000, 1.80000>", "90.000000 90.000000"}));
}

// A10: DAMAGEABLE (0x20) finds an object with a script that has on_damage or final_damage (the lsl-definitions)
void LslSharedTest::damageableSensor()
{
  const QString seeker = R"lsl(default { state_entry() { llSensor("", NULL_KEY, DAMAGEABLE, 20.0, PI); }
    sensor(integer n) { integer i; for (i = 0; i < n; ++i) llOwnerSay(llDetectedName(i) + " " + (string)(llDetectedType(i) & DAMAGEABLE)); }
    no_sensor() { llOwnerSay("none"); } })lsl";
  const QJsonObject a = runObjects(QJsonArray{
      QJsonObject{{"name", "Seeker"}, {"source", seeker}},
      QJsonObject{{"name", "Shield"}, {"position", QJsonArray{130, 128, 20}}, {"source", "default { on_damage(integer n) { } }"}},
      QJsonObject{{"name", "Plain"}, {"position", QJsonArray{131, 128, 20}}, {"source", "default { state_entry() { } }"}}});
  QStringList got = said(a).value("Seeker");
  QVERIFY2(got.contains("Shield 32"), qPrintable(got.join(" | ")));
  QVERIFY2(!got.join(" ").contains("Plain"), qPrintable(got.join(" | ")));
}

// task 30: negative damage heals an avatar (the wiki, llDamage: "Negative damage can be used to heal instead"), never above
// 100, and healing is not counted by the throttle (the wiki: the throttle is skipped when the damage is negative)
void LslSharedTest::negativeDamageHeals()
{
  const QString src = R"lsl(default { state_entry() {
      llDamage(llGetOwner(), 30.0, 0);
      llDamage(llGetOwner(), -20.0, 0);
      llOwnerSay((string)llGetHealth(llGetOwner()));
      integer i; for (i = 0; i < 12; ++i) llDamage(llGetOwner(), -5.0, 0);
      llOwnerSay((string)llGetHealth(llGetOwner())); } })lsl";
  const QJsonObject a = runObjects(QJsonArray{QJsonObject{{"name", "Medic"}, {"source", src}}});
  QCOMPARE(said(a).value("Medic"), QStringList({"90.000000", "100.000000"}));
  QCOMPARE(debugTexts(a), QStringList());
}

// task 30: two hits that wait for one script come in one on_damage (the wiki: its number is "the number of damage events
// pending"); each is adjusted on its own and the avatar's health drops by both
void LslSharedTest::severalHitsInOneOnDamage()
{
  const QString shooter = R"lsl(integer n;
    default { state_entry() { llSetTimerEvent(0.5); }
      timer() { if (++n == 1) { llDamage(llGetOwner(), 10.0, 0); llDamage(llGetOwner(), 20.0, DAMAGE_TYPE_FIRE); }
                else { llOwnerSay("health " + (string)llGetHealth(llGetOwner())); llSetTimerEvent(0.0); } } })lsl";
  const QString vest = R"lsl(default {
    on_damage(integer n) { llOwnerSay("on_damage " + (string)n + ": " + llList2CSV(llDetectedDamage(0)) + " / " + llList2CSV(llDetectedDamage(1)));
      llAdjustDamage(1, 5.0); }
    final_damage(integer n) { llOwnerSay("final " + llList2CSV(llDetectedDamage(0))); } })lsl";
  const QJsonObject a = runObjects(QJsonArray{
      QJsonObject{{"name", "Shooter"}, {"source", shooter}},
      QJsonObject{{"name", "Vest"}, {"attached", 6}, {"source", vest}}});
  const QMap<QString, QStringList> s = said(a);
  QCOMPARE(s.value("NOT OK"), QStringList());
  QCOMPARE(s.value("Vest"), QStringList({"on_damage 2: 10.000000, 0, 10.000000 / 20.000000, 5, 20.000000",
                                         "final 10.000000, 0, 10.000000", "final 5.000000, 5, 20.000000"}));
  // 100 - 10 - 5, plus half a second of health_regen_rate
  QCOMPARE(s.value("Shooter"), QStringList({"health 85.083340"}));
}

// task 30: an avatar at 0 gets on_death and stays at 0 for a moment (the sandbox's choice: 1 second, while Second Life sends it
// home), then has 100 again (region setting restore_health, on in the sandbox and by default in Second Life)
void LslSharedTest::avatarComesBackAfterDeath()
{
  const QString src = R"lsl(integer n;
    default { state_entry() { llSetTimerEvent(0.5); }
      timer() { ++n; if (n == 1) llDamage(llGetOwner(), 150.0, 0);
                else if (n == 2) { llDamage(llGetOwner(), 150.0, 0); llOwnerSay("dead " + (string)llGetHealth(llGetOwner())); }
                else { llOwnerSay("back " + (string)llGetHealth(llGetOwner())); llSetTimerEvent(0.0); } }
      on_death() { llOwnerSay("on_death"); } })lsl";
  const QJsonObject a = runObjects(QJsonArray{QJsonObject{{"name", "Hat"}, {"attached", 2}, {"source", src}}}, 2);
  QCOMPARE(said(a).value("Hat"), QStringList({"on_death", "dead 0.000000", "back 100.000000"}));
}

// task 30: an avatar regains health_regen_rate (0.166667) points a second, up to 100 (the combat guide; llGetEnv answers it)
void LslSharedTest::avatarRegainsHealth()
{
  const QString src = R"lsl(default { state_entry() { llDamage(llGetOwner(), 50.0, 0); llSetTimerEvent(6.0); }
      timer() { llSetTimerEvent(0.0); llOwnerSay(llGetEnv("health_regen_rate") + " " + (string)llGetHealth(llGetOwner())); } })lsl";
  const QJsonObject a = runObjects(QJsonArray{QJsonObject{{"name", "Gun"}, {"source", src}}}, 7);
  QCOMPARE(said(a).value("Gun"), QStringList({"0.166667 51.000000"}));
}

// task 30: llGetAttachedList and llGetAttachedListFiltered list in the order the objects were attached (the wiki): the hat worn
// from the start comes before the cap put on later, although the cap comes first in the request
void LslSharedTest::attachedListInAttachOrder()
{
  const QString asker = R"lsl(default { state_entry() { llSetTimerEvent(0.5); }
    timer() { llSetTimerEvent(0.0);
      llOwnerSay(llList2CSV(llGetAttachedList(llGetOwner())) + " | " + llList2CSV(llGetAttachedListFiltered(llGetOwner(), []))); } })lsl";
  const QString idle = "default { state_entry() { } }";
  const QString cap = "aaaaaaaa-0000-4000-8000-0000000000c1", hat = "aaaaaaaa-0000-4000-8000-0000000000c2";
  const QJsonObject a = runObjects(QJsonArray{
      QJsonObject{{"name", "Asker"}, {"source", asker}},
      QJsonObject{{"name", "Cap"}, {"key", cap}, {"source", idle}},
      QJsonObject{{"name", "Hat"}, {"key", hat}, {"attached", 2}, {"source", idle}}},
      1, QJsonArray{QJsonObject{{"at", 0.2}, {"type", "attach"}, {"object", "Cap"}, {"point", 1}}});
  QCOMPARE(said(a).value("Asker"), QStringList({hat + ", " + cap + " | " + hat + ", " + cap}));
}

QTEST_GUILESS_MAIN(LslSharedTest)
#include "tst_lslshared.moc"
