/*
 * PinglyMotion - tests of the signed update check (src/updateverify.*, WP-03)
 *
 * Every key here is made inside the test from random bytes and forgotten when
 * the test ends, except the two public test vectors of RFC 8032, which prove
 * that the check is standard Ed25519 (the same as OpenSSL signs with).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QBuffer>
#include <QCryptographicHash>
#include <QRandomGenerator>
#include <QTemporaryDir>
#include <QtTest>

#include "monocypher-ed25519.h"

#include "updateverify.h"

namespace
{
  struct TestKey
  {
    QByteArray secret;  // 64 bytes (seed and public key, Monocypher's form)
    QByteArray publicKey;
  };

  TestKey makeKey()
  {
    uint8_t seed[32];
    for (uint8_t& b : seed) b = static_cast<uint8_t>(QRandomGenerator::system()->bounded(256));
    uint8_t secret[64];
    uint8_t publicKey[32];
    crypto_ed25519_key_pair(secret, publicKey, seed);  // wipes the seed
    TestKey key;
    key.secret = QByteArray(reinterpret_cast<const char*>(secret), 64);
    key.publicKey = QByteArray(reinterpret_cast<const char*>(publicKey), 32);
    return key;
  }

  QByteArray sign(const TestKey& key, const QByteArray& message)
  {
    uint8_t signature[64];
    crypto_ed25519_sign(signature, reinterpret_cast<const uint8_t*>(key.secret.constData()),
                        reinterpret_cast<const uint8_t*>(message.constData()), static_cast<size_t>(message.size()));
    return QByteArray(reinterpret_cast<const char*>(signature), 64);
  }

  // the signature file as the release workflow writes it: base64 and a line break
  QByteArray signatureFile(const TestKey& key, const QByteArray& message)
  {
    return sign(key, message).toBase64() + "\n";
  }

  const QByteArray PAYLOAD = "pretend this is the Windows zip of a new version";

  QByteArray sha256Hex(const QByteArray& data)
  {
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
  }

  QByteArray manifest(const QByteArray& version = "0.4.0")
  {
    return "pinglymotion-update 1\n"
           "version " + version + "\n"
           "file windows PinglyMotion-v" + version + "-windows.zip " + QByteArray::number(PAYLOAD.size()) + " "
           + sha256Hex(PAYLOAD) + "\n"
           "file linux PinglyMotion-v" + version + "-linux-x86_64.AppImage 1234 " + QByteArray(64, 'a') + "\n";
  }
}

class UpdateVerifyTest : public QObject
{
  Q_OBJECT

  private slots:
    void rfc8032Vectors();
    void signedManifestIsAccepted();
    void tamperedManifestIsRefused_data();
    void tamperedManifestIsRefused();
    void wrongKeyIsRefused();
    void truncatedManifestIsRefused();
    void badSignatureFileIsRefused_data();
    void badSignatureFileIsRefused();
    void downgradeIsRefused_data();
    void downgradeIsRefused();
    void versionOrder();
    void fileCheck();
    void fileCheckOnDisk();
    void parseRefuses_data();
    void parseRefuses();
    void parseAcceptsWindowsLineEnds();
    void publicKeyHex();
    void noKeyMeansNoInstall();
};

void UpdateVerifyTest::rfc8032Vectors()
{
  // RFC 8032, section 7.1, TEST 1 (empty message) and TEST 2 (one byte 0x72)
  const QByteArray pk1 = QByteArray::fromHex("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a");
  const QByteArray sig1 = QByteArray::fromHex(
    "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b");
  const QByteArray pk2 = QByteArray::fromHex("3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c");
  const QByteArray sig2 = QByteArray::fromHex(
    "92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00");
  QVERIFY(UpdateVerify::signatureValid(QByteArray(), sig1, pk1));
  QVERIFY(UpdateVerify::signatureValid(QByteArray("\x72", 1), sig2, pk2));
  // crossed over, or one bit changed, they fail
  QVERIFY(!UpdateVerify::signatureValid(QByteArray(), sig1, pk2));
  QVERIFY(!UpdateVerify::signatureValid(QByteArray("\x72", 1), sig1, pk1));
  QByteArray flipped = sig2;
  flipped[10] = char(flipped[10] ^ 0x01);
  QVERIFY(!UpdateVerify::signatureValid(QByteArray("\x72", 1), flipped, pk2));
  // wrong lengths are refused, not read past
  QVERIFY(!UpdateVerify::signatureValid(QByteArray(), sig1.left(63), pk1));
  QVERIFY(!UpdateVerify::signatureValid(QByteArray(), sig1, pk1.left(31)));
}

void UpdateVerifyTest::signedManifestIsAccepted()
{
  const TestKey key = makeKey();
  const QByteArray text = manifest("0.4.0");
  const UpdateVerify::ManifestResult result =
    UpdateVerify::verifyManifest(text, signatureFile(key, text), key.publicKey, "0.3.0");
  QVERIFY2(result.ok(), qPrintable(result.error));
  QCOMPARE(result.manifest->version, QString("0.4.0"));
  QCOMPARE(result.manifest->files.size(), 2);
  const auto windows = result.manifest->fileFor("windows");
  QVERIFY(windows.has_value());
  QCOMPARE(windows->name, QString("PinglyMotion-v0.4.0-windows.zip"));
  QCOMPARE(windows->size, qint64(PAYLOAD.size()));
  QCOMPARE(windows->sha256, QCryptographicHash::hash(PAYLOAD, QCryptographicHash::Sha256));
  QCOMPARE(result.manifest->fileFor("linux")->size, qint64(1234));
  QVERIFY(!result.manifest->fileFor("mac").has_value());
}

void UpdateVerifyTest::tamperedManifestIsRefused_data()
{
  QTest::addColumn<QByteArray>("from");
  QTest::addColumn<QByteArray>("to");
  QTest::newRow("version raised") << QByteArray("version 0.4.0") << QByteArray("version 0.9.0");
  QTest::newRow("file size") << QByteArray(" 1234 ") << QByteArray(" 1235 ");
  QTest::newRow("checksum") << QByteArray("aaaa") << QByteArray("aaab");
  QTest::newRow("file name") << QByteArray("windows.zip") << QByteArray("windowz.zip");
  QTest::newRow("extra line break") << QByteArray("\nfile linux") << QByteArray("\r\nfile linux");
}

void UpdateVerifyTest::tamperedManifestIsRefused()
{
  QFETCH(QByteArray, from);
  QFETCH(QByteArray, to);
  const TestKey key = makeKey();
  const QByteArray text = manifest("0.4.0");
  const QByteArray signature = signatureFile(key, text);
  QByteArray changed = text;
  QVERIFY(changed.contains(from));
  changed.replace(changed.indexOf(from), from.size(), to);
  QVERIFY(changed != text);
  const UpdateVerify::ManifestResult result = UpdateVerify::verifyManifest(changed, signature, key.publicKey, "0.3.0");
  QVERIFY(!result.ok());
  QVERIFY(!result.manifest.has_value());
  QCOMPARE(result.error, QString("The update's signature is not valid. It may have been changed on the way."));
}

void UpdateVerifyTest::wrongKeyIsRefused()
{
  const TestKey key = makeKey();
  const TestKey other = makeKey();
  QVERIFY(key.publicKey != other.publicKey);
  const QByteArray text = manifest("0.4.0");
  const UpdateVerify::ManifestResult result =
    UpdateVerify::verifyManifest(text, signatureFile(other, text), key.publicKey, "0.3.0");
  QVERIFY(!result.ok());
  QCOMPARE(result.error, QString("The update's signature is not valid. It may have been changed on the way."));
}

void UpdateVerifyTest::truncatedManifestIsRefused()
{
  const TestKey key = makeKey();
  const QByteArray text = manifest("0.4.0");
  const QByteArray signature = signatureFile(key, text);
  // every shorter start of the signed text is refused
  for (int length = 0; length < text.size(); ++length)
  {
    const UpdateVerify::ManifestResult result =
      UpdateVerify::verifyManifest(text.left(length), signature, key.publicKey, "0.3.0");
    QVERIFY2(!result.ok(), qPrintable(QString("accepted at length %1").arg(length)));
  }
  // and a manifest that is signed while cut off still fails the format check
  const QByteArray cut = text.left(text.indexOf("file linux") + 20);
  const UpdateVerify::ManifestResult result = UpdateVerify::verifyManifest(cut, signatureFile(key, cut), key.publicKey, "0.3.0");
  QVERIFY(!result.ok());
  QCOMPARE(result.error, QString("The update description is not in the expected format (line 4)."));
}

void UpdateVerifyTest::badSignatureFileIsRefused_data()
{
  QTest::addColumn<int>("kind");
  QTest::newRow("empty") << 0;
  QTest::newRow("cut short") << 1;
  QTest::newRow("not base64") << 2;
  QTest::newRow("raw bytes") << 3;
  QTest::newRow("too large") << 4;
}

void UpdateVerifyTest::badSignatureFileIsRefused()
{
  QFETCH(int, kind);
  const TestKey key = makeKey();
  const QByteArray text = manifest("0.4.0");
  const QByteArray good = signatureFile(key, text);
  QByteArray bad;
  switch (kind)
  {
    case 0: bad = QByteArray(); break;
    case 1: bad = good.left(80); break;
    case 2: bad = good; bad[5] = '*'; break;
    case 3: bad = sign(key, text); break;
    case 4: bad = good + QByteArray(2000, ' '); break;
  }
  QVERIFY(UpdateVerify::decodeSignature(bad).isEmpty());
  const UpdateVerify::ManifestResult result = UpdateVerify::verifyManifest(text, bad, key.publicKey, "0.3.0");
  QVERIFY(!result.ok());
  QCOMPARE(result.error, QString("The update has no usable signature."));
}

void UpdateVerifyTest::downgradeIsRefused_data()
{
  QTest::addColumn<QByteArray>("offered");
  QTest::addColumn<QString>("installed");
  QTest::addColumn<bool>("accepted");
  QTest::newRow("same version") << QByteArray("0.3.0") << QString("0.3.0") << false;
  QTest::newRow("older version") << QByteArray("0.2.9") << QString("0.3.0") << false;
  QTest::newRow("older major") << QByteArray("0.9.9") << QString("1.0.0") << false;
  QTest::newRow("beta of the installed release") << QByteArray("0.3.0-beta.5") << QString("0.3.0") << false;
  QTest::newRow("older beta") << QByteArray("0.3.0-beta.1") << QString("0.3.0-beta.2") << false;
  QTest::newRow("same beta") << QByteArray("0.3.0-beta.2") << QString("0.3.0-beta.2") << false;
  QTest::newRow("newer patch") << QByteArray("0.3.1") << QString("0.3.0") << true;
  QTest::newRow("newer beta") << QByteArray("0.3.0-beta.3") << QString("0.3.0-beta.2") << true;
  QTest::newRow("skipped beta numbers") << QByteArray("0.3.0-beta.9") << QString("0.3.0-beta.4") << true;
  QTest::newRow("back to a skipped-over beta") << QByteArray("0.3.0-beta.4") << QString("0.3.0-beta.9") << false;
  QTest::newRow("release after its beta") << QByteArray("0.3.0") << QString("0.3.0-beta.2") << true;
  QTest::newRow("beta of a newer version") << QByteArray("0.4.0-beta.1") << QString("0.3.0") << true;
  QTest::newRow("ten after nine") << QByteArray("0.10.0") << QString("0.9.0") << true;
  // 14 Dec 2026: the build after v0.3.0-beta.10 is v0.9.0-beta.1 (the owner's choice)
  QTest::newRow("0.9.0-beta.1 after 0.3.0-beta.10") << QByteArray("0.9.0-beta.1") << QString("0.3.0-beta.10") << true;
  QTest::newRow("back from 0.9.0-beta.1 to 0.3.0-beta.10") << QByteArray("0.3.0-beta.10") << QString("0.9.0-beta.1") << false;
  QTest::newRow("0.9.0-beta.1 after a 0.3.0 release") << QByteArray("0.9.0-beta.1") << QString("0.3.0") << true;
}

void UpdateVerifyTest::downgradeIsRefused()
{
  QFETCH(QByteArray, offered);
  QFETCH(QString, installed);
  QFETCH(bool, accepted);
  const TestKey key = makeKey();
  const QByteArray text = manifest(offered);
  const UpdateVerify::ManifestResult result =
    UpdateVerify::verifyManifest(text, signatureFile(key, text), key.publicKey, installed);
  QCOMPARE(result.ok(), accepted);
  if (!accepted)
  {
    QCOMPARE(result.error, QString("The update (version %1) is not newer than this PinglyMotion (version %2).")
                           .arg(QString::fromLatin1(offered), installed));
  }
}

void UpdateVerifyTest::versionOrder()
{
  QVERIFY(UpdateVerify::isReleaseVersion("0.3.0"));
  QVERIFY(UpdateVerify::isReleaseVersion("0.3.0-beta.1"));
  QVERIFY(!UpdateVerify::isReleaseVersion("0.3"));
  QVERIFY(!UpdateVerify::isReleaseVersion("v0.3.0"));
  QVERIFY(!UpdateVerify::isReleaseVersion("0.03.0"));
  QVERIFY(!UpdateVerify::isReleaseVersion("0.3.0-rc.1"));
  QVERIFY(!UpdateVerify::isReleaseVersion("0.3.0-beta"));
  QVERIFY(!UpdateVerify::isReleaseVersion("1234567.0.0"));
  QVERIFY(!UpdateVerify::isReleaseVersion(""));
  QVERIFY(UpdateVerify::compareVersions("0.3.0", "0.3.0-beta.9") > 0);
  QVERIFY(UpdateVerify::compareVersions("0.3.0-beta.10", "0.3.0-beta.9") > 0);
  QVERIFY(UpdateVerify::compareVersions("1.0.0", "0.99.99") > 0);
  QCOMPARE(UpdateVerify::compareVersions("2.1.3", "2.1.3"), 0);
  // an invalid version is lower than any valid one, so it is never "newer"
  QVERIFY(UpdateVerify::compareVersions("junk", "0.0.0") < 0);
  QVERIFY(UpdateVerify::compareVersions("0.0.0", "junk") > 0);
  const TestKey key = makeKey();
  const QByteArray text = manifest("0.4.0");
  const UpdateVerify::ManifestResult result =
    UpdateVerify::verifyManifest(text, signatureFile(key, text), key.publicKey, "not a version");
  QVERIFY(!result.ok());
  QCOMPARE(result.error, QString("The version of this PinglyMotion is not known, so no update is installed."));
}

void UpdateVerifyTest::fileCheck()
{
  UpdateVerify::FileEntry entry;
  entry.platform = "windows";
  entry.name = "x.zip";
  entry.size = PAYLOAD.size();
  entry.sha256 = QCryptographicHash::hash(PAYLOAD, QCryptographicHash::Sha256);

  QByteArray data = PAYLOAD;
  QBuffer good(&data);
  QVERIFY2(UpdateVerify::verifyFile(good, entry).ok(), "the right file is refused");

  QByteArray changed = PAYLOAD;
  changed[3] = char(changed[3] ^ 0x20);
  QBuffer tampered(&changed);
  QCOMPARE(UpdateVerify::verifyFile(tampered, entry).error,
           QString("The downloaded file's checksum does not match. It may be damaged or changed."));

  QByteArray shorter = PAYLOAD.left(PAYLOAD.size() - 1);
  QBuffer truncated(&shorter);
  QCOMPARE(UpdateVerify::verifyFile(truncated, entry).error,
           QString("The downloaded file has the wrong size (%1 bytes, expected %2).").arg(shorter.size()).arg(PAYLOAD.size()));

  QByteArray longer = PAYLOAD + "!";
  QBuffer extended(&longer);
  QVERIFY(!UpdateVerify::verifyFile(extended, entry).ok());

  // a file bigger than the read buffer is hashed in full
  QByteArray big(700 * 1024, 'z');
  big[600 * 1024] = 'y';
  UpdateVerify::FileEntry bigEntry = entry;
  bigEntry.size = big.size();
  bigEntry.sha256 = QCryptographicHash::hash(big, QCryptographicHash::Sha256);
  QBuffer bigBuffer(&big);
  QVERIFY(UpdateVerify::verifyFile(bigBuffer, bigEntry).ok());
  QByteArray bigChanged = big;
  bigChanged[600 * 1024] = 'x';
  QBuffer bigChangedBuffer(&bigChanged);
  QVERIFY(!UpdateVerify::verifyFile(bigChangedBuffer, bigEntry).ok());

  // an entry without a checksum is never a pass
  UpdateVerify::FileEntry empty = entry;
  empty.sha256.clear();
  QBuffer again(&data);
  QVERIFY(!UpdateVerify::verifyFile(again, empty).ok());
}

void UpdateVerifyTest::fileCheckOnDisk()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString path = dir.filePath("download.zip");
  QFile file(path);
  QVERIFY(file.open(QIODevice::WriteOnly));
  file.write(PAYLOAD);
  file.close();
  UpdateVerify::FileEntry entry;
  entry.size = PAYLOAD.size();
  entry.sha256 = QCryptographicHash::hash(PAYLOAD, QCryptographicHash::Sha256);
  QVERIFY(UpdateVerify::verifyFile(path, entry).ok());
  QCOMPARE(UpdateVerify::verifyFile(dir.filePath("missing.zip"), entry).error, QString("The downloaded file cannot be read."));
}

void UpdateVerifyTest::parseRefuses_data()
{
  const QByteArray hash(64, 'b');
  const QByteArray head = "pinglymotion-update 1\nversion 0.4.0\n";
  QTest::addColumn<QByteArray>("text");
  QTest::addColumn<QString>("error");
  QTest::newRow("empty") << QByteArray() << "The update description is empty.";
  QTest::newRow("other format") << QByteArray("pinglymotion-update 2\nversion 0.4.0\n") << "This is not an update description of PinglyMotion.";
  QTest::newRow("no version") << QByteArray("pinglymotion-update 1\nfile linux a 1 " + hash + "\n") << "The update description has no version number.";
  QTest::newRow("no file") << head << "The update description names no file.";
  QTest::newRow("version twice") << QByteArray(head + "version 0.5.0\n") << "The update description names the version twice.";
  QTest::newRow("bad version") << QByteArray("pinglymotion-update 1\nversion 0.4\n") << "The update description has no usable version number (line 2).";
  QTest::newRow("path in name") << QByteArray(head + "file linux ../evil 1 " + hash + "\n") << "The update description has a file name that is not allowed (line 3).";
  QTest::newRow("folder in name") << QByteArray(head + "file linux a/b 1 " + hash + "\n") << "The update description has a file name that is not allowed (line 3).";
  QTest::newRow("backslash in name") << QByteArray(head + "file windows a\\b 1 " + hash + "\n") << "The update description has a file name that is not allowed (line 3).";
  QTest::newRow("hidden name") << QByteArray(head + "file linux .x 1 " + hash + "\n") << "The update description has a file name that is not allowed (line 3).";
  QTest::newRow("long name") << QByteArray(head + "file linux " + QByteArray(201, 'n') + " 1 " + hash + "\n") << "The update description has a file name that is not allowed (line 3).";
  QTest::newRow("zero size") << QByteArray(head + "file linux a 0 " + hash + "\n") << "The update description has a file size that is not allowed (line 3).";
  QTest::newRow("negative size") << QByteArray(head + "file linux a -5 " + hash + "\n") << "The update description has a file size that is not allowed (line 3).";
  QTest::newRow("huge size") << QByteArray(head + "file linux a 99999999999 " + hash + "\n") << "The update description has a file size that is not allowed (line 3).";
  QTest::newRow("upper-case hash") << QByteArray(head + "file linux a 1 " + QByteArray(64, 'B') + "\n") << "The update description has a checksum that is not allowed (line 3).";
  QTest::newRow("short hash") << QByteArray(head + "file linux a 1 " + QByteArray(63, 'b') + "\n") << "The update description has a checksum that is not allowed (line 3).";
  QTest::newRow("unknown platform") << QByteArray(head + "file mac a 1 " + hash + "\n") << "The update description names an unknown platform (line 3).";
  QTest::newRow("platform twice") << QByteArray(head + "file linux a 1 " + hash + "\nfile linux b 1 " + hash + "\n") << "The update description names a platform twice (line 4).";
  QTest::newRow("unknown line") << QByteArray(head + "run something\n") << "The update description is not in the expected format (line 3).";
  QTest::newRow("double space") << QByteArray(head + "file linux  a 1 " + hash + "\n") << "The update description is not in the expected format (line 3).";
  QTest::newRow("tab") << QByteArray(head + "file\tlinux a 1 " + hash + "\n") << "The update description is not in the expected format (line 3).";
  QTest::newRow("empty line") << QByteArray(head + "\nfile linux a 1 " + hash + "\n") << "The update description is not in the expected format (line 3).";
  QTest::newRow("too large") << QByteArray(head + QByteArray(UpdateVerify::MAX_MANIFEST_BYTES, 'x')) << "The update description is too large.";
}

void UpdateVerifyTest::parseRefuses()
{
  QFETCH(QByteArray, text);
  QFETCH(QString, error);
  const UpdateVerify::ManifestResult result = UpdateVerify::parseManifest(text);
  QVERIFY(!result.ok());
  QVERIFY(!result.manifest.has_value());
  QCOMPARE(result.error, error);
}

void UpdateVerifyTest::parseAcceptsWindowsLineEnds()
{
  QByteArray text = manifest("0.4.0");
  text.replace("\n", "\r\n");
  const UpdateVerify::ManifestResult result = UpdateVerify::parseManifest(text);
  QVERIFY2(result.ok(), qPrintable(result.error));
  QCOMPARE(result.manifest->files.size(), 2);
  // and without a final line break
  QVERIFY(UpdateVerify::parseManifest(manifest("0.4.0").chopped(1)).ok());
}

void UpdateVerifyTest::publicKeyHex()
{
  const QByteArray hex = "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a";
  QCOMPARE(UpdateVerify::publicKeyFromHex(hex), QByteArray::fromHex(hex));
  QCOMPARE(UpdateVerify::publicKeyFromHex(hex.toUpper() + "\n"), QByteArray::fromHex(hex));
  QVERIFY(UpdateVerify::publicKeyFromHex(hex.left(62)).isEmpty());
  QVERIFY(UpdateVerify::publicKeyFromHex(hex.left(63) + "g").isEmpty());
  QVERIFY(UpdateVerify::publicKeyFromHex("").isEmpty());
  // the built-in key is either not set yet or exactly 32 bytes
  const QByteArray builtIn = UpdateVerify::builtInPublicKey();
  QVERIFY(builtIn.isEmpty() || builtIn.size() == 32);
}

void UpdateVerifyTest::noKeyMeansNoInstall()
{
  const TestKey key = makeKey();
  const QByteArray text = manifest("0.4.0");
  const UpdateVerify::ManifestResult result =
    UpdateVerify::verifyManifest(text, signatureFile(key, text), QByteArray(), "0.3.0");
  QVERIFY(!result.ok());
  QCOMPARE(result.error, QString("This build of PinglyMotion has no key to check updates with."));
}

QTEST_GUILESS_MAIN(UpdateVerifyTest)
#include "tst_updateverify.moc"
