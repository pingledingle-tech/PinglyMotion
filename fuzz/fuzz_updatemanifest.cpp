/*
 * PinglyMotion - fuzz target for the update manifest (src/updateverify.*, WP-03)
 *
 * Feeds any bytes to UpdateVerify::parseManifest() and, as a signed update,
 * to UpdateVerify::verifyManifest(). It must never crash; an accepted manifest
 * must keep the limits in updateverify.h; and no bytes may ever pass the
 * signature check without the private key (the key below has none).
 * The same bytes also go to ReleaseInfo::newestRelease() (GitHub's answer to
 * the update check): only this project's download addresses may come out.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <cstdlib>

#include <QSet>

#include "releaseinfo.h"
#include "updateverify.h"

static void check(bool ok)
{
  if (!ok) abort();
}

extern "C" int LLVMFuzzerTestOneInput(const unsigned char* data, size_t size)
{
  const QByteArray bytes(reinterpret_cast<const char*>(data), static_cast<int>(size));
  const UpdateVerify::ManifestResult result = UpdateVerify::parseManifest(bytes);
  check(result.ok() == result.error.isEmpty());
  if (result.ok())
  {
    const UpdateVerify::Manifest& manifest = *result.manifest;
    check(bytes.size() <= UpdateVerify::MAX_MANIFEST_BYTES);
    check(UpdateVerify::isReleaseVersion(manifest.version));
    check(!manifest.files.isEmpty() && manifest.files.size() <= UpdateVerify::MAX_FILES);
    QSet<QString> platforms;
    for (const UpdateVerify::FileEntry& entry : manifest.files)
    {
      check(entry.platform == "windows" || entry.platform == "linux");
      check(!platforms.contains(entry.platform));
      platforms.insert(entry.platform);
      check(!entry.name.isEmpty() && entry.name.size() <= UpdateVerify::MAX_NAME_LENGTH);
      check(!entry.name.startsWith('.') && !entry.name.contains('/') && !entry.name.contains('\\'));
      check(entry.size >= 1 && entry.size <= UpdateVerify::MAX_FILE_BYTES);
      check(entry.sha256.size() == 32);
    }
  }
  // the first 88 bytes as a signature file, the rest as the manifest: never valid
  // for this public key (RFC 8032 test 1), whose signatures the fuzzer cannot make
  static const QByteArray publicKey =
    UpdateVerify::publicKeyFromHex("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a");
  check(publicKey.size() == 32);
  if (bytes.size() > 88)
  {
    const UpdateVerify::ManifestResult signedResult =
      UpdateVerify::verifyManifest(bytes.mid(88), bytes.left(88), publicKey, "0.0.0");
    check(!signedResult.ok());
  }
  UpdateVerify::decodeSignature(bytes);

  const std::optional<ReleaseInfo::Release> release = ReleaseInfo::newestRelease(bytes);
  if (release)
  {
    check(UpdateVerify::isReleaseVersion(release->version));
    check(release->notes.size() <= ReleaseInfo::MAX_NOTES_CHARS);
    for (auto it = release->assets.constBegin(); it != release->assets.constEnd(); ++it)
    {
      check(it.value().startsWith(ReleaseInfo::downloadPrefix()));
      check(!it.key().contains('/') && !it.value().contains(".."));
    }
  }
  return 0;
}
