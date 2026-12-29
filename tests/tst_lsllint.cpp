/*
 * PinglyMotion - tests for the Script Lab static warnings (lint) and the
 * control command lsl_lint
 *
 * Each check gives exactly the expected warnings (place, id and message), and
 * the example scripts and the fuzz corpus give none: lint must not cry wolf on
 * valid scripts.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <algorithm>

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QTest>

#include "scriptlab/lsl/control.h"
#include "scriptlab/lsl/lint.h"

using namespace lsl;

class LslLintTest : public QObject
{
  Q_OBJECT

  private slots:
    void checks_data();
    void checks();
    void messages();
    void cleanScripts_data();
    void cleanScripts();
    void repositoryScripts();
    void compileErrorsGiveNoWarnings();
    void limit();
    void newChecks19Dec();
    void lslLintCommand();

  private:
    // "line:column id" for every warning, in order
    static QStringList places(const QString& source);
};

QStringList LslLintTest::places(const QString& source)
{
  const Lint::Result r = Lint::lint(source);
  QStringList out;
  for (const Diagnostic& e : r.errors) out << QString("error %1:%2 %3").arg(e.line).arg(e.column).arg(e.message);
  for (const LintWarning& w : r.warnings) out << QString("%1:%2 %3").arg(w.line).arg(w.column).arg(w.id);
  return out;
}

void LslLintTest::checks_data()
{
  QTest::addColumn<QString>("source");
  QTest::addColumn<QStringList>("expected");

  // WP-08 task 37: a listen handler that acts for anyone who speaks
  QTest::newRow("listen acts without a sender check")
      << "default { state_entry() { llListen(5, \"\", NULL_KEY, \"\"); }\n listen(integer c, string n, key id, string m) { if (m == \"lock\") llOwnerSay(\"@detach=n\"); } }"
      << QStringList{"2:2 listen-no-sender-check"};
  QTest::newRow("listen acts through a function")
      << "lock() { llMessageLinked(LINK_SET, 1, \"lock\", \"\"); }\ndefault { state_entry() { llListen(5, \"\", NULL_KEY, \"\"); }\n listen(integer c, string n, key id, string m) { lock(); } }"
      << QStringList{"3:2 listen-no-sender-check"};
  QTest::newRow("listen checks the speaker's owner")
      << "default { state_entry() { llListen(5, \"\", NULL_KEY, \"\"); }\n listen(integer c, string n, key id, string m) { if (llGetOwnerKey(id) == llGetOwner()) llOwnerSay(\"@detach=n\"); } }"
      << QStringList{};
  // 18 Dec 2026, the owner's third chat log: a locked cuff tells the key holder from attach(NULL_KEY) without asking
  // whether the wearer is still there (a logout looks the same)
  QTest::newRow("detach tells the key holder")
      << "key holder; integer locked = 1;\ndefault { attach(key id) { if (id == NULL_KEY) { if (locked) llInstantMessage(holder, \"removed while locked\"); } } }"
      << QStringList{"2:11 attach-logout"};
  QTest::newRow("detach in the else branch, through a function")
      << "key holder;\ntell() { llRegionSayTo(holder, 0, \"removed while locked\"); }\ndefault { attach(key id) { if (id) llOwnerSay(\"locked\"); else tell(); } }"
      << QStringList{"3:11 attach-logout"};
  QTest::newRow("NULL_KEY on the left counts too")
      << "key holder;\ndefault { attach(key id) { if (NULL_KEY == id) llInstantMessage(holder, \"off\"); } }"
      << QStringList{"2:11 attach-logout"};
  QTest::newRow("detach checks the wearer is still there")
      << "key holder;\ndefault { attach(key id) { if (id == NULL_KEY && llGetAgentSize(llGetOwner()) != ZERO_VECTOR) llInstantMessage(holder, \"off\"); } }"
      << QStringList{};
  QTest::newRow("attach side only tells")
      << "key holder;\ndefault { attach(key id) { if (id != NULL_KEY) llInstantMessage(holder, \"worn\"); } }"
      << QStringList{};
  QTest::newRow("detach only talks to the wearer")
      << "default { attach(key id) { if (id == NULL_KEY) llOwnerSay(\"bye\"); } }"
      << QStringList{};
  QTest::newRow("listen filtered by key")
      << "default { state_entry() { llListen(5, \"\", llGetOwner(), \"\"); }\n listen(integer c, string n, key id, string m) { llOwnerSay(\"@detach=n\"); } }"
      << QStringList{};
  QTest::newRow("listen that only talks")
      << "default { state_entry() { llListen(5, \"\", NULL_KEY, \"\"); }\n listen(integer c, string n, key id, string m) { llOwnerSay(m); } }"
      << QStringList{};
  QTest::newRow("unused local") << "default { state_entry() {\n integer a;\n integer b = 2;\n integer c = 1; llOwnerSay((string)c); } }"
                                << QStringList{"2:10 unused-local", "3:10 unused-local"};
  QTest::newRow("assigned local is not read") << "default { state_entry() { integer a; a = 3; } }" << QStringList{"1:35 unused-local"};
  QTest::newRow("compound assignment and ++ count as use")
      << "default { state_entry() { integer a; a += 3; integer b; b++; vector v; v.x = 1; } }" << QStringList{};
  QTest::newRow("unused parameter") << "f(integer used, string unused) { llOwnerSay((string)used); }\ndefault { state_entry() { f(1, \"\"); } }"
                                    << QStringList{"1:1 unused-param"};
  QTest::newRow("unused event parameter is fine") << "default { touch_start(integer n) { llOwnerSay(\"hi\"); } }" << QStringList{};
  QTest::newRow("unused global") << "integer gA;\nstring gB = \"x\";\ninteger gC;\ndefault { state_entry() { gB = \"y\"; gC = 1; llOwnerSay((string)gC); } }"
                                 << QStringList{"1:9 unused-global", "2:8 unused-global"};
  QTest::newRow("unused function") << "integer never() { return 1; }\nloop() { loop(); }\ndefault { state_entry() { } }"
                                   << QStringList{"1:9 unused-function", "2:1 unused-function"};
  QTest::newRow("function called from another") << "a() { }\nb() { a(); }\ndefault { state_entry() { b(); } }" << QStringList{};
  QTest::newRow("shadowed global") << "integer g = 1;\ndefault { state_entry() { integer g = 2; llOwnerSay((string)g); } }"
                                   << QStringList{"1:9 unused-global", "2:35 shadowed"};
  QTest::newRow("shadowed local in inner block")
      << "default { state_entry() { integer a = 1; { integer a = 2; llOwnerSay((string)a); } llOwnerSay((string)a); } }"
      << QStringList{"1:52 shadowed"};
  QTest::newRow("event parameter shadows global") << "integer channel = 5;\ndefault { listen(integer channel, string n, key i, string m) { } state_entry() { llListen(channel, \"\", \"\", \"\"); } }"
                                                  << QStringList{"2:11 shadowed"};
  QTest::newRow("after return") << "default { state_entry() {\n return;\n llOwnerSay(\"a\");\n llOwnerSay(\"b\"); } }"
                                << QStringList{"3:2 unreachable"};
  QTest::newRow("after state change") << "default { state_entry() {\n state two;\n llOwnerSay(\"a\"); } }\nstate two { state_entry() { } }"
                                      << QStringList{"3:2 unreachable"};
  QTest::newRow("after jump, until the label")
      << "default { state_entry() {\n jump over;\n llOwnerSay(\"a\");\n @over;\n llOwnerSay(\"b\"); } }" << QStringList{"3:2 unreachable"};
  QTest::newRow("after if with both branches returning")
      << "integer f(integer a) {\n if (a) return 1; else return 2;\n llOwnerSay(\"x\");\n return 0; }\ndefault { state_entry() { f(1); } }"
      << QStringList{"3:2 unreachable"};
  QTest::newRow("if without else may go on") << "default { state_entry() { if (TRUE) return; llOwnerSay(\"a\"); } }" << QStringList{};
  QTest::newRow("loop back with jump") << "default { state_entry() { integer i; @again; i++; if (i < 3) jump again; llOwnerSay((string)i); } }"
                                       << QStringList{};
  QTest::newRow("empty statement after return is fine") << "default { state_entry() { return;; } }" << QStringList{};
  QTest::newRow("assign in if") << "default { state_entry() { integer a; if (a = 1) llOwnerSay((string)a); } }"
                                << QStringList{"1:44 assign-in-condition"};
  QTest::newRow("assign in while, do and for")
      << "default { state_entry() { integer a;\n while (a = 0) { }\n do { } while (a = 0);\n for (; a = 0; ) { } } }"
      << QStringList{"1:35 unused-local", "2:11 assign-in-condition", "3:18 assign-in-condition", "4:11 assign-in-condition"};
  QTest::newRow("comparison and compound assignment in a condition are fine")
      << "default { state_entry() { integer a; if (a == 1) { /* kept */ } while ((a += 1) < 3) { } } }" << QStringList{};
  QTest::newRow("empty body") << "default { state_entry() { integer a;\n if (a == 1);\n while (a > 5);\n for (a = 0; a < 2; a++); } }"
                              << QStringList{"2:13 empty-body", "3:15 empty-body", "4:25 empty-body"};
  QTest::newRow("self assignment") << "default { state_entry() { integer a = 1; a = a; vector v; v.x = v.x; v.x = v.y; llOwnerSay((string)v); } }"
                                   << QStringList{"1:44 self-assign", "1:63 self-assign"};
  QTest::newRow("list comparison") << "default { state_entry() { list a = [1]; list b = [2];\n if (a == b) { /* x */ }\n if (a != [3]) { /* x */ }\n if (a == []) { /* x */ }\n if ([] != b) { /* x */ } } }"
                                   << QStringList{"2:8 list-compare", "3:8 list-compare"};
  QTest::newRow("divide by zero") << "default { state_entry() { integer a = 4; float f = 2.0;\n a = a / 0;\n a = a % 0;\n a /= 0;\n f = f / 0.0;\n a = a / 1; } }"
                                  << QStringList{"2:8 divide-by-zero", "3:8 divide-by-zero", "4:4 divide-by-zero", "5:8 divide-by-zero"};
  QTest::newRow("deprecated, once per function")
      << "default { state_entry() {\n llMakeFire(1, 1.0, 1.0, 1.0, 1.0, \"\", ZERO_VECTOR);\n llMakeFire(1, 1.0, 1.0, 1.0, 1.0, \"\", ZERO_VECTOR); } }"
      << QStringList{"2:2 deprecated"};
  QTest::newRow("rlv valid commands") << "default { state_entry() { llOwnerSay(\"@detach=n,sendim=n\"); llOwnerSay(\"@version=2222\"); llOwnerSay(\"@clear\"); llOwnerSay(\"@showself=n\"); } }"
                                      << QStringList{};
  QTest::newRow("rlv unknown behaviour") << "default { state_entry() {\n llOwnerSay(\"@detach=n,flyaway=n\"); } }" << QStringList{"2:13 rlv-unknown"};
  QTest::newRow("rlv bad syntax") << "default { state_entry() {\n llOwnerSay(\"@detach\");\n llOwnerSay(\"@sendim=maybe\");\n llOwnerSay(\"@\"); } }"
                                  << QStringList{"2:13 rlv-syntax", "3:13 rlv-syntax", "4:13 rlv-syntax"};
  QTest::newRow("rlv wrong parameter or option") << "default { state_entry() {\n llOwnerSay(\"@version=n\");\n llOwnerSay(\"@fly:x=n\"); } }"
                                                 << QStringList{"2:13 rlv-param", "3:13 rlv-param"};
  QTest::newRow("rlv option value RLVa refuses") << "default { state_entry() {\n llOwnerSay(\"@sendim:notauuid=n\");\n llOwnerSay(\"@detach:spine=n,detach:x=n\"); } }"
                                                << QStringList{"2:13 rlv-param", "3:13 rlv-param"};
  QTest::newRow("rlv with a changing part") << "default { state_entry() {\n llOwnerSay(\"@sit:\" + (string)llGetOwner() + \"=force\");\n llOwnerSay(\"@detach=n,sitt:\" + (string)llGetOwner() + \"=force\");\n llOwnerSay(\"@\" + llGetObjectDesc()); } }"
                                            << QStringList{"3:13 rlv-unknown"};
  QTest::newRow("rlv constant parts joined") << "default { state_entry() {\n llOwnerSay(\"@detach=n,\" + \"nosuch=n\"); } }" << QStringList{"2:13 rlv-unknown"};
  QTest::newRow("plain owner say is no rlv") << "default { state_entry() { llOwnerSay(\"hello @detach\"); llSay(0, \"@nosuch=n\"); } }" << QStringList{};
  // job 2 of the 6 Dec script checker list: common Second Life mistakes
  QTest::newRow("dialog 13 buttons") << "default { touch_start(integer n) {\n llDialog(llDetectedKey(0), \"m\", [\"1\",\"2\",\"3\",\"4\",\"5\",\"6\",\"7\",\"8\",\"9\",\"10\",\"11\",\"12\",\"13\"], 5); } }"
                                     << QStringList{"2:34 dialog-buttons"};
  QTest::newRow("dialog buttons in a fixed global") << "list B = [\"1\",\"2\",\"3\",\"4\",\"5\",\"6\",\"7\",\"8\",\"9\",\"10\",\"11\",\"12\",\"13\"];\ndefault { touch_start(integer n) {\n llDialog(llDetectedKey(0), \"m\", B, 5); } }"
                                                    << QStringList{"3:34 dialog-buttons"};
  QTest::newRow("dialog buttons in a changed global are not judged") << "list B = [\"1\",\"2\",\"3\",\"4\",\"5\",\"6\",\"7\",\"8\",\"9\",\"10\",\"11\",\"12\",\"13\"];\ndefault { touch_start(integer n) {\n B = [\"A\"]; llDialog(llDetectedKey(0), \"m\", B, 5); } }"
                                                                     << QStringList{};
  QTest::newRow("dialog 12 buttons and a space button") << "default { touch_start(integer n) { llDialog(llDetectedKey(0), \"m\", [\"1\",\"2\",\"3\",\"4\",\"5\",\"6\",\"7\",\"8\",\"9\",\"10\",\"11\",\" \"], 5); } }"
                                                        << QStringList{};
  QTest::newRow("dialog bad labels") << "default { touch_start(integer n) {\n llDialog(llDetectedKey(0), \"m\", [\"OK\", \"A button name that is too long\"], 5);\n llDialog(llDetectedKey(0), \"m\", [\"\"], 5);\n llDialog(llDetectedKey(0), \"m\", [1], 5); } }"
                                     << QStringList{"2:41 dialog-button-label", "3:35 dialog-button-label", "4:35 dialog-button-label"};
  QTest::newRow("dialog empty message") << "default { touch_start(integer n) {\n llDialog(llDetectedKey(0), \"\", [\"OK\"], 5); } }" << QStringList{"2:29 dialog-message"};
  QTest::newRow("listen on channel 0 without a filter") << "default { state_entry() {\n llListen(0, \"\", NULL_KEY, \"\");\n llListen(PUBLIC_CHANNEL, \"\", \"\", \"\"); } listen(integer c, string n, key i, string m) { } }"
                                                        << QStringList{"2:2 listen-channel-zero", "3:2 listen-channel-zero"};
  QTest::newRow("listen on channel 0 for the owner only") << "default { state_entry() { llListen(0, \"\", llGetOwner(), \"\"); llListen(5, \"\", NULL_KEY, \"\"); } listen(integer c, string n, key i, string m) { } }"
                                                          << QStringList{};
  QTest::newRow("listen opened on every touch") << "default { touch_start(integer n) {\n llListen(-5, \"\", llDetectedKey(0), \"\");\n llListen(-6, \"\", llDetectedKey(0), \"\"); } listen(integer c, string n, key i, string m) { } }"
                                                << QStringList{"2:2 listen-leak"};
  QTest::newRow("listen on touch that is removed") << "integer h;\ndefault { touch_start(integer n) { llListenRemove(h); h = llListen(-5, \"\", llDetectedKey(0), \"\"); } listen(integer c, string n, key i, string m) { } }"
                                                   << QStringList{};
  QTest::newRow("listen on touch freed by a state change") << "default { touch_start(integer n) { llListen(-5, \"\", llDetectedKey(0), \"\"); state menu; } }\nstate menu { state_entry() { state default; } }"
                                                           << QStringList{};
  QTest::newRow("timer and sensor too fast") << "default { state_entry() {\n llSetTimerEvent(0.01);\n llSensorRepeat(\"\", NULL_KEY, AGENT, 20.0, PI, 0.1);\n llSetTimerEvent(0.1); llSetTimerEvent(0.0); llSensorRepeat(\"\", NULL_KEY, AGENT, 20.0, PI, 2); } timer() { } sensor(integer n) { } }"
                                             << QStringList{"2:2 timer-too-fast", "3:48 sensor-too-fast"};
}

