/*
 * PinglyMotion - the steps of installing a signed update (WP-03)
 *
 * Plain functions, no network and no windows, so each step is tested on its own:
 *   plan()            can this build install the release, and from which files?
 *   checkManifest()   the downloaded manifest: signature, newer version, the same
 *                     version as the release, and a file for this platform
 *   replaceFile()     Linux AppImage: swap in the checked file
 *   windowsHelper*()  Windows: a small PowerShell script that runs after the
 *                     program has closed, checks the zip's SHA-256 again and only
 *                     then swaps the program folder (the old one is kept beside it)
 * Nothing downloaded is ever started before both the signature and the SHA-256
 * have been checked. Any failure leaves the old version as it was.
 *
 * Desktop-only part (docs/DEV.md, web-ready rule 3): the web version never
 * installs anything; plan() says so.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef UPDATEINSTALL_H
#define UPDATEINSTALL_H

#include <optional>

#include <QString>
#include <QStringList>

#include "releaseinfo.h"
#include "updateverify.h"

namespace UpdateInstall
{
  // names of the two signed files of every release (docs/RELEASE_SIGNING.md)
  QString manifestName();
  QString signatureName();

  // "windows" for the Windows build, "linux" when running as an AppImage, otherwise empty
  QString currentPlatform();

  // What is replaced: the program folder on Windows, the AppImage file on Linux.
  struct Target
  {
    QString platform;
    QString path;
    QString error;       // why nothing can be installed; empty when it can
    bool ok() const { return error.isEmpty() && !platform.isEmpty(); }
  };
  // the target of the running program
  Target currentTarget();
  // the same from given parts (tests): the platform, the program's folder and the AppImage path
  Target targetFor(const QString& platform, const QString& programFolder, const QString& appImagePath);

  struct Plan
  {
    bool canInstall = false;
    QString reason;      // why only the download page is offered (empty when canInstall)
    QString manifestUrl;
    QString signatureUrl;
  };
  Plan plan(const ReleaseInfo::Release& release, const Target& target, bool hasPublicKey, bool installAllowed);

  struct Prepared
  {
    std::optional<UpdateVerify::FileEntry> file;
    QString url;         // where the file is downloaded from
    QString error;
    bool ok() const { return file.has_value() && error.isEmpty(); }
  };
  // The downloaded manifest and signature, checked for this release and platform.
  Prepared checkManifest(const QByteArray& manifest, const QByteArray& signatureFile, const QByteArray& publicKey,
                         const QString& installedVersion, const ReleaseInfo::Release& release, const QString& platform);

  // Linux: puts the checked download in place of target (the AppImage). The download is
  // copied next to the target, checked again there, made executable and renamed over the
  // target in one step. On any failure the target is unchanged and the copy removed.
  UpdateVerify::Check replaceFile(const QString& download, const UpdateVerify::FileEntry& entry, const QString& target);

  // Windows: the helper script's text, and how to start it.
  QString windowsHelperScript();
  QStringList windowsHelperArguments(const QString& scriptPath, const QString& zip, const QByteArray& sha256,
                                     const QString& targetFolder, qint64 waitPid, bool restart, const QString& logPath);
}

#endif
