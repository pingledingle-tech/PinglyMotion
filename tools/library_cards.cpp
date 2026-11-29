/*
 * PinglyMotion - library_cards: write library/cards.json, the text card of every library clip (WP-02 task E1)
 *
 * Opens every bundled clip of library/index.json with the program's own code and makes its
 * card with src/librarycard.cpp (steps, key poses, use, limits). Nothing is written by hand per
 * clip. Each card also holds the SHA-256 of the clip it was made from, so a clip that changes
 * without its card is found by tests/test_reference_library.py.
 *
 * Usage: library_cards <library folder> [--out FILE] [--check]
 *   --out FILE  where to write (default: <library folder>/cards.json)
 *   --check     write nothing; exit 1 when the file on disk differs from what would be written
 *
 * Run from the bin/ folder of the checkout (the program's skeleton data is found from there):
 *   cd bin && /tmp/build/tests/librarycards/pinglymotion_library_cards ../library
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>

#include "animation.h"
#include "bvh.h"
#include "librarycard.h"

int main(int argc, char** argv)
{
  QCoreApplication app(argc, argv);
  QTextStream err(stderr);
  QString folder, outPath;
  bool check = false;
  const QStringList args = app.arguments().mid(1);
  for (int i = 0; i < args.size(); i++)
  {
    if (args[i] == "--out" && i + 1 < args.size()) outPath = args[++i];
    else if (args[i] == "--check") check = true;
    else if (folder.isEmpty()) folder = args[i];
    else { err << "Unknown argument " << args[i] << "\n"; return 2; }
  }
  if (folder.isEmpty()) { err << "Usage: library_cards <library folder> [--out FILE] [--check]\n"; return 2; }
  if (outPath.isEmpty()) outPath = folder + "/cards.json";

  QFile indexFile(folder + "/index.json");
  if (!indexFile.open(QIODevice::ReadOnly)) { err << "Cannot read " << folder << "/index.json\n"; return 2; }
  const QJsonObject index = QJsonDocument::fromJson(indexFile.readAll()).object();

  QJsonObject cards;
  int failed = 0;
  for (const QJsonValue& value : index.value("clips").toArray())
  {
    const QJsonObject clip = value.toObject();
    if (!clip.contains("file")) continue;
    const QString id = clip.value("id").toString();
    QFile file(folder + "/" + clip.value("file").toString());
    if (!file.open(QIODevice::ReadOnly)) { err << id << ": cannot read the file\n"; failed++; continue; }
    const QByteArray data = file.readAll();
    BVH bvh;
    Animation animation(&bvh, file.fileName(), &data);
    QJsonObject card = LibraryCard::make(&animation, clip.value("source").toString());
    if (card.isEmpty()) { err << id << ": no card could be made\n"; failed++; continue; }
    card["from_sha256"] = QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
    cards[id] = card;
  }
  if (failed) return 1;

  const QJsonObject root{{"schema_version", 1}, {"cards", cards}};
  const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
  if (check)
  {
    QFile existing(outPath);
    if (!existing.open(QIODevice::ReadOnly) || existing.readAll() != bytes)
    {
      err << outPath << " is not what the program makes now. Run the tool without --check.\n";
      return 1;
    }
    return 0;
  }
  QFile out(outPath);
  if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) { err << "Cannot write " << outPath << "\n"; return 2; }
  out.write(bytes);
  QTextStream(stdout) << "Wrote " << cards.size() << " cards to " << outPath << "\n";
  return 0;
}
