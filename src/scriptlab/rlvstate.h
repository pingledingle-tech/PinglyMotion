/*
 * PinglyMotion Script Lab - RLV restriction state
 *
 * Holds the restrictions each object has set, counts how many objects hold
 * each one, carries out @clear, and answers @version* and @getstatus* with a
 * reply on a channel. Nothing here touches the 3D view or a viewer: the state
 * only says what the avatar would be allowed to do.
 *
 * Licence note: the per-object command lists, the counters and the @clear and
 * @getstatus rules follow RLVa (Firestorm viewer, rlvhandler.cpp and
 * rlvhelper.cpp; LGPL 2.1, copyright Kitty Barnett). Modified port written for
 * PinglyMotion with Qt types; RLVa's handler is not used. See CREDITS.md.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef RLVSTATE_H
#define RLVSTATE_H

#include <QHash>
#include <QMap>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

#include <vector>

#include "rlvbehaviours.h"
#include "rlvcommand.h"

class RlvState : public QObject
{
  Q_OBJECT

  public:
    // WP-08 task 39 (crawl snapshot): what other holds; the avatar view (m_avatar) stays this state's own
    void copyStateFrom(const RlvState& other)
    {
      // kept: m_avatar
      m_objects = other.m_objects;
      m_objectKeys = other.m_objectKeys;
      m_notifies = other.m_notifies;
      m_total = other.m_total;
      m_counts = other.m_counts;
      m_mode = other.m_mode;
      m_recorded = other.m_recorded;
      m_recordedBy = other.m_recordedBy;
      m_shared = other.m_shared;
      m_hasShared = other.m_hasShared;
    }
    // bounds so that a script or a control client cannot make the state grow without end. They are the sandbox's
    // memory guard, not a viewer limit: Firestorm's RLVa (RlvObject::addCommand) and Kokua (RRInterface::add) keep
    // every restriction and every object; Aurora guards its memory at 65536 issuers and 65536 rules per issuer
    // (world/rlva.rs, "Memory bounds the Legacy Viewer does not have"). OpenCollar test round 2, gap 2: the old 128
    // per object refused real OpenCollar lines (about 6 exceptions per trusted name), so the guard is now far above
    // what scripts do: 65536 restrictions in all, as Aurora's bound for one issuer.
    static constexpr int MAX_OBJECTS = 1024;
    static constexpr int MAX_RESTRICTIONS = 65536;
    static constexpr int MAX_OBJECT_ID_LENGTH = 64;
    static constexpr int MAX_RECORDED_LENGTH = 128;
    // one line never makes more answers than this (notify messages included)
    static constexpr int MAX_REPLIES_PER_LINE = 256;
    // at most this many effects outside the sandbox are recorded (setdebug_<name> and setenv_<name> take any name)
    static constexpr int MAX_RECORDED_ENTRIES = 256;
    // an answer is cut to this many UTF-8 bytes, never inside a character: Aurora's limit for one
    // chat line from the viewer; the same in Second Life is still to be confirmed
    static constexpr int MAX_REPLY_BYTES = 1023;

    struct Reply
    {
      int channel = 0;
      QString text;
    };

    struct Outcome
    {
      Rlv::Command command;
      Rlv::Result result = Rlv::Result::Failed;
      QString reason;   // why it failed or was retained; empty on success
    };

    struct ApplyResult
    {
      QVector<Outcome> outcomes;   // one per command, in order
      QVector<Reply> replies;      // answers to @version*, @getstatus*
      QString error;               // the whole line was refused (bad object id, no "@", too long ...)
      bool ok() const { return error.isEmpty(); }
    };

    // one held restriction: "detach" or "sendim:<uuid>"
    struct Restriction
    {
      QString object;
      QString behaviour;
      QString option;
    };

    // What the avatar sits on and wears, told by a world that knows it: the Script Lab sandbox fills it while
    // its scripts run, so @getsitid and @getattach answer what the LSL side sees. Without one (an rlv_command
    // from a control client, or between runs) the questions keep their fixed answers: the null key and zeros.
    class Avatar
    {
      public:
        virtual ~Avatar() = default;
        // the key of the prim the avatar sits on, empty while standing
        virtual QString sitId() const = 0;
        // the attachment point numbers (1 chest ... 40 avatar center, as LSL's ATTACH_*) where something is worn;
        // numbers outside Rlv::attachmentPoints() are left out of the answers
        virtual QSet<int> attachmentPoints() const = 0;
    };

    // ---- the #RLV folder (shared folders) ----
    // One wearable item of a shared folder: an attachment worn on a point when it is worn.
    struct SharedItem
    {
      QString name;
      int point = 1;        // LSL attachment point number (1 chest ... 55), where it goes when worn
      bool worn = false;
      QString object;       // the object id (as apply() gets it) this item is, for @getpath and @detachme; may be empty
    };
    // One folder: its own items and its sub-folders. A name that starts with "." is hidden, as in RLV:
    // @getinv, @getinvworn and @findfolder leave it out, a full path still reaches it.
    struct SharedFolder
    {
      QString name;
      std::vector<SharedItem> items;
      std::vector<SharedFolder> folders;
    };
    // bounds for the folder a run gives
    static constexpr int MAX_SHARED_FOLDERS = 256;
    static constexpr int MAX_SHARED_ITEMS = 512;
    static constexpr int MAX_SHARED_DEPTH = 16;
    static constexpr int MAX_SHARED_NAME_LENGTH = 63;

    explicit RlvState(QObject* parent = nullptr);

    // Sets the #RLV folder (the root's own name is not used; its sub-folders are the top folders). Empty when it
    // was taken, otherwise why not (too many folders or items, too deep, a bad name, a point out of range) and
    // nothing changes. The folder stays across reset() and setMode() (it is inventory, not a restriction).
    QString setSharedFolders(const SharedFolder& root);
    // forgets the #RLV folder: the questions answer empty again and folder force commands change nothing
    void clearSharedFolders();
    bool hasSharedFolders() const { return m_hasShared; }
    const SharedFolder& sharedFolders() const { return m_shared; }

    // Sets the avatar the questions are answered from (nullptr: none, the fixed answers) and returns the one set
    // before, so a caller can put it back. The state does not own it; the caller removes it before it goes away.
    const Avatar* setAvatar(const Avatar* avatar);
    const Avatar* avatar() const { return m_avatar; }

    // An object id is 1 to 64 characters: letters, digits, "-", "_", "." and space
    // (a UUID or a plain name such as "collar").
    static bool validObjectId(const QString& id);

    // Runs one owner-say line from an object, e.g. "@detach=n,sendim=n". worn false: the object is rezzed, not
    // worn, so its restrictions and force commands fail with NOT_WORN; questions, =y and @clear still run. The
    // sandbox passes true for every object of the owner (RLVa takes rezzed ones too, 4 Dec 2026); false is kept for
    // callers that model a viewer without that.
    ApplyResult apply(const QString& objectId, const QString& text, bool worn = true);
    static const char* const NOT_WORN;

    // true while any object holds the behaviour without an option (or with exactly this option)
    bool has(const QString& behaviour, const QString& option = QString()) const;
    // how many objects hold it
    int count(const QString& behaviour, const QString& option = QString()) const;
    // every held restriction, by object id, then in the order they were set
    QVector<Restriction> restrictions() const;
    // object id -> its commands as text ("detach", "sendim:<uuid>")
    QMap<QString, QStringList> objects() const;
    // every action id (Rlv::actions()) -> true when allowed, false when blocked
    QMap<QString, bool> actions() const;
    // removes every restriction of every object (and the recorded outside effects)
    void reset();

    // The mode the sandbox answers in: RLVa (the default) or plain RLV. In plain
    // mode the RLVa-only behaviours are unknown, in RLVa mode the RLV-only ones. Changing the mode starts from a
    // clean state (as after a relog): every restriction and recorded effect is removed.
    Rlv::Mode mode() const { return m_mode; }
    void setMode(Rlv::Mode mode);

    // Effects outside the sandbox (camera, sky, debug settings and so on) that a
    // force command asked for: behaviour -> the option of the last command. They
    // are only recorded; the real program never changes, except where the user
    // lets the 3D view show them (src/scriptlab/cameraoverride.h). A force command
    // that adds or changes a value emits changed(), as a restriction does.
    QMap<QString, QString> recorded() const { return m_recorded; }
    // behaviour -> the object whose force command set the recorded value. A forced
    // value belongs to that object: its @clear (with no filter, or a filter that
    // "behaviour:option" contains) forgets it, so the 3D view goes back to how it was.
    QMap<QString, QString> recordedBy() const { return m_recordedBy; }

  signals:
    // the set of restrictions or a recorded (forced) value changed
    void changed();
    // the mode was switched
    void modeChanged();

  private:
    struct Entry
    {
      QString behaviour;
      QString option;
      // as written (the name that was used); shown by getstatus and in the lists
      QString key() const { return option.isEmpty() ? behaviour : behaviour + ":" + option; }
      // the key the counters use: an old name counts as the new one
      QString stateKey() const
      {
        const QString name = Rlv::canonicalName(behaviour);
        return option.isEmpty() ? name : name + ":" + option;
      }
    };

    Outcome run(const QString& objectId, const Rlv::Command& command, QVector<Reply>& replies, bool& changed);
    QString outsideNote(const QString& behaviour) const;
    // tells the object's notify entries that a restriction was added (n) or lifted (y)
    void notifyChange(const QString& objectId, const Entry& changed, bool added, QVector<Reply>& replies) const;
    // true and the channel and filter when the option is <channel>[;filter] with a channel from 1
    static bool parseNotifyOption(const QString& option, int& channel, QString& filter);
    QString status(const QString& objectId, const QString& option, bool all) const;
    // the zoom limits held now (camzoommin, camzoommax), as Kokua answers them
    double zoomLimit(bool max) const;
    // answers of the folder questions (@getinv, @getinvworn, @findfolder(s), @getpath(new))
    QString folderAnswer(const QString& objectId, const Rlv::Command& command) const;
    // carries out a folder force command; true when it is one (attach*, detach* on a folder, detachme)
    bool folderForce(const QString& objectId, const Rlv::Command& command, Outcome& outcome, bool& changed);
    // the points where something is worn: the avatar's (when set) and the worn items of the #RLV folder
    QSet<int> wornPoints() const;
    void removeEntry(const QString& objectId, int index);

    // object id -> its restrictions, in the order they were set; objects without any are removed
    QMap<QString, QVector<Entry>> m_objects;
    // the stateKey of every entry of each object, and how many of them are @notify, so that adding one is not a walk
    // over all of them (up to MAX_RESTRICTIONS)
    QHash<QString, QSet<QString>> m_objectKeys;
    QHash<QString, int> m_notifies;
    int m_total = 0;
    // "behaviour" or "behaviour:option" -> how many objects hold it
    QMap<QString, int> m_counts;
    Rlv::Mode m_mode = Rlv::Mode::Rlva;
    // behaviour -> option of the last force command that acts outside the sandbox (at most one per known behaviour)
    QMap<QString, QString> m_recorded;
    // behaviour -> the object that set the recorded value
    QMap<QString, QString> m_recordedBy;
    // what the avatar sits on and wears, or nullptr (not owned)
    const Avatar* m_avatar = nullptr;
    // the #RLV folder of the run (empty and m_hasShared false: none)
    SharedFolder m_shared;
    bool m_hasShared = false;
};

#endif