void LslLintTest::checks()
{
  QFETCH(QString, source);
  QFETCH(QStringList, expected);
  QCOMPARE(places(source), expected);
}

void LslLintTest::messages()
{
  const Lint::Result r = Lint::lint(R"lsl(integer gOld;
f(integer p) { }
default
{
    state_entry()
    {
        integer n = 1;
        list a; list b;
        if (n = 2) llOwnerSay("@detach=n,flyaway=n,sendim=maybe,fly:x=n");
        if (a == b);
        n = n / 0;
        f(1);
        return;
        llOwnerSay("never");
    }
}
)lsl");
  QVERIFY(r.valid());
  QStringList got;
  for (const LintWarning& w : r.warnings) got << QString("%1:%2 %3: %4").arg(w.line).arg(w.column).arg(w.id, w.message);
  const QStringList expected{
      "1:9 unused-global: The global variable gOld is never used.",
      "2:1 unused-param: The parameter p of f is never used.",
      "9:15 assign-in-condition: This condition assigns with =; write == to compare.",
      "9:31 rlv-unknown: @flyaway=n: flyaway is not an RLV command. Check the spelling.",
      "9:31 rlv-syntax: @sendim=maybe: maybe is not valid. Use n or y.",
      "9:31 rlv-param: @fly:x=n: fly takes no option. Remove \":x\".",
      "10:15 list-compare: == between two lists only compares their lengths, not what they hold.",
      "10:20 empty-body: The if has an empty body: the ; right after it ends it.",
      "11:15 divide-by-zero: Dividing by zero stops the script with a math error.",
      "14:9 unreachable: This code never runs: it comes after a return, jump or state change.",
  };
  QCOMPARE(got, expected);

  const Lint::Result s = Lint::lint("integer g;\ndefault { state_entry() { integer g; g = 1; } }");
  QCOMPARE(int(s.warnings.size()), 3);
  QCOMPARE(s.warnings[0].message, QString("The global variable g is never used."));
  QCOMPARE(s.warnings[1].id, QString("shadowed"));
  QCOMPARE(s.warnings[1].message, QString("g hides the global variable of the same name declared on line 1."));
  QCOMPARE(s.warnings[2].id, QString("unused-local"));
  const Lint::Result t = Lint::lint("default { state_entry() { integer a; a = 1; integer b = 1; b = b; } }");
  QCOMPARE(int(t.warnings.size()), 2);
  QCOMPARE(t.warnings[0].message, QString("The local variable a is set but never read."));
  QCOMPARE(t.warnings[1].message, QString("b is set to itself, which does nothing."));
  const Lint::Result u = Lint::lint("integer never() { return 1; }\ndefault { state_entry() { llMakeFire(1, 1.0, 1.0, 1.0, 1.0, \"\", ZERO_VECTOR); } }");
  QCOMPARE(int(u.warnings.size()), 2);
  QCOMPARE(u.warnings[0].message, QString("The function never is never called."));
  QCOMPARE(u.warnings[1].message, QString("llMakeFire is deprecated in Second Life; use llParticleSystem instead."));
  const Lint::Result v = Lint::lint("default { state_entry() { llOwnerSay(\"@\"); llOwnerSay(\"@nosuch:\" + llGetObjectDesc()); } }");
  QCOMPARE(int(v.warnings.size()), 2);
  QCOMPARE(v.warnings[0].message, QString("RLV text \"@\": no command after \"@\"."));
  QCOMPARE(v.warnings[1].message, QString("@nosuch:...: nosuch is not an RLV command. Check the spelling."));

  const Lint::Result w = Lint::lint("default { state_entry() { llOwnerSay(\"@detach:x=n\"); } }");
  QCOMPARE(int(w.warnings.size()), 1);
  QCOMPARE(w.warnings[0].id, QString("rlv-param"));
  QCOMPARE(w.warnings[0].message, QString("@detach:x=n: \"x\" is not an attachment point. Use a name such as spine or left hand."));

  QCOMPARE(Lint::ids(), (QStringList{"unused-local", "unused-param", "unused-global", "unused-function", "shadowed", "unreachable",
                                     "assign-in-condition", "empty-body", "self-assign", "list-compare", "divide-by-zero", "deprecated",
                                     "rlv-syntax", "rlv-unknown", "rlv-param", "rlv-no-key", "dialog-buttons", "dialog-button-label", "dialog-message",
                                     "listen-channel-zero", "listen-leak", "timer-too-fast", "sensor-too-fast", "key-not-null", "listen-no-sender-check",
                                     "attach-logout", "must-use-result", "god-mode", "script-economy", "integer-times-float", "empty-if-body", "empty-else-body"}));

  // 29 Dec 2026: integer *= float, which the compiler lets through by mistake
  const Lint::Result f = Lint::lint("default { state_entry() { integer i = 5; float g = 1.5; i *= 1.5; i *= 2; g *= 1.5; llOwnerSay((string)i + (string)g); } }");
  QCOMPARE(int(f.warnings.size()), 1);
  QCOMPARE(f.warnings[0].id, QString("integer-times-float"));

  // job 2 of the 6 Dec script checker list: the messages say what Second Life does and what to do
  const Lint::Result d = Lint::lint("default { touch_start(integer n) { llDialog(llDetectedKey(0), \"m\", [\"1\",\"2\",\"3\",\"4\",\"5\",\"6\",\"7\",\"8\",\"9\",\"10\",\"11\",\"12\",\"13\",\"A button name that is too long\"], 5); llListen(-5, \"\", llDetectedKey(0), \"\"); llSetTimerEvent(0.01); } listen(integer c, string n, key i, string m) { } timer() { } }");
  QStringList texts;
  for (const LintWarning& x : d.warnings) texts << x.id + ": " + x.message;
  QCOMPARE(texts, (QStringList{
    "dialog-buttons: llDialog gets 14 buttons; Second Life allows at most 12 and shows the error \"button list too long\" instead of the menu.",
    "dialog-button-label: In llDialog the button \"A button name that is too long\" is 30 bytes long, more than 24: Second Life refuses the whole menu and shows a script error.",
    "listen-leak: llListen in touch_start opens a new listener every time it runs, and the script never calls llListenRemove: after 65 listeners the script stops with an error. Keep the handle and remove it, or open the listener once in state_entry.",
    "timer-too-fast: llSetTimerEvent(0.01): Second Life runs a script at most about 45 times a second, so a timer under 0.05 seconds cannot keep up and only adds load. Use 0.1 seconds or more if you can."}));

  // OpenCollar test round 2, gap 5: "" next to NULL_KEY quiets key-not-null only for that key
  const Lint::Result k = Lint::lint("key gA; key gB; default { touch_start(integer n) { if (gA == NULL_KEY || gB == \"\") llOwnerSay(\"x\"); gA = gB = llDetectedKey(0); } }");
  QCOMPARE(int(k.warnings.size()), 1);
  QCOMPARE(k.warnings[0].id, QString("key-not-null"));
  QVERIFY(k.warnings[0].message.startsWith("gA has no start value"));

  // pinglyscript list of 11 Dec, item 5: a key compared with "" anywhere in the script is no mistake in a NULL_KEY test elsewhere
  const Lint::Result both = Lint::lint("key gA; default { touch_start(integer n) { if (gA == NULL_KEY || gA == \"\") gA = llDetectedKey(0); llOwnerSay((string)(gA != NULL_KEY)); } }");
  QCOMPARE(int(both.warnings.size()), 0);
  const Lint::Result apart = Lint::lint("key gA; default { touch_start(integer n) { if (gA != \"\") llOwnerSay(\"a\"); } timer() { if (gA == NULL_KEY) llOwnerSay(\"b\"); } }");
  QCOMPARE(int(apart.warnings.size()), 0);
}

