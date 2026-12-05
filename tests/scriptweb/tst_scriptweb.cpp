/*
 * PinglyMotion - tests for Script Lab on the web (WP-15): the JSON entry the page calls
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

#include "scriptwebapi.h"

class TestScriptWeb : public QObject
{
  Q_OBJECT

  private:
    static QJsonObject call(const QJsonObject& request) { return ScriptWeb::call(request); }

  private slots:
    void initTestCase() { ScriptWeb::setExamplesDir(QStringLiteral(PINGLYMOTION_EXAMPLES_DIR)); }

    void versionIsPinglyscripts()
    {
      const QJsonObject a = call({{"op", "version"}});
      QVERIFY(a.value("ok").toBool());
      QCOMPARE(a.value("exit").toInt(), 0);
      QCOMPARE(a.value("result").toObject().value("tool").toString(), QStringLiteral("pinglyscript"));
      QVERIFY(!a.value("result").toObject().value("version").toString().isEmpty());
    }

    void checkGoodScript()
    {
      const QJsonObject a = call({{"op", "check"}, {"name", "hello.lsl"},
                                  {"source", "default { state_entry() { llOwnerSay(\"Hi\"); } }"}});
      QCOMPARE(a.value("exit").toInt(), 0);
      const QJsonObject r = a.value("result").toObject();
      QCOMPARE(r.value("command").toString(), QStringLiteral("check"));
      QCOMPARE(r.value("passed").toBool(), true);
      QCOMPARE(r.value("level").toString(), QStringLiteral("syntax-checked"));
      const QJsonObject file = r.value("files").toArray().at(0).toObject();
      QCOMPARE(file.value("file").toString(), QStringLiteral("hello.lsl"));   // the page's name, not a temporary path
      QCOMPARE(file.value("states").toArray(), QJsonArray{"default"});
    }

    void checkFindsCompileErrorWithPlace()
    {
      const QJsonObject a = call({{"op", "check"}, {"name", "bad.lsl"},
                                  {"source", "default\n{\n    state_entry()\n    {\n        llOwnerSay(\"Hi\")\n    }\n}\n"}});
      QCOMPARE(a.value("exit").toInt(), 1);
      const QJsonObject r = a.value("result").toObject();
      QCOMPARE(r.value("passed").toBool(), false);
      QCOMPARE(r.value("errors").toInt(), 1);
      const QJsonObject f = r.value("files").toArray().at(0).toObject().value("findings").toArray().at(0).toObject();
      QCOMPARE(f.value("severity").toString(), QStringLiteral("error"));
      QCOMPARE(f.value("code").toString(), QStringLiteral("compile"));
      QCOMPARE(f.value("file").toString(), QStringLiteral("bad.lsl"));
      QVERIFY(f.value("line").toInt() >= 5);
    }

    void strictTurnsWarningsIntoFailure()
    {
      const QString source = "default { state_entry() { integer unused; llOwnerSay(\"x\"); } }";
      QCOMPARE(call({{"op", "check"}, {"source", source}}).value("exit").toInt(), 0);
      const QJsonObject strict = call({{"op", "check"}, {"source", source}, {"strict", true}});
      QCOMPARE(strict.value("exit").toInt(), 1);
      QVERIFY(strict.value("result").toObject().value("warnings").toInt() >= 1);
    }

    void runShowsTheLog()
    {
      const QJsonObject a = call({{"op", "run"}, {"name", "hello"},
                                  {"source", "default { state_entry() { llOwnerSay(\"Hello, Avatar!\"); } }"}});
      QCOMPARE(a.value("exit").toInt(), 0);
      const QJsonObject r = a.value("result").toObject();
      QCOMPARE(r.value("level").toString(), QStringLiteral("simulated"));
      QVERIFY(r.value("simulation").toString().contains(QStringLiteral("not Second Life")));
      bool said = false;
      for (const QJsonValue& v : r.value("answer").toObject().value("log").toArray())
        if (v.toObject().value("type").toString() == QLatin1String("owner_say") && v.toObject().value("text").toString() == QLatin1String("Hello, Avatar!")) said = true;
      QVERIFY(said);
    }

    void runWithTestExpectations()
    {
      const QString source = "default { state_entry() { llOwnerSay(\"Ready\"); } }";
      QJsonObject ok = call({{"op", "run"}, {"source", source}, {"test", QJsonObject{{"expect", QJsonArray{QJsonObject{{"said", "Ready"}}}}}}});
      QCOMPARE(ok.value("exit").toInt(), 0);
      QCOMPARE(ok.value("result").toObject().value("expects_passed").toInt(), 1);
      QJsonObject fail = call({{"op", "run"}, {"source", source}, {"test", QJsonObject{{"expect", QJsonArray{QJsonObject{{"said", "Gone"}}}}}}});
      QCOMPARE(fail.value("exit").toInt(), 1);
      QCOMPARE(fail.value("result").toObject().value("expects_passed").toInt(), 0);
      QCOMPARE(call({{"op", "run"}, {"source", source}, {"test", "nope"}}).value("ok").toBool(), false);
    }

    void runSecondsOutOfRangeIsAUsageError()
    {
      const QJsonObject a = call({{"op", "run"}, {"source", "default { state_entry() { } }"}, {"seconds", -1}});
      QCOMPARE(a.value("exit").toInt(), 2);
      QVERIFY(a.value("text").toString().contains(QStringLiteral("--seconds")));
    }

    void rlvChecksOwnerSayLines()
    {
      const QString source = "default { state_entry() { llOwnerSay(\"@detach=n\"); llOwnerSay(\"@nosuchthing=n\"); } }";
      const QJsonObject a = call({{"op", "rlv"}, {"name", "lock.lsl"}, {"source", source}});
      QVERIFY(a.value("ok").toBool());
      const QJsonObject r = a.value("result").toObject();
      QCOMPARE(r.value("command").toString(), QStringLiteral("rlv"));
      QCOMPARE(r.value("mode").toString(), QStringLiteral("rlva"));
      QVERIFY(QJsonDocument(r).toJson().contains("rlv-unknown"));
      QCOMPARE(call({{"op", "rlv"}, {"source", source}, {"mode", "rlv"}}).value("result").toObject().value("mode").toString(), QStringLiteral("rlv"));
    }

    void suggestFunctionsWithHelp()
    {
      const QString source = "default { state_entry() { llOwnerS } }";
      const int cursor = source.indexOf("llOwnerS") + 8;
      const QJsonObject a = call({{"op", "suggest"}, {"source", source}, {"cursor", cursor}});
      QVERIFY(a.value("ok").toBool());
      QCOMPARE(a.value("from").toInt(), cursor - 8);
      const QJsonObject first = a.value("items").toArray().at(0).toObject();
      QCOMPARE(first.value("name").toString(), QStringLiteral("llOwnerSay"));
      QCOMPARE(first.value("kind").toString(), QStringLiteral("Function"));
      QVERIFY(!first.value("plain").toString().isEmpty());
      QVERIFY(first.value("callable").toBool());
    }

    void suggestRlvAfterAt()
    {
      const QString source = "default { state_entry() { llOwnerSay(\"@deta\"); } }";
      const int cursor = source.indexOf("@deta") + 5;
      const QJsonObject a = call({{"op", "suggest"}, {"source", source}, {"cursor", cursor}});
      bool detach = false;
      for (const QJsonValue& v : a.value("items").toArray())
        if (v.toObject().value("name").toString().startsWith(QLatin1String("detach"))) detach = true;
      QVERIFY(detach);
      QCOMPARE(call({{"op", "suggest"}, {"source", source}, {"cursor", 9999}}).value("ok").toBool(), false);
    }

    void helpAndNames()
    {
      const QJsonObject h = call({{"op", "help"}, {"name", "llSetTimerEvent"}});
      QVERIFY(h.value("found").toBool());
      QVERIFY(!h.value("plain").toString().isEmpty());
      QCOMPARE(call({{"op", "help"}, {"name", "notAName"}}).value("found").toBool(), false);
      const QJsonObject names = call({{"op", "names"}}).value("names").toObject();
      QVERIFY(names.value("function").toArray().contains(QJsonValue("llOwnerSay")));
      QVERIFY(names.value("event").toArray().contains(QJsonValue("touch_start")));
      QVERIFY(names.value("constant").toArray().contains(QJsonValue("PERMISSION_TRIGGER_ANIMATION")));
    }

    void examplesComeFromTheExampleFolder()
    {
      const QJsonArray list = call({{"op", "examples"}}).value("examples").toArray();
      QStringList found;
      for (const QJsonValue& v : list) found << v.toObject().value("name").toString();
      QVERIFY(found.contains(QStringLiteral("hello.lsl")));
      QVERIFY(found.contains(QStringLiteral("rlv_lock.lsl")));
      for (const QJsonValue& v : list) QVERIFY(!v.toObject().value("source").toString().isEmpty());
    }

    void safeNames()
    {
      QCOMPARE(ScriptWeb::safeName(""), QStringLiteral("script.lsl"));
      QCOMPARE(ScriptWeb::safeName("../../etc/passwd"), QStringLiteral("passwd.lsl"));
      QCOMPARE(ScriptWeb::safeName("my door.LSL"), QStringLiteral("my_door.lsl"));
      QCOMPARE(ScriptWeb::safeName("...hidden"), QStringLiteral("hidden.lsl"));
      QCOMPARE(ScriptWeb::safeName("test"), QStringLiteral("script.lsl"));   // never the name of the test file
      QCOMPARE(ScriptWeb::safeName(QString(200, 'a')).size(), ScriptWeb::MAX_NAME_CHARS);
      // WP-20 part 3: SLua names keep their ending, so the script is checked and run as SLua
      QCOMPARE(ScriptWeb::safeName("door.luau"), QStringLiteral("door.luau"));
      QCOMPARE(ScriptWeb::safeName("Door.SLUA"), QStringLiteral("Door.slua"));
      QCOMPARE(ScriptWeb::safeName("x.luau"), QStringLiteral("x.luau"));
      QCOMPARE(ScriptWeb::safeName(QString(200, 'a') + ".luau").size(), ScriptWeb::MAX_NAME_CHARS);
      QVERIFY(ScriptWeb::safeName(QString(200, 'a') + ".luau").endsWith(".luau"));
    }

    void wrongRequests()
    {
      auto parse = [](const QByteArray& text) { return QJsonDocument::fromJson(ScriptWeb::call(text)).object(); };
      QCOMPARE(parse("not json").value("ok").toBool(), false);
      QCOMPARE(parse("[1,2]").value("ok").toBool(), false);
      QCOMPARE(parse("{\"op\":\"format_disk\"}").value("ok").toBool(), false);
      QCOMPARE(parse(QByteArray(ScriptWeb::MAX_REQUEST_BYTES + 1, ' ')).value("error").toString(), QStringLiteral("The request is too large."));
      QCOMPARE(call({{"op", "check"}, {"source", 5}}).value("ok").toBool(), false);
      QCOMPARE(parse("{\"op\":\"version\"}").value("ok").toBool(), true);
    }
};

QTEST_GUILESS_MAIN(TestScriptWeb)
#include "tst_scriptweb.moc"
