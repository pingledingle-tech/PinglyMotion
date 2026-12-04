/*
 * PinglyMotion - library_cards: write library/cards.json, the text card of every library clip (WP-02 task E1)
 *
 * Opens every bundled clip of library/index.json with the program's own code and makes its
 * card with src/librarycard.cpp (steps, key poses, use, limits). Nothing is written by hand per
 * clip. Each card also holds the SHA-256 of the clip it was made from, so a clip that changes
 * without its card is found by tests/test_reference_library.py.
 *
 * Usage: library_cards <library folder> [--out FILE] [--check]
 *        library_cards --own <folder of .bvh files> [--check]
 *   --out FILE  where to write (default: <library folder>/cards.json)
 *   --check     write nothing; exit 1 when the file on disk differs from what would be written
 *   --own       make a private library of the user's own clips (for example .bvh files saved
 *               with "Save as BVH" in our Aurora fork): writes <folder>/index.json and
 *               <folder>/cards.json for every .bvh file in the folder and its subfolders, so
 *               find_reference and load_reference read them with PINGLYMOTION_LIBRARY_FOLDER set
 *               to that folder. The files stay where they are; nothing leaves the computer.
 *
 * Run from the bin/ folder of the checkout (the program's skeleton data is found from there):
 *   cd bin && /tmp/build/tests/librarycards/pinglymotion_library_cards ../library
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QTextStream>

#include <algorithm>
#include <cmath>

#include "animation.h"
#include "bvh.h"
#include "librarycard.h"

namespace
{
  // write "bytes" to "path", or with "check" only compare; 0 when done or equal
  int writeOrCheck(const QString& path, const QByteArray& bytes, bool check, QTextStream& err)
  {
    if (check)
    {
      QFile existing(path);
      if (!existing.open(QIODevice::ReadOnly) || existing.readAll() != bytes)
      {
        err << path << " is not what the program makes now. Run the tool without --check.\n";
        return 1;
      }
      return 0;
    }
    QFile out(path);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) { err << "Cannot write " << path << "\n"; return 2; }
    out.write(bytes);
    return 0;
  }

  // a clip id from its path in the folder: "Sits/Floor sit 2.bvh" gives "own-sits-floor-sit-2"
  QString ownId(const QString& relative)
  {
    QString base = relative.left(relative.size() - 4).toLower();
    base.replace(QRegularExpression("[^a-z0-9]+"), "-");
    base.remove(QRegularExpression("^-+|-+$"));
    return "own-" + (base.isEmpty() ? QStringLiteral("clip") : base);
  }

  // the user's own clips: index.json and cards.json for every .bvh file below "folder"
  int ownLibrary(const QString& folder, bool check, QTextStream& err)
  {
    const QDir root(folder);
    if (!root.exists()) { err << "Cannot read " << folder << "\n"; return 2; }
    QStringList files;
    QDirIterator it(folder, {"*.bvh", "*.BVH"}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) files << root.relativeFilePath(it.next());
    files.sort(Qt::CaseInsensitive);
    if (files.isEmpty()) { err << "No .bvh files in " << folder << "\n"; return 2; }

    QJsonArray clips;
    QJsonObject cards;
    QSet<QString> ids;
    int failed = 0;
    for (const QString& relative : files)
    {
      QFile file(root.filePath(relative));
      if (!file.open(QIODevice::ReadOnly)) { err << relative << ": cannot read the file\n"; failed++; continue; }
      const QByteArray data = file.readAll();
      BVH bvh;
      Animation animation(&bvh, file.fileName(), &data);
      QJsonObject card = LibraryCard::make(&animation, "own");
      if (card.isEmpty()) { err << relative << ": no card could be made (the file needs a rest frame and at least one played frame)\n"; failed++; continue; }
      const QString sha = QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
      card["from_sha256"] = sha;
      QString id = ownId(relative);
      for (int n = 2; ids.contains(id); n++) id = ownId(relative) + "-" + QString::number(n);
      ids.insert(id);
      cards[id] = card;
      // frame 0 is the rest pose, as in every library clip
      const double seconds = std::max(0, animation.getNumberOfFrames() - 1) * animation.frameTime();
      clips.append(QJsonObject{{"id", id},
                               {"name", QFileInfo(relative).completeBaseName()},
                               {"description", ""},
                               {"file", relative},
                               {"source", "own"},
                               // the Second Life skeleton, Bento joints included: what PinglyMotion opens
                               {"skeleton", "sl-classic"},
                               {"tags", QJsonArray()},
                               {"duration_s", std::round(seconds * 100.0) / 100.0},
                               {"bytes", double(data.size())},
                               {"sha256", sha}});
    }
    if (failed) return 1;

    const QJsonObject source{{"name", "Your own animations"},
                             {"licence", "Your own work, private: not part of PinglyMotion"},
                             {"credit", ""}};
    const QJsonObject index{{"schema_version", 1}, {"tag_vocabulary", QJsonArray()}, {"sources", QJsonObject{{"own", source}}}, {"clips", clips}};
    const int a = writeOrCheck(root.filePath("index.json"), QJsonDocument(index).toJson(QJsonDocument::Indented), check, err);
    const int b = writeOrCheck(root.filePath("cards.json"), QJsonDocument(QJsonObject{{"schema_version", 1}, {"cards", cards}}).toJson(QJsonDocument::Indented), check, err);
    if (a || b) return std::max(a, b);
    if (!check) QTextStream(stdout) << "Wrote " << cards.size() << " own clips with cards to " << folder << "\n";
    return 0;
  }
}

int main(int argc, char** argv)
{
  QCoreApplication app(argc, argv);
  QTextStream err(stderr);
  QString folder, outPath;
  bool check = false, own = false;
  const QStringList args = app.arguments().mid(1);
  for (int i = 0; i < args.size(); i++)
  {
    if (args[i] == "--out" && i + 1 < args.size()) outPath = args[++i];
    else if (args[i] == "--check") check = true;
    else if (args[i] == "--own") own = true;
    else if (folder.isEmpty()) folder = args[i];
    else { err << "Unknown argument " << args[i] << "\n"; return 2; }
  }
  if (folder.isEmpty()) { err << "Usage: library_cards <library folder> [--out FILE] [--check]\n       library_cards --own <folder of .bvh files> [--check]\n"; return 2; }
  if (own) return ownLibrary(folder, check, err);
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
  if (const int result = writeOrCheck(outPath, bytes, check, err); result || check) return result;
  QTextStream(stdout) << "Wrote " << cards.size() << " cards to " << outPath << "\n";
  return 0;
}