// common valid patterns that must give no warning
void LslLintTest::cleanScripts_data()
{
  QTest::addColumn<QString>("source");
  QTest::newRow("listen handle") << R"lsl(integer gHandle;
default
{
    state_entry() { gHandle = llListen(7, "", llGetOwner(), ""); }
    listen(integer channel, string name, key id, string message)
    {
        if (message == "off") llListenRemove(gHandle);
    }
}
)lsl";
  QTest::newRow("loops and lists") << R"lsl(list gItems = ["a", "b"];
string join(list items, string sep)
{
    string out;
    integer i;
    integer n = llGetListLength(items);
    for (i = 0; i < n; ++i)
    {
        if (i) out += sep;
        out += llList2String(items, i);
    }
    return out;
}
default
{
    state_entry()
    {
        if (gItems == []) return;
        llOwnerSay(join(gItems, ", "));
        state done;
    }
}
state done
{
    state_entry() { llSetTimerEvent(0.0); }
}
)lsl";
  // OpenCollar test round 2, gap 5 (oc_capture, oc_cuff_resizer): a key tested for both start values is fine
  QTest::newRow("key tested for NULL_KEY and empty") << R"lsl(key gCaptor;
default
{
    touch_start(integer n)
    {
        if (gCaptor == NULL_KEY || gCaptor == "") gCaptor = llDetectedKey(0);
        else if (gCaptor != NULL_KEY && gCaptor != "") llOwnerSay((string)gCaptor);
    }
}
)lsl";
  QTest::newRow("label at the end of a block") << R"lsl(default
{
    touch_start(integer n)
    {
        integer i;
        while (i < 5)
        {
            if (i == 3) jump out;
            i++;
        }
        @out;
        llOwnerSay((string)i);
    }
}
)lsl";
}

