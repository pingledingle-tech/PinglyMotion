/*
 * PinglyMotion - checks a signed update before anything is replaced
 *
 * A release carries a small text file, the update manifest, and its Ed25519
 * signature. The manifest names the version and, for each platform, the file
 * with its size and SHA-256. The program installs an update only when
 *   1. the signature over the exact manifest bytes is valid for the public key
 *      built into the program (src/updatekey.h),
 *   2. the manifest's version is newer than the running one (no downgrade), and
 *   3. the downloaded file has exactly the size and SHA-256 the manifest names.
 * Any failure refuses the update; the old version is kept.
 *
 * Manifest format (UTF-8, one item per line, "\n" or "\r\n", at most 16 KB):
 *   pinglymotion-update 1
 *   version 0.3.1-beta.2
 *   file windows PinglyMotion-v0.3.1-beta.2-windows.zip 31234567 <64 hex digits>
 *   file linux PinglyMotion-v0.3.1-beta.2-linux-x86_64.AppImage 98765432 <64 hex digits>
 * The signature file holds the 64-byte signature in base64 (one line).
 * Format and key steps: docs/RELEASE_SIGNING.md.
 *
 * QtCore only, no network and no files written (web-ready, docs/DEV.md).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef UPDATEVERIFY_H
#define UPDATEVERIFY_H

#include <optional>

#include <QByteArray>
#include <QList>
#include <QString>

class QIODevice;

namespace UpdateVerify
{
  // limits of what is read
  constexpr int MAX_MANIFEST_BYTES = 16 * 1024;
  constexpr int MAX_SIGNATURE_FILE_BYTES = 1024;
  constexpr int MAX_FILES = 16;
  constexpr int MAX_NAME_LENGTH = 200;
  // the largest update file accepted (the Windows zip is about 30 MB)
  constexpr qint64 MAX_FILE_BYTES = qint64(1024) * 1024 * 1024;

  // one downloadable file of a release
  struct FileEntry
  {
    QString platform;   // "windows" or "linux"
    QString name;       // file name only: letters, digits, ".", "_" and "-"
    qint64 size = 0;    // bytes
    QByteArray sha256;  // 32 raw bytes
  };

  struct Manifest
  {
    QString version;    // like "0.3.1" or "0.3.1-beta.2"
    QList<FileEntry> files;

    // the file for a platform, if the release has one
    std::optional<FileEntry> fileFor(const QString& platform) const;
  };

  struct ManifestResult
  {
    std::optional<Manifest> manifest;
    QString error;      // for the user; empty when it worked
    bool ok() const { return manifest.has_value() && error.isEmpty(); }
  };

  struct Check
  {
    QString error;      // for the user; empty when it worked
    bool ok() const { return error.isEmpty(); }
  };

  // Reads the manifest text. Checks only the format, NOT the signature: use
  // verifyManifest() before trusting anything in it.
  ManifestResult parseManifest(const QByteArray& text);

  // The signature from the signature file (base64 of 64 bytes); empty if it is not one.
  QByteArray decodeSignature(const QByteArray& signatureFile);

  // true when signature (64 bytes) is a valid Ed25519 signature of message for publicKey (32 bytes)
  bool signatureValid(const QByteArray& message, const QByteArray& signature, const QByteArray& publicKey);

  // The full manifest check: size limit, then the signature over the exact bytes,
  // then the format, then that the version is newer than installedVersion.
  ManifestResult verifyManifest(const QByteArray& manifestBytes, const QByteArray& signatureFile,
                                const QByteArray& publicKey, const QString& installedVersion);

  // Reads the device to its end and compares size and SHA-256 with the entry.
  Check verifyFile(QIODevice& device, const FileEntry& entry);
  // The same for a file on disk.
  Check verifyFile(const QString& path, const FileEntry& entry);

  // A release version: "1.2.3" or "1.2.3-beta.4" (as release.yml allows).
  bool isReleaseVersion(const QString& version);
  // <0, 0 or >0. A release is newer than every beta of the same numbers.
  // Both must be release versions; an invalid one counts as lower than any valid one.
  int compareVersions(const QString& a, const QString& b);

  // The public key built into the program (32 bytes); empty when none is set yet.
  QByteArray builtInPublicKey();
  // The same from 64 hex digits; empty when the text is not exactly that.
  QByteArray publicKeyFromHex(const QByteArray& hex);
}

#endif
