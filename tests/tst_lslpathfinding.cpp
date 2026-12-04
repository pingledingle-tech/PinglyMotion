/*
 * PinglyMotion - tests for the simulated pathfinding functions and the three god-mode functions (WP-08, the last 15
 * functions of the definitions): llCreateCharacter, llDeleteCharacter, llUpdateCharacter, llNavigateTo, llPatrolPoints,
 * llWanderWithin, llPursue, llEvade, llFleeFrom, llExecCharacterCmd, llGetClosestNavPoint, llGetStaticPath,
 * llGodLikeRezObject, llSetInventoryPermMask, llSetObjectPermMask, and the path_update event.
 *
 * Nothing here was measured in Second Life. The expected numbers follow the model in src/scriptlab/lsl/pathfinding.h (one
 * flat region without obstacles, a straight-line path, constant speed) and are exact. What that model guesses is listed
 * in docs/LSL_GAP_FUNCTIONS.md.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QJsonArray>
#include <QJsonDocument>
#include <QTest>

#include "scriptlab/lsl/builtins.h"
#include "scriptlab/lsl/control.h"

using namespace lsl;

class LslPathfindingTest : public QObject
{
  Q_OBJECT

  private slots:
    void allFifteenRun();
    void navigateReachesTheGoal();
    void navigateStopsShortWithoutEvents();
    void notACharacter();
    void invalidGoal();
    void badOptionsChangeNothing();
    void deleteAndUpdate();
    void patrolWalksTheLoop();
    void wanderStaysInTheBox();
    void pursueStopsInTheTolerance();
    void pursueTargetGone();
    void evadeIsSpottedNeverHidden();
    void fleeReachesTheDistance();
    void fleeAtTheEdgeFails();
    void stopCommand();
    void closestNavPoint();
    void staticPath();
    void pathfindingType();
    void godModeDoesNothing();
    void createAgainResetsButKeepsTheSize();
    void pathUpdateGoesToTheRootPrim();

  private:
    static QJsonObject runSource(const QString& source, const QJsonObject& extra = QJsonObject(), double seconds = 1);
    static QStringList said(const QJsonObject& answer);
    static QStringList entries(const QJsonObject& answer, const QString& type);
    static QJsonArray steps(int count, double dt, double from = 0.5);
};

static const char* const BOB = "11111111-2222-4333-8444-555555555555";

QJsonObject LslPathfindingTest::runSource(const QString& source, const QJsonObject& extra, double seconds)
{
  QJsonObject request{{"command", "lsl_run"}, {"source", source}, {"seconds", seconds}};
  for (auto it = extra.begin(); it != extra.end(); ++it) request[it.key()] = it.value();
  return Control::run(request);
}

QStringList LslPathfindingTest::said(const QJsonObject& a)
{
  if (!a["ok"].toBool())
  {
    QString why = a["error"].toString();
    for (const QJsonValue& e : a["errors"].toArray()) why += " | " + e.toObject()["message"].toString();
    return QStringList{"NOT OK: " + why};
  }
  QStringList out;
  for (const QJsonValue& v : a["log"].toArray())
  {
    const QJsonObject e = v.toObject();
    const QString type = e["type"].toString();
    if (type == "owner_say") out << e["text"].toString();
    else if (type == "unsupported" || type == "error" || type == "limit") out << "STOPPED: " + e["message"].toString();
  }
  return out;
}

QStringList LslPathfindingTest::entries(const QJsonObject& answer, const QString& type)
{
  QStringList out;
  for (const QJsonValue& v : answer["log"].toArray())
  {
    QJsonObject e = v.toObject();
    if (e["type"].toString() != type) continue;
    e.remove("t");
    out << QString::fromUtf8(QJsonDocument(e).toJson(QJsonDocument::Compact));
  }
  return out;
}

// count "step" inputs of dt seconds, the first at time from
QJsonArray LslPathfindingTest::steps(int count, double dt, double from)
{
  QJsonArray out;
  for (int i = 0; i < count; ++i) out.append(QJsonObject{{"at", from + i * 0.01}, {"type", "step"}, {"dt", dt}});
  return out;
}

static const char* const PRELUDE = "vector gStart;\nsay(string s) { llOwnerSay(s); }\n";
// says the type of every path_update and how far the object is from where it started
static const char* const HANDLER = "path_update(integer type, list r) { say(\"pu \" + (string)type + \" \" + (string)llVecDist(llGetPos(), gStart)); }";

static QString script(const QString& entry, const QString& events = HANDLER)
{
  return QString(PRELUDE) + "default {\n state_entry() {\n  gStart = llGetPos();\n" + entry + "\n }\n" + events + "\n}\n";
}

void LslPathfindingTest::allFifteenRun()
{
  for (const char* name : {"llCreateCharacter", "llDeleteCharacter", "llUpdateCharacter", "llNavigateTo", "llPatrolPoints", "llWanderWithin",
                           "llPursue", "llEvade", "llFleeFrom", "llExecCharacterCmd", "llGetClosestNavPoint", "llGetStaticPath",
                           "llGodLikeRezObject", "llSetInventoryPermMask", "llSetObjectPermMask"})
  {
    const BuiltinFunction* f = Builtins::function(name);
    QVERIFY2(f != nullptr, name);
    QVERIFY2(f->supported, name);
  }
}

void LslPathfindingTest::navigateReachesTheGoal()
{
  // 2 m/s, a goal 4 m away: after two steps of one second the character is there; the slowdown comes at the goal (the slowdown
  // distance of 2 m/s with 30 m/s2 braking is 0.067 m) and then PU_GOAL_REACHED; nothing more after that
  const QString src = script("llCreateCharacter([CHARACTER_DESIRED_SPEED, 2.0]);\n  llNavigateTo(gStart + <4, 0, 0>, []);\n  say(\"called\");");
  const QJsonObject a = runSource(src, QJsonObject{{"inputs", steps(4, 1.0)}});
  QCOMPARE(said(a), QStringList({"called", "pu 0 4.000000", "pu 1 4.000000"}));
  QCOMPARE(entries(a, "pathfinding").size(), 2);   // llCreateCharacter and llNavigateTo each say what the sandbox did
}

void LslPathfindingTest::navigateStopsShortWithoutEvents()
{
  const QString src = script("llCreateCharacter([CHARACTER_DESIRED_SPEED, 2.0]);\n  llNavigateTo(gStart + <40, 0, 0>, []);\n  llSetTimerEvent(2.0);",
    "timer() { llSetTimerEvent(0.0); say(\"at \" + (string)llVecDist(llGetPos(), gStart) + \" speed \" + (string)llVecMag(llGetVel())); }\n" + QString(HANDLER));
  const QJsonObject a = runSource(src, QJsonObject{{"inputs", steps(1, 1.0, 1.0)}}, 3);
  // one step of a second moves 2 m; the timer reads it at 2 s; the velocity is the character's speed
  QCOMPARE(said(a), QStringList({"at 2.000000 speed 2.000000"}));
}

void LslPathfindingTest::notACharacter()
{
  const QJsonObject a = runSource(script("llNavigateTo(gStart + <4, 0, 0>, []);\n  llPursue(llGetOwner(), []);\n  llExecCharacterCmd(CHARACTER_CMD_STOP, []);"),
                                  QJsonObject{{"inputs", steps(3, 1.0)}});
  // rezless measured on the beta grid: each call shows the owner "You must call llCreateCharacter before <name>." (llExecCharacterCmd
  // names itself llExecPathingCmd), the script goes on and no path_update comes
  QCOMPARE(said(a), QStringList());
  const QStringList d = entries(a, "debug");
  QCOMPARE(d.size(), 3);
  QVERIFY2(d[0].contains("You must call llCreateCharacter before llNavigateTo."), qPrintable(d[0]));
  QVERIFY2(d[1].contains("You must call llCreateCharacter before llPursue."), qPrintable(d[1]));
  QVERIFY2(d[2].contains("You must call llCreateCharacter before llExecPathingCmd."), qPrintable(d[2]));
  // llUpdateCharacter and llDeleteCharacter on no character show nothing
  const QJsonObject b = runSource(script("llUpdateCharacter([CHARACTER_DESIRED_SPEED, 2.0]);\n  llDeleteCharacter();\n  say(\"on\");"));
  QCOMPARE(said(b), QStringList({"on"}));
  QCOMPARE(entries(b, "debug").size(), 0);
}

void LslPathfindingTest::invalidGoal()
{
  // a goal outside the region is PU_FAILURE_INVALID_GOAL (3) at once, no step needed
  const QJsonObject a = runSource(script("llCreateCharacter([]);\n  llNavigateTo(<900, 128, 20>, []);"));
  QCOMPARE(said(a), QStringList({"pu 3 0.000000"}));
  // so is the region next door: the sandbox region has no neighbour (llEdgeOfWorld is TRUE)
  const QJsonObject b = runSource(script("llCreateCharacter([]);\n  llNavigateTo(<-100, 128, 20>, []);"));
  QCOMPARE(said(b), QStringList({"pu 3 0.000000"}));
  // inside the region it is fine
  const QJsonObject c = runSource(script("llCreateCharacter([]);\n  llNavigateTo(<100, 128, 20>, []);"));
  QCOMPARE(said(c), QStringList());
}

void LslPathfindingTest::badOptionsChangeNothing()
{
  // a wrong value type: a debug line and no character, so the next call finds none
  const QJsonObject a = runSource(script("llCreateCharacter([CHARACTER_DESIRED_SPEED, \"fast\"]);\n  llNavigateTo(gStart + <4, 0, 0>, []);\n  llPatrolPoints([<1,1,1>], []);"),
                                  QJsonObject{{"inputs", steps(3, 1.0)}});
  QCOMPARE(said(a), QStringList());
  QCOMPARE(entries(a, "debug").size(), 3);   // the bad option, then "You must call llCreateCharacter before ..." twice
  QVERIFY(entries(a, "debug")[0].contains("llCreateCharacter: CHARACTER_DESIRED_SPEED has a value of the wrong type"));
  QVERIFY(entries(a, "debug")[1].contains("You must call llCreateCharacter before llNavigateTo."));
  // an unknown constant and an odd list
  const QJsonObject b = runSource(script("llCreateCharacter([99, 1.0]);\n  llCreateCharacter([CHARACTER_RADIUS]);"));
  QCOMPARE(entries(b, "debug").size(), 2);
}

void LslPathfindingTest::deleteAndUpdate()
{
  // llUpdateCharacter changes the speed in the middle of a walk; llDeleteCharacter stops it for good
  const QString src = script("llCreateCharacter([CHARACTER_DESIRED_SPEED, 1.0]);\n  llNavigateTo(gStart + <100, 0, 0>, []);\n  llSetTimerEvent(2.0);",
    "timer() { llSetTimerEvent(0.0); say(\"a \" + (string)llVecDist(llGetPos(), gStart));\n"
    "  llUpdateCharacter([CHARACTER_DESIRED_SPEED, 4.0]); llSetTimerEvent(4.0); state two; }\n"
    "}\nstate two {\n timer() { llSetTimerEvent(0.0); say(\"b \" + (string)llVecDist(llGetPos(), gStart)); llDeleteCharacter(); llSetTimerEvent(6.0); state three; }\n"
    "}\nstate three {\n timer() { say(\"c \" + (string)llVecDist(llGetPos(), gStart)); }");
  const QJsonObject a = runSource(src, QJsonObject{{"inputs", QJsonArray{
      QJsonObject{{"at", 1.0}, {"type", "step"}, {"dt", 1.0}}, QJsonObject{{"at", 2.5}, {"type", "step"}, {"dt", 1.0}},
      QJsonObject{{"at", 6.5}, {"type", "step"}, {"dt", 1.0}}, QJsonObject{{"at", 7.0}, {"type", "step"}, {"dt", 10.0}}}}}, 12);
  // 1 m after the first step; the speed is 4 m/s from then on, so 5 m after the second; the third step comes after
  // llDeleteCharacter: the object is a plain object again and falls (gravity), it does not walk on
  const QStringList got = said(a);
  QVERIFY2(got.size() >= 2, qPrintable(got.join(" / ")));
  QCOMPARE(got[0], QString("a 1.000000"));
  QCOMPARE(got[1], QString("b 5.000000"));
}

void LslPathfindingTest::patrolWalksTheLoop()
{
  // 3 m/s between a point 3 m east and a point 3 m east and 3 m north, then back to the first: one leg a step
  const QString src = script("llCreateCharacter([CHARACTER_DESIRED_SPEED, 3.0]);\n  llPatrolPoints([gStart + <3, 0, 0>, gStart + <3, 3, 0>], [PATROL_PAUSE_AT_WAYPOINTS, TRUE]);\n  llSetTimerEvent(3.5);",
    "timer() { vector d = llGetPos() - gStart; say(\"x \" + (string)d.x + \" y \" + (string)d.y); }");
  const QJsonObject a = runSource(src, QJsonObject{{"inputs", steps(3, 1.0, 1.0)}}, 3.6);
  QCOMPARE(said(a), QStringList({"x 3.000000 y 0.000000"}));
  // fewer than two points: a debug line
  const QJsonObject b = runSource(script("llCreateCharacter([]);\n  llPatrolPoints([<1, 1, 1>], []);"));
  QVERIFY(entries(b, "debug")[0].contains("at least two positions"));
}

void LslPathfindingTest::wanderStaysInTheBox()
{
  const QString src2 = script("llCreateCharacter([CHARACTER_DESIRED_SPEED, 5.0]);\n  llWanderWithin(gStart, <4, 6, 0>, []);\n  llSetTimerEvent(30.5);",
    "timer() { vector p = llGetPos(); say((string)(llFabs(p.x - gStart.x) <= 4.001 && llFabs(p.y - gStart.y) <= 6.001) + \" \" + (string)(llVecDist(p, gStart) > 0.0)); }");
  const QJsonObject b = runSource(src2, QJsonObject{{"inputs", steps(30, 1.0, 0.5)}}, 31);
  QCOMPARE(said(b), QStringList({"1 1"}));
  // the same in every run
  const QJsonObject c = runSource(src2, QJsonObject{{"inputs", steps(30, 1.0, 0.5)}}, 31);
  QCOMPARE(said(c), said(b));
}

void LslPathfindingTest::pursueStopsInTheTolerance()
{
  const QString avatar = QString("{\"name\": \"Bob Resident\", \"key\": \"%1\", \"position\": [138, 128, 20]}").arg(BOB);
  const QString src = script(QString("llCreateCharacter([CHARACTER_DESIRED_SPEED, 2.0]);\n  llPursue(\"%1\", [PURSUIT_GOAL_TOLERANCE, 3.0]);\n  llSetTimerEvent(9.0);").arg(BOB),
    "timer() { say(\"gap \" + (string)llVecDist(llGetPos(), <138, 128, 20>)); }\n" + QString(HANDLER));
  const QJsonObject a = runSource(src, QJsonObject{{"avatars", QJsonArray{QJsonDocument::fromJson(avatar.toUtf8()).object()}}, {"inputs", steps(8, 1.0, 1.0)}}, 9.5);
  const QStringList got = said(a);
  QCOMPARE(got.size(), 2);
  QVERIFY(got[0].startsWith("pu 1 "));   // PU_GOAL_REACHED once
  QVERIFY2(got[1].startsWith("gap 2.99"), qPrintable(got[1]));   // stopped at the edge of the 3 m circle
}

void LslPathfindingTest::pursueTargetGone()
{
  const QJsonObject a = runSource(script("llCreateCharacter([]);\n  llPursue(\"99999999-0000-4000-8000-000000000001\", []);\n  llEvade(\"99999999-0000-4000-8000-000000000001\", []);"));
  QCOMPARE(said(a), QStringList({"pu 5 0.000000", "pu 5 0.000000"}));
}

void LslPathfindingTest::evadeIsSpottedNeverHidden()
{
  const QString avatar = QString("{\"name\": \"Bob Resident\", \"key\": \"%1\", \"position\": [126, 128, 20]}").arg(BOB);
  const QString src = script(QString("llCreateCharacter([CHARACTER_DESIRED_SPEED, 3.0]);\n  llEvade(\"%1\", []);\n  llSetTimerEvent(5.5);").arg(BOB),
    "timer() { say(\"gap \" + (string)llVecDist(llGetPos(), <126, 128, 20>)); }\n" + QString(HANDLER));
  const QJsonObject a = runSource(src, QJsonObject{{"avatars", QJsonArray{QJsonDocument::fromJson(avatar.toUtf8()).object()}}, {"inputs", steps(5, 1.0, 1.0)}}, 6);
  // PU_EVADE_SPOTTED (8) once, never PU_EVADE_HIDDEN (7); 5 steps of 3 m straight away from the avatar: 2 m + 15 m
  QCOMPARE(said(a), QStringList({"pu 8 3.000000", "gap 17.000000"}));
}

void LslPathfindingTest::fleeReachesTheDistance()
{
  // flee from the start position until 5 m away at 2 m/s: three steps (2, 4, then the last 1 m)
  const QString src = script("llCreateCharacter([CHARACTER_DESIRED_SPEED, 2.0]);\n  llFleeFrom(gStart, 5.0, []);");
  const QJsonObject a = runSource(src, QJsonObject{{"inputs", steps(5, 1.0)}});
  QCOMPARE(said(a), QStringList({"pu 1 5.000000"}));
}

void LslPathfindingTest::fleeAtTheEdgeFails()
{
  // standing 2 m from the west edge, fleeing from a point to the east: the region ends first (PU_FAILURE_NO_VALID_DESTINATION, 6)
  const QString src = script("llCreateCharacter([CHARACTER_DESIRED_SPEED, 5.0]);\n  llFleeFrom(gStart + <10, 0, 0>, 50.0, []);");
  const QJsonObject a = Control::run(QJsonObject{{"command", "lsl_run"}, {"seconds", 1},
      {"objects", QJsonArray{QJsonObject{{"name", "edge"}, {"position", QJsonArray{2, 128, 20}}, {"source", src}}}}, {"inputs", steps(4, 1.0)}});
  QCOMPARE(said(a), QStringList({"pu 6 1.000000"}));
}

void LslPathfindingTest::stopCommand()
{
  const QString src = script("llCreateCharacter([CHARACTER_DESIRED_SPEED, 2.0]);\n  llNavigateTo(gStart + <40, 0, 0>, []);\n  llSetTimerEvent(1.5);",
    "timer() { llSetTimerEvent(2.0); if (llGetTime() < 2.0) { llExecCharacterCmd(CHARACTER_CMD_STOP, []); say(\"stopped at \" + (string)llVecDist(llGetPos(), gStart)); } else say(\"later \" + (string)llVecDist(llGetPos(), gStart)); }");
  const QJsonObject a = runSource(src, QJsonObject{{"inputs", steps(1, 1.0, 1.0)}}, 4);
  const QStringList got = said(a);
  QCOMPARE(got.value(0), QString("stopped at 2.000000"));
  // jump needs its height; with one it is recorded
  const QJsonObject b = runSource(script("llCreateCharacter([]);\n  llExecCharacterCmd(CHARACTER_CMD_JUMP, []);\n  llExecCharacterCmd(CHARACTER_CMD_JUMP, [1.0]);"));
  QCOMPARE(entries(b, "debug").size(), 1);
}

void LslPathfindingTest::closestNavPoint()
{
  const QString body = R"lsl(
    say(llList2CSV(llGetClosestNavPoint(<100, 100, 50>, [])));
    say(llList2CSV(llGetClosestNavPoint(<300, 128, 50>, [])));
    say(llList2CSV(llGetClosestNavPoint(<300, 128, 50>, [GCNP_RADIUS, 100.0, GCNP_STATIC, TRUE])));
    say(llList2CSV(llGetClosestNavPoint(<300, 128, 50>, [GCNP_RADIUS, "far"])));)lsl";
  const QJsonObject a = runSource(script(body));
  // the first: 30 m above the ground is more than the 20 m default radius, so nothing; the second: 44 m off the east edge; the
  // third finds the edge on the ground (the sandbox stays 1 mm inside the region); the fourth is a bad option (debug line, empty list)
  QCOMPARE(said(a), QStringList({"", "", "<255.999000, 128.000000, 20.000000>", ""}));
  const QJsonObject b = runSource(script("say(llList2CSV(llGetClosestNavPoint(<100, 100, 30>, [])));"));
  QCOMPARE(said(b), QStringList({"<100.000000, 100.000000, 20.000000>"}));
}

void LslPathfindingTest::staticPath()
{
  const QString body = R"lsl(
    say(llList2CSV(llGetStaticPath(<10, 10, 25>, <20, 30, 25>, 0.5, [])));
    say(llList2CSV(llGetStaticPath(<-10, 10, 25>, <20, 30, 25>, 0.5, [CHARACTER_TYPE, CHARACTER_TYPE_A])));
    say(llList2CSV(llGetStaticPath(<10, 10, 25>, <300, 30, 25>, 0.5, [])));
    say(llList2CSV(llGetStaticPath(<10, 10, 25>, <20, 30, 25>, 0.5, [CHARACTER_TYPE])));)lsl";
  QCOMPARE(said(runSource(script(body))),
           QStringList({"<10.000000, 10.000000, 20.000000>, <20.000000, 30.000000, 20.000000>, 1", "2", "3", "1000000"}));
  // a radius outside 0.125 .. 5 gives an empty list (rezless measured: -1, 0.1 and 6 gave [], 0.125 and 5 an answer)
  const QString radii = R"lsl(
    list r = [-1.0, 0.1, 0.125, 5.0, 6.0];
    integer i;
    for (i = 0; i < 5; ++i) say((string)llGetListLength(llGetStaticPath(<10, 10, 25>, <20, 30, 25>, llList2Float(r, i), [])));)lsl";
  QCOMPARE(said(runSource(script(radii))), QStringList({"0", "0", "3", "3", "0"}));
}

void LslPathfindingTest::createAgainResetsButKeepsTheSize()
{
  // rezless measured: a second llCreateCharacter starts from the defaults again (the speed fell back) but keeps radius and length
  const QString src = script("llCreateCharacter([CHARACTER_DESIRED_SPEED, 1.0, CHARACTER_RADIUS, 0.5, CHARACTER_LENGTH, 2.0]);\n"
                             "  llCreateCharacter([CHARACTER_MAX_SPEED, 10.0]);\n  llNavigateTo(gStart + <100, 0, 0>, []);\n  llSetTimerEvent(1.5);",
                             "timer() { llSetTimerEvent(0.0); say((string)llVecDist(llGetPos(), gStart)); }");
  const QJsonObject a = runSource(src, QJsonObject{{"inputs", steps(1, 1.0, 1.0)}}, 2);
  // the default desired speed is 6 m/s (below the new maximum of 10), so one step of a second walks 6 m, not 1 m
  QCOMPARE(said(a), QStringList({"6.000000"}));
}

void LslPathfindingTest::pathUpdateGoesToTheRootPrim()
{
  // rezless measured: only the scripts of the root prim hear path_update, also when a child prim drives the character
  auto one = [](const QString& name, const QString& source, int link) { return QJsonObject{{"name", name}, {"source", source}, {"link", link}}; };
  const QString hear = "default { path_update(integer t, list r) { llOwnerSay(llGetScriptName() + \" \" + (string)t); } }";
  const QString drive = "default { state_entry() { llCreateCharacter([]); llNavigateTo(<900, 128, 20>, []); }\n"
                        " path_update(integer t, list r) { llOwnerSay(\"child \" + (string)t); } }";
  const QJsonObject o{{"name", "box"}, {"prims", 2}, {"scripts", QJsonArray{one("root", hear, 1), one("observer", hear, 1), one("child", drive, 2)}}};
  const QJsonObject r = Control::run(QJsonObject{{"command", "lsl_run"}, {"objects", QJsonArray{o}}, {"seconds", 1}});
  QVERIFY2(r["ok"].toBool(), qPrintable(QJsonDocument(r).toJson()));
  QStringList got;
  for (const QJsonValue& v : r["log"].toArray())
    if (v.toObject()["type"].toString() == "owner_say") got << v.toObject()["text"].toString();
  got.sort();
  QCOMPARE(got, QStringList({"observer 3", "root 3"}));
}

void LslPathfindingTest::pathfindingType()
{
  const QString body = R"lsl(
    say((string)llList2Integer(llGetObjectDetails(llGetKey(), [OBJECT_PATHFINDING_TYPE]), 0));
    llCreateCharacter([]);
    say((string)llList2Integer(llGetObjectDetails(llGetKey(), [OBJECT_PATHFINDING_TYPE]), 0));
    llDeleteCharacter();
    say((string)llList2Integer(llGetObjectDetails(llGetKey(), [OBJECT_PATHFINDING_TYPE]), 0));)lsl";
  QCOMPARE(said(runSource(script(body))), QStringList({"0", "2", "0"}));
}

void LslPathfindingTest::godModeDoesNothing()
{
  const QString body = R"lsl(
    llGodLikeRezObject("00000000-0000-4000-8000-000000000001", <1, 2, 3>);
    llSetObjectPermMask(MASK_NEXT, PERM_COPY | PERM_TRANSFER);
    llSetInventoryPermMask("thing", MASK_OWNER, PERM_ALL);
    say("done " + (string)llGetObjectPermMask(MASK_NEXT) + " " + (string)llGetInventoryPermMask("thing", MASK_OWNER));)lsl";
  const QString before = "say(\"before \" + (string)llGetObjectPermMask(MASK_NEXT) + \" \" + (string)llGetInventoryPermMask(\"thing\", MASK_OWNER));";
  const QJsonObject a = runSource(script(before + body));
  const QStringList got = said(a);
  QCOMPARE(got.size(), 2);
  QCOMPARE(got[1], QString("done") + got[0].mid(6));   // the same numbers before and after: nothing changed
  QCOMPARE(entries(a, "god_mode").size(), 3);
  QVERIFY(entries(a, "god_mode")[0].contains("llGodLikeRezObject"));
  QVERIFY(entries(a, "god_mode")[0].contains("no god bit"));
}

QTEST_GUILESS_MAIN(LslPathfindingTest)
#include "tst_lslpathfinding.moc"