void LslLintTest::cleanScripts()
{
  QFETCH(QString, source);
  QCOMPARE(places(source), QStringList{});
}

// every example script and every compiling script of the fuzz corpus is lint clean
void LslLintTest::repositoryScripts()
{
  int linted = 0;
  for (const QString& folder : {QString(PINGLYMOTION_EXAMPLES) + "/scriptlab", QString(PINGLYMOTION_EXAMPLES) + "/../fuzz/corpus/lsl"})
  {
    const QDir dir(folder);
    const QStringList files = dir.entryList({"*.lsl"}, QDir::Files);
    QVERIFY2(!files.isEmpty(), qPrintable(folder));
    for (const QString& name : files)
    {
      QFile file(dir.filePath(name));
      QVERIFY(file.open(QIODevice::ReadOnly));
      Lint::Result r = Lint::lint(QString::fromUtf8(file.readAll()));
      if (!r.valid()) continue;   // bad_syntax.lsl and the like
      ++linted;
      // the fuzz corpus tries edge values on purpose (a sensor every 0.0001 seconds): the Second Life load warnings
      // of job 2 of the 6 Dec script checker list are right there, so only those are allowed in it; its listeners obey
      // anyone on purpose (functions.lsl changes state on any chat), so listen-no-sender-check is right there too
      if (folder.endsWith(QLatin1String("corpus/lsl")))
        r.warnings.erase(std::remove_if(r.warnings.begin(), r.warnings.end(), [](const LintWarning& w) {
          return w.id == QLatin1String("sensor-too-fast") || w.id == QLatin1String("timer-too-fast") || w.id == QLatin1String("listen-no-sender-check") ||
                 // the corpus calls every kind of function, deprecated and god-mode ones too, and has empty blocks and idle scripts on purpose
                 w.id == QLatin1String("deprecated") || w.id == QLatin1String("god-mode") || w.id == QLatin1String("must-use-result") ||
                 w.id == QLatin1String("empty-if-body") || w.id == QLatin1String("empty-else-body") || w.id == QLatin1String("script-economy"); }), r.warnings.end());
      QVERIFY2(r.warnings.empty(), qPrintable(name + ": " + (r.warnings.empty() ? QString()
                                                    : QString("%1:%2 %3").arg(r.warnings[0].line).arg(r.warnings[0].column).arg(r.warnings[0].message))));
    }
  }
  QVERIFY(linted >= 10);
}

