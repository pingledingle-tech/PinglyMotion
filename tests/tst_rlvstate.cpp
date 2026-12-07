/*
 * PinglyMotion - tests for the Script Lab's RLV restriction state (issue 287)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QSignalSpy>
#include <QtTest>

#include "scriptlab/rlvbehaviours.h"
#include "scriptlab/rlvstate.h"
#include "scriptlab/utf8cut.h"

class TestRlvState : public QObject
{
  Q_OBJECT

  private slots:
    void addAndRemove();
    void duplicate();
    void clearAll();
    void clearWithFilter();
    void unknownBehaviour();
    void badSyntaxInALine();
    void multipleCommandsInOneLine();
    void replyOnChannel();
    void version();
    void getStatus();
    void options();
    void twoObjectsSameRestriction();
    void forceIsRetained();
    void reset();
    void limits();
    void changedSignal();
    void utf8Cut();
    void replyCutInUtf8Bytes();
    void avatarAnswers();
    // Kokua findings, 3 Dec 2026 (fixtures: the answers Kokua 26.4.0 gave)
    void kokuaVersionAnswers();
    void kokuaZoomFollowsRestrictions();
    void kokuaUnknownQuestions();
    void kokuaListLengths();
    void firestormAnswers();
    void kokuaFolderAnswers();
    void kokuaFolderForce();
    void folderForceDetails();
    void folderLimitsAndHidden();
    void folderNamesAsRlva();

  private:
    // #RLV > PinglyTest > Sub > "ting" (right hand), as in Kokua tests 5b and 6
    static RlvState::SharedFolder kokuaFolder(bool worn)
    {
      RlvState::SharedItem ting;
      ting.name = "ting";
      ting.point = 6;
      ting.worn = worn;
      RlvState::SharedFolder sub;
      sub.name = "Sub";
      sub.items.push_back(ting);
      RlvState::SharedFolder test;
      test.name = "PinglyTest";
      test.folders.push_back(sub);
      RlvState::SharedFolder root;
      root.folders.push_back(test);
      return root;
    }
    static QString ask(RlvState& state, const QString& line)
    {
      const RlvState::ApplyResult r = state.apply("tester", line);
      return r.replies.isEmpty() ? QStringLiteral("<silent>") : r.replies.first().text;
    }

    static QList<Rlv::Result> results(const RlvState::ApplyResult& r)
    {
      QList<Rlv::Result> list;
      for (const RlvState::Outcome& o : r.outcomes) list << o.result;
      return list;
    }
};

void TestRlvState::addAndRemove()
{
  RlvState state;
  RlvState::ApplyResult r = state.apply("collar", "@detach=n");
  QVERIFY(r.ok());
  QCOMPARE(results(r), QList<Rlv::Result>{Rlv::Result::Success});
  QVERIFY(state.has("detach"));
  QCOMPARE(state.actions().value("detach"), false);
  QCOMPARE(state.actions().value("fly"), true);

  r = state.apply("collar", "@detach=y");
  QCOMPARE(results(r), QList<Rlv::Result>{Rlv::Result::Success});
  QVERIFY(!state.has("detach"));
  QCOMPARE(state.actions().value("detach"), true);
  QVERIFY(state.objects().isEmpty());   // an object without restrictions is dropped

  // removing what is not set is a success of its own kind
  r = state.apply("collar", "@detach=y");
  QCOMPARE(results(r), QList<Rlv::Result>{Rlv::Result::Unset});
}

void TestRlvState::duplicate()
{
  RlvState state;
  state.apply("collar", "@fly=n");
  const RlvState::ApplyResult r = state.apply("collar", "@fly=add");
  QCOMPARE(results(r), QList<Rlv::Result>{Rlv::Result::Duplicate});
  QCOMPARE(state.count("fly"), 1);
  QCOMPARE(state.restrictions().size(), 1);
}

void TestRlvState::clearAll()
{
  RlvState state;
  state.apply("collar", "@detach=n,sendim=n");
  state.apply("hud", "@fly=n");
  const RlvState::ApplyResult r = state.apply("collar", "@clear");
  QCOMPARE(results(r), QList<Rlv::Result>{Rlv::Result::Success});
  // only the sending object's restrictions go
  QVERIFY(!state.has("detach"));
  QVERIFY(!state.has("sendim"));
  QVERIFY(state.has("fly"));
  QCOMPARE(state.objects().keys(), QStringList{"hud"});
  // @clear from an object without restrictions is fine
  QCOMPARE(results(state.apply("nobody", "@clear")), QList<Rlv::Result>{Rlv::Result::Success});
}

void TestRlvState::clearWithFilter()
{
  RlvState state;
  state.apply("collar", "@tplm=n,tploc=n,tplure=n,fly=n,sendim:12=n");
  state.apply("collar", "@clear=tp");
  QVERIFY(!state.has("tplm"));
  QVERIFY(!state.has("tploc"));
  QVERIFY(!state.has("tplure"));
  QVERIFY(state.has("fly"));
  // the filter also matches the option part
  QVERIFY(state.has("sendim", "12"));
  state.apply("collar", "@clear=12");
  QVERIFY(!state.has("sendim", "12"));
  QCOMPARE(state.objects().value("collar"), QStringList{"fly"});
}

void TestRlvState::unknownBehaviour()
{
  RlvState state;
  const RlvState::ApplyResult r = state.apply("collar", "@dance=n");
  QVERIFY(r.ok());   // the line itself is fine
  QCOMPARE(results(r), QList<Rlv::Result>{Rlv::Result::Failed});
  QVERIFY(r.outcomes[0].reason.contains("unknown behaviour"));
  QVERIFY(state.restrictions().isEmpty());
}

void TestRlvState::badSyntaxInALine()
{
  RlvState state;
  RlvState::ApplyResult r = state.apply("collar", "@detach,fly=n,sendim=maybe");
  QVERIFY(r.ok());
  QCOMPARE(results(r), (QList<Rlv::Result>{Rlv::Result::Failed, Rlv::Result::Success, Rlv::Result::Failed}));
  QVERIFY(!r.outcomes[0].reason.isEmpty());
  QVERIFY(!r.outcomes[2].reason.isEmpty());
  QCOMPARE(state.objects().value("collar"), QStringList{"fly"});

  // a line without "@" is refused as a whole
  r = state.apply("collar", "detach=n");
  QVERIFY(!r.ok());
  QVERIFY(r.outcomes.isEmpty());
}

void TestRlvState::multipleCommandsInOneLine()
{
  RlvState state;
  const RlvState::ApplyResult r = state.apply("collar", "@detach=n,sendim=n");
  QCOMPARE(results(r), (QList<Rlv::Result>{Rlv::Result::Success, Rlv::Result::Success}));
  QCOMPARE(state.restrictions().size(), 2);
  QCOMPARE(state.objects().value("collar"), (QStringList{"detach", "sendim"}));
  QCOMPARE(state.actions().value("detach"), false);
  QCOMPARE(state.actions().value("sendim"), false);
}

void TestRlvState::replyOnChannel()
{
  RlvState state;
  const RlvState::ApplyResult r = state.apply("collar", "@versionnum=12345,fly=n,versionnum=7");
  QCOMPARE(r.replies.size(), 2);
  QCOMPARE(r.replies[0].channel, 12345);
  QCOMPARE(r.replies[0].text, QString("3040300"));
  QCOMPARE(r.replies[1].channel, 7);
  QVERIFY(state.has("fly"));
}

void TestRlvState::version()
{
  RlvState state;
  const RlvState::ApplyResult r = state.apply("collar", "@version=1,versionnew=2,versionnum=3");
  QCOMPARE(r.replies.size(), 3);
  QCOMPARE(r.replies[0].text, QString("RestrainedLife viewer v3.4.3 (PinglyMotion Script Lab)"));
  QCOMPARE(r.replies[1].text, QString("RestrainedLove viewer v3.4.3 (PinglyMotion Script Lab)"));
  QCOMPARE(r.replies[2].text, QString("3040300"));
  QVERIFY(state.restrictions().isEmpty());   // questions hold nothing
}

void TestRlvState::getStatus()
{
  RlvState state;
  state.apply("collar", "@detach=n,sendim=n,sendim:12=n");
  state.apply("hud", "@fly=n");

  RlvState::ApplyResult r = state.apply("collar", "@getstatus=2222");
  QCOMPARE(r.replies.size(), 1);
  QCOMPARE(r.replies[0].channel, 2222);
  QCOMPARE(r.replies[0].text, QString("/detach/sendim/sendim:12"));

  r = state.apply("collar", "@getstatus:send=2222");
  QCOMPARE(r.replies[0].text, QString("/sendim/sendim:12"));

  r = state.apply("collar", "@getstatus:send;|=2222");
  QCOMPARE(r.replies.size(), 1);
  QCOMPARE(r.replies[0].text, QString("|sendim|sendim:12"));

  r = state.apply("collar", "@getstatusall=5");
  QCOMPARE(r.replies[0].text, QString("/detach/sendim/sendim:12/fly"));

  // an object without restrictions gets an empty answer
  r = state.apply("other", "@getstatus=5");
  QCOMPARE(r.replies.size(), 1);
  QVERIFY(r.replies[0].text.isEmpty());
}

void TestRlvState::options()
{
  RlvState state;
  const QString uuid = "00000000-0000-0000-0000-000000000001";
  state.apply("collar", "@sendim:" + uuid + "=n");
  QVERIFY(state.has("sendim", uuid));
  QVERIFY(!state.has("sendim"));
  // an exception alone does not block sending IMs
  QCOMPARE(state.actions().value("sendim"), true);

  state.apply("collar", "@sendim=n");
  QCOMPARE(state.actions().value("sendim"), false);
  QCOMPARE(state.restrictions().size(), 2);
  QCOMPARE(state.restrictions()[0].option, uuid);

  state.apply("collar", "@sendim:" + uuid + "=y");
  QVERIFY(!state.has("sendim", uuid));
  QVERIFY(state.has("sendim"));
}

void TestRlvState::twoObjectsSameRestriction()
{
  RlvState state;
  state.apply("collar", "@detach=n");
  state.apply("cuffs", "@detach=n");
  QCOMPARE(state.count("detach"), 2);
  QCOMPARE(state.restrictions().size(), 2);

  state.apply("collar", "@detach=y");
  QCOMPARE(state.count("detach"), 1);
  QVERIFY(state.has("detach"));   // the cuffs still hold it
  QCOMPARE(state.actions().value("detach"), false);

  state.apply("cuffs", "@clear");
  QCOMPARE(state.count("detach"), 0);
  QCOMPARE(state.actions().value("detach"), true);
}

void TestRlvState::forceIsRetained()
{
  RlvState state;
  const RlvState::ApplyResult r = state.apply("collar", "@unsit=force,fly=force,showinv=force");
  QCOMPARE(results(r), (QList<Rlv::Result>{Rlv::Result::Retained, Rlv::Result::Retained, Rlv::Result::Failed}));
  QVERIFY(!r.outcomes[0].reason.isEmpty());
  QVERIFY(state.restrictions().isEmpty());
}

void TestRlvState::reset()
{
  RlvState state;
  state.apply("collar", "@detach=n,sendim=n");
  state.apply("hud", "@fly=n");
  state.reset();
  QVERIFY(state.restrictions().isEmpty());
  QVERIFY(state.objects().isEmpty());
  QCOMPARE(state.count("detach"), 0);
  for (bool allowed : state.actions()) QVERIFY(allowed);
}

void TestRlvState::limits()
{
  RlvState state;
  QVERIFY(!state.apply("", "@fly=n").ok());
  QVERIFY(!state.apply(QString(RlvState::MAX_OBJECT_ID_LENGTH + 1, 'a'), "@fly=n").ok());
  QVERIFY(!state.apply("bad/id", "@fly=n").ok());
  QVERIFY(!state.apply(" collar", "@fly=n").ok());
  QVERIFY(state.apply("Collar 2.0_x-y", "@fly=n").ok());
  state.reset();

  for (int i = 0; i < RlvState::MAX_OBJECTS; i++)
    QCOMPARE(results(state.apply(QString("obj%1").arg(i), "@fly=n")), QList<Rlv::Result>{Rlv::Result::Success});
  const RlvState::ApplyResult r = state.apply("one-too-many", "@fly=n");
  QCOMPARE(results(r), QList<Rlv::Result>{Rlv::Result::Failed});
  QCOMPARE(state.objects().size(), RlvState::MAX_OBJECTS);
  state.reset();

  // OpenCollar test round 2, gap 2: no viewer limits one object to 128; the sandbox's memory guard is 65536 in all
  QVERIFY(RlvState::MAX_RESTRICTIONS >= 65536);
  for (int i = 0; i < 1200; i++)
    QCOMPARE(results(state.apply("collar", QString("@sendim:%1=n").arg(i))), QList<Rlv::Result>{Rlv::Result::Success});
  QCOMPARE(state.restrictions().size(), 1200);
  QCOMPARE(results(state.apply("collar", "@sendim:5=n")), QList<Rlv::Result>{Rlv::Result::Duplicate});
  for (int i = 1200; i < RlvState::MAX_RESTRICTIONS; i++)
    state.apply(QString("obj%1").arg(i % 8), QString("@sendim:%1=n").arg(i));
  QCOMPARE(state.restrictions().size(), RlvState::MAX_RESTRICTIONS);
  const RlvState::ApplyResult full = state.apply("collar", "@fly=n");
  QCOMPARE(results(full), QList<Rlv::Result>{Rlv::Result::Failed});
  QCOMPARE(full.outcomes[0].reason, QString("the sandbox already holds 65536 restrictions, the most it keeps to guard its memory; this is not a viewer limit (Firestorm and Kokua have none)"));
  // lifting one makes room again, and @clear keeps the count right
  QCOMPARE(results(state.apply("collar", "@sendim:5=y")), QList<Rlv::Result>{Rlv::Result::Success});
  QCOMPARE(results(state.apply("collar", "@fly=n")), QList<Rlv::Result>{Rlv::Result::Success});
  state.apply("collar", "@clear");
  QCOMPARE(results(state.apply("collar", "@sendim:5=n")), QList<Rlv::Result>{Rlv::Result::Success});
  state.reset();
  for (int i = 0; i < 128; i++) state.apply("collar", QString("@sendim:%1=n").arg(i));

  // a long answer is cut to one chat message
  const RlvState::ApplyResult status = state.apply("collar", "@getstatus=9");
  QCOMPARE(status.replies[0].text.length(), 1023);
  QCOMPARE(RlvState::MAX_REPLY_BYTES, 1023);
}

void TestRlvState::changedSignal()
{
  RlvState state;
  QSignalSpy spy(&state, &RlvState::changed);
  state.apply("collar", "@detach=n,sendim=n");
  QCOMPARE(spy.count(), 1);   // once per line
  state.apply("collar", "@version=5");
  QCOMPARE(spy.count(), 1);   // a question changes nothing
  state.apply("collar", "@detach=n");
  QCOMPARE(spy.count(), 1);   // a duplicate changes nothing
  state.apply("collar", "@clear");
  QCOMPARE(spy.count(), 2);
  state.reset();
  QCOMPARE(spy.count(), 2);   // nothing to reset
}

void TestRlvState::utf8Cut()
{
  const QString e(QChar(0xE9));                              // 2 bytes
  const QString euro(QChar(0x20AC));                         // 3 bytes
  const QString emoji = QString::fromUcs4(U"\U0001F600");    // 4 bytes, 2 UTF-16 units
  QCOMPARE(Utf8Cut::bytes(QString("abc")), qsizetype(3));
  QCOMPARE(Utf8Cut::bytes(e + euro + emoji), qsizetype(9));
  QCOMPARE(Utf8Cut::bytes(QString(QChar(0xD800))), qsizetype(3));   // a lone surrogate is written as U+FFFD
  QCOMPARE(Utf8Cut::prefix(QString(1100, 'x'), 1023), QString(1023, 'x'));
  QCOMPARE(Utf8Cut::prefix(QString(1023, 'x'), 1023), QString(1023, 'x'));
  QCOMPARE(Utf8Cut::prefix(e.repeated(600), 1023), e.repeated(511));         // 1022 bytes, the next would split
  QCOMPARE(Utf8Cut::prefix(euro.repeated(400), 1023), euro.repeated(341));   // 1023 bytes
  QCOMPARE(Utf8Cut::prefix(emoji.repeated(300), 1023), emoji.repeated(255)); // 1020 bytes, never half a pair
  QCOMPARE(Utf8Cut::prefix("ab" + euro, 4), QString("ab"));
  QCOMPARE(Utf8Cut::prefix("ab" + euro, 5), "ab" + euro);
  QCOMPARE(Utf8Cut::prefix(QString("abc"), 0), QString());
  // a real U+FFFD in the text is kept, not taken for a broken character
  const QString replacement(QChar(0xFFFD));
  QCOMPARE(Utf8Cut::prefix(QString(1020, 'x') + replacement + "y", 1023), QString(1020, 'x') + replacement);
  // the same answer as encoding and checking each cut by hand
  const QString mixed = (QString("a") + e + euro + emoji).repeated(150);
  const QString cut = Utf8Cut::prefix(mixed, 1023);
  QVERIFY(cut.toUtf8().size() <= 1023);
  QVERIFY(mixed.startsWith(cut));
  QVERIFY(cut.size() < mixed.size());
  int next = cut.size();
  const int nextLength = mixed.at(next).isHighSurrogate() ? 2 : 1;
  QVERIFY((cut + mixed.mid(next, nextLength)).toUtf8().size() > 1023);
}

void TestRlvState::replyCutInUtf8Bytes()
{
  // an answer longer than one chat line is cut at 1023 UTF-8 bytes, between whole characters:
  // getstatus with the separator "\u20ac" (3 bytes) and 128 restrictions makes an answer far over the limit
  RlvState state;
  for (int i = 0; i < 128; i++) state.apply("collar", QString("@sendim:%1=n").arg(i));
  const QString euro(QChar(0x20AC));
  const RlvState::ApplyResult status = state.apply("collar", "@getstatus:;" + euro + "=9");
  QCOMPARE(status.replies.size(), 1);
  QString whole;
  for (int i = 0; i < 128; i++) whole += euro + QString("sendim:%1").arg(i);
  // the expected start, worked out character by character with toUtf8
  QString expected;
  for (const QChar c : whole)
  {
    if ((expected + c).toUtf8().size() > 1023) break;
    expected += c;
  }
  QCOMPARE(status.replies[0].text, expected);
  QVERIFY(status.replies[0].text.toUtf8().size() <= 1023);
  QVERIFY(status.replies[0].text.length() < 1023);   // counted in characters it would have been too long
}

namespace
{
  struct FakeAvatar : RlvState::Avatar
  {
    QString sitOn;
    QSet<int> points;
    QString sitId() const override { return sitOn; }
    QSet<int> attachmentPoints() const override { return points; }
  };
}

void TestRlvState::avatarAnswers()
{
  RlvState state;
  const QString nullKey = "00000000-0000-0000-0000-000000000000";
  const auto answer = [&state](const QString& line) { return state.apply("collar", line).replies.value(0).text; };
  // without an avatar: the fixed answers
  QCOMPARE(state.avatar(), static_cast<const RlvState::Avatar*>(nullptr));
  QCOMPARE(answer("@getsitid=1"), nullKey);
  QCOMPARE(answer("@getattach=1"), QString(56, '0'));
  QCOMPARE(answer("@getattach:neck=1"), QString("0"));

  // with one: what it sits on and where something is worn (39 neck, 2 skull, 35 the HUD center, 50 alt left eye)
  FakeAvatar avatar;
  avatar.sitOn = "c0ffee00-0000-4000-8000-0000000000aa";
  avatar.points = {39, 2, 35, 50};
  QCOMPARE(state.setAvatar(&avatar), static_cast<const RlvState::Avatar*>(nullptr));
  QCOMPARE(state.avatar(), static_cast<const RlvState::Avatar*>(&avatar));
  QCOMPARE(answer("@getsitid=1"), avatar.sitOn);
  QString worn(56, '0');
  worn[2] = '1';
  worn[35] = '1';
  worn[39] = '1';
  worn[50] = '1';
  QCOMPARE(answer("@getattach=1"), worn);
  QCOMPARE(answer("@getattach:neck=1"), QString("1"));
  QCOMPARE(answer("@getattach:skull=1"), QString("1"));
  QCOMPARE(answer("@getattach:center=1"), QString("1"));
  QCOMPARE(answer("@getattach:chest=1"), QString("0"));
  QCOMPARE(answer("@getattach:none=1"), QString("0"));
  QCOMPARE(answer("@getattach:alt left eye=1"), QString("1"));
  QCOMPARE(answer("@getattach:tail=1"), QString());
  // standing: the null key again; the outfit stays the fixed answer
  avatar.sitOn.clear();
  QCOMPARE(answer("@getsitid=1"), nullKey);
  QCOMPARE(answer("@getoutfit=1"), QString(17, '0'));

  // taken away: the fixed answers again, and the one set before is returned
  QCOMPARE(state.setAvatar(nullptr), static_cast<const RlvState::Avatar*>(&avatar));
  QCOMPARE(answer("@getattach=1"), QString(56, '0'));
}

void TestRlvState::kokuaVersionAnswers()
{
  RlvState state;
  state.setMode(Rlv::Mode::Rlv);
  QCOMPARE(ask(state, "@versionnum=2224"), QString("2093500"));
  QCOMPARE(ask(state, "@version=2222"), QString("RestrainedLife viewer v2.09.35.00 (26.4.0)"));
  QCOMPARE(ask(state, "@versionnew=2223"), QString("RestrainedLove viewer v2.09.35.00 (26.4.0)"));
  // no blacklist: the number alone, no comma
  QCOMPARE(ask(state, "@versionnumbl=2225"), QString("2093500"));
  // RLVa mode keeps its own version
  state.setMode(Rlv::Mode::Rlva);
  QCOMPARE(ask(state, "@versionnum=2224"), QString("3040300"));
}

void TestRlvState::kokuaZoomFollowsRestrictions()
{
  RlvState state;
  state.setMode(Rlv::Mode::Rlv);
  // unrestricted Kokua
  QCOMPARE(ask(state, "@getcam_zoommax=1"), QString("1000000.000000"));
  QCOMPARE(ask(state, "@getcam_zoommin=1"), QString("-1000000.000000"));
  QCOMPARE(ask(state, "@getcam_zoom=1"), QString("1.000000"));
  // test 2: @camzoommax:2=n and @camzoommin:0.5=n
  state.apply("tester", "@camzoommax:2=n,camzoommin:0.5=n");
  QCOMPARE(ask(state, "@getcam_zoommax=1"), QString("2.000000"));
  QCOMPARE(ask(state, "@getcam_zoommin=1"), QString("0.500000"));
  QCOMPARE(ask(state, "@getstatus=1"), QString("/camzoommax:2/camzoommin:0.5"));
  QCOMPARE(ask(state, "@getstatus:camzoommax=1"), QString("/camzoommax:2"));
  // the most limiting object wins: the smallest max, the largest min
  state.apply("other", "@camzoommax:1.5=n,camzoommin:0.25=n");
  QCOMPARE(ask(state, "@getcam_zoommax=1"), QString("1.500000"));
  QCOMPARE(ask(state, "@getcam_zoommin=1"), QString("0.500000"));
  // the zoom is kept inside the limits
  state.apply("third", "@camzoommin:1.2=n");
  QCOMPARE(ask(state, "@getcam_zoom=1"), QString("1.200000"));
  state.apply("tester", "@clear");
  state.apply("other", "@clear");
  state.apply("third", "@clear");
  QCOMPARE(ask(state, "@getcam_zoommax=1"), QString("1000000.000000"));
  // the zoom questions are not RLVa's
  state.setMode(Rlv::Mode::Rlva);
  QCOMPARE(ask(state, "@getcam_zoom=1"), QString("<silent>"));
  QCOMPARE(ask(state, "@getcam_zoommax=1"), QString("<silent>"));
}

void TestRlvState::kokuaUnknownQuestions()
{
  RlvState state;
  state.setMode(Rlv::Mode::Rlv);
  for (const QString line : {"@getcommand:setsphere=2222", "@getheightoffset=2222"})
  {
    const RlvState::ApplyResult r = state.apply("tester", line);
    QVERIFY2(r.replies.isEmpty(), qPrintable(line));
    QCOMPARE(r.outcomes.value(0).result, Rlv::Result::Failed);
  }
  // the group name is never a real one: the sandbox has no group
  QCOMPARE(ask(state, "@getgroup=2222"), QString("none"));
  QCOMPARE(ask(state, "@getsitid=2222"), QString("00000000-0000-0000-0000-000000000000"));
  QCOMPARE(ask(state, "@getstatusall=2222"), QString());
  QCOMPARE(ask(state, "@getinv=2222"), QString());
  QCOMPARE(ask(state, "@getpath=2222"), QString());
}

void TestRlvState::kokuaListLengths()
{
  RlvState state;
  state.setMode(Rlv::Mode::Rlv);
  // Kokua: @getoutfit 17 characters, @getattach 56
  QCOMPARE(ask(state, "@getoutfit=1").size(), 17);
  QCOMPARE(ask(state, "@getattach=1").size(), 56);
  QCOMPARE(ask(state, "@getoutfit:universal=1"), QString("0"));
  QCOMPARE(ask(state, "@getattach:right hind foot=1"), QString("0"));
  // Firestorm (RLVa 2.4.2, 4 Dec 2026) answered the same lengths
  state.setMode(Rlv::Mode::Rlva);
  QCOMPARE(ask(state, "@getoutfit=1").size(), 17);
  QCOMPARE(ask(state, "@getattach=1").size(), 56);
  QCOMPARE(ask(state, "@getattach:right hind foot=1"), QString("0"));
}

void TestRlvState::firestormAnswers()
{
  // what Firestorm (RLVa 2.4.2) answered on 4 Dec 2026, and the rules behind it
  RlvState state;
  const auto replies = [&state](const QString& line) {
    QStringList out;
    for (const RlvState::Reply& r : state.apply("tester", line).replies) out << QString::number(r.channel) + " " + r.text;
    return out;
  };
  // @getcommand: alphabetical, ";" between, no leading "/"; a type and a separator of its own
  QCOMPARE(ask(state, "@getcommand:hovertext=1"), QString("showhovertext;showhovertextall;showhovertexthud;showhovertextworld"));
  QCOMPARE(ask(state, "@getcommand:hovertextw;;|=1"), QString("showhovertextworld"));
  QCOMPARE(ask(state, "@getcommand:hovertext;add;|=1"), QString("showhovertext|showhovertextall|showhovertexthud|showhovertextworld"));
  QCOMPARE(ask(state, "@getcommand:hovertext;reply=1"), QString());
  QCOMPARE(ask(state, "@getcommand:hovertext;nonsense=1"), QString());
  // a new @notify announces itself, with "=add"; the filter is looked for in the whole text
  QCOMPARE(replies("@notify:2222=add"), QStringList{"2222 /notify:2222=add"});
  QCOMPARE(replies("@showhovertextworld=n"), QStringList{"2222 /showhovertextworld=n"});
  state.apply("tester", "@clear");
  QCOMPARE(replies("@notify:2222;hud=add"), QStringList{"2222 /notify:2222;hud=add"});
  QCOMPARE(replies("@showhovertextworld=n"), QStringList());
  QCOMPARE(replies("@showhovertexthud=n"), QStringList{"2222 /showhovertexthud=n"});
  state.apply("tester", "@clear");
  // only A to Z are lowered: capitals beyond ASCII stay in an option
  state.apply("tester", "@showhovertextworld=n");
  QCOMPARE(ask(state, "@GETSTATUS:;ÆØÅ=1"), QString("ÆØÅshowhovertextworld"));
  // a long option is taken, and the answer is cut at 1023 bytes without half a letter
  const QString separator = QString("æøåÆØÅ").repeated(50);
  const QString answer = ask(state, "@getstatus:;" + separator + "=1");
  QCOMPARE(answer, separator + "showhovertextworld");
  state.apply("tester", "@showhovertexthud=n");
  state.apply("tester", "@showhovertextall=n");
  const QString cut = ask(state, "@getstatus:;" + separator + "=1");
  QCOMPARE(cut.size(), 520);
  QCOMPARE(cut.toUtf8().size(), 1022);
  // RLVa gives no answer on the debug channel
  QCOMPARE(ask(state, "@versionnum=2147483647"), QString("<silent>"));
  QCOMPARE(ask(state, "@versionnum=2147483646"), QString("3040300"));
  // the plain RLV mode does not announce a new @notify (Kokua was not asked)
  RlvState plain;
  plain.setMode(Rlv::Mode::Rlv);
  QVERIFY(plain.apply("box", "@notify:2222=add").replies.isEmpty());
}

void TestRlvState::kokuaFolderAnswers()
{
  for (const Rlv::Mode mode : {Rlv::Mode::Rlv, Rlv::Mode::Rlva})
  {
    RlvState state;
    state.setMode(mode);
    // test 5: #RLV > PinglyTest > Sub, nothing worn (no items)
    RlvState::SharedFolder root = kokuaFolder(false);
    root.folders[0].folders[0].items.clear();
    QCOMPARE(state.setSharedFolders(root), QString());
    QCOMPARE(ask(state, "@getinv=1"), QString("PinglyTest"));
    QCOMPARE(ask(state, "@getinv:PinglyTest=1"), QString("Sub"));
    QCOMPARE(ask(state, "@getinvworn=1"), QString("|00,PinglyTest|00"));
    QCOMPARE(ask(state, "@getinvworn:PinglyTest=1"), QString("|00,Sub|00"));
    QCOMPARE(ask(state, "@findfolder:PinglyTest=1"), QString("PinglyTest"));
    QCOMPARE(ask(state, "@findfolder:Sub=1"), QString("PinglyTest/Sub"));
    QCOMPARE(ask(state, "@getpath=1"), QString());
    QCOMPARE(ask(state, "@getpathnew=1"), QString());
    QCOMPARE(ask(state, "@getinv:Nowhere=1"), QString());
    // test 5b: the item worn and not worn
    QCOMPARE(state.setSharedFolders(kokuaFolder(true)), QString());
    QCOMPARE(ask(state, "@getinvworn=1"), QString("|03,PinglyTest|03"));
    QCOMPARE(ask(state, "@getinvworn:PinglyTest=1"), QString("|03,Sub|30"));
    QCOMPARE(ask(state, "@getinvworn:PinglyTest/Sub=1"), QString("|30"));
    QCOMPARE(state.setSharedFolders(kokuaFolder(false)), QString());
    QCOMPARE(ask(state, "@getinvworn:PinglyTest=1"), QString("|01,Sub|10"));
    QCOMPARE(ask(state, "@getinvworn:PinglyTest/Sub=1"), QString("|10"));
  }
}

void TestRlvState::kokuaFolderForce()
{
  RlvState state;
  state.setMode(Rlv::Mode::Rlv);
  QCOMPARE(state.setSharedFolders(kokuaFolder(false)), QString());
  // test 6: @attach on the folder above takes no sub-folders, so nothing is worn
  RlvState::ApplyResult r = state.apply("tester", "@attach:PinglyTest=force");
  QCOMPARE(r.outcomes.value(0).result, Rlv::Result::Success);
  QVERIFY2(r.outcomes.value(0).reason.contains("@attachall"), qPrintable(r.outcomes.value(0).reason));
  QCOMPARE(ask(state, "@getinvworn:PinglyTest=1"), QString("|01,Sub|10"));
  // @attach on Sub wears it: |10 -> |30
  QSignalSpy spy(&state, &RlvState::changed);
  r = state.apply("tester", "@attach:PinglyTest/Sub=force");
  QCOMPARE(r.outcomes.value(0).result, Rlv::Result::Success);
  QCOMPARE(spy.count(), 1);
  QCOMPARE(ask(state, "@getinvworn:PinglyTest=1"), QString("|03,Sub|30"));
  QCOMPARE(ask(state, "@getattach:right hand=1"), QString("1"));
  // @detach on Sub takes it off: |30 -> |10
  r = state.apply("tester", "@detach:PinglyTest/Sub=force");
  QCOMPARE(r.outcomes.value(0).result, Rlv::Result::Success);
  QCOMPARE(ask(state, "@getinvworn:PinglyTest=1"), QString("|01,Sub|10"));
  QCOMPARE(ask(state, "@getattach:right hand=1"), QString("0"));
  // @attachall on the folder above takes the sub-folders too
  state.apply("tester", "@attachall:PinglyTest=force");
  QCOMPARE(ask(state, "@getinvworn=1"), QString("|03,PinglyTest|03"));
  state.apply("tester", "@detachall:PinglyTest=force");
  QCOMPARE(ask(state, "@getinvworn=1"), QString("|01,PinglyTest|01"));
  // folder force commands are not restrictions
  QVERIFY(state.restrictions().isEmpty());
}

void TestRlvState::folderForceDetails()
{
  RlvState state;
  // without a #RLV folder nothing is worn, and the reason says why
  RlvState::ApplyResult r = state.apply("tester", "@attach:PinglyTest=force");
  QCOMPARE(r.outcomes.value(0).result, Rlv::Result::Retained);
  QVERIFY2(r.outcomes.value(0).reason.contains("not carried out"), qPrintable(r.outcomes.value(0).reason));
  // two items on the same point: @attach replaces, @attachover adds
  RlvState::SharedFolder root;
  RlvState::SharedFolder a, b;
  a.name = "A";
  b.name = "+B";
  RlvState::SharedItem ia, ib;
  ia.name = "cuff a";
  ia.point = 6;
  ib.name = "cuff b";
  ib.point = 6;
  ib.object = "collar";
  a.items.push_back(ia);
  b.items.push_back(ib);
  root.folders.push_back(a);
  root.folders.push_back(b);
  QCOMPARE(state.setSharedFolders(root), QString());
  state.apply("tester", "@attach:a=force");   // names are compared without regard to case
  QCOMPARE(ask(state, "@getinvworn=1"), QString("|02,A|30,+B|10"));
  state.apply("tester", "@attachover:+B=force");
  QCOMPARE(ask(state, "@getinvworn=1"), QString("|03,A|30,+B|30"));
  state.apply("tester", "@detach:right hand=force");   // a point name: what is worn there comes off
  QCOMPARE(ask(state, "@getinvworn=1"), QString("|01,A|10,+B|10"));
  state.apply("tester", "@attach:+B=force");
  state.apply("tester", "@attach:A=force");   // replaces cuff b on the same point
  QCOMPARE(ask(state, "@getinvworn=1"), QString("|02,A|30,+B|10"));
  // @getpath finds the folder of the object that asks; @detachme takes it off
  state.apply("tester", "@attach:+B=force");
  QCOMPARE(state.apply("collar", "@getpath=1").replies.value(0).text, QString("+B"));
  QCOMPARE(ask(state, "@getpath:right hand=1"), QString("+B"));
  state.apply("collar", "@detachme=force");
  QCOMPARE(ask(state, "@getinvworn:+B=1"), QString("|10"));
  // @attachthis without an option: the folder of the object
  state.apply("collar", "@attachthis=force");
  QCOMPARE(ask(state, "@getinvworn:+B=1"), QString("|30"));
  // a folder that is not there changes nothing
  r = state.apply("tester", "@attach:Missing=force");
  QCOMPARE(r.outcomes.value(0).result, Rlv::Result::Retained);
  QVERIFY(r.outcomes.value(0).reason.contains("no shared folder"));
  // @findfolders lists every match, @findfolder needs every part
  QCOMPARE(ask(state, "@findfolders:a=1"), QString("A"));
  QCOMPARE(ask(state, "@findfolder:+&&b=1"), QString("+B"));
  QCOMPARE(ask(state, "@findfolder:x&&b=1"), QString());
  // the folder stays across reset() and a mode change, and goes with clearSharedFolders()
  state.reset();
  state.setMode(Rlv::Mode::Rlv);
  QCOMPARE(ask(state, "@getinv=1"), QString("A,+B"));
  state.clearSharedFolders();
  QCOMPARE(ask(state, "@getinv=1"), QString());
}

void TestRlvState::folderLimitsAndHidden()
{
  RlvState state;
  RlvState::SharedFolder root;
  RlvState::SharedFolder hidden;
  hidden.name = ".private";
  RlvState::SharedFolder shown;
  shown.name = "Shown";
  root.folders.push_back(hidden);
  root.folders.push_back(shown);
  QCOMPARE(state.setSharedFolders(root), QString());
  QCOMPARE(ask(state, "@getinv=1"), QString("Shown"));
  QCOMPARE(ask(state, "@getinvworn=1"), QString("|00,Shown|00"));
  QCOMPARE(ask(state, "@findfolder:private=1"), QString());
  QCOMPARE(ask(state, "@getinv:.private=1"), QString());   // reached by its path, it has no sub-folders
  // bad folders are refused and change nothing
  RlvState::SharedFolder bad;
  RlvState::SharedFolder slash;
  slash.name = "a/b";
  bad.folders.push_back(slash);
  QVERIFY(!state.setSharedFolders(bad).isEmpty());
  RlvState::SharedFolder badPoint;
  RlvState::SharedItem item;
  item.name = "x";
  item.point = 56;
  badPoint.items.push_back(item);
  QVERIFY(!state.setSharedFolders(badPoint).isEmpty());
  RlvState::SharedFolder deep;
  RlvState::SharedFolder* at = &deep;
  for (int i = 0; i <= RlvState::MAX_SHARED_DEPTH + 1; ++i)
  {
    RlvState::SharedFolder child;
    child.name = QString("d%1").arg(i);
    at->folders.push_back(child);
    at = &at->folders.back();
  }
  QVERIFY(!state.setSharedFolders(deep).isEmpty());
  RlvState::SharedFolder many;
  for (int i = 0; i <= RlvState::MAX_SHARED_FOLDERS; ++i)
  {
    RlvState::SharedFolder child;
    child.name = QString("f%1").arg(i);
    many.folders.push_back(child);
  }
  QVERIFY(!state.setSharedFolders(many).isEmpty());
  QCOMPARE(ask(state, "@getinv=1"), QString("Shown"));
}

void TestRlvState::folderNamesAsRlva()
{
  // RLVa 2.4.2 (RlvInventory::getSharedFolder, RlvHandler::onFindFolder, RlvCriteriaCategoryCollector)
  RlvState state;
  RlvState::SharedFolder root;
  RlvState::SharedFolder cuffs;
  cuffs.name = "Pingly Cuffs";
  RlvState::SharedFolder red;
  red.name = "Red cuffs";
  RlvState::SharedItem item;
  item.name = "cuff";
  item.point = 6;
  red.items.push_back(item);
  cuffs.folders.push_back(red);
  RlvState::SharedFolder give;
  give.name = "~cuffs given";
  RlvState::SharedFolder inside;
  inside.name = "cuffs inside";
  give.folders.push_back(inside);
  root.folders.push_back(cuffs);
  root.folders.push_back(give);
  QCOMPARE(state.setSharedFolders(root), QString());
  // a part of a name finds the folder when no name is the same
  QCOMPARE(ask(state, "@getinv:pingly=1"), QString("Red cuffs"));
  state.apply("tester", "@attach:pingly/red=force");
  QCOMPARE(ask(state, "@getinvworn:Pingly Cuffs=1"), QString("|03,Red cuffs|30"));
  // @findfolder gives the deepest match; a "~" folder never matches, the folders inside it do
  QCOMPARE(ask(state, "@findfolder:cuffs=1"), QString("Pingly Cuffs/Red cuffs"));
  QCOMPARE(ask(state, "@findfolders:cuffs=1"), QString("Pingly Cuffs,Pingly Cuffs/Red cuffs,~cuffs given/cuffs inside"));
  // RLVa does not read ";<separator>" in @findfolders; plain RLV mode does
  QCOMPARE(ask(state, "@findfolders:red;|=1"), QString());
  state.setMode(Rlv::Mode::Rlv);
  QCOMPARE(ask(state, "@findfolders:cuffs;|=1"), QString("Pingly Cuffs|Pingly Cuffs/Red cuffs|~cuffs given/cuffs inside"));
}

QTEST_GUILESS_MAIN(TestRlvState)
#include "tst_rlvstate.moc"
