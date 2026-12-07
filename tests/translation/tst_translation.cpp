/*
 * PinglyMotion - tests for loading translation files (docs/TRANSLATION.md)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include "translation.h"

class TestTranslation : public QObject
{
  Q_OBJECT

  private slots:
    void cleanup();

    void candidatesFollowTheSetting();
    void candidatesForTheSystemLanguages();
    void unsafeCodesAreDropped();
    void englishChangesNothing();
    void pseudoLanguageChangesKnownTexts();
    void systemSettingUsesTheComputersLanguage();
    void unknownLanguageStaysEnglish();
    void anotherInstallReplacesTheFirst();
    void sourceFileHasTheTextsOfTheTest();
    void availableListsTheFilesInTheFolders();
    void nativeNamesOfTheLanguages();
    void japaneseAndChineseTranslateKnownTexts();
    void systemLanguageFindsChinese();
};

static const QString programFolder = QStringLiteral(PINGLYMOTION_TEST_QM_DIR);
static QString plain() { return QCoreApplication::translate("LabWatcher", "The folder does not exist."); }

void TestTranslation::cleanup()
{
  // leaves the application English for the next test
  Translation::install(*QCoreApplication::instance(), "en", {programFolder}, {"en"});
}

void TestTranslation::candidatesFollowTheSetting()
{
  QCOMPARE(Translation::candidates("nb_NO", {"de"}), (QStringList{"nb_NO", "nb"}));
  QCOMPARE(Translation::candidates("nb-NO", {}), (QStringList{"nb_NO", "nb"}));
  QCOMPARE(Translation::candidates("de", {"nb"}), (QStringList{"de"}));
}

void TestTranslation::candidatesForTheSystemLanguages()
{
  QCOMPARE(Translation::candidates("system", {"nb-NO", "de-DE"}), (QStringList{"nb_NO", "nb", "de_DE", "de"}));
  QCOMPARE(Translation::candidates("", {"de"}), (QStringList{"de"}));
  // English is the source text: a list that reaches English stops there
  QCOMPARE(Translation::candidates("system", {"en-US", "de"}), QStringList());
  QCOMPARE(Translation::candidates("system", {"de", "en-US", "nb"}), (QStringList{"de"}));
}

void TestTranslation::unsafeCodesAreDropped()
{
  QCOMPARE(Translation::candidates("../../etc/passwd", {}), QStringList());
  QCOMPARE(Translation::candidates("nb/NO", {}), QStringList());
  QCOMPARE(Translation::candidates("C", {}), QStringList());
  QCOMPARE(Translation::candidates(QString(40, 'a'), {}), QStringList());
}

void TestTranslation::englishChangesNothing()
{
  QCOMPARE(Translation::install(*QCoreApplication::instance(), "en", {programFolder}), QString());
  QCOMPARE(plain(), QString("The folder does not exist."));
}

void TestTranslation::pseudoLanguageChangesKnownTexts()
{
  QCOMPARE(Translation::install(*QCoreApplication::instance(), "qaa", {programFolder}), QString("qaa"));
  QCOMPARE(plain(), QString("[qaa] The folder does not exist."));
  QCOMPARE(QObject::tr("The prop file is larger than %1 KB.").arg(7), QString("[qaa] Prop file over 7 KB."));
  QCOMPARE(QCoreApplication::translate("AboutDialog", "Checking for updates..."), QString("[qaa] Checking..."));
  // a text the file does not have stays as written
  QCOMPARE(QCoreApplication::translate("LabWatcher", "No such text"), QString("No such text"));
}

void TestTranslation::systemSettingUsesTheComputersLanguage()
{
  QCOMPARE(Translation::install(*QCoreApplication::instance(), "system", {programFolder}, {"qaa-XX"}), QString("qaa_XX"));
  QCOMPARE(plain(), QString("[qaa] The folder does not exist."));
}

void TestTranslation::unknownLanguageStaysEnglish()
{
  QCOMPARE(Translation::install(*QCoreApplication::instance(), "qab", {programFolder}), QString());
  QCOMPARE(plain(), QString("The folder does not exist."));
  QCOMPARE(Translation::install(*QCoreApplication::instance(), "qaa", {"/this/folder/does/not/exist"}), QString());
  QCOMPARE(plain(), QString("The folder does not exist."));
}

void TestTranslation::anotherInstallReplacesTheFirst()
{
  Translation::install(*QCoreApplication::instance(), "qaa", {programFolder});
  QCOMPARE(plain(), QString("[qaa] The folder does not exist."));
  Translation::install(*QCoreApplication::instance(), "en", {programFolder});
  QCOMPARE(plain(), QString("The folder does not exist."));
}

// The texts the pseudo-language file translates must still exist in the program: when a text is
// reworded, the English source file changes and this test says which file to fix.
void TestTranslation::sourceFileHasTheTextsOfTheTest()
{
  QFile file(QStringLiteral(PINGLYMOTION_SOURCE_TS));
  QVERIFY2(file.open(QIODevice::ReadOnly), "translations/pinglymotion_en.ts is missing");
  const QString text = QString::fromUtf8(file.readAll());
  for (const QString& source : {QStringLiteral("The folder does not exist."),
                                QStringLiteral("The prop file is larger than %1 KB."),
                                QStringLiteral("Checking for updates...")})
    QVERIFY2(text.contains(QStringLiteral("<source>") + source + QStringLiteral("</source>")), qPrintable(source));
}

void TestTranslation::availableListsTheFilesInTheFolders()
{
  QList<Translation::Language> list = Translation::available({programFolder});
  QStringList codes;
  for (const Translation::Language& language : list) codes << language.code;
  QCOMPARE(codes, (QStringList{"ja", "qaa", "zh_CN"}));
  QCOMPARE(list.at(0).name, QStringLiteral("日本語"));
  QCOMPARE(list.at(2).name, QStringLiteral("简体中文"));
  // a folder that does not exist gives nothing, and the same folder twice lists a code once
  QVERIFY(Translation::available({"/this/folder/does/not/exist"}).isEmpty());
  QCOMPARE(Translation::available({programFolder, programFolder}).size(), 3);
  // a file whose code a setting could not name is not offered
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QFile::copy(programFolder + "/pinglymotion_ja.qm", dir.filePath("pinglymotion_en.qm"));
  QFile::copy(programFolder + "/pinglymotion_ja.qm", dir.filePath("pinglymotion_a b.qm"));
  QVERIFY(Translation::available({dir.path()}).isEmpty());
}

void TestTranslation::nativeNamesOfTheLanguages()
{
  QCOMPARE(Translation::nativeName("ja"), QStringLiteral("日本語"));
  QCOMPARE(Translation::nativeName("zh_CN"), QStringLiteral("简体中文"));
  QCOMPARE(Translation::nativeName("zh_TW"), QStringLiteral("繁體中文"));
  QCOMPARE(Translation::nativeName("de"), QStringLiteral("Deutsch"));
  QCOMPARE(Translation::nativeName("qaa"), QStringLiteral("qaa"));
}

// a few texts, asserted exactly, from the files the program carries: the Setup dialog's language
// choice and words from the main menus. When a translation is changed on purpose, change it here too.
void TestTranslation::japaneseAndChineseTranslateKnownTexts()
{
  const auto setup = [](const char* text) { return QCoreApplication::translate("SetupDialog", text); };
  QCOMPARE(Translation::install(*QCoreApplication::instance(), "ja", {programFolder}), QString("ja"));
  QCOMPARE(setup("Language"), QStringLiteral("言語"));
  QCOMPARE(setup("Same as this computer"), QStringLiteral("このコンピューターと同じ"));
  QCOMPARE(setup("Theme"), QStringLiteral("テーマ"));
  QCOMPARE(Translation::install(*QCoreApplication::instance(), "zh_CN", {programFolder}), QString("zh_CN"));
  QCOMPARE(setup("Language"), QStringLiteral("语言"));
  QCOMPARE(setup("Same as this computer"), QStringLiteral("与本机相同"));
  QCOMPARE(setup("Theme"), QStringLiteral("主题"));
}

void TestTranslation::systemLanguageFindsChinese()
{
  // a Chinese computer says "zh-Hans-CN" or "zh-CN"; both find the Simplified Chinese file
  QCOMPARE(Translation::install(*QCoreApplication::instance(), "system", {programFolder}, {"zh-CN"}), QString("zh_CN"));
  QCOMPARE(Translation::install(*QCoreApplication::instance(), "system", {programFolder}, {"zh-Hans-CN"}), QString("zh_CN"));
  QCOMPARE(Translation::install(*QCoreApplication::instance(), "system", {programFolder}, {"zh"}), QString("zh_CN"));
  QCOMPARE(Translation::install(*QCoreApplication::instance(), "system", {programFolder}, {"ja-JP"}), QString("ja_JP"));   // QTranslator finds pinglymotion_ja.qm for ja_JP
  QCOMPARE(Translation::candidates("system", {"zh-Hant-TW"}), (QStringList{"zh_Hant_TW", "zh_Hant", "zh", "zh_TW"}));
  QCOMPARE(Translation::candidates("zh_HK", {}), (QStringList{"zh_HK", "zh", "zh_TW"}));
  // a Traditional Chinese computer never gets the Simplified file: no zh_TW file here, so English
  QCOMPARE(Translation::install(*QCoreApplication::instance(), "system", {programFolder}, {"zh-Hant-TW"}), QString());
}

QTEST_MAIN(TestTranslation)
#include "tst_translation.moc"