void LslLintTest::compileErrorsGiveNoWarnings()
{
  const Lint::Result r = Lint::lint("default { state_entry() { integer a; llOwnerSay(b); } }");
  QVERIFY(!r.valid());
  QCOMPARE(int(r.errors.size()), 1);
  QCOMPARE(r.errors[0].message, QString("The variable b is not declared."));
  QVERIFY(r.warnings.empty());
  const Lint::Result s = Lint::lint("default { state_entry() { ");
  QVERIFY(!s.valid());
  QVERIFY(s.warnings.empty());
}

// 19 Dec 2026, the lint list after the lsl-lsp comparison and plan S5: ideas from lsl-lsp, own code
void LslLintTest::newChecks19Dec()
{
  // must-use-result: a pure function whose answer is thrown away; a used answer and an impure function are fine
  QCOMPARE(places("default { state_entry() { list l; llListInsertList(l, [1], -1); } }"),
           (QStringList{"1:35 must-use-result"}));
  QCOMPARE(places("default { state_entry() { list l; l = llListInsertList(l, [1], -1); llOwnerSay(llDumpList2String(l, \",\")); } }"), QStringList{});
  QCOMPARE(places("default { state_entry() { llOwnerSay(\"x\"); } }"), QStringList{});
  // deprecated: the definitions name the replacement, and the table of the interpreter missed this one
  const Lint::Result d = Lint::lint("default { state_entry() { llSetLinkPrimitiveParams(1, []); llSetLinkPrimitiveParams(1, []); } }");
  QCOMPARE(int(d.warnings.size()), 1);
  QCOMPARE(d.warnings[0].id, QString("deprecated"));
  QCOMPARE(d.warnings[0].message, QString("llSetLinkPrimitiveParams is deprecated in Second Life; use llSetLinkPrimitiveParamsFast instead."));
  // god-mode: one warning per function, not an error
  const Lint::Result g = Lint::lint("default { state_entry() { llSetObjectPermMask(0, 0); llSetObjectPermMask(1, 0); llGodLikeRezObject(NULL_KEY, ZERO_VECTOR); } }");
  QStringList ids;
  for (const LintWarning& w : g.warnings) ids << w.id;
  QCOMPARE(ids, (QStringList{"god-mode", "god-mode"}));
  // empty blocks of if and else; a comment inside is a reason to keep them
  QCOMPARE(places("default { state_entry() { if (llGetListLength([]) == 0) { } else { } } }"),
           (QStringList{"1:57 empty-if-body", "1:66 empty-else-body"}));
  QCOMPARE(places("default { state_entry() { if (llGetListLength([]) == 0) { // nothing to do yet\n } else { /* later */ } } }"), QStringList{});
  QCOMPARE(places("default { state_entry() { if (llGetListLength([]) == 0) { llOwnerSay(\"x\"); } } }"), QStringList{});
  // script-economy: only state_entry and link_message; any other event means the script has work of its own
  QCOMPARE(places("default { state_entry() { llOwnerSay(\"up\"); }\n link_message(integer s, integer n, string m, key id) { llOwnerSay(m); } }"),
           (QStringList{"2:2 script-economy"}));
  QCOMPARE(places("default { link_message(integer s, integer n, string m, key id) { llOwnerSay(m); } touch_start(integer n) { llOwnerSay(\"t\"); } }"), QStringList{});
  QCOMPARE(places("default { state_entry() { llOwnerSay(\"up\"); } }"), QStringList{});
  // a helper that is split off on purpose says so in a comment
  QCOMPARE(places("default { link_message(integer s, integer n, string m, key id) { llOwnerSay(m); } }\n// pinglyscript-ignore: script-economy"), QStringList{});
}

