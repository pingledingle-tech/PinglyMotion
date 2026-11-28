/*
 * PinglyMotion - the steps of installing a signed update (WP-03)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <cstdio>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <QUuid>

#include "updateinstall.h"

namespace UpdateInstall
{
  QString manifestName()
  {
    return QStringLiteral("update-manifest.txt");
  }

  QString signatureName()
  {
    return QStringLiteral("update-manifest.txt.sig");
  }

  QString currentPlatform()
  {
#if defined(Q_OS_WASM)
    return QString();
#elif defined(Q_OS_WIN)
    return QStringLiteral("windows");
#elif defined(Q_OS_LINUX)
    return qEnvironmentVariableIsEmpty("APPIMAGE") ? QString() : QStringLiteral("linux");
#else
    return QString();
#endif
  }

  Target targetFor(const QString& platform, const QString& programFolder, const QString& appImagePath)
  {
    Target target;
    target.platform = platform;
    if (platform == "windows")
    {
      const QFileInfo exe(QDir(programFolder).filePath("PinglyMotion.exe"));
      const QFileInfo parent(QFileInfo(programFolder).absolutePath());
      if (!exe.isFile())
      {
        target.error = QObject::tr("PinglyMotion is not in its own folder from the download, so it cannot update itself.");
      }
      else if (!QFileInfo(programFolder).isWritable() || !parent.isWritable())
      {
        target.error = QObject::tr("PinglyMotion's folder cannot be changed with your user rights.");
      }
      else target.path = QDir(programFolder).absolutePath();
    }
    else if (platform == "linux")
    {
      const QFileInfo file(appImagePath);
      if (appImagePath.isEmpty() || !file.isFile())
      {
        target.error = QObject::tr("Only the AppImage of PinglyMotion can update itself.");
      }
      else if (!QFileInfo(file.absolutePath()).isWritable() || !file.isWritable())
      {
        target.error = QObject::tr("The AppImage's folder cannot be changed with your user rights.");
      }
      else target.path = file.absoluteFilePath();
    }
    else
    {
      target.platform.clear();
      target.error = QObject::tr("This version of PinglyMotion cannot update itself.");
    }
    return target;
  }

  Target currentTarget()
  {
    const QString platform = currentPlatform();
    return targetFor(platform, QCoreApplication::applicationDirPath(), qEnvironmentVariable("APPIMAGE"));
  }

  Plan plan(const ReleaseInfo::Release& release, const Target& target, bool hasPublicKey, bool installAllowed)
  {
    Plan result;
    if (!installAllowed)
    {
      result.reason = QObject::tr("Installing updates from PinglyMotion is turned off in Help, About.");
      return result;
    }
    if (!target.ok())
    {
      result.reason = target.error.isEmpty() ? QObject::tr("This version of PinglyMotion cannot update itself.") : target.error;
      return result;
    }
    if (!hasPublicKey)
    {
      result.reason = QObject::tr("This build of PinglyMotion has no key to check updates with.");
      return result;
    }
    if (!release.assets.contains(manifestName()) || !release.assets.contains(signatureName()))
    {
      result.reason = QObject::tr("This release is not signed, so it can only be downloaded by hand.");
      return result;
    }
    result.canInstall = true;
    result.manifestUrl = release.assets.value(manifestName());
    result.signatureUrl = release.assets.value(signatureName());
    return result;
  }

  Prepared checkManifest(const QByteArray& manifest, const QByteArray& signatureFile, const QByteArray& publicKey,
                         const QString& installedVersion, const ReleaseInfo::Release& release, const QString& platform)
  {
    Prepared prepared;
    const UpdateVerify::ManifestResult checked =
      UpdateVerify::verifyManifest(manifest, signatureFile, publicKey, installedVersion);
    if (!checked.ok())
    {
      prepared.error = checked.error;
      return prepared;
    }
    // the signed version must be the release that was offered (an old manifest under a new tag is refused)
    if (checked.manifest->version != release.version)
    {
      prepared.error = QObject::tr("The update description is for version %1, not for version %2.")
                       .arg(checked.manifest->version, release.version);
      return prepared;
    }
    const std::optional<UpdateVerify::FileEntry> entry = checked.manifest->fileFor(platform);
    if (!entry)
    {
      prepared.error = QObject::tr("This update has no file for your system.");
      return prepared;
    }
    if (!release.assets.contains(entry->name))
    {
      prepared.error = QObject::tr("The release does not have the file the update description names.");
      return prepared;
    }
    prepared.file = entry;
    prepared.url = release.assets.value(entry->name);
    return prepared;
  }

  UpdateVerify::Check replaceFile(const QString& download, const UpdateVerify::FileEntry& entry, const QString& target)
  {
    UpdateVerify::Check result;
    const QFileInfo targetInfo(target);
    if (!targetInfo.isFile())
    {
      result.error = QObject::tr("The file to replace is missing.");
      return result;
    }
    // first the download itself
    result = UpdateVerify::verifyFile(download, entry);
    if (!result.ok()) return result;

    // a copy next to the target, so the last step is one rename on the same disk
    const QString copy = QDir(targetInfo.absolutePath())
                         .filePath("." + targetInfo.fileName() + ".update-" + QUuid::createUuid().toString(QUuid::Id128));
    QFile::remove(copy);
    if (!QFile::copy(download, copy))
    {
      result.error = QObject::tr("The update could not be copied next to PinglyMotion.");
      return result;
    }
    // checked again where it will run
    result = UpdateVerify::verifyFile(copy, entry);
    if (!result.ok())
    {
      QFile::remove(copy);
      return result;
    }
    QFile::setPermissions(copy, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner | QFile::ReadGroup | QFile::ExeGroup
                                | QFile::ReadOther | QFile::ExeOther);
    // std::rename replaces the target in one step on Linux; the running program keeps its old file open
    if (std::rename(QFile::encodeName(copy).constData(), QFile::encodeName(targetInfo.absoluteFilePath()).constData()) != 0)
    {
      QFile::remove(copy);
      result.error = QObject::tr("PinglyMotion could not be replaced. The old version is kept.");
      return result;
    }
    return result;
  }

  QString windowsHelperScript()
  {
    // Windows PowerShell 5 (part of Windows 10 and 11). ASCII only.
    return QStringLiteral(R"PS(# PinglyMotion update helper, written by PinglyMotion (src/updateinstall.cpp).
# Waits until PinglyMotion has closed, checks the downloaded zip's SHA-256 again,
# and only then swaps the program folder. The old folder is kept as <folder>-previous.
# On any failure nothing is changed, or the old folder is put back.
param(
  [Parameter(Mandatory=$true)][string]$Zip,
  [Parameter(Mandatory=$true)][string]$Sha256,
  [Parameter(Mandatory=$true)][string]$Target,
  [int]$WaitPid = 0,
  [string]$Exe = 'PinglyMotion.exe',
  [switch]$Restart,
  [string]$Log = ''
)
$ErrorActionPreference = 'Stop'
function Say([string]$text) {
  if ($Log -ne '') { Add-Content -LiteralPath $Log -Value ((Get-Date -Format s) + ' ' + $text) }
}
$Target = $Target.TrimEnd('\')
$id = [guid]::NewGuid().ToString('N')
$staging = $Target + '.update-' + $id
$moved = $Target + '.old-' + $id
$previous = $Target + '-previous'
$swapped = $false
$ok = $false
try {
  if ($WaitPid -gt 0) {
    $p = Get-Process -Id $WaitPid -ErrorAction SilentlyContinue
    if ($p -and -not $p.WaitForExit(120000)) { throw 'PinglyMotion did not close' }
  }
  if (-not (Test-Path -LiteralPath (Join-Path $Target $Exe) -PathType Leaf)) { throw 'the program folder is not as expected' }
  $hash = (Get-FileHash -LiteralPath $Zip -Algorithm SHA256).Hash.ToLowerInvariant()
  if ($hash -ne $Sha256.ToLowerInvariant()) { throw 'the checksum of the update does not match' }
  New-Item -ItemType Directory -Path $staging | Out-Null
  Expand-Archive -LiteralPath $Zip -DestinationPath $staging
  $folders = @(Get-ChildItem -LiteralPath $staging -Directory -Force)
  $files = @(Get-ChildItem -LiteralPath $staging -File -Force)
  if ($folders.Count -ne 1 -or $files.Count -ne 0) { throw 'the zip does not hold one program folder' }
  $new = $folders[0].FullName
  if (-not (Test-Path -LiteralPath (Join-Path $new $Exe) -PathType Leaf)) { throw 'the program is missing in the zip' }
  Rename-Item -LiteralPath $Target -NewName (Split-Path -Leaf $moved)
  $swapped = $true
  Move-Item -LiteralPath $new -Destination $Target
  if (Test-Path -LiteralPath $previous) { Remove-Item -LiteralPath $previous -Recurse -Force -ErrorAction SilentlyContinue }
  if (-not (Test-Path -LiteralPath $previous)) { Rename-Item -LiteralPath $moved -NewName (Split-Path -Leaf $previous) }
  $ok = $true
  Say 'updated'
} catch {
  Say ('not updated: ' + $_.Exception.Message)
  if ($swapped -and -not (Test-Path -LiteralPath (Join-Path $Target $Exe))) {
    if (Test-Path -LiteralPath $Target) { Remove-Item -LiteralPath $Target -Recurse -Force -ErrorAction SilentlyContinue }
    Rename-Item -LiteralPath $moved -NewName (Split-Path -Leaf $Target)
    Say 'the old version is back'
  }
}
if (Test-Path -LiteralPath $staging) { Remove-Item -LiteralPath $staging -Recurse -Force -ErrorAction SilentlyContinue }
if ($ok) { Remove-Item -LiteralPath $Zip -Force -ErrorAction SilentlyContinue }
if ($Restart -and (Test-Path -LiteralPath (Join-Path $Target $Exe))) {
  Start-Process -FilePath (Join-Path $Target $Exe) -WorkingDirectory $Target
}
if ($ok) { exit 0 } else { exit 1 }
)PS");
  }

  QStringList windowsHelperArguments(const QString& scriptPath, const QString& zip, const QByteArray& sha256,
                                     const QString& targetFolder, qint64 waitPid, bool restart, const QString& logPath)
  {
    QStringList arguments = {"-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-WindowStyle", "Hidden",
                             "-File", QDir::toNativeSeparators(scriptPath),
                             "-Zip", QDir::toNativeSeparators(zip),
                             "-Sha256", QString::fromLatin1(sha256.toHex()),
                             "-Target", QDir::toNativeSeparators(targetFolder),
                             "-WaitPid", QString::number(waitPid)};
    if (!logPath.isEmpty()) arguments << "-Log" << QDir::toNativeSeparators(logPath);
    if (restart) arguments << "-Restart";
    return arguments;
  }
}
