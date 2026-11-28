/*
 * PinglyMotion - checks a signed update before anything is replaced
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QCryptographicHash>
#include <QObject>
#include <QFile>
#include <QIODevice>
#include <QRegularExpression>
#include <QSet>

#include "monocypher-ed25519.h"

#include "updatekey.h"
#include "updateverify.h"

namespace
{
  const QByteArray MAGIC = "pinglymotion-update 1";

  // the numbers of a release version and its beta number (-1 for a release)
  struct VersionParts
  {
    bool valid = false;
    qint64 major = 0, minor = 0, patch = 0;
    qint64 beta = -1;
  };

  VersionParts versionParts(const QString& version)
  {
    // at most 6 digits per number, no leading zeros (as VersionNumber)
    static const QRegularExpression pattern(
      "^(0|[1-9][0-9]{0,5})\\.(0|[1-9][0-9]{0,5})\\.(0|[1-9][0-9]{0,5})(?:-beta\\.(0|[1-9][0-9]{0,5}))?$");
    VersionParts parts;
    const QRegularExpressionMatch match = pattern.match(version);
    if (!match.hasMatch()) return parts;
    parts.valid = true;
    parts.major = match.captured(1).toLongLong();
    parts.minor = match.captured(2).toLongLong();
    parts.patch = match.captured(3).toLongLong();
    if (match.hasCaptured(4) && !match.captured(4).isEmpty()) parts.beta = match.captured(4).toLongLong();
    return parts;
  }

  bool isPlainName(const QByteArray& name)
  {
    if (name.isEmpty() || name.size() > UpdateVerify::MAX_NAME_LENGTH) return false;
    // no hidden files, no "." or ".."
    if (name.startsWith('.')) return false;
    for (const char c : name)
    {
      const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                      || c == '.' || c == '_' || c == '-';
      if (!ok) return false;
    }
    return true;
  }

  bool isLowerHex(const QByteArray& text)
  {
    for (const char c : text)
    {
      if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    }
    return true;
  }

  // a size in bytes: digits only, no leading zero, 1 to MAX_FILE_BYTES
  qint64 parseSize(const QByteArray& text)
  {
    if (text.isEmpty() || text.size() > 12 || text.startsWith('0')) return -1;
    qint64 value = 0;
    for (const char c : text)
    {
      if (c < '0' || c > '9') return -1;
      value = value * 10 + (c - '0');
    }
    if (value < 1 || value > UpdateVerify::MAX_FILE_BYTES) return -1;
    return value;
  }

  UpdateVerify::ManifestResult refuse(const QString& error)
  {
    UpdateVerify::ManifestResult result;
    result.error = error;
    return result;
  }
}

namespace UpdateVerify
{
  std::optional<FileEntry> Manifest::fileFor(const QString& platform) const
  {
    for (const FileEntry& entry : files)
    {
      if (entry.platform == platform) return entry;
    }
    return std::nullopt;
  }

  ManifestResult parseManifest(const QByteArray& text)
  {
    if (text.size() > MAX_MANIFEST_BYTES) return refuse(QObject::tr("The update description is too large."));
    if (text.isEmpty()) return refuse(QObject::tr("The update description is empty."));

    QList<QByteArray> lines = text.split('\n');
    // one final line break is allowed, so the last piece may be empty
    if (lines.last().isEmpty()) lines.removeLast();

    Manifest manifest;
    bool hasVersion = false;
    QSet<QString> platforms;
    for (int i = 0; i < lines.size(); ++i)
    {
      QByteArray line = lines.at(i);
      if (line.endsWith('\r')) line.chop(1);
      const QString where = QObject::tr("line %1").arg(i + 1);
      if (line.isEmpty() || line.contains('\r') || line.contains('\t') || line.startsWith(' ') || line.endsWith(' ')
          || line.contains("  "))
      {
        return refuse(QObject::tr("The update description is not in the expected format (%1).").arg(where));
      }
      if (i == 0)
      {
        if (line != MAGIC) return refuse(QObject::tr("This is not an update description of PinglyMotion."));
        continue;
      }
      const QList<QByteArray> words = line.split(' ');
      if (words.at(0) == "version" && words.size() == 2)
      {
        if (hasVersion) return refuse(QObject::tr("The update description names the version twice."));
        const QString version = QString::fromLatin1(words.at(1));
        if (!isReleaseVersion(version))
        {
          return refuse(QObject::tr("The update description has no usable version number (%1).").arg(where));
        }
        manifest.version = version;
        hasVersion = true;
      }
      else if (words.at(0) == "file" && words.size() == 5)
      {
        const QByteArray& platform = words.at(1);
        if (platform != "windows" && platform != "linux")
        {
          return refuse(QObject::tr("The update description names an unknown platform (%1).").arg(where));
        }
        if (platforms.contains(QString::fromLatin1(platform)))
        {
          return refuse(QObject::tr("The update description names a platform twice (%1).").arg(where));
        }
        if (manifest.files.size() >= MAX_FILES) return refuse(QObject::tr("The update description names too many files."));
        if (!isPlainName(words.at(2)))
        {
          return refuse(QObject::tr("The update description has a file name that is not allowed (%1).").arg(where));
        }
        const qint64 size = parseSize(words.at(3));
        if (size < 0) return refuse(QObject::tr("The update description has a file size that is not allowed (%1).").arg(where));
        const QByteArray& hash = words.at(4);
        if (hash.size() != 64 || !isLowerHex(hash))
        {
          return refuse(QObject::tr("The update description has a checksum that is not allowed (%1).").arg(where));
        }
        FileEntry entry;
        entry.platform = QString::fromLatin1(platform);
        entry.name = QString::fromLatin1(words.at(2));
        entry.size = size;
        entry.sha256 = QByteArray::fromHex(hash);
        platforms.insert(entry.platform);
        manifest.files.append(entry);
      }
      else
      {
        return refuse(QObject::tr("The update description is not in the expected format (%1).").arg(where));
      }
    }
    if (lines.isEmpty()) return refuse(QObject::tr("This is not an update description of PinglyMotion."));
    if (!hasVersion) return refuse(QObject::tr("The update description has no version number."));
    if (manifest.files.isEmpty()) return refuse(QObject::tr("The update description names no file."));

    ManifestResult result;
    result.manifest = manifest;
    return result;
  }

  QByteArray decodeSignature(const QByteArray& signatureFile)
  {
    if (signatureFile.size() > MAX_SIGNATURE_FILE_BYTES) return QByteArray();
    const QByteArray text = signatureFile.trimmed();
    // 64 bytes are 88 base64 characters with "==" at the end
    if (text.size() != 88) return QByteArray();
    const auto decoded = QByteArray::fromBase64Encoding(text, QByteArray::AbortOnBase64DecodingErrors);
    if (!decoded || decoded.decoded.size() != 64) return QByteArray();
    return decoded.decoded;
  }

  bool signatureValid(const QByteArray& message, const QByteArray& signature, const QByteArray& publicKey)
  {
    if (signature.size() != 64 || publicKey.size() != 32) return false;
    return crypto_ed25519_check(reinterpret_cast<const uint8_t*>(signature.constData()),
                                reinterpret_cast<const uint8_t*>(publicKey.constData()),
                                reinterpret_cast<const uint8_t*>(message.constData()),
                                static_cast<size_t>(message.size())) == 0;
  }

  ManifestResult verifyManifest(const QByteArray& manifestBytes, const QByteArray& signatureFile,
                                const QByteArray& publicKey, const QString& installedVersion)
  {
    if (publicKey.size() != 32)
    {
      return refuse(QObject::tr("This build of PinglyMotion has no key to check updates with."));
    }
    if (manifestBytes.size() > MAX_MANIFEST_BYTES) return refuse(QObject::tr("The update description is too large."));
    const QByteArray signature = decodeSignature(signatureFile);
    if (signature.isEmpty()) return refuse(QObject::tr("The update has no usable signature."));
    // the signature comes first: nothing in an unsigned description is read
    if (!signatureValid(manifestBytes, signature, publicKey))
    {
      return refuse(QObject::tr("The update's signature is not valid. It may have been changed on the way."));
    }
    ManifestResult result = parseManifest(manifestBytes);
    if (!result.ok()) return result;
    if (!isReleaseVersion(installedVersion))
    {
      return refuse(QObject::tr("The version of this PinglyMotion is not known, so no update is installed."));
    }
    if (compareVersions(result.manifest->version, installedVersion) <= 0)
    {
      return refuse(QObject::tr("The update (version %1) is not newer than this PinglyMotion (version %2).")
                    .arg(result.manifest->version, installedVersion));
    }
    return result;
  }

  Check verifyFile(QIODevice& device, const FileEntry& entry)
  {
    Check check;
    if (entry.sha256.size() != 32 || entry.size < 1)
    {
      check.error = QObject::tr("The update description of this file is not usable.");
      return check;
    }
    if (!device.isOpen() && !device.open(QIODevice::ReadOnly))
    {
      check.error = QObject::tr("The downloaded file cannot be read.");
      return check;
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    qint64 total = 0;
    QByteArray buffer;
    while (true)
    {
      buffer = device.read(256 * 1024);
      if (buffer.isEmpty()) break;
      total += buffer.size();
      // stop early: never read far more than was promised
      if (total > entry.size) break;
      hash.addData(buffer);
    }
    if (total != entry.size)
    {
      check.error = QObject::tr("The downloaded file has the wrong size (%1 bytes, expected %2).")
                    .arg(total).arg(entry.size);
      return check;
    }
    if (hash.result() != entry.sha256)
    {
      check.error = QObject::tr("The downloaded file's checksum does not match. It may be damaged or changed.");
    }
    return check;
  }

  Check verifyFile(const QString& path, const FileEntry& entry)
  {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
      Check check;
      check.error = QObject::tr("The downloaded file cannot be read.");
      return check;
    }
    return verifyFile(file, entry);
  }

  bool isReleaseVersion(const QString& version)
  {
    return versionParts(version).valid;
  }

  int compareVersions(const QString& a, const QString& b)
  {
    const VersionParts left = versionParts(a);
    const VersionParts right = versionParts(b);
    if (!left.valid || !right.valid) return int(left.valid) - int(right.valid);
    auto cmp = [](qint64 x, qint64 y) { return x < y ? -1 : (x > y ? 1 : 0); };
    if (int c = cmp(left.major, right.major)) return c;
    if (int c = cmp(left.minor, right.minor)) return c;
    if (int c = cmp(left.patch, right.patch)) return c;
    // a release (-1) is newer than any beta of the same numbers
    if (left.beta == right.beta) return 0;
    if (left.beta < 0) return 1;
    if (right.beta < 0) return -1;
    return cmp(left.beta, right.beta);
  }

  QByteArray publicKeyFromHex(const QByteArray& hex)
  {
    const QByteArray lower = hex.trimmed().toLower();
    if (lower.size() != 64 || !isLowerHex(lower)) return QByteArray();
    return QByteArray::fromHex(lower);
  }

  QByteArray builtInPublicKey()
  {
    return publicKeyFromHex(QByteArray(PINGLYMOTION_UPDATE_PUBLIC_KEY_HEX));
  }
}
