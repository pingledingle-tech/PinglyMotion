/*
 * PinglyMotion - unsaved work kept in case the program stops (audit 18 Dec 2026)
 *
 * While the program runs, every animation with unsaved changes is copied once a
 * minute into a folder of its own:
 *
 *   <settings folder>/recovery/<session>/lock          held while the program runs
 *   <settings folder>/recovery/<session>/index.json    which copy belongs to which file
 *   <settings folder>/recovery/<session>/copy-<n>.dingle
 *
 * The copies are ordinary .dingle files (docs/DINGLE_FORMAT.md), written with
 * QSaveFile, so a copy is never half written. The original files are never touched.
 * A normal close removes the folder. When the program stopped without closing
 * (a crash, a power cut, a killed process), the folder stays; its lock belongs to
 * a process that is gone, so the next start finds it and offers the work back.
 * Two programs running at once each have their own folder, and a folder whose
 * program still runs is never offered or removed.
 *
 * index.json: {"version":1,"saved":<ISO time>,"entries":[{"name":<file shown in
 * the window>,"copy":"copy-<n>.dingle"}]}. Only file names without folders are
 * read back as copies, so the index can never point outside its own folder.
 *
 * No Qt widgets in here; the window (src/pinglymotionwindowrecovery.cpp) uses it.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef RECOVERY_H
#define RECOVERY_H

#include <QDateTime>
#include <QList>
#include <QLockFile>
#include <QString>
#include <memory>

class Recovery
{
  public:
    // one kept animation: the file name the window showed (empty or a name without a
    // folder for a new animation) and the full path of its copy
    struct Entry
    {
      QString name;
      QString copy;
    };
    // the work one program left behind when it stopped
    struct Session
    {
      QString folder;
      QDateTime saved;
      QList<Entry> entries;
    };

    // how often the copies are written while something is unsaved
    static constexpr int INTERVAL_MS = 60 * 1000;
    // an index.json larger than this is not read (it holds only a few names)
    static constexpr qint64 MAX_INDEX_BYTES = 256 * 1024;

    // root: the folder that holds the session folders; empty means defaultRoot()
    explicit Recovery(const QString& root = QString());
    ~Recovery();

    // <settings folder>/recovery
    static QString defaultRoot();

    // makes this program's own folder and takes its lock; false when that failed
    // (then nothing is kept, and the program works as before)
    bool start();
    bool started() const { return static_cast<bool>(m_lock); }
    QString folder() const { return m_folder; }

    // where the copy number n goes
    QString copyPath(int n) const;
    // writes the index for these entries (each copy must be one made with copyPath) and
    // removes every older copy that is not in it; an empty list removes all copies.
    // Returns an error text, empty when it worked.
    QString keep(const QList<Entry>& entries);
    // a normal close: removes this program's folder and lets go of its lock
    void finish();

    // the work of programs that stopped without closing, newest first; folders of programs
    // that still run are left out. Empty folders found on the way are removed.
    QList<Session> leftBehind() const;
    // removes the folder of a session (after its work was opened again, or thrown away)
    static bool discard(const Session& session);

  private:
    QString m_root;
    QString m_folder;
    std::unique_ptr<QLockFile> m_lock;
};

#endif
