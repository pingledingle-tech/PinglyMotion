/*
 * PinglyMotion - reads GitHub's list of releases for the update check
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef RELEASEINFO_H
#define RELEASEINFO_H

#include <optional>

#include <QByteArray>
#include <QDateTime>
#include <QMap>
#include <QString>

namespace ReleaseInfo
{
  // the most of a release's notes that is kept
  constexpr int MAX_NOTES_CHARS = 20000;
  // the most releases that are read from one answer
  constexpr int MAX_RELEASES = 30;

  struct Release
  {
    QString version;     // "0.3.1" or "0.3.1-beta.2" (the tag without "v")
    bool prerelease = false;
    QString notes;       // the release text from GitHub (Markdown), at most MAX_NOTES_CHARS
    QString pageUrl;     // the release page on github.com, or empty
    // file name -> download address; only addresses of this project's release files are kept
    QMap<QString, QString> assets;
  };

  // where the program asks for the newest releases (the list, so pre-releases are found too:
  // "releases/latest" ignores pre-releases and answers 404 while every release is one)
  QString apiUrl();
  // the start of every download address the program accepts
  QString downloadPrefix();

  // The User-Agent of the update check: the program name and version, nothing else
  // (GitHub refuses a request without one).
  QString userAgent(const QString& versionText);
  // How many days after the last successful check the next one is made at startup.
  constexpr int CHECK_EVERY_DAYS = 7;
  // True when the check at startup is due: never done ("Never"), or the last successful
  // one (written with QDateTime::toString()) is more than CHECK_EVERY_DAYS days before now.
  bool checkIsDue(const QString& lastSuccessfulCheck, const QDateTime& now);

  // The newest release in GitHub's answer: the list of releases (or one release object).
  // Drafts and tags that are not a release version ("v1.2.3" or "v1.2.3-beta.4") are skipped;
  // pre-releases count. Nothing when the answer has no usable release.
  std::optional<Release> newestRelease(const QByteArray& json);

  // newestRelease() when it is newer than installedVersion (a release version, like
  // Constants::releaseVersion()); nothing otherwise
  std::optional<Release> newerRelease(const QByteArray& json, const QString& installedVersion);

  // the version of newestRelease(), or empty
  QString latestVersion(const QByteArray& json);
}

#endif
