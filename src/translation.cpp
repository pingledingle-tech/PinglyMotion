/*
 * PinglyMotion - loading of the translations (docs/TRANSLATION.md)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "translation.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>

namespace
{
  const QString programBase = QStringLiteral("pinglymotion");
  const QString qtBase = QStringLiteral("qtbase");

  // translators of the last install, removed again by the next one
  QTranslator* programTranslator = nullptr;
  QTranslator* qtTranslator = nullptr;

  void removeOld(QCoreApplication& application)
  {
    for (QTranslator** t : {&programTranslator, &qtTranslator})
    {
      if (!*t) continue;
      application.removeTranslator(*t);
      delete *t;
      *t = nullptr;
    }
  }

  bool isEnglish(const QString& code)
  {
    return code == QLatin1String("en") || code.startsWith(QLatin1String("en_"));
  }

  // the Chinese file for a Chinese language code, or nothing: Traditional for the Hant script,
  // Taiwan, Hong Kong and Macao, Simplified for everything else
  QString chineseFile(const QString& code)
  {
    if (code != QLatin1String("zh") && !code.startsWith(QLatin1String("zh_"))) return QString();
    const QStringList parts = code.split(QLatin1Char('_'));
    for (const char* traditional : {"Hant", "TW", "HK", "MO"})
      if (parts.contains(QLatin1String(traditional))) return QStringLiteral("zh_TW");
    return QStringLiteral("zh_CN");
  }

  // true and the translator filled when <base>_<code>.qm is in one of the folders
  bool loadFrom(QTranslator& translator, const QString& base, const QString& code, const QStringList& folders)
  {
    for (const QString& folder : folders)
      if (translator.load(base + QLatin1Char('_') + code, folder)) return true;
    return false;
  }
}

QStringList Translation::candidates(const QString& setting, const QStringList& systemLanguages)
{
  QStringList source;
  if (setting.isEmpty() || setting.compare(QLatin1String("system"), Qt::CaseInsensitive) == 0)
    source = systemLanguages;
  else
    source << setting;

  QStringList result;
  for (QString language : source)
  {
    language = language.trimmed();
    language.replace(QLatin1Char('-'), QLatin1Char('_'));
    // codes are folder and file name parts: letters, digits and "_" only, so a setting can
    // never point outside the translation folders
    if (language.isEmpty() || language.size() > 32) continue;
    bool clean = true;
    for (const QChar c : language)
      if (c.unicode() > 127 || !(c.isLetterOrNumber() || c == QLatin1Char('_'))) clean = false;
    if (!clean) continue;
    if (language == QLatin1String("C") || language == QLatin1String("POSIX")) continue;
    // "nb_NO" then "nb"
    for (QString part = language; !part.isEmpty();)
    {
      if (isEnglish(part)) return result;   // English is the source text: nothing after it is wanted
      if (!result.contains(part)) result << part;
      const int cut = part.lastIndexOf(QLatin1Char('_'));
      if (cut <= 0) break;
      part.truncate(cut);
    }
    // Chinese is two written languages, and computers name them by script ("zh_Hans_CN") or by
    // country ("zh_TW"); the files are named by country: Simplified zh_CN, Traditional zh_TW
    const QString chinese = chineseFile(language);
    if (!chinese.isEmpty() && !result.contains(chinese)) result << chinese;
  }
  return result;
}

QStringList Translation::defaultFolders()
{
  QStringList folders;
  folders << QStringLiteral(":/i18n");
  if (QCoreApplication::instance())
    folders << QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("translations"));
  return folders;
}

QString Translation::install(QCoreApplication& application, const QString& setting,
                             const QStringList& folders, const QStringList& systemLanguages)
{
  removeOld(application);

  const QStringList codes = candidates(setting,
    systemLanguages.isEmpty() ? QLocale::system().uiLanguages() : systemLanguages);

  for (const QString& code : codes)
  {
    auto* translator = new QTranslator;
    if (!loadFrom(*translator, programBase, code, folders))
    {
      delete translator;
      continue;
    }
    programTranslator = translator;
    application.installTranslator(programTranslator);

    // Qt's own texts, from the folders and from the Qt installation; missing is fine
    auto* qt = new QTranslator;
    QStringList qtFolders = folders;
    qtFolders << QLibraryInfo::path(QLibraryInfo::TranslationsPath);
    // windeployqt puts Qt's texts into one file qt_<code>.qm next to the program; an
    // installed Qt has qtbase_<code>.qm
    if (loadFrom(*qt, qtBase, code, qtFolders) || loadFrom(*qt, QStringLiteral("qt"), code, qtFolders))
    {
      qtTranslator = qt;
      application.installTranslator(qtTranslator);
    }
    else
      delete qt;
    return code;
  }
  return QString();
}

QString Translation::nativeName(const QString& code)
{
  // names Qt writes in another way than a reader of the language expects; everything else comes
  // from Qt's own language data
  if (code == QLatin1String("zh_CN")) return QStringLiteral("简体中文");
  if (code == QLatin1String("zh_TW")) return QStringLiteral("繁體中文");
  if (code == QLatin1String("pt_BR")) return QStringLiteral("Português (Brasil)");
  const QLocale locale(code);
  if (locale.language() == QLocale::C) return code;
  QString name = locale.nativeLanguageName();
  if (name.isEmpty()) return code;
  // "norsk bokmål" and "español" start with a small letter in Qt's data; a list entry should not
  name[0] = name.at(0).toUpper();
  return name;
}

QList<Translation::Language> Translation::available(const QStringList& folders)
{
  QStringList codes;
  const QString prefix = programBase + QLatin1Char('_');
  for (const QString& folder : folders)
  {
    const QStringList files = QDir(folder).entryList({prefix + QStringLiteral("*.qm")}, QDir::Files, QDir::Name);
    for (const QString& file : files)
    {
      const QString code = QFileInfo(file).completeBaseName().mid(prefix.size());
      // the same rules as a setting: a code that candidates() would drop is not offered
      if (candidates(code, {}).value(0) != code || codes.contains(code)) continue;
      codes << code;
    }
  }
  codes.sort();
  QList<Language> result;
  for (const QString& code : codes)
    result.append({code, nativeName(code)});
  return result;
}
