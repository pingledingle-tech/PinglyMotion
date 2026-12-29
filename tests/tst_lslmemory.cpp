/*
 * Test: the memory a script sees in the Script Lab sandbox (src/scriptlab/lsl/memmodel.*, interp.*)
 *
 *  - the code size is built from the parts of the script (CodeModel): a fixed base, functions and event handlers,
 *    global variables by type, built-in calls (with the first use of each), stack blocks where a handler calls a
 *    built-in function (a vector takes 3 places, a rotation 4), the other lines, the operators and each text once
 *  - llGetUsedMemory gives the code and the values now; llGetFreeMemory gives the lowest free memory the script has had
 *  - memory a script took is not given back while it runs: a list built and emptied keeps its memory taken until
 *    a reset or a change of state
 *  - llSetMemoryLimit refuses a limit below what the script uses (code included)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QJsonArray>
#include <QTest>

#include "scriptlab/lsl/control.h"
#include "scriptlab/lsl/memmodel.h"
#include "scriptlab/lsl/parser.h"

using namespace lsl;

class LslMemoryTest : public QObject
{
  Q_OBJECT

  private slots:
    void emptyScript();
    void globalsByType();
    void builtinCalls();
    void stackBlocks();
    void vectorAndRotationTakeMorePlaces();
    void noBlocksWithoutBuiltinCall();
    void plainLines();
    void operators();
    void sameTextCountsOnce();
    void ownFunctionIsNotBuiltin();
    void usedMemoryHoldsTheCode();
    void freeMemoryIsTheLowest();
    void emptyTextKeepsItsMemory();
    void resetGivesMemoryBack();
    void stateChangeGivesMemoryBack();
    void setMemoryLimitCountsTheCode();
    void answerHasTheCode();

  private:
    static CodeSize size(const QString& source);
    static QStringList said(const QJsonObject& answer);
};

CodeSize LslMemoryTest::size(const QString& source)
{
  const Parser::Result r = Parser::parse(source);
  if (!r.ok()) qFatal("does not parse: %s", qPrintable(source));
  return estimateCodeSize(*r.script);
}

QStringList LslMemoryTest::said(const QJsonObject& answer)
{
  QStringList out;
  if (!answer["ok"].toBool()) return QStringList{"NOT OK: " + answer["error"].toString()};
  for (const QJsonValue& v : answer["log"].toArray())
    if (v.toObject()["type"].toString() == "owner_say") out << v.toObject()["text"].toString();
  return out;
}

void LslMemoryTest::emptyScript()
{
  const CodeSize s = size("default { state_entry() { } }");
  QCOMPARE(s.base, qint64(CodeModel::BASE));
  QCOMPARE(s.functions, qint64(CodeModel::FUNCTION));
  QCOMPARE(s.total(), qint64(CodeModel::BASE + CodeModel::FUNCTION));
}

void LslMemoryTest::globalsByType()
{
  const CodeSize s = size("integer a; float b; key c; string d; list e; vector f; rotation g;\n"
                          "default { state_entry() { } }");
  QCOMPARE(s.globals, qint64(CodeModel::GLOBAL_INTEGER + CodeModel::GLOBAL_FLOAT + CodeModel::GLOBAL_KEY + CodeModel::GLOBAL_STRING
                             + CodeModel::GLOBAL_LIST + CodeModel::GLOBAL_VECTOR + CodeModel::GLOBAL_ROTATION));
  QVERIFY(CodeModel::GLOBAL_ROTATION > CodeModel::GLOBAL_VECTOR);
  QVERIFY(CodeModel::GLOBAL_VECTOR > CodeModel::GLOBAL_STRING);
  QVERIFY(CodeModel::GLOBAL_STRING > CodeModel::GLOBAL_INTEGER);
}

void LslMemoryTest::builtinCalls()
{
  // two calls of llOwnerSay (one text each), one of llInstantMessage (two texts: a key and a string) and one of
  // llGetOwner (no arguments); the first use of each of the three functions is counted once
  const CodeSize s = size("default { state_entry() {\n"
                          "  llOwnerSay(\"a\");\n"
                          "  llOwnerSay(\"a\");\n"
                          "  llInstantMessage(llGetOwner(), \"a\");\n"
                          "} }");
  QCOMPARE(s.builtinCalls, qint64(2 * CodeModel::BUILTIN_CALL + CodeModel::BUILTIN_CALL_TEXTS + CodeModel::BUILTIN_CALL
                                  + 3 * CodeModel::BUILTIN_FIRST_USE));
  QCOMPARE(s.lines, qint64(0));   // statements that are only a built-in call cost the call
  QVERIFY(CodeModel::BUILTIN_CALL_TEXTS > CodeModel::BUILTIN_CALL);
}

void LslMemoryTest::stackBlocks()
{
  auto handler = [](int locals) {
    QString body;
    for (int i = 0; i < locals; ++i) body += QString("  integer v%1;\n").arg(i);
    return "default { state_entry() {\n" + body + "  llOwnerSay(\"x\");\n} }";
  };
  QCOMPARE(size(handler(0)).stackBlocks, qint64(0));
  QCOMPARE(size(handler(1)).stackBlocks, qint64(CodeModel::STACK_BLOCK));
  QCOMPARE(size(handler(CodeModel::STACK_SLOTS)).stackBlocks, qint64(CodeModel::STACK_BLOCK));
  QCOMPARE(size(handler(CodeModel::STACK_SLOTS + 1)).stackBlocks, qint64(2 * CodeModel::STACK_BLOCK));
  // parameters take places too: touch_start has one
  QCOMPARE(size("default { touch_start(integer n) { llOwnerSay(\"x\"); } }").stackBlocks, qint64(CodeModel::STACK_BLOCK));
}

void LslMemoryTest::vectorAndRotationTakeMorePlaces()
{
  QCOMPARE(stackSlots(Type::Integer), 1);
  QCOMPARE(stackSlots(Type::List), 1);
  QCOMPARE(stackSlots(Type::Vector), CodeModel::SLOTS_VECTOR);
  QCOMPARE(stackSlots(Type::Rotation), CodeModel::SLOTS_ROTATION);
  // 3 rotations (12 places) fit one block; one more integer needs a second
  QCOMPARE(size("default { state_entry() { rotation a; rotation b; rotation c; llOwnerSay(\"x\"); } }").stackBlocks,
           qint64(CodeModel::STACK_BLOCK));
  QCOMPARE(size("default { state_entry() { rotation a; rotation b; rotation c; integer d; llOwnerSay(\"x\"); } }").stackBlocks,
           qint64(2 * CodeModel::STACK_BLOCK));
}

void LslMemoryTest::noBlocksWithoutBuiltinCall()
{
  QCOMPARE(size("integer f(integer a) { integer b = a + 1; return b; }\n"
                "default { state_entry() { f(1); } }").stackBlocks, qint64(0));
}

void LslMemoryTest::plainLines()
{
  QString body;
  for (int i = 0; i < 200; ++i) body += "  x = x + i;\n";
  const CodeSize s = size("default { state_entry() {\n  integer x; integer i;\n" + body + "} }");
  QCOMPARE(s.lines, qint64(200 * CodeModel::LINE));
  QCOMPARE(s.operators, qint64(200 * CodeModel::OPERATOR));   // the +, not the =
}

void LslMemoryTest::operators()
{
  // +, >, &&, <, ++, +=, ! and ~ count; =, the minus of a number, a cast and the < > of a vector do not
  const CodeSize s = size("default { state_entry() { integer a = -1; vector v = <1, 2, 3>; if (a + 1 > 0 && a < 5) a++; a += 2; a = !a; a = ~a; string t = (string)a; } }");
  QCOMPARE(s.operators, qint64(8 * CodeModel::OPERATOR));
}

void LslMemoryTest::sameTextCountsOnce()
{
  const CodeSize once = size("default { state_entry() { string a = \"hello\"; } }");
  const CodeSize twice = size("default { state_entry() { string a = \"hello\"; string b = \"hello\"; } }");
  QCOMPARE(once.texts, qint64(5 * CodeModel::TEXT_PER_CHAR));
  QCOMPARE(twice.texts, once.texts);
}

void LslMemoryTest::ownFunctionIsNotBuiltin()
{
  const CodeSize s = size("say() { }\n"
                          "default { state_entry() { say(); } }");
  QCOMPARE(s.builtinCalls, qint64(0));
  QCOMPARE(s.functions, qint64(2 * CodeModel::FUNCTION));
  QCOMPARE(s.lines, qint64(CodeModel::LINE));
}

void LslMemoryTest::usedMemoryHoldsTheCode()
{
  const QString source = "default { state_entry() { llOwnerSay((string)llGetUsedMemory()); } }";
  const qint64 code = size(source).total();
  const QStringList out = said(Control::run(QJsonObject{{"command", "lsl_run"}, {"source", source}, {"seconds", 1}}));
  QCOMPARE(out.size(), 1);
  // the code, and the few values of the running handler
  QVERIFY2(out[0].toLongLong() >= code && out[0].toLongLong() < code + 200, qPrintable(out[0]));
  QVERIFY(code > CodeModel::BASE);
}

void LslMemoryTest::freeMemoryIsTheLowest()
{
  // a list of 300 numbers is built and emptied: free memory does not come back (the memory taken is kept), while used
  // memory is the use now and goes down
  const QString source = "list big;\n"
                         "default { state_entry() {\n"
                         "  integer full; integer used; integer i;\n"
                         "  integer before = llGetFreeMemory();\n"
                         "  for (i = 0; i < 300; ++i) big += i;\n"
                         "  full = llGetFreeMemory();\n"
                         "  used = llGetUsedMemory();\n"
                         "  big = [];\n"
                         "  llOwnerSay((string)(full < before - 4000) + \" \" + (string)(llGetFreeMemory() == full) + \" \" + (string)(llGetUsedMemory() < used - 4000));\n"
                         "} }";
  QCOMPARE(said(Control::run(QJsonObject{{"command", "lsl_run"}, {"source", source}, {"seconds", 1}})), QStringList({"1 1 1"}));
}

void LslMemoryTest::emptyTextKeepsItsMemory()
{
  // a long text set to "" does not give its memory back
  const QString source = "string s;\n"
                         "default { state_entry() {\n"
                         "  integer full; integer i;\n"
                         "  for (i = 0; i < 100; ++i) s += \"0123456789\";\n"
                         "  full = llGetFreeMemory();\n"
                         "  s = \"\";\n"
                         "  llOwnerSay((string)(llGetFreeMemory() == full));\n"
                         "} }";
  QCOMPARE(said(Control::run(QJsonObject{{"command", "lsl_run"}, {"source", source}, {"seconds", 1}})), QStringList({"1"}));
}

void LslMemoryTest::resetGivesMemoryBack()
{
  const QString source = "list big;\n"
                         "default { state_entry() {\n"
                         "  if (llLinksetDataRead(\"done\") == \"\") {\n"
                         "    integer i; for (i = 0; i < 300; ++i) big += i;\n"
                         "    big = [];\n"
                         "    llLinksetDataWrite(\"before\", (string)llGetFreeMemory());\n"
                         "    llLinksetDataWrite(\"done\", \"1\");\n"
                         "    llResetScript();\n"
                         "  }\n"
                         "  llOwnerSay((string)(llGetFreeMemory() > (integer)llLinksetDataRead(\"before\") + 4000));\n"
                         "} }";
  QCOMPARE(said(Control::run(QJsonObject{{"command", "lsl_run"}, {"source", source}, {"seconds", 1}})), QStringList({"1"}));
}

void LslMemoryTest::stateChangeGivesMemoryBack()
{
  const QString source = "list big; integer low;\n"
                         "default { state_entry() {\n"
                         "  integer i; for (i = 0; i < 300; ++i) big += i;\n"
                         "  big = [];\n"
                         "  low = llGetFreeMemory();\n"
                         "  state two;\n"
                         "} }\n"
                         "state two { state_entry() { llOwnerSay((string)(llGetFreeMemory() > low + 4000)); } }";
  const QStringList expected{CodeModel::STATE_CHANGE_FREES ? "1" : "0"};
  QCOMPARE(said(Control::run(QJsonObject{{"command", "lsl_run"}, {"source", source}, {"seconds", 1}})), expected);
}

void LslMemoryTest::setMemoryLimitCountsTheCode()
{
  // the code alone is more than 2048 bytes, so a limit of 2048 is refused; one of 32768 is kept
  // (LSL works out an expression from right to left, so each call has its own line)
  const QString source = "default { state_entry() {\n"
                         "  integer low = llSetMemoryLimit(2048);\n"
                         "  integer ok = llSetMemoryLimit(32768);\n"
                         "  llOwnerSay((string)low + (string)ok + \" \" + (string)llGetMemoryLimit());\n"
                         "} }";
  QCOMPARE(said(Control::run(QJsonObject{{"command", "lsl_run"}, {"source", source}, {"seconds", 1}})), QStringList({"01 32768"}));
}

void LslMemoryTest::answerHasTheCode()
{
  const QString source = "default { state_entry() { } }";
  const QJsonObject object{{"name", "a"}, {"scripts", QJsonArray{QJsonObject{{"name", "s"}, {"source", source}}}}};
  const QJsonObject answer = Control::run(QJsonObject{{"command", "lsl_run"}, {"objects", QJsonArray{object}}, {"seconds", 1}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  const QJsonObject script = answer["objects"].toArray().at(0).toObject()["scripts"].toArray().at(0).toObject();
  QCOMPARE(script["memory_code"].toDouble(), double(CodeModel::BASE + CodeModel::FUNCTION));
}

QTEST_GUILESS_MAIN(LslMemoryTest)
#include "tst_lslmemory.moc"