void LslLintTest::limit()
{
  QString source = "default { state_entry() {\n";
  for (int i = 0; i < 300; ++i) source += QString(" integer v%1;\n").arg(i);
  source += "} }";
  const Lint::Result r = Lint::lint(source);
  QVERIFY(r.valid());
  QCOMPARE(int(r.warnings.size()), Lint::MAX_WARNINGS);
  QCOMPARE(r.warnings.front().line, 2);
  QCOMPARE(r.warnings.back().line, Lint::MAX_WARNINGS + 1);
}

void LslLintTest::lslLintCommand()
{
  QJsonObject answer = Control::lint(QJsonObject{{"command", "lsl_lint"}, {"source", "default { state_entry() { integer a; } }"}});
  QCOMPARE(answer["ok"].toBool(), true);
  QCOMPARE(answer["valid"].toBool(), true);
  QCOMPARE(answer["errors"].toArray().size(), 0);
  QCOMPARE(answer["warnings"].toArray().size(), 1);
  const QJsonObject w = answer["warnings"].toArray()[0].toObject();
  QCOMPARE(w["line"].toInt(), 1);
  QCOMPARE(w["column"].toInt(), 35);
  QCOMPARE(w["id"].toString(), QString("unused-local"));
  QCOMPARE(w["message"].toString(), QString("The local variable a is never used."));

  answer = Control::lint(QJsonObject{{"command", "lsl_lint"}, {"source", "default { state_entry() { llOwnerSay(1); } }"}});
  QCOMPARE(answer["ok"].toBool(), true);
  QCOMPARE(answer["valid"].toBool(), false);
  QCOMPARE(answer["warnings"].toArray().size(), 0);
  const QJsonObject e = answer["errors"].toArray()[0].toObject();
  QCOMPARE(e["message"].toString(), QString("Argument 1 of llOwnerSay must be a string, not an integer."));
  QCOMPARE(e["line"].toInt(), 1);
  QCOMPARE(e["column"].toInt(), 38);

  answer = Control::lint(QJsonObject{{"command", "lsl_lint"}});
  QCOMPARE(answer["ok"].toBool(), false);
  QCOMPARE(answer["error"].toString(), QString("Missing \"source\": the LSL script as text."));
  answer = Control::lint(QJsonObject{{"command", "lsl_lint"}, {"source", "x"}, {"extra", 1}});
  QCOMPARE(answer["ok"].toBool(), false);
  QCOMPARE(answer["error"].toString(), QString("Unknown option \"extra\". Options: source."));
}

QTEST_APPLESS_MAIN(LslLintTest)
#include "tst_lsllint.moc"
