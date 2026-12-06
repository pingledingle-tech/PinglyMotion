/*
 * PinglyMotion control interface - the commands
 *
 * An open, local interface so that any program (and any AI tool) can pose and
 * play the animation that is open in PinglyMotion. This file holds the commands
 * only; controlserver.cpp carries them over a local HTTP connection.
 *
 * Frame numbers in this interface start at 1, like the frame counter shown in
 * the program. Angles are degrees, as in the rotation fields.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef CONTROLAPI_H
#define CONTROLAPI_H

#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <QString>
#include <QVector3D>

#include <memory>

#include "avatarprofile.h"
#include "scriptlab/labwatcher.h"
#include "scriptlab/rlvstate.h"
#include "scriptlab/lsl/session.h"

class Animation;
class BVH;
class BVHNode;

// What the host and the ControlApi helpers answer (issue 207, docs/DEV.md): error is
// empty when it worked.
struct ControlResult
{
  QString error;
  bool ok() const { return error.isEmpty(); }
};

// What the commands need from the program. The window implements it; the
// automatic tests use a stand-in.
class ControlHost
{
  public:
    virtual ~ControlHost() {}
    virtual Animation* animation() = 0;
    // move to a frame (0-based) and let the program follow
    virtual void goToFrame(int frame) = 0;
    virtual void refresh() = 0;
    virtual void selectJoint(const QString& name) = 0;
    // a picture of the 3D view, drawn at this size
    virtual QImage screenshot(int width, int height) = 0;
    virtual ControlResult newAnimation() = 0;
    virtual ControlResult openFile(const QString& path) = 0;
    // like openFile, but parses these bytes instead of reading the file again
    // (load_reference: the bytes it checked against the library index)
    virtual ControlResult openFileData(const QString& path, const QByteArray& data) = 0;
    virtual ControlResult saveFile(const QString& path) = 0;
    virtual void setPlaying(bool on) = 0;
    virtual bool playing() = 0;
    virtual QString fileName() = 0;
    // true when any open animation has changes that are not saved
    virtual bool unsavedChanges() = 0;
    // which figure is shown: false = female, true = male (display only, the BVH is the same)
    virtual bool male() = 0;
    virtual void setMale(bool male) = 0;
    // camera around the middle of the figure: height and angle in degrees, distance in scene units
    virtual void setCamera(float height, float angle, float distance) = 0;
    virtual void resetCamera() = 0;
    // current camera as height, angle, distance
    virtual QVector3D camera() = 0;
    // set_camera with a joint: where the joint is now (current frame), in the 3D view's scene
    // units. The default is the pose maths (PoseDescribe::worldTransforms); the window gives
    // where the 3D view draws it, the point the Picked joint framing (F key) looks at.
    virtual QVector3D jointPosition(BVHNode* joint);
    // the camera at height and angle (degrees), looking at "target" from "distance" instead of
    // at the middle of the figure. The default only turns the camera (setCamera).
    virtual void setCameraFocus(float height, float angle, float distance, const QVector3D& target);
    // loop points as frame numbers (first frame is 1), already checked by the command
    virtual void setLoopPoints(int loopIn, int loopOut);
    // layered animations (WP-11): plays the dance in path (a file already checked to be in the
    // work folder) under the open animation in the 3D view; an empty path stops it. The default
    // refuses (there is no 3D view).
    virtual ControlResult setDancePreview(const QString& path);
    // the file name of the dance under the open animation, empty when none
    virtual QString dancePreview();
    // WP-26 part 2: the body shape the window shows (View > Body: taken from Aurora or a shape
    // file), which the measuring commands use when avatar_profile has loaded none; null when
    // the window shows the default shape. The default has no window, so null.
    virtual std::shared_ptr<const AvatarProfile::Profile> bodyShapeProfile();
};

class ControlApi
{
  public:
    // a path made safe or found in the work folder; error is empty when it worked
    struct PathResult
    {
      QString path;
      QString error;
      bool ok() const { return error.isEmpty(); }
    };
    // a joint found by name; error is empty when it worked
    struct JointResult
    {
      BVHNode* joint = nullptr;
      QString error;
      bool ok() const { return error.isEmpty(); }
    };
    // the shape the body commands use; error is empty when it worked
    struct ProfileResult
    {
      const AvatarProfile::Profile* profile = nullptr;
      QString error;
      bool ok() const { return error.isEmpty(); }
    };
    explicit ControlApi(ControlHost* host);

    // Runs one command, e.g. {"command":"set_pose","joints":{...}}.
    // The answer always has "ok": true or false; on false there is an "error".
    QJsonObject execute(const QJsonObject& request);
    // F6 of the Script Lab test report: smaller run answers. lsl_run, lsl_event, lab_watch and lab_result take
    // rlv (true, the default: the whole rlv block; false: left out; "used": only when a script sent an RLV line or
    // something is held) and log_types (only the log entries of these types; log_left_out counts the rest)
    struct AnswerFilter
    {
      enum class Rlv { All, None, Used } rlv = Rlv::All;
      QSet<QString> types;     // empty: every log entry
      bool active() const { return rlv != Rlv::All || !types.isEmpty(); }
    };
    // takes rlv and log_types out of the request; empty when fine, else why not
    static QString takeAnswerFilter(QJsonObject& request, AnswerFilter& filter);
    // applies the filter to every run answer inside the answer (also result, folder_result and the per-script results)
    static void applyAnswerFilter(QJsonObject& answer, const AnswerFilter& filter);

    // name and description of every command, for help texts and MCP
    static QJsonArray commandList();

    // open_file, save_file and export_anim only work inside this folder: PinglyMotion in the
    // user's Documents folder, or PINGLYMOTION_CONTROL_FOLDER if set
    void setWorkFolder(const QString& folder) { m_workFolder = folder; }
    static QString defaultWorkFolder();
    // Checks a file name for open_file, save_file and export_anim by its text alone, before any
    // file system call: refuses absolute paths outside the work folder, network names, drive
    // letters, ':', '..' and device names (CON, NUL, COM1 ...). On success "relative" is the name
    // relative to the work folder (issue 244).
    static bool plainNameInWorkFolder(const QString& workFolder, const QString& path, QString& relative);

    // find_reference and load_reference read the reference library (library/index.json, issue 19)
    // and the index that tools/fetch_reference.py writes (downloaded_index.json). load_reference
    // opens only files inside these two folders, never a path from the caller.
    // Defaults: PINGLYMOTION_LIBRARY_FOLDER or library/ next to the program; and
    // PINGLYMOTION_REFERENCE_FOLDER or PinglyMotion-reference in the home folder.
    void setLibraryFolder(const QString& folder) { m_libraryFolder = folder; }
    void setReferenceFolder(const QString& folder) { m_referenceFolder = folder; }
    static QString defaultLibraryFolder();
    static QString defaultReferenceFolder();

    // the Script Lab's RLV state that rlv_command, rlv_state and rlv_reset work on (issue 287)
    RlvState& rlv() { return m_rlv; }
    // the world of the last lsl_run, for lsl_event and the panel's object list (Script Lab step 5)
    lsl::Session& lslSession() { return m_lslSession; }
    // the Script Lab's folder watch that lab_watch, lab_unwatch and lab_result work on (issue 292)
    LabWatcher& lab() { return m_lab; }

    // lab_watch (an AI) may only watch a folder inside the work folder or inside one of these
    // folders, which the user added in the AI Assistant window (WP-03, src/aiassistant.*). Only
    // the program sets them; no control command can read or change them. The Script Lab panel's
    // own watch (the user's choice) is not limited.
    void setAiReadFolders(const QStringList& folders) { m_aiReadFolders = folders; }
    QStringList aiReadFolders() const { return m_aiReadFolders; }
    // true when path (absolute) is one of the folders or inside one: first by its text alone,
    // before any file system call, then again with links resolved when the folder exists
    static bool insideAllowedFolder(const QString& path, const QStringList& allowed);
    // the answer when the folder is not on the list (approved by the project owner)
    static QString notAllowedMessage();
    // notAllowedMessage plus the folders on the list now and how the path was compared (F8 of the Script Lab test report)
    QString notAllowedAnswer(const QString& path) const;

  private:
    typedef QJsonObject (ControlApi::*Handler)(const QJsonObject&);
    QJsonObject executeRaw(const QJsonObject& request);
    QJsonObject executeOne(const QJsonObject& request);
    // F9: checks the expectations against the run answer inside a lab_watch or lab_result answer
    void addLabExpects(QJsonObject& answer) const;

    QJsonObject state(const QJsonObject&);
    QJsonObject joints(const QJsonObject&);
    QJsonObject getPose(const QJsonObject&);
    QJsonObject setPose(const QJsonObject&);
    // WP-02 task C2 (src/controlapihand.cpp)
    QJsonObject setHand(const QJsonObject&);
    QJsonObject setFace(const QJsonObject&);   // src/controlapiface.cpp (WP-27)
    QJsonObject setFaceOverTime(const QJsonObject&);   // blink and look_at (WP-27 part 3)
    QJsonObject setPosition(const QJsonObject&);
    QJsonObject deleteKey(const QJsonObject&);
    QJsonObject keys(const QJsonObject&);
    QJsonObject setLoop(const QJsonObject&);
    QJsonObject setFrame(const QJsonObject&);
    QJsonObject setFrameCount(const QJsonObject&);
    QJsonObject setFps(const QJsonObject&);
    QJsonObject play(const QJsonObject&);
    QJsonObject stop(const QJsonObject&);
    QJsonObject newAnimation(const QJsonObject&);
    QJsonObject openFile(const QJsonObject&);
    QJsonObject saveFile(const QJsonObject&);
    QJsonObject screenshot(const QJsonObject&);
    QJsonObject screenshotSheet(const QJsonObject&);
    QJsonObject pngAnswer(const QImage& image);
    QJsonObject setFigure(const QJsonObject&);
    QJsonObject setCamera(const QJsonObject&);
    QJsonObject describePose(const QJsonObject&);
    QJsonObject describeMotion(const QJsonObject&);
    QJsonObject describeBody(const QJsonObject&);
    QJsonObject jointPositions(const QJsonObject&);
    QJsonObject compare(const QJsonObject&);
    // compare: reads the file "path" (a request's "key") from the work folder whole and builds it
    // as open_file would, without showing it; empty when it worked
    QString loadVersion(const QString& key, const QString& path, std::unique_ptr<BVH>& bvh, std::unique_ptr<Animation>& animation);
    // WP-02 part B (src/controlapibody.cpp): the avatar profile and the body measuring commands
    QJsonObject avatarProfile(const QJsonObject&);
    QJsonObject measureClearance(const QJsonObject&);
    QJsonObject checkBalance(const QJsonObject&);
    QJsonObject suggestHover(const QJsonObject&);
    // the shape loaded with avatar_profile, else the window's body shape (View > Body, WP-26
    // part 2), else the default shape; an error if none of them can be read
    ProfileResult profile();
    // which of the three profile() gave: "avatar_profile", "window" or "default"
    QString profileFrom();
    // reads a shape XML from the work folder onto the default shape; empty when it worked
    QString loadShape(const QString& key, const QString& path, AvatarProfile::Profile& out);
    std::shared_ptr<AvatarProfile::Profile> m_profile;
    // the window's shape while a command uses it (the window may change it afterwards)
    std::shared_ptr<const AvatarProfile::Profile> m_windowProfile;
    QJsonObject motionScript(const QJsonObject&);
    QJsonObject loadMotionScript(const QJsonObject&);
    QJsonObject checkAnimation(const QJsonObject&);
    // the body put on the floor of frame 1 (src/flooropen.*)
    QJsonObject putOnFloor(const QJsonObject&);
    QJsonObject keepFeetStill(const QJsonObject&);
    QJsonObject exportAnim(const QJsonObject&);
    QJsonObject dancePreview(const QJsonObject&);
    QJsonObject findReference(const QJsonObject&);
    QJsonObject loadReference(const QJsonObject&);
    // WP-02 task F1 (src/controlapiimport.cpp): a BVH from an outside tool onto the Second Life skeleton
    QJsonObject importMotion(const QJsonObject&);
    // text to motion, part 1 (src/controlapicombine.cpp): two clips put together by body part
    QJsonObject combineMotion(const QJsonObject&);
    // a reference library clip by id, its bytes checked against the index (size and SHA-256);
    // shared by load_reference and combine_motion
    struct ReferenceData
    {
      QByteArray bytes;
      QString file, id, name, licence, credit, card;
      QStringList tags;   // the clip's tags (HandMotion::moodOf picks the hands from them)
      QString error;   // empty when it worked
      bool ok() const { return error.isEmpty(); }
    };
    ReferenceData readReferenceClip(const QString& id);
    QJsonObject rlvCommand(const QJsonObject&);
    QJsonObject rlvStateAnswer(const QJsonObject&);
    QJsonObject rlvReset(const QJsonObject&);
    QJsonObject labWatch(const QJsonObject&);
    QJsonObject labUnwatch(const QJsonObject&);
    QJsonObject labResult(const QJsonObject&);
    QJsonObject improveAnswer();
    QJsonObject labReplay(const QJsonObject&);
    QJsonObject saveScript(const QJsonObject&);
    // save_script: the path made safe (relative, no "..", no hidden or reserved names, at most
    // LabWatcher::MAX_DEPTH folders, ending in .lsl); an error when it is refused
    static PathResult cleanScriptPath(const QString& path);
    // lsl_run (F3 of the Script Lab test report): "file" in place of "source" (top level, objects[] and
    // objects[].scripts[]) is read from disk: a whole path, or a path relative to the watched folder, inside
    // the folders lab_watch may read; empty when fine, else why not
    QString loadRunFiles(QJsonObject& request);

    JointResult findJoint(const QString& name);
    QStringList jointNames();
    // goes to "frame" when the request has one; an error if it is out of range
    ControlResult applyFrame(const QJsonObject& request);
    // goes to a frame (0-based) and makes sure the animation is on it
    void goToFrame(int frame);
    // the first frame is the reference pose; PinglyMotion refuses edits there unless the option is off
    ControlResult checkNotProtected();
    QJsonObject fail(const QString& message);
    QJsonObject ok();
    // the absolute path of a file in the work folder; an error if it is outside
    PathResult resolveInWorkFolder(const QString& path, bool mustExist);

    ControlHost* m_host;
    QString m_workFolder;
    QString m_libraryFolder;
    QString m_referenceFolder;
    RlvState m_rlv;
    lsl::Session m_lslSession;     // after m_rlv: its world refers to m_rlv
    LabWatcher m_lab;
    QStringList m_aiReadFolders;
    QJsonArray m_labExpect;   // F9: the expectations lab_watch was given, checked in every lab_watch and lab_result answer
    // WP-07: the files save_script made since the program started (absolute paths); only these
    // may be replaced, and at most MAX_SAVED_SCRIPTS new ones are made
    QSet<QString> m_savedScripts;
    static constexpr int MAX_SAVED_SCRIPTS = 100;
    static constexpr int MAX_SCRIPT_PATH_CHARS = 255;
    // job 23: lab_result's "improve" (the suggestions and reports read every script: made again only after a new folder run)
    QString m_improveKey;
    QJsonObject m_improveCache;
};

#endif
