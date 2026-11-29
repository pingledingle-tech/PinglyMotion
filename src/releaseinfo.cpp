/*
 * PinglyMotion - reads GitHub's list of releases for the update check
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "releaseinfo.h"
#include "updateverify.h"

namespace
{
  const QString REPOSITORY = "https://github.com/pingledingle-tech/PinglyMotion";

  std::optional<ReleaseInfo::Release> readRelease(const QJsonObject& object)
  {
    if (object.value("draft").toBool()) return std::nullopt;
    QString tag = object.value("tag_name").toString().trimmed();
    if (tag.startsWith('v') || tag.startsWith('V')) tag.remove(0, 1);
    if (!UpdateVerify::isReleaseVersion(tag)) return std::nullopt;

    ReleaseInfo::Release release;
    release.version = tag;
    release.prerelease = object.value("prerelease").toBool();
    release.notes = object.value("body").toString().left(ReleaseInfo::MAX_NOTES_CHARS);
    const QString page = object.value("html_url").toString();
    if (page.startsWith(REPOSITORY + "/releases/")) release.pageUrl = page;
    const QJsonArray assets = object.value("assets").toArray();
    for (const QJsonValue& value : assets)
    {
      const QJsonObject asset = value.toObject();
      const QString name = asset.value("name").toString();
      const QString url = asset.value("browser_download_url").toString();
      // only this project's own release files, under the name they are listed with
      if (name.isEmpty() || name.contains('/') || name.contains('\\') || name.startsWith('.')) continue;
      if (!url.startsWith(ReleaseInfo::downloadPrefix()) || !url.endsWith('/' + name)) continue;
      if (url.contains("..") || url.contains('?') || url.contains('#')) continue;
      release.assets.insert(name, url);
    }
    return release;
  }
}

namespace ReleaseInfo
{
  QString apiUrl()
  {
    return QString("https://api.github.com/repos/pingledingle-tech/PinglyMotion/releases?per_page=10");
  }

  QString userAgent(const QString& versionText)
  {
    return QString("PinglyMotion/%1").arg(versionText);
  }

  bool checkIsDue(const QString& lastSuccessfulCheck, const QDateTime& now)
  {
    return lastSuccessfulCheck == "Never"
        || QDateTime::fromString(lastSuccessfulCheck).addDays(CHECK_EVERY_DAYS) < now;
  }

  QString downloadPrefix()
  {
    return REPOSITORY + "/releases/download/";
  }

  std::optional<Release> newestRelease(const QByteArray& json)
  {
    const QJsonDocument document = QJsonDocument::fromJson(json);
    QJsonArray list;
    if (document.isArray()) list = document.array();
    else if (document.isObject()) list.append(document.object());
    else return std::nullopt;

    std::optional<Release> newest;
    int read = 0;
    for (const QJsonValue& value : list)
    {
      if (++read > MAX_RELEASES) break;
      if (!value.isObject()) continue;
      const std::optional<Release> release = readRelease(value.toObject());
      if (!release) continue;
      if (!newest || UpdateVerify::compareVersions(release->version, newest->version) > 0) newest = release;
    }
    return newest;
  }

  std::optional<Release> newerRelease(const QByteArray& json, const QString& installedVersion)
  {
    std::optional<Release> newest = newestRelease(json);
    if (!newest || !UpdateVerify::isReleaseVersion(installedVersion)) return std::nullopt;
    if (UpdateVerify::compareVersions(newest->version, installedVersion) <= 0) return std::nullopt;
    return newest;
  }

  QString latestVersion(const QByteArray& json)
  {
    const std::optional<Release> release = newestRelease(json);
    return release ? release->version : QString();
  }
}
