/*
 * PinglyMotion Script Lab - LSL interpreter: the world around a script
 *
 * What a script does to the world (chat, owner messages, animations, errors)
 * goes through this class, which writes it to the event log as plain data.
 * Later steps override the virtual functions: step 4 sends llOwnerSay("@...")
 * to the RLV core, step 7 plays animations in the 3D view.
 *
 * Every log entry is a JSON object with "t" (simulated seconds since the start)
 * and "type"; the other fields depend on the type (docs/CONTROL.md, lsl_run).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_WORLD_H
#define LSL_WORLD_H

#include <deque>
#include <memory>
#include <vector>

#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QString>
#include <QStringList>

#include "chatthrottle.h"
#include "parcels.h"
#include "pathfinding.h"
#include "sltiming.h"

namespace lsl
{

struct ObjectContents;   // WP-09: what an object item holds (sandbox.h)

// Linkset Data (step 9a): name and value pairs that belong to the object, not to a script, so they
// survive a script reset and every script in the object sees the same pairs. Rules from the Second
// Life wiki (llLinksetDataWrite and the linkset_data event): a pair costs the UTF-8 bytes of its name
// plus its value, 131072 bytes (128 KiB) in all; an empty name is refused; writing an empty value
// deletes the pair; writing the value already stored changes nothing.
class LinksetData
{
  public:
    static constexpr int MAX_BYTES = 131072;
    // the LINKSETDATA_* return codes of Second Life
    enum Result { Ok = 0, EMemory = 1, ENoKey = 2, EProtected = 3, NotFound = 4, NoUpdate = 5 };
    // the LINKSETDATA_* actions of the linkset_data event
    enum Action { ActionReset = 0, ActionUpdate = 1, ActionDelete = 2, ActionMultiDelete = 3 };

    // llLinksetDataWrite: Ok, EMemory, ENoKey, NotFound (empty value, no such pair) or NoUpdate
    int write(const QString& name, const QString& value);
    // llLinksetDataRead: the value, or "" when there is no such pair (and for a protected pair)
    QString read(const QString& name) const { return m_pass.contains(name) ? QString() : m_pairs.value(name); }
    // Protected pairs (llLinksetDataWriteProtected and friends), simulated from the wiki text: a protected pair is
    // readable, changeable and deletable only with its passphrase; the plain functions answer EProtected (write, delete)
    // or "" (read). writeProtected: Ok, EMemory, ENoKey, EProtected (a pair that exists unprotected or under another
    // passphrase), NotFound (empty value, no such pair) or NoUpdate (same value, same passphrase).
    int writeProtected(const QString& name, const QString& value, const QString& pass);
    QString readProtected(const QString& name, const QString& pass) const
    {
      auto it = m_pass.constFind(name);
      return it != m_pass.constEnd() && *it == pass ? m_pairs.value(name) : QString();
    }
    int removeProtected(const QString& name, const QString& pass);
    bool isProtected(const QString& name) const { return m_pass.contains(name); }
    // llLinksetDataDelete: Ok or NotFound
    int remove(const QString& name);
    // llLinksetDataReset
    void reset() { m_pairs.clear(); m_pass.clear(); m_used = 0; }
    // llLinksetDataListKeys: alphabetical; count < 1 means all from start; a start below 0 counts as 0
    QStringList keys(qint64 start, qint64 count) const;
    int available() const { return MAX_BYTES - m_used; }
    int used() const { return m_used; }
    int count() const { return int(m_pairs.size()); }
    const QMap<QString, QString>& pairs() const { return m_pairs; }
    // "LINKSETDATA_OK" and so on
    static QString resultName(int result);
    // the bytes a pair costs
    static int cost(const QString& name, const QString& value);

  private:
    QMap<QString, QString> m_pairs;
    QMap<QString, QString> m_pass;   // the passphrase of each protected pair
    int m_used = 0;
};

// Step 9b-3: simulated state of the prims of an object. Nothing here is drawn; scripts read it back and every
// change is recorded in the event log (type "prim"). A prim is a box with FACES faces; a mesh prim (WP-10 B2) has
// faceCount faces, one per material of its mesh file, at most MAX_FACES.
// Gap list 2, step 5: the media of one face (llSetPrimMediaParams and friends). Record only: nothing is ever fetched
// or played. "present" is false until a script sets media on the face; llClearPrimMedia makes it false again.
struct MediaState
{
  bool present = false;
  int altImageEnable = 0;           // PRIM_MEDIA_ALT_IMAGE_ENABLE
  int controls = 0;                 // PRIM_MEDIA_CONTROLS: 0 standard, 1 mini
  QString currentUrl, homeUrl;
  int autoLoop = 0, autoPlay = 0, autoScale = 1, autoZoom = 0, firstClickInteract = 0;
  int widthPixels = 0, heightPixels = 0;
  int whitelistEnable = 0;
  QString whitelist;                // the comma separated list as given
  int permsInteract = 7, permsControl = 0;   // PRIM_MEDIA_PERM_* flags
};

// a Blinn-Phong normal or specular map of a face; a face without a material reads NULL_KEY, <1,1,0>, ZERO_VECTOR, 0.0
// and, for the specular map, <1,1,1>, 51, 0 (the wiki pages PRIM_NORMAL and PRIM_SPECULAR)
struct MapState
{
  QString texture;
  float repeats[2] = {1.0f, 1.0f};
  float offsets[2] = {0.0f, 0.0f};
  float rotation = 0.0f;
  float color[3] = {1.0f, 1.0f, 1.0f};
  int glossiness = 51, environment = 0;
};

// PRIM_POINT_LIGHT, PRIM_PROJECTOR, PRIM_REFLECTION_PROBE and PRIM_FLEXIBLE of a prim. The values of a new prim are the
// viewer's defaults for a light and a flexible prim; the projector's and the probe's are not measured (0 and NULL_KEY).
struct LightState { int on = 0; float color[3] = {1.0f, 1.0f, 1.0f}; float intensity = 1.0f, radius = 10.0f, falloff = 0.75f; };
struct ProjectorState { QString texture; float fov = 0.0f, focus = 0.0f, ambiance = 0.0f; };
struct ProbeState { int on = 0; float ambiance = 0.0f, clipDistance = 0.0f; int flags = 0; };
struct FlexState { int on = 0, softness = 2; float gravity = 0.3f, friction = 2.0f, wind = 0.0f, tension = 1.0f; float force[3] = {0.0f, 0.0f, 0.0f}; };

struct FaceState
{
  MediaState media;
  float color[3] = {1.0f, 1.0f, 1.0f};
  float alpha = 1.0f;
  QString texture = "89556747-24cb-43ed-920b-47caed15465f";   // the default plywood texture
  float repeats[2] = {1.0f, 1.0f};
  float offsets[2] = {0.0f, 0.0f};
  float rotation = 0.0f;
  int fullbright = 0;
  float glow = 0.0f;
  QString renderMaterial;           // llSetRenderMaterial: the asset key of the PBR material (empty: none)
  // appearance rules of llSetPrimitiveParams (builtins_detail_appearance.h); kept only, nothing is drawn
  int shiny = 0, bump = 0;          // PRIM_BUMP_SHINY: PRIM_SHINY_*, PRIM_BUMP_*
  int texgen = 0;                   // PRIM_TEXGEN: 0 default, 1 planar
  MapState normal, specular;        // PRIM_NORMAL, PRIM_SPECULAR (texture empty: no map)
  int alphaMode = 1, maskCutoff = 0;   // PRIM_ALPHA_MODE: a face without a material reads [PRIM_ALPHA_MODE_BLEND, 0] (the wiki)
  // the glTF overrides, one value per slot after the face (null: no override, read as ""); empty array: none set
  QJsonArray gltfNormal, gltfEmissive, gltfMetallicRoughness, gltfBaseColor;
};

struct PrimState
{
  static constexpr int FACES = 6;
  static constexpr int MAX_FACES = 8;   // the most faces (materials) a Second Life mesh can have
  QString name = "Object";          // a child prim's name; the root prim's is the object's name
  QString description;              // a child prim's description; the root's is the object's
  float position[3] = {0.0f, 0.0f, 0.0f};   // local to the root (for the root: the offset of an attachment)
  float rotation[4] = {0.0f, 0.0f, 0.0f, 1.0f};   // local to the root (for the root: its rotation in the region)
  float size[3] = {0.5f, 0.5f, 0.5f};
  QString text;                     // hover text
  float textColor[3] = {1.0f, 1.0f, 1.0f};
  float textAlpha = 1.0f;
  QString sitText;
  bool sitTargetSet = false;        // step 9b-5: llSitTarget (an offset or rotation that is not zero)
  float sitOffset[3] = {0.0f, 0.0f, 0.0f};
  float sitRotation[4] = {0.0f, 0.0f, 0.0f, 1.0f};
  int physics = 0, phantom = 0, tempOnRez = 0;
  int sitFlags = 2;                 // llSetLinkSitFlags: SIT_FLAG_ALLOW_UNSIT is on in a new prim (rezless measured 2); bit 1 comes from the sit target
  // WP-10 B2: a mesh prim answers PRIM_TYPE with PRIM_TYPE_SCULPT and PRIM_SCULPT_TYPE_MESH; setting PRIM_TYPE on it does nothing
  bool mesh = false;
  int faceCount = FACES;            // the faces the prim has: 6 for a box, 1 to MAX_FACES for a mesh
  FaceState faces[MAX_FACES];
  // appearance and other kept-only rules of llSetPrimitiveParams (builtins_detail_appearance.h)
  LightState light;
  ProjectorState projector;
  ProbeState probe;
  FlexState flex;
  float omegaAxis[3] = {0.0f, 0.0f, 0.0f};   // PRIM_OMEGA and llTargetOmega
  float omegaRate = 0.0f, omegaGain = 0.0f;
  float slice[3] = {0.0f, 1.0f, 0.0f};       // PRIM_SLICE of a whole box
  int material = 3;                          // PRIM_MATERIAL: PRIM_MATERIAL_WOOD, as a new prim in Second Life
  int physicsShape = -1;                     // PRIM_PHYSICS_SHAPE_TYPE; -1: the default (prim for a box, convex for a mesh)
  int clickAction = 0;                       // PRIM_CLICK_ACTION and llSetClickAction: CLICK_ACTION_TOUCH
  float damage = 0.0f;                       // PRIM_DAMAGE (at most 100) and its damage type
  int damageType = 0;
  float health = 0.0f;                       // PRIM_HEALTH: objects start at 0 (lsl-definitions)
  QString collisionSound;                    // PRIM_COLLISION_SOUND and llCollisionSound (empty: the default sound)
  float collisionVolume = 1.0f;
};

class PrimStore
{
  public:
    static constexpr int STATUS_ROTATE_XYZ = 0xE;
    // prims of the object, link 1 (the root) first; made on first use for the object's prim count
    PrimState& prim(int link, int count)
    {
      if (int(m_prims.size()) < count) m_prims.resize(size_t(count));
      return m_prims[size_t(link < 1 ? 0 : link - 1)];
    }
    // third gap list run, step 9: prims joined into or taken out of the list (0-based place); count is the prims the list
    // holds now. The prims of an object linked with llCreateLink are copied into the root's list while they are linked; the linked object's
    // scripts then read and change that list, and the copy goes back when the links are broken.
    void insertPrims(int at, const std::vector<PrimState>& added, int count)
    {
      if (int(m_prims.size()) < count) m_prims.resize(size_t(count));
      m_prims.insert(m_prims.begin() + std::ptrdiff_t(qBound(0, at, int(m_prims.size()))), added.begin(), added.end());
    }
    std::vector<PrimState> copyPrims(int at, int n, int count)
    {
      if (int(m_prims.size()) < count) m_prims.resize(size_t(count));
      at = qBound(0, at, int(m_prims.size()));
      n = qBound(0, n, int(m_prims.size()) - at);
      return std::vector<PrimState>(m_prims.begin() + std::ptrdiff_t(at), m_prims.begin() + std::ptrdiff_t(at + n));
    }
    std::vector<PrimState> removePrims(int at, int n, int count)
    {
      if (int(m_prims.size()) < count) m_prims.resize(size_t(count));
      at = qBound(0, at, int(m_prims.size()));
      n = qBound(0, n, int(m_prims.size()) - at);
      std::vector<PrimState> out(m_prims.begin() + std::ptrdiff_t(at), m_prims.begin() + std::ptrdiff_t(at + n));
      m_prims.erase(m_prims.begin() + std::ptrdiff_t(at), m_prims.begin() + std::ptrdiff_t(at + n));
      return out;
    }
    int status = STATUS_ROTATE_XYZ;   // the STATUS_* flags of the object (llSetStatus)
    // llGetMass (gap list 2, step 2): every prim a box of density 10 lindograms per cubic metre (1000 kg/m3), the root
    // with rootSize (the object's scale), the children with their own size
    float mass(const float rootSize[3], int count);
    // llGetBoundingBox (third gap list run): the smallest box along the region's axes round all prims (each a box turned by
    // its rotation; a child's place and rotation are turned by the root's), as min and max corner relative to the root's position
    void boundingBox(const float rootSize[3], int count, float outMin[3], float outMax[3]);

  private:
    std::vector<PrimState> m_prims;
};

// Step 18: what the physics reads and settings keep for an object. accel is what the motion model's last "step" changed the
// velocity by, per second; omega, torque (region axes) are records the model does not use; material is llGetPhysicsMaterial's
// list in its order: gravity multiplier, restitution, friction, density.
struct PhysicsState
{
  float accel[3] = {0.0f, 0.0f, 0.0f};
  float omega[3] = {0.0f, 0.0f, 0.0f};
  float torque[3] = {0.0f, 0.0f, 0.0f};
  float material[4] = {1.0f, 0.3f, 0.5f, 1000.0f};
};

// Third gap list run, step 8: llSetKeyframedMotion. The frames are relative to the object's transform before them: a
// translation in region axes and a rotation in the object's own axes (the Second Life wiki). The Sandbox's "step" input
// advances it (advance); nothing here runs on its own.
struct KeyframedMotion
{
  static constexpr int MODE_FORWARD = 0, MODE_LOOP = 1, MODE_PING_PONG = 2, MODE_REVERSE = 3;
  static constexpr int DATA_ROTATION = 1, DATA_TRANSLATION = 2;
  struct Frame
  {
    float move[3] = {0.0f, 0.0f, 0.0f};
    float turn[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    double time = 1.0;
  };
  std::vector<Frame> frames;       // empty: no keyframed motion
  int mode = MODE_FORWARD;
  int data = DATA_ROTATION | DATA_TRANSLATION;
  bool playing = false;
  int index = 0;                   // the frame in progress
  double into = 0.0;               // seconds already played of that frame
  bool backwards = false;          // REVERSE, and the way back of PING_PONG: frames run last to first, undone
  bool active() const { return !frames.empty(); }
  // back to the start of the motion for its mode (STOP, and a motion that has ended)
  void reset();
  // plays dt seconds: moves pos, turns rot (x y z s), and gives the velocity (m/s) of the frame in progress, 0 when the
  // motion is not playing any more
  void advance(double dt, float pos[3], float rot[4], float velocity[3]);
};

// WP-09 parts 3 and 4: the permissions of an object or an item for its owner now and for the next owner. The default is what
// Second Life gives a new object to the avatar who made it: copy, modify and transfer for the owner; transfer only for the next
// owner (the next owner's move permission is always there). When the owner changes, the owner keeps only what the next owner
// was allowed (passToNextOwner), as in Second Life.
struct Perms
{
  bool copy = true;
  bool modify = true;
  bool transfer = true;
  bool nextCopy = false;
  bool nextModify = false;
  bool nextTransfer = true;
  static constexpr int PERM_TRANSFER = 0x2000;
  static constexpr int PERM_MODIFY = 0x4000;
  static constexpr int PERM_COPY = 0x8000;
  static constexpr int PERM_MOVE = 0x80000;
  static constexpr int PERM_ALL = 0x7FFFFFFF;
  // the owner gets the next owner's permissions (a no-copy next owner makes the item no-copy, and so on)
  void passToNextOwner()
  {
    copy = copy && nextCopy;
    modify = modify && nextModify;
    transfer = transfer && nextTransfer;
  }
  // the mask llGetObjectPermMask and llGetInventoryPermMask give: MASK_BASE (0) and MASK_OWNER (1) the owner's permissions,
  // MASK_GROUP (2) and MASK_EVERYONE (3) nothing, MASK_NEXT (4) the next owner's; MASK_COMBINED (16) changes nothing
  int mask(int which) const
  {
    switch (which & ~0x10)
    {
      case 0: case 1:
        return PERM_ALL & ~(copy ? 0 : PERM_COPY) & ~(modify ? 0 : PERM_MODIFY) & ~(transfer ? 0 : PERM_TRANSFER);
      case 4:
        return PERM_MOVE | (nextCopy ? PERM_COPY : 0) | (nextModify ? PERM_MODIFY : 0) | (nextTransfer ? PERM_TRANSFER : 0);
      default:
        return 0;
    }
  }
};

// Step 9b-4: the simulated inventory of an object. Nothing is read from disk: the items come from the lsl_run input
// (and the object's scripts are in it too). llGetInventoryName lists them sorted by name (upper and lower case alike),
// as Second Life does. A notecard is a list of lines.
struct InventoryItem
{
  QString name;
  int type = 7;                     // the INVENTORY_* number (7 = notecard)
  QString key;                      // the asset key; empty: made from the name when the item is added
  QStringList lines;                // a notecard's lines
  // several-objects job: llGetInventoryCreator (empty: the owner of the object that holds it) and llGetInventoryDesc
  QString creator;
  QString description;
  // steps 13 to 15: a landmark's place, as an offset from the region's origin (llRequestInventoryData)
  float landmark[3] = {0.0f, 0.0f, 0.0f};
  // WP-09 parts 1 and 2: an object item with scripts (given in a test file; the Sandbox defines ObjectContents), and an
  // object that was taken back into this inventory with its state (a place in the Sandbox's object list, -1: none)
  std::shared_ptr<const ObjectContents> contents;
  int storedObject = -1;
  // WP-09 parts 3 and 4: the item's permissions ("copy", "modify", "transfer", "next_owner" in a test file), and whether it
  // came to a new owner since it was last rezzed (given to another avatar, or llTransferOwnership with TRANSFER_FLAG_TAKE or
  // TRANSFER_FLAG_COPY): rezzed, its scripts get changed(CHANGED_OWNER) after on_rez
  Perms perms;
  bool ownerChanged = false;
};

class Inventory
{
  public:
    // the items an object can be given (MAX_GIVEN_ITEMS) plus its scripts (Sandbox::MAX_SCRIPTS_PER_OBJECT, 256); a sandbox
    // guard, Second Life has no fixed number (WP-08 task 25)
    static constexpr int MAX_GIVEN_ITEMS = 224;
    static constexpr int MAX_ITEMS = MAX_GIVEN_ITEMS + 256;
    static constexpr int MAX_NOTECARD_LINES = 2000;
    static constexpr int MAX_NOTECARD_CHARS = 65536;   // one notecard, all lines together
    // the key an item gets when none is given (also used for animation names that are not in the inventory)
    static QString derivedKey(const QString& seed, const QString& name);
    // INVENTORY_* name to number ("notecard", "object", "INVENTORY_SCRIPT", any case); -2 when unknown
    static int typeFromName(const QString& name);
    // adds an item: false when the name is empty or taken, or MAX_ITEMS are there. An empty key is made from seed and name.
    bool add(InventoryItem item, const QString& seed);
    bool remove(const QString& name);
    const InventoryItem* find(const QString& name) const;
    InventoryItem* find(const QString& name);           // WP-09 parts 3 and 4: to change an item in place
    int count(int type) const;                          // type -1 (INVENTORY_ALL): every item
    const InventoryItem* at(int type, int index) const; // sorted by name; null when index is out of range
    const std::vector<InventoryItem>& items() const { return m_items; }

  private:
    std::vector<InventoryItem> m_items;
};

// Where a touch hit the prim (7 Dec 2026, owner's script checker gap 1). Without values from the test the touch hits
// the middle of face 0: UV and ST <0.5, 0.5, 0>, normal <0, 0, 1>, binormal <1, 0, 0>, position the prim's position.
struct TouchHit
{
  int face = 0;                     // llDetectedTouchFace; -1 is TOUCH_INVALID_FACE (Second Life gives it when the viewer sent no face)
  float st[3] = {0.5f, 0.5f, 0.0f};
  float uv[3] = {0.5f, 0.5f, 0.0f};
  float normal[3] = {0.0f, 0.0f, 1.0f};
  float binormal[3] = {1.0f, 0.0f, 0.0f};
  bool hasPos = false;              // false: llDetectedTouchPos is the touched prim's position
  float pos[3] = {0.0f, 0.0f, 0.0f};
  static constexpr int MAX_FACE = 8;  // a prim has at most 9 faces (0 to 8)
};

// Step 9b-7: something a sensor found or a touch came from: an avatar or an object
struct Detected
{
  QString key;
  QString name;
  QString owner;                    // an avatar is its own owner
  float position[3] = {0.0f, 0.0f, 0.0f};
  float velocity[3] = {0.0f, 0.0f, 0.0f};
  float rotation[4] = {0.0f, 0.0f, 0.0f, 1.0f};
  int type = 1;                     // AGENT (1) for an avatar, SCRIPTED (8) for an object
  int group = 0;                    // llDetectedGroup: 1 when it shares the active group of the sensing object
  int link = 0;
  bool touch = false;               // made by a touch event: llDetectedTouchFace and friends answer from hit
  TouchHit hit;                     // where the touch hit (the test input's face, st, uv ...; else the middle of face 0)
  // group 4: a damage event (on_damage, final_damage): llDetectedDamage answers [damage, type, original damage]
  bool damageEvent = false;
  bool damageAdjusted = false;      // llAdjustDamage changed it in on_damage
  int damageHit = 0;                // WP-08 task 29: the Sandbox's number for this hit (0: a plain World, the script settles it)
  float damage = 0.0f;
  float originalDamage = 0.0f;
  int damageType = 0;
};

// Step 9b-9: a canned answer to llHTTPRequest, given in the lsl_run input ("http"). The sandbox never goes on the
// network: a request gets the first reply whose method and URL match, or status 499 when none does.
struct HttpReply
{
  QString url;                      // the exact URL, or a prefix that ends in "*" ("*" alone matches every URL)
  QString method;                   // GET, POST, PUT or DELETE; empty: any method
  int status = 200;
  QString body;
  // job 23: simulated seconds until the reply comes (0: at once); from HTTP_TIMEOUT on it never comes, and the request
  // gets status 499 after HTTP_TIMEOUT seconds, as in Second Life
  double delay = 0.0;
  static constexpr double HTTP_TIMEOUT = 60.0;
  static constexpr double MAX_DELAY = 300.0;

  bool matches(const QString& requestMethod, const QString& requestUrl) const;
  // the first reply of the list that matches, or null
  static const HttpReply* find(const std::vector<HttpReply>& replies, const QString& method, const QString& url);
};

// Anafin HUD test: how one llTransferLindenDollars call is answered, given in the lsl_run option "transfers" (one entry
// per call that passes the script-side checks, in call order; after the list, or without one, "ok" at once). result:
// "ok", one of the failure tags in TRANSFER_FAILURES, or "none" (no transaction_result ever comes); delay: simulated
// seconds until transaction_result comes.
struct TransferPlan
{
  QString result = "ok";
  double delay = 0.0;
  static constexpr double MAX_DELAY = 300.0;
  static constexpr int MAX_PLANS = 64;
  static const char* const FAILURES[4];   // THROTTLED, EXPIRED, SERVICE_ERROR, LINDENDOLLAR_INSUFFICIENTFUNDS
};

// Anafin HUD test, gaps 4 and 6: how an answer from outside comes, given in the lsl_run options "permissions" (the owner's
// answer to llRequestPermissions: result "grant", "deny" or "none") and "replies" (an RLV viewer's reply on the reply
// channel, or a dataserver reply: result "ok" or "none"); delay: simulated seconds until it comes. One kind's plans are
// used in call order (after the list, or without one, at once with the default result); "every" uses one plan for all.
enum class AnswerKind { Permission = 0, Rlv = 1, Dataserver = 2 };

struct AnswerPlan
{
  QString result;                   // empty: the kind's default (grant, ok)
  double delay = 0.0;
  static constexpr double MAX_DELAY = 300.0;
  static constexpr int MAX_PLANS = 64;
};

struct AnswerPlans
{
  std::vector<AnswerPlan> list;
  bool every = false;               // true: "all" answers every call
  AnswerPlan all;
  size_t next = 0;
  // the plan for the next call
  AnswerPlan take()
  {
    if (every) return all;
    if (next < list.size()) return list[next++];
    return AnswerPlan();
  }
};

// Gap list 2, step 2: what llGetObjectDetails (and llSameGroup) know about a key: an object of the world (its root
// prim) or an avatar. Values the sandbox does not simulate keep these defaults.
struct ObjectDetails
{
  bool avatar = false;
  bool inGroup = false;             // an avatar: shares the objects' group (the avatar's in_group)
  QString key;
  QString name;
  QString description;
  QString owner;
  QString creator;                  // an object: who made it (OBJECT_CREATOR; empty: its owner)
  float position[3] = {0.0f, 0.0f, 0.0f};
  float rotation[4] = {0.0f, 0.0f, 0.0f, 1.0f};
  float velocity[3] = {0.0f, 0.0f, 0.0f};
  float scale[3] = {0.5f, 0.5f, 0.5f};
  int prims = 1;
  int sitters = 0;
  int attached = 0;
  int runningScripts = 0;
  qint64 scriptMemory = 0;          // 19 Dec 2026: OBJECT_SCRIPT_MEMORY, the running scripts as the wiki says (sandbox_objects.cpp)
  int totalScripts = 0;
  int inventoryItems = 0;
  int physics = 0, phantom = 0, tempOnRez = 0;
  float mass = 0.0f;
  QString text;
  float textColor[3] = {1.0f, 1.0f, 1.0f};
  float textAlpha = 1.0f;
  QString sitRoot;                  // an avatar sitting on an object: that object's key
  QString rezzer;                   // WP-09: the object that rezzed this one (empty: rezzed by the owner, OBJECT_REZZER_KEY gives the owner)
  float height = 0.0f;              // gap list 2, step 3: an avatar's height in metres (llGetAgentSize)
  float boundMin[3] = {0.0f, 0.0f, 0.0f};   // an object: the corners of the box round all its prims, relative to the root
  float boundMax[3] = {0.0f, 0.0f, 0.0f};   // prim's position, along the region's axes (llGetBoundingBox)
  bool character = false;           // an object that llCreateCharacter made a pathfinding character (OBJECT_PATHFINDING_TYPE)
  Perms perms;                      // WP-09 parts 3 and 4: OBJECT_PERMS
  float health = 0.0f;              // WP-08 task 29: OBJECT_HEALTH, an object's PRIM_HEALTH or an avatar's health
  double scriptTime = 0.0;          // 15 Dec 2026: OBJECT_SCRIPT_TIME in seconds (the timing option's model; 0 without it)
};

// Gap list 2, step 3: the region every object of the sandbox stands in, with canned settings, so every run gives the
// same answers (lsl_run can give other values with "region"). The ground and the water are flat; the clock is the
// sandbox's simulated clock (seconds since the start), never the computer's clock.
struct RegionSettings
{
  static constexpr qint64 DEFAULT_UNIX_START = 1767225600;   // 2026-01-01T00:00:00Z
  static constexpr float DEFAULT_AVATAR_HEIGHT = 1.8f;
  static constexpr float AVATAR_WIDTH = 0.45f;               // llGetAgentSize x (and y: AVATAR_DEPTH), the sandbox's choice
  static constexpr float AVATAR_DEPTH = 0.6f;
  QString name = "Sandbox";                                  // llGetRegionName
  float corner[3] = {256000.0f, 256000.0f, 0.0f};            // llGetRegionCorner: the region at grid position 1000, 1000
  float ground = 20.0f;                                      // llGround everywhere
  float water = 20.0f;                                       // llWater everywhere (Second Life's default water height)
  double dayLength = 14400.0;                                // seconds of one day of the region's sun (Second Life's default 4 hours)
  double timeOfDay = 7200.0;                                 // llGetTimeOfDay at the start: noon of that day
  qint64 unixStart = DEFAULT_UNIX_START;                     // llGetUnixTime at the start (UTC seconds since 1970)

  // Land and parcel reads (llGetLandOwnerAt, llGetParcelFlags, llGetParcelDetails and friends). Without "parcels" the whole
  // region is one parcel with these canned values (no lsl_run option sets them, C++ only); with it, see parcels.h.
  static constexpr float SIZE = 256.0f;                      // a region is SIZE by SIZE metres; a position outside it is on no parcel
  QString parcelOwner;                                       // the parcel's owner; empty means the objects' owner (then llOverMyLand is TRUE)
  QString parcelName = "Sandbox Parcel";                     // PARCEL_DETAILS_NAME
  QString parcelDescription;                                 // PARCEL_DETAILS_DESC
  QString parcelId = "5a7d0000-0000-4000-8000-000000000001"; // PARCEL_DETAILS_ID
  int parcelArea = 65536;                                    // PARCEL_DETAILS_AREA: the whole region, in square metres
  int parcelFlags = 0x0800004B;                              // fly, scripts, landmark, create objects, all object entry
  int parcelMaxPrims = 20000;                                // llGetParcelMaxPrims and PARCEL_DETAILS_PRIM_CAPACITY (a full region)
  int parcelSeeAvatars = 1;                                  // PARCEL_DETAILS_SEE_AVATARS
  int parcelTpRouting = 2;                                   // PARCEL_DETAILS_TP_ROUTING: 2, teleports land anywhere
  int parcelScriptDanger = 0;                                // PARCEL_DETAILS_SCRIPT_DANGER
  std::vector<ParcelSpec> parcels;                           // 19 Dec 2026: the "parcels" option; empty: the one canned parcel

  // Third gap list run, step 3: canned region reads (llGetRegionTimeDilation, llGetRegionFPS, llGetSimulatorHostname) and
  // the mass llGetObjectMass gives an avatar. llGetRegionAgentCount counts the agents of the world (llGetAgentList).
  static constexpr float AVATAR_MASS = 50.0f;                // kg, the sandbox's choice
  float timeDilation = 1.0f;                                 // a healthy region
  float fps = 45.0f;                                         // the frame rate of a healthy region
  // 15 Dec 2026: how time behaves, from the owner's measurements in Second Life (sltiming.h, the "timing" option). With
  // dips the frame rate and time dilation above are those between the dips.
  SlTiming timing;
  double fpsAt(double now) const { return timing.dips ? timing.fpsAt(now) : double(fps); }
  double dilationAt(double now) const { return timing.dips ? timing.dilationAt(now) : double(timeDilation); }
  QString hostname = "sim-sandbox.invalid";                  // llGetSimulatorHostname: a name that never resolves

  // 18 Dec 2026, the owner's third chat log: the server channel and version (llGetEnv "sim_channel", "sim_version") and
  // the kind of land ("land" option of "region"): the channels Second Life showed on 17 Dec 2026, and that mainland
  // regions take 44 avatars, estate regions ("Estate / Full Region 30k") 110. Without the options the old canned values stay.
  struct Channel { const char* name; const char* version; };
  static constexpr Channel CHANNELS[] = {{"Second Life Server", "2026-11-24.45447161591"}, {"RC Magnum", "2026-11-24.45447161591"},
                                         {"RC Ferrari", "2026-11-24.45447161591"}, {"RC LeTigre", "2026-11-24.45447161591"},
                                         {"RC BlueSteel", "2026-11-24.45447161591"},   // seen 19 Dec 2026
                                         {"Luau", "2026-12-10.48634407012"}};   // "Luau": the channel where SLua runs
  QString simChannel = "Second Life Server";
  QString simVersion = "2026-11-24.45447161591";             // the form Second Life showed on 16 Dec 2026
  QString land;                                              // "", "mainland" or "estate"
  int agentLimit = 40;                                       // llGetEnv "agent_limit"
  int agentLimitMax = 100;                                   // llGetEnv "agent_limit_max"
  QString productName = "Estate / Full Region";              // llGetEnv "region_product_name"
  int maxPrims = 20000;                                      // llGetEnv "region_max_prims": a Full Region holds 20 000 (Linden Lab, 2016)
  QString estateName = "mainland";                           // llGetEnv "estate_name"
  int estateId = 1;                                          // llGetEnv "estate_id": 1 is the mainland estate
  // sets the land kind and the values that go with it; false for an unknown kind
  bool setLand(const QString& kind);
  // 19 Dec 2026: the product, "full" (Estate / Full Region, 20 000) or "full30k" (30 000); false for another
  bool setProduct(const QString& product);

  // Step 18: llGetRegionFlags (a typical region: fly over allowed, direct teleport allowed; no damage, no sandbox) and llWind
  // (no wind anywhere). No lsl_run option sets them yet (C++ only).
  int regionFlags = 0x100000;                                // REGION_FLAG_ALLOW_DIRECT_TELEPORT only
  float wind[3] = {0.0f, 0.0f, 0.0f};                        // llWind: the same at every offset

  // the date, a time stamp and the Second Life time (US Pacific, with summer time) at simulated time now
  QString date(double now) const;                            // llGetDate: "YYYY-MM-DD" (UTC)
  QString timestamp(double now) const;                       // llGetTimestamp: "YYYY-MM-DDThh:mm:ss.ffffffZ" (UTC)
  double wallclock(double now) const;                        // llGetWallclock: seconds since midnight in Second Life time
  double timeOfDayAt(double now) const;                      // llGetTimeOfDay
  void sunDirection(double now, float out[3]) const;         // llGetSunDirection
};

// Gap list 2, step 4: the sandbox's fake web server and mailbox. Nothing here opens a socket or sends mail.
// An HTTP request from outside (an lsl_run input or lsl_event) to a URL a script got with llRequestURL or
// llRequestSecureURL; the script answers with llHTTPResponse and reads headers with llGetHTTPHeader.
struct IncomingRequest
{
  QString id;                       // the request key of http_request
  QString method;                   // GET, POST, PUT or DELETE
  QString url;                      // the script's URL (x-script-url)
  QString path;                     // what follows the URL before "?" (x-path-info)
  QString query;                    // what follows the first "?" (x-query-string)
  QString body;                     // at most 2048 bytes (UTF-8)
  QMap<QString, QString> headers;   // lower-case names: the input's headers and the generated x-* ones
  double at = 0.0;                  // simulated time it arrived
};

// an email waiting in an object's mailbox (llGetNextEmail takes it out and raises email)
struct Email
{
  QString time;                     // UTC seconds since 1970 as text, as the email event gives it
  QString address;                  // the sender
  QString subject;
  QString message;
};

// Steps 10-12 of the third gap-list run: the media of the sandbox's one parcel (llParcelMediaCommandList and
// llParcelMediaQuery). Record only: nothing is fetched or played; "status" is what the last STOP, PAUSE, PLAY, LOOP or
// UNLOAD left ("stop", "pause", "play" or "loop").
struct ParcelMediaState
{
  QString url;
  QString texture = "00000000-0000-0000-0000-000000000000";
  QString description;
  QString type;
  int width = 0;
  int height = 0;
  int autoAlign = 0;
  float loopSet = 0.0f;
  float time = 0.0f;
  QString agent;                    // PARCEL_MEDIA_COMMAND_AGENT: the avatar the commands are for (empty: everyone)
  QString status = "stop";
};

// Step 19: the experience every script of the world belongs to (set up with "experience" of lsl_run; without it no script is
// in an experience) and its key-value store. Rules from the Second Life wiki (llCreateKeyValue and the other key-value
// functions, llGetExperienceDetails, llRequestExperiencePermissions); the choices where the wiki is silent are listed in
// docs/CONTROL.md. The store is shared by every script of the world, as an experience's store is.
struct ExperienceState
{
  static constexpr int MAX_KEY_BYTES = 1011;                // the wiki: at most 1011 bytes for a key and 4095 for a value
  static constexpr int MAX_VALUE_BYTES = 4095;
  static constexpr qint64 DEFAULT_QUOTA = 134217728;        // the wiki: 128 MiB in all
  static constexpr int MAX_KEYS_CHARS = 4096;               // llKeysKeyValue: the answer after "1," is cut here
  // the XP_ERROR_* values the store gives
  enum Error { None = 0, InvalidParameters = 3, NotPermitted = 4, NoExperience = 5, Disabled = 8, Suspended = 9, QuotaExceeded = 11,
               StoreDisabled = 12, StorageException = 13, KeyNotFound = 14, RetryUpdate = 15 };

  bool present = false;                                     // an experience is set up
  QString key = "e0000000-0000-4000-8000-0000000000e1";
  QString name = "Sandbox Experience";
  QString owner;                                            // empty: the owner of the world
  QString group = "00000000-0000-0000-0000-000000000000";
  int state = None;                                         // None (enabled), Disabled or Suspended
  QStringList members;                                      // avatars that allowed the experience
  QStringList blocked;                                      // avatars that blocked it
  bool storeEnabled = true;
  qint64 quota = DEFAULT_QUOTA;
  QMap<QString, QString> store;                             // sorted by key, so llKeysKeyValue gives a stable order

  // None when the store can be used: an experience is set up, enabled, and its store is on; else the error every call gives
  int ready() const;
  // the bytes the store uses: the UTF-8 bytes of every key and value
  qint64 used() const;
  // each gives an Error; on success value is what the dataserver answer holds after "1,"
  int create(const QString& k, const QString& v);
  int read(const QString& k, QString& value) const;
  int update(const QString& k, const QString& v, bool checked, const QString& original);
  int remove(const QString& k, QString& value);
  // the dataserver string: "1,<payload>" for None, else "0,<error>"
  static QString answer(int error, const QString& payload = QString());
  // llGetExperienceErrorMessage
  static QString errorMessage(int error);

  private:
    int check(const QString& k, const QString* v) const;
};

// Step 19: the estate llManageEstateAccess changes (set up with "estate" of lsl_run). An empty owner means the owner of the world.
struct EstateState
{
  static constexpr int THROTTLE_CALLS = 30;                 // the wiki: 30 calls in 30 seconds
  static constexpr double THROTTLE_SECONDS = 30.0;
  QString owner;
  QStringList managers;
  QStringList allowedAgents;
  QStringList allowedGroups;
  QStringList bannedAgents;
  bool mainland = false;                                    // the call does not work there
  std::deque<double> calls;                                 // when the recent calls were made (the throttle)
};

// WP-08 gap job: the small pieces of state the newer functions need (builtins_gap.cpp). Simulated, not measured in Second Life
// unless a function's comment says so.
//
// WP-08 task 29 (one shared world): this part belongs to one object, so every script of the object sees the same (the Sandbox
// keeps one per object; a plain World, one script alone, keeps its own). What belongs to the region or to an avatar is in
// SharedState below.
struct GapState
{
  QSet<QString> cachedNotecards;    // notecards an asynchronous read has put in the region cache (names of inventory items)
  // group 3
  QMap<QString, QString> rezzed;          // objects this object rezzed, still there: key -> item name (llDerezObject, llDetectedRezzer;
                                          // the wiki: the rezzer must be the object hosting the script, so any script of it)
  QMap<QString, int> forcedSits;          // llSitOnLink: avatar -> the link whose sit target was chosen (recorded; the avatar is not moved)
};

// WP-08 task 29: what the whole region shares, whichever script or object asks: the sky, the parcel, the health of each avatar,
// the game controller state of each avatar and the llDamage throttle of each receiver. The Sandbox keeps one for its world; a
// plain World keeps its own. Keys are kept in lower case (a key in capital letters is the same avatar).
struct SharedState
{
  int keySeries = 0;                // 29 Dec 2026: the next script's series of keys (Interpreter::nextKey, llGenerateKey)

  // group 2, sky: what llSetEnvironment, llReplaceEnvironment and the agent versions changed. Parameter values are kept as JSON
  // (a vector or rotation is an array of numbers) in the order the parameter gives them; the type of each comes from the table
  // in builtins_gap.cpp.
  struct EnvLevel
  {
    QMap<int, QJsonArray> params;   // SKY_* and WATER_* parameter -> its values
    int dayLength = -1;             // seconds of the day cycle, -1: not changed
    int dayOffset = -1;
    QString replacement;            // the environment (asset key) llReplaceEnvironment put on the level
  };
  EnvLevel regionEnv, parcelEnv;
  QMap<QString, EnvLevel> agentEnv; // per avatar, by llSetAgentEnvironment and llReplaceAgentEnvironment
  QMap<int, QJsonArray> groundTextures;   // llSetGroundTexture: TERRAIN_* -> its values
  struct ParcelSale { bool forSale = false; int price = 0; QString agent; bool objects = false; } sale;   // llSetParcelForSale

  // group 4: the health of each avatar (100 until damaged; a missing key is 100). An object's health is its PRIM_HEALTH (the
  // wiki: objects start with 0 and llDamage never changes it), so it is not kept here.
  // WP-08 task 34: the region settings llGetEnv answers (the combat guide "LSL Combat2", read 9 Dec 2026): an avatar regains
  // health_regen_rate points a second up to 100, and with restore_health on its health is 100 again after it reached 0
  // (on_death). Guessed, not in the wiki: healing starts at once after a hit, and the avatar stays at 0 (taking no more damage)
  // for RESPAWN_SECONDS before it has 100 again (Second Life sends it home then; the sandbox leaves it where it is).
  static constexpr double AVATAR_HEALTH = 100.0;
  static constexpr double HEALTH_REGEN_RATE = 0.166667;
  static constexpr bool RESTORE_HEALTH = true;
  static constexpr double RESPAWN_SECONDS = 1.0;
  QMap<QString, double> avatarHealth;     // avatar (lower case) -> health at the time in avatarHealthAt
  QMap<QString, double> avatarHealthAt;
  QMap<QString, double> deadUntil;        // avatar (lower case) -> until when it is at 0 after reaching it
  double healthOfAvatar(const QString& key, double now) const
  {
    const QString k = key.toLower();
    if (deadUntil.contains(k) && now < deadUntil.value(k)) return 0.0;
    if (!avatarHealth.contains(k)) return AVATAR_HEALTH;
    const double kept = avatarHealth.value(k);
    const double since = qMax(0.0, now - avatarHealthAt.value(k));
    return qMin(AVATAR_HEALTH, kept + HEALTH_REGEN_RATE * since);
  }
  // one hit on an avatar at time now: damage lowers its health, negative damage heals it (the wiki, llDamage), never above 100.
  // true when the avatar reached 0 (on_death); with restore_health it has 100 again RESPAWN_SECONDS later
  bool hitAvatar(const QString& key, double damage, double now, double& before, double& after)
  {
    const QString k = key.toLower();
    before = healthOfAvatar(k, now);
    if (deadUntil.contains(k) && now < deadUntil.value(k))
    {
      after = 0.0;
      return false;
    }
    after = qBound(0.0, before - damage, AVATAR_HEALTH);
    const bool died = before > 0.0 && after <= 0.0;
    if (died && RESTORE_HEALTH)
    {
      deadUntil[k] = now + RESPAWN_SECONDS;
      avatarHealth[k] = AVATAR_HEALTH;
      avatarHealthAt[k] = now + RESPAWN_SECONDS;
    }
    else
    {
      avatarHealth[k] = after;
      avatarHealthAt[k] = now;
    }
    return died;
  }
  struct GameControl { int mode = 0; int buttons = 0; QList<double> axes = {0, 0, 0, 0, 0, 0}; };
  QMap<QString, GameControl> gameControl;   // per avatar (lower case)

  // the wiki, llDamage: at most 10 calls in 30 seconds per receiver; more shout an error on DEBUG_CHANNEL
  static constexpr int DAMAGE_CALLS = 10;
  static constexpr double DAMAGE_SECONDS = 30.0;
  QMap<QString, std::deque<double>> damageCalls;   // receiver (lower case) -> when the recent calls were made
  // true (and counted) when one more llDamage on this receiver at time now is allowed
  bool allowDamage(const QString& receiver, double now)
  {
    std::deque<double>& calls = damageCalls[receiver.toLower()];
    while (!calls.empty() && calls.front() <= now - DAMAGE_SECONDS) calls.pop_front();
    if (int(calls.size()) >= DAMAGE_CALLS) return false;
    calls.push_back(now);
    return true;
  }
};

// Pingle-Works report after WP-14: L$ balances. Off unless lsl_run gives "balance" (the owner's) or an avatar's
// "balance"; while off, the owner always has enough L$ and nothing is counted (as before). A key without a balance is
// not counted either: it can always pay, and what it gets is not added up. Only simulated: no real L$ ever moves.
struct MoneyBook
{
  static constexpr qint64 MAX_BALANCE = 1000000000;
  bool on = false;
  QMap<QString, qint64> balances;   // avatar key -> L$
  bool counts(const QString& key) const { return on && balances.contains(key); }
  // false (nothing moves) when the payer is counted and has less than amount; otherwise moves it
  bool pay(const QString& from, const QString& to, qint64 amount)
  {
    if (counts(from) && balances.value(from) < amount) return false;
    if (counts(from)) balances[from] -= amount;
    if (counts(to)) balances[to] = qMin(MAX_BALANCE, balances.value(to) + amount);
    return true;
  }
};

class World
{
  public:
    static constexpr int MAX_LOG_ENTRIES = 2000;      // the log keeps this many entries unless a run asks for more
    static constexpr int MAX_LOG_LIMIT = 200000;      // the most a run can ask for ("log_limit" of lsl_run)
    // the group every object of the sandbox is set to (llSameGroup, OBJECT_GROUP)
    static const char* const GROUP_KEY;
    // a text in the log (and chat typed by the avatar) is cut to this many UTF-8 bytes, never inside a
    // character: Aurora's limit for one chat line; the same in Second Life is still to be confirmed
    static constexpr int MAX_TEXT_BYTES = 1023;
    // a message a script sends with llSay, llWhisper, llShout, llRegionSay, llRegionSayTo or llOwnerSay is cut
    // after this many UTF-8 bytes: measured in Second Life on 16 Dec 2026 (a longer llOwnerSay arrived with exactly
    // its first 1024 bytes); the log entry then has "truncated_at" and a note
    static constexpr int MAX_CHAT_BYTES = 1024;

    virtual ~World() {}
    // WP-08 task 39 (crawl snapshot): every part of other's state; where the log goes (m_target) stays
    void restoreFrom(const World& other)
    {
      // kept: m_target
      World* const target = m_target;
      World::operator=(other);
      m_target = target;
    }

    // fixed names and keys, so runs are repeatable
    virtual QString ownerKey() const { return "a2e76fcd-9360-4f6d-a924-000000000001"; }
    virtual QString ownerName() const { return "Owner"; }
    // 6 Dec script checker list, item 6: who made the object (llGetCreator); the owner unless a test gives "creator"
    virtual QString creatorKey() const { return ownerKey(); }
    virtual QString objectKey() const { return "c0ffee00-0000-4000-8000-000000000002"; }
    // the key of the prim the script is in (llGetKey): the root has the object's key, a child prim its own key, the
    // same one llGetLinkKey gives it. llRegionSayTo to it reaches only that prim (Second Life wiki, llRegionSayTo).
    virtual QString primKey() const { return objectKey(); }
    virtual QString objectName() const { return m_objectName; }

    // llSay, llWhisper, llShout, llRegionSay: kind is "say", "whisper", "shout" or "region_say"
    virtual void chat(double time, const QString& kind, int channel, const QString& text);
    // llOwnerSay
    virtual void ownerSay(double time, const QString& text);
    // llInstantMessage
    virtual void instantMessage(double time, const QString& key, const QString& text);
    // llStartAnimation / llStopAnimation (logged only until step 7)
    virtual void animation(double time, bool start, const QString& name);
    // llRegionSayTo (step 5): to one object or avatar, any distance
    virtual void chatTo(double time, const QString& target, int channel, const QString& text);
    // llDialog (step 5): a blue dialog for an avatar; a button press comes back as chat on the channel
    virtual void dialog(double time, const QString& avatar, const QString& message, const QStringList& buttons, int channel);

    // Step 9a. llGetLinkNumber: the prim the script is in (0 in a single-prim object, 1 for the root otherwise)
    virtual int linkNumber() const { return 0; }
    // llGetScriptName
    virtual QString scriptName() const { return "Script"; }
    // llMessageLinked: logs a message_linked entry; the Sandbox delivers it to the scripts of the object
    virtual void messageLinked(double time, int link, int num, const QString& str, const QString& id);
    // the object's Linkset Data (a script running alone keeps its own)
    virtual LinksetData& linksetData() { return m_linksetData; }
    // after a change of the Linkset Data: the Sandbox sends linkset_data to every script of the object
    virtual void linksetDataChanged(double time, int action, const QString& name, const QString& value);

    // Step 9b-1: simple object state. llSetObjectName (at most 63 characters) and llSetObjectDesc (at most 127)
    // change what llGetObjectName and llGetObjectDesc answer, and the speaker name of later chat.
    virtual void setObjectName(const QString& name) { m_objectName = name; }
    virtual QString objectDesc() const { return m_objectDesc; }
    virtual void setObjectDesc(const QString& desc) { m_objectDesc = desc; }
    // llGetScale (the object's size in metres; one size for every prim), llGetNumberOfPrims, llGetStartParameter
    virtual void scale(float out[3]) const { for (int i = 0; i < 3; ++i) out[i] = m_scale[i]; }
    virtual void setScale(const float s[3]) { for (int i = 0; i < 3; ++i) m_scale[i] = s[i]; }
    virtual int numberOfPrims() const { return 1; }
    virtual int startParameter() const { return 0; }
    // WP-09: llGetStartString, the REZ_PARAM_STRING the object was rezzed with ("" when rezzed without one)
    virtual QString startString() const { return QString(); }
    // WP-09 part 1: llRezObject, llRezAtRoot and llRezObjectWithParams of an object item with scripts (contents) or with a
    // stored object: the Sandbox makes it a live object (after the scripts of this round have run) and sets key to the new
    // object's key. False when the world does not: problem is "not_simulated" (a plain World, or an item without scripts:
    // the old rez that only logs) or why the sandbox could not (a limit of the sandbox).
    // The item may leave the inventory (a no-copy item): the caller must not use it afterwards.
    virtual bool rezObject(double time, const InventoryItem& item, const float pos[3], int param, const QString& startString,
                           QString& key, QString& problem)
    {
      Q_UNUSED(time); Q_UNUSED(item); Q_UNUSED(pos); Q_UNUSED(param); Q_UNUSED(startString); Q_UNUSED(key);
      problem = "not_simulated";
      return false;
    }
    // WP-09: llDerezObject of a live object this object rezzed: flag 0 (DEREZ_DIE) deletes it, 2 (DEREZ_TO_INVENTORY) puts it
    // back into this object's inventory with its state. False when the sandbox has no such live object (only logged then).
    virtual bool derezObject(double time, const QString& key, int flag) { Q_UNUSED(time); Q_UNUSED(key); Q_UNUSED(flag); return false; }
    // WP-09 parts 3 and 4: the permissions of this object (llGetObjectPermMask, OBJECT_PERMS)
    virtual Perms objectPerms() const { return Perms(); }
    // WP-09 part 4: llTransferOwnership of this object to an avatar. The Sandbox answers TRANSFER_OK (0) or a TRANSFER_* error
    // and changes the owner after the scripts of this round have run; NOT_SIMULATED from a plain World (only logged, as before).
    static constexpr int NOT_SIMULATED = -1000;
    virtual int transferOwnership(double time, const QString& agent, int flags) { Q_UNUSED(time); Q_UNUSED(agent); Q_UNUSED(flags); return NOT_SIMULATED; }

    // where the object is (llGetPos) and its attachment point (llGetAttached, 0 = not attached)
    virtual void position(float out[3]) const { for (int i = 0; i < 3; ++i) out[i] = m_position[i]; }
    // llSetPos on a rezzed object (step 9b-3)
    virtual void setPosition(const float p[3]) { for (int i = 0; i < 3; ++i) m_position[i] = p[i]; }
    // Second gap list, step 6, part 3: llGetVel (and the Sandbox's simple motion model, which neither this
    // plain World nor a worn object ever runs); llApplyImpulse and the model's "step" change the velocity.
    virtual void velocity(float out[3]) const { for (int i = 0; i < 3; ++i) out[i] = m_velocity[i]; }
    virtual void setVelocity(const float v[3]) { for (int i = 0; i < 3; ++i) m_velocity[i] = v[i]; }
    // third gap list run, step 6: llSetForce / llGetForce record the force (region axes); the motion model does not use it
    virtual void force(float out[3]) const { for (int i = 0; i < 3; ++i) out[i] = m_force[i]; }
    virtual void setForce(const float f[3]) { for (int i = 0; i < 3; ++i) m_force[i] = f[i]; }
    // llSetBuoyancy: 0 (full gravity) to 1 (floats); the model's "step" scales gravity by (1 - buoyancy)
    virtual float buoyancy() const { return m_buoyancy; }
    virtual void setBuoyancy(float b) { m_buoyancy = b; }
    // third gap list run, step 7: llSetDamage keeps the damage the object does on a collision (-100 to 100; nothing reads
    // it in the sandbox, as nothing is damaged there)
    virtual float damage() const { return m_damage; }
    virtual void setDamage(float d) { m_damage = d; }
    // step 8: llSetKeyframedMotion
    virtual KeyframedMotion& keyframes() { return m_keyframes; }
    // step 18: llGetAccel, llGetOmega, llGetTorque and llGetPhysicsMaterial read this; the Sandbox's "step" sets accel
    virtual PhysicsState& physics() { return m_physics; }
    // step 18: llBreakLink (a link number of an object that llCreateLink joined; the plain World has none)
    virtual bool breakLink(double time, int link);
    // step 9: llCreateLink and llBreakAllLinks. The Sandbox joins and separates the objects of its world; the permission is
    // checked by the function before. The plain World has no other object to link.
    virtual bool createLink(double time, const QString& target, bool parent);
    virtual int breakAllLinks(double time);
    // the simulated prims of the object (step 9b-3)
    virtual PrimStore& primStore() { return m_prims; }
    virtual GapState& gap() { return m_gap; }
    // WP-08 task 29: what the region and its avatars share (sky, parcel, avatar health, game controller, damage throttle)
    virtual SharedState& shared() { return m_shared; }
    // WP-08: the pathfinding character of the object (llCreateCharacter and the functions that move it)
    virtual CharacterState& character() { return m_character; }
    // WP-08: path_update goes to the scripts in the root prim of the character (rezless measured). The Sandbox routes it and
    // answers true; the plain World (one script) answers false and the calling script gets the event itself.
    virtual bool routePathUpdate(int type) { Q_UNUSED(type); return false; }
    // a text box (llTextBox, or llDialog with the button "!!llTextBox!!"): the avatar answers by chat on the channel
    static bool isTextBox(const QStringList& buttons) { return !buttons.isEmpty() && buttons.first() == "!!llTextBox!!"; }
    // an effect the sandbox does not play (particles, sounds, URLs): one log entry with the function and its arguments
    void recordOnly(double time, const QString& function, const QJsonArray& args);
    virtual int attachPoint() const { return 0; }
    // Step 9b-4: the object's inventory; inventoryChanged is called after a script changed it (the Sandbox sends
    // the changed event to the scripts of the object); giveInventory (llGiveInventory) answers "given",
    // "unknown_target" or "name_exists" (the receiving object already has an item of that name)
    virtual Inventory& inventory() { return m_inventory; }
    virtual void inventoryChanged(double) {}
    virtual QString giveInventory(double time, const QString& to, const InventoryItem& item);
    // Several-objects job (Script Lab gap list). giveInventoryList (llGiveInventoryList) answers like giveInventory; an
    // object of the world gets every item it does not have yet (the names it already has go to refused) and one changed
    // event. remoteScriptPin and setRemoteScriptPin (llSetRemoteScriptAccessPin; 0: remote loading is off). remoteLoadScript
    // (llRemoteLoadScriptPin) answers "loaded", "replaced", "unknown_target", "wrong_pin", "no_source" (the sandbox has
    // the code only of the object's own scripts), "too_many_scripts" or "other_owner_attachment"; a plain World knows no
    // other object. allowDrop and setAllowDrop (llAllowInventoryDrop). scriptReset is called when the script resets.
    virtual QString giveInventoryList(double time, const QString& to, const std::vector<InventoryItem>& items, QStringList& refused);
    virtual int remoteScriptPin() const { return m_remotePin; }
    virtual void setRemoteScriptPin(int pin) { m_remotePin = pin; }
    virtual QString remoteLoadScript(double time, const QString& target, const QString& name, int pin, bool running, int param)
    {
      Q_UNUSED(time); Q_UNUSED(target); Q_UNUSED(name); Q_UNUSED(pin); Q_UNUSED(running); Q_UNUSED(param);
      return "unknown_target";
    }
    virtual bool allowDrop() const { return m_allowDrop; }
    virtual void setAllowDrop(bool allow) { m_allowDrop = allow; }
    virtual void scriptReset() {}
    // Step 9b-5: avatars sitting on the object. The key of the avatar on the sit target of a prim (link 1 is the root;
    // empty when none), how many avatars sit on the object (llGetNumberOfPrims counts them), llUnSit, and the avatars
    // the sandbox knows: the owner and the avatars sitting on this object (for permissions and llGetAgentInfo).
    virtual QString sitterOnTarget(int link) const { Q_UNUSED(link); return QString(); }
    virtual int sitterCount() const { return 0; }
    virtual bool unSit(double time, const QString& key) { Q_UNUSED(time); Q_UNUSED(key); return false; }
    virtual bool isSitting(const QString& key) const { Q_UNUSED(key); return false; }       // on any object of the world
    virtual bool sitsOnObject(const QString& key) const { Q_UNUSED(key); return false; }   // on this object
    virtual bool hasAttachments() const { return false; }
    // llGetAttachedList: the keys of the objects the avatar wears (HUDs left out); a plain World has none
    virtual QStringList attachedKeys(const QString& avatar) const { Q_UNUSED(avatar); return QStringList(); }
    // llGetAttachedListFiltered: every object the avatar wears with its attachment point (HUDs included), in attach order
    virtual std::vector<std::pair<QString, int>> attachmentsOf(const QString& avatar) const { Q_UNUSED(avatar); return {}; }
    // llDamage on another object or avatar of the world: its scripts (an avatar's: the scripts of what it wears; a seated
    // avatar's: the seat's) get the damage events, one hit shared by all of them. false: nothing in the world has that key (a
    // plain World always: the caller handles itself and its owner). healthOf: one health for an object (its PRIM_HEALTH) or
    // an avatar (kept for the whole region); false when the world does not know the key
    virtual bool damageOther(double time, const QString& target, double amount, int type)
    {
      Q_UNUSED(time); Q_UNUSED(target); Q_UNUSED(amount); Q_UNUSED(type);
      return false;
    }
    virtual bool healthOf(const QString& key, double& health) { Q_UNUSED(key); Q_UNUSED(health); return false; }
    // WP-08 task 29: a script finished (or dropped) the on_damage of a hit the Sandbox numbered (Detected::damageHit): the
    // Sandbox applies the damage once, when every script of the hit is done. false: a plain World, the script settles it itself.
    virtual bool damageDone(double time, const Detected& d) { Q_UNUSED(time); Q_UNUSED(d); return false; }
    // Step 9b-7: llSensor and llSensorRepeat look for avatars and other objects of the world: name and id filters
    // (empty and null key: any), type mask (AGENT 1, ACTIVE 2, PASSIVE 4, SCRIPTED 8), range in metres (at most 96) and
    // arc in radians around the object's forward direction; the nearest first, at most 16. A plain World knows no one.
    virtual std::vector<Detected> sense(const QString& name, const QString& id, int type, double range, double arc)
    {
      Q_UNUSED(name); Q_UNUSED(id); Q_UNUSED(type); Q_UNUSED(range); Q_UNUSED(arc);
      return std::vector<Detected>();
    }
    // llKey2Name and llGetOwnerKey: the name and owner of a key in the sandbox (empty when unknown)
    virtual QString nameOf(const QString& key) const;
    virtual QString ownerOf(const QString& key) const;
    // Step 9b-9: the canned reply for an llHTTPRequest (null: none), the times of the object's recent requests (for the
    // throttle), and http_response for every script of the requesting prim (false: the calling script queues it itself)
    virtual const HttpReply* httpReply(const QString& method, const QString& url) const { return HttpReply::find(m_httpReplies, method, url); }
    void setHttpReplies(const std::vector<HttpReply>& replies) { m_httpReplies = replies; }
    // Anafin HUD test: the answer to the next llTransferLindenDollars that passed its own checks ("transfers" of lsl_run;
    // the Sandbox keeps one list for the whole world, in call order)
    virtual TransferPlan nextTransfer()
    {
      if (m_transferNext < m_transfers.size()) return m_transfers[m_transferNext++];
      return TransferPlan();
    }
    void setTransfers(const std::vector<TransferPlan>& plans) { m_transfers = plans; m_transferNext = 0; }
    // the L$ balances of the run (the Sandbox keeps one book for the whole world)
    virtual MoneyBook& money() { return m_money; }
    // Anafin HUD test, gaps 4 and 6: the plan for the next answer of a kind ("permissions" and "replies" of lsl_run; the
    // Sandbox keeps one list per kind for the whole world, in call order)
    virtual AnswerPlan nextAnswer(AnswerKind kind) { return m_answers[int(kind)].take(); }
    void setAnswers(AnswerKind kind, const AnswerPlans& plans) { m_answers[int(kind)] = plans; }
    // Anafin HUD test, gap 4: whether an avatar is online now (an avatar of the avatars list can be offline, or log in or
    // out at a given time; anyone else is online), and the name of a listed avatar that is offline now (false otherwise:
    // llRequestAgentData and the name requests still answer for an offline avatar, as in Second Life)
    virtual bool avatarOnline(const QString& key) const { Q_UNUSED(key); return true; }
    virtual bool offlineAvatar(const QString& key, QString& name) const { Q_UNUSED(key); Q_UNUSED(name); return false; }
    // relog (18 Dec 2026): true for a moment after the owner logged in again, when avatar names are not known yet
    virtual bool namesLoading() const { return false; }
    virtual std::deque<double>& httpTimes() { return m_httpTimes; }
    // item 5 of the sandbox gap list: Second Life's chat throttles of the object's owner (chatthrottle.h; the Sandbox keeps
    // one per owner for the whole world)
    virtual ChatThrottle& chatThrottle() { return m_chatThrottle; }
    virtual bool httpResponse(double time, const QString& id, int status, int truncatedAt, const QString& body, double at = -1.0)
    {
      Q_UNUSED(time); Q_UNUSED(id); Q_UNUSED(status); Q_UNUSED(truncatedAt); Q_UNUSED(body); Q_UNUSED(at);
      return false;
    }

    // Gap list 2, step 2: reads and state of the object itself.
    // llDie: the object is deleted (false: nothing happens, as for a worn object). A Sandbox stops the object's other scripts.
    virtual bool die(double time) { Q_UNUSED(time); return attachPoint() == 0; }
    // the avatars sitting on the object, in the order they sat (llGetLinkKey and llGetLinkName number them after the prims)
    virtual QString sitterKey(int index) const { Q_UNUSED(index); return QString(); }
    virtual QString sitterName(int index) const { Q_UNUSED(index); return QString(); }
    // another script in the same prim, by name: -1 when there is none, else 1 running or 0 not running (llGetScriptState)
    virtual int scriptState(const QString& name) const { Q_UNUSED(name); return -1; }
    // llSetScriptState on another script of the prim: -1 when there is none, 0 when nothing changed, 1 when it changed
    virtual int setScriptState(double time, const QString& name, bool running) { Q_UNUSED(time); Q_UNUSED(name); Q_UNUSED(running); return -1; }
    // llResetOtherScript on another script of the prim: -1 when there is none, 0 when it is not running (no effect), 1 when reset
    virtual int resetOtherScript(double time, const QString& name) { Q_UNUSED(time); Q_UNUSED(name); return -1; }
    // llGetObjectDetails: the object (its root prim) or avatar with this key; false when the sandbox does not know it.
    // A plain World knows its own object and the owner.
    virtual bool details(const QString& key, ObjectDetails& out);

    // Gap list 2, step 3: the region (llGetRegionName, llGround, the clock functions) and the avatars in it
    // (llGetAgentList; a plain World has only the owner)
    virtual const RegionSettings& region() const { return m_region; }
    void setRegion(const RegionSettings& region) { m_region = region; }
    virtual QStringList agents() const { return QStringList{ownerKey()}; }
    // job 23: llName2Key and llRequestUserKey. The key of the avatar whose name (legacy "First Last", "first.last" or
    // "first", which means "First Resident"; any case) matches, among the agents in the region; with includeOffline also
    // the avatars of the world that are offline now. Empty when none matches.
    virtual QString avatarKeyByName(const QString& name, bool includeOffline) const;
    // job 23: llIsFriend: whether the avatar is a friend of the owner (the avatars option's "friend"; nobody by default)
    // 29 Dec 2026: DATA_BORN, the day the avatar's account was made ("YYYY-MM-DD"); empty: not given, so the day the run starts
    virtual QString bornOf(const QString& key) const { Q_UNUSED(key); return QString(); }
    virtual bool isFriend(const QString& key) const { Q_UNUSED(key); return false; }
    // "first last" in lower case, with "resident" added to a single name; empty for an empty name
    static QString normalAvatarName(const QString& name);
    // step 19: the experience and its store, the estate, and how many scripts the world runs (llGetSimStats)
    virtual ExperienceState& experience() { return m_experience; }
    void setExperience(const ExperienceState& experience) { m_experience = experience; }
    virtual EstateState& estate() { return m_estate; }
    void setEstate(const EstateState& estate) { m_estate = estate; }
    virtual int scriptCount() const { return 1; }
    // steps 13 to 15: the keys of the objects llCastRay can hit (a plain World has only its own object)
    virtual QStringList objectKeys() const { return QStringList{objectKey()}; }
    // llSetParcelMusicURL stores the address and llGetParcelMusicURL reads it back (the one parcel's music)
    const QString& parcelMusicUrl() const { return m_parcelMusicUrl; }
    void setParcelMusicUrl(const QString& url) { m_parcelMusicUrl = url; }
    ParcelMediaState& parcelMedia() { return m_parcelMedia; }
    const ParcelMediaState& parcelMedia() const { return m_parcelMedia; }

    // Gap list 2, step 4: URLs of the sandbox's fake web server (host URL_HOST, which never resolves; port 12046 for
    // http, 12043 for https, as in Second Life). MAX_URLS in the whole world (Second Life's cap of 38 per resident).
    // grantUrl answers the new URL without a trailing slash, or "" when none is free; releaseUrl answers false when this
    // script does not hold the URL; releaseAllUrls (script reset) frees every URL of this script.
    static constexpr int MAX_URLS = 38;
    static const char* const URL_HOST;
    virtual QString grantUrl(bool secure);
    virtual bool releaseUrl(const QString& url) { return m_urls.removeAll(url) > 0; }
    virtual int releaseAllUrls() { const int n = int(m_urls.size()); m_urls.clear(); return n; }
    virtual int freeUrls() const { return MAX_URLS - int(m_urls.size()); }
    // the object's mailbox: llGetNextEmail takes the first email whose sender and subject match (an empty filter matches
    // any; upper and lower case alike) and answers how many are left; false when none matches
    static constexpr int MAX_MAILBOX = 100;
    virtual bool nextEmail(const QString& address, const QString& subject, Email& out, int& left);
    void addEmail(const Email& email) { if (int(m_mail.size()) < MAX_MAILBOX) m_mail.push_back(email); }

    // Step 5: entries go to another World's log instead (the shared log of several objects), each with
    // "object" set to tag when tag is not empty, and "script" set to scriptTag when that is not empty
    // (step 9a). The target must outlive this World.
    // the script line of the function call that runs now (Interpreter::callBuiltin); a "debug" entry (a message on
    // DEBUG_CHANNEL, the error Second Life shows in the script warning window) gets it as line and column, so the
    // test, pinglyscript and the Script Lab problem list can say where the error came from. 0: no line.
    void setSourceLine(int line, int column) { m_srcLine = line; m_srcColumn = column; }
    int sourceLine() const { return m_srcLine; }
    int sourceColumn() const { return m_srcColumn; }

    void forwardLog(World* target, const QString& tag, const QString& scriptTag = QString())
    {
      m_target = target;
      m_tag = tag;
      m_scriptTag = scriptTag;
    }

    // adds an entry; "t" is set from time. Past logLimit() entries (MAX_LOG_ENTRIES unless set) are dropped and truncated() is true,
    // except a forced entry (why the script stopped), which always comes last.
    void log(double time, QJsonObject entry, bool force = false);
    // true when the log is full, so a new entry would be dropped: marks the log truncated. Callers check it
    // before they build an entry, which saves time in long runs (an endless exchange between scripts).
    bool logFull();
    // part b (the weight view): how many entries this World made or tried to make (counted also when the log is full);
    // a handler that leaves it unchanged called nothing that acts
    qint64 actions() const { return m_actions; }
    // part b: the script with this id() sent a message that the script getting it did nothing with (the Sandbox counts it)
    virtual void messageIgnored(quint64 from) { Q_UNUSED(from); }
    const QJsonArray& entries() const { return m_log; }
    bool truncated() const { return m_truncated; }
    // how many entries the log keeps (Pingle-Works report after WP-14: long runs need the whole log), clamped to
    // 1 .. MAX_LOG_LIMIT
    void setLogLimit(int limit) { m_logLimit = qBound(1, limit, MAX_LOG_LIMIT); }
    int logLimit() const { return m_logLimit; }
    void clear() { m_log = QJsonArray(); m_truncated = false; }

    // text cut to MAX_TEXT_BYTES UTF-8 bytes, between whole characters
    static QString clip(const QString& text);
    // a script's chat message cut to MAX_CHAT_BYTES UTF-8 bytes, between whole characters
    static QString chatClip(const QString& text);
    // the log entry of a script's chat message: "text" cut as in Second Life, and when the text was longer,
    // "truncated_at" (the byte limit) and a note that says how much was lost
    static QJsonObject chatEntry(QJsonObject entry, const QString& text);

  protected:
    // a new URL for this script: the same in every run, never given twice
    QString makeUrl(bool secure);

  private:
    QJsonArray m_log;
    bool m_truncated = false;
    int m_logLimit = MAX_LOG_ENTRIES;
    MoneyBook m_money;
    qint64 m_actions = 0;
    World* m_target = nullptr;
    QString m_tag;
    QString m_scriptTag;
    int m_srcLine = 0;
    int m_srcColumn = 0;
    LinksetData m_linksetData;
    float m_position[3] = {128.0f, 128.0f, 20.0f};
    float m_velocity[3] = {0.0f, 0.0f, 0.0f};
    float m_buoyancy = 0.0f;
    float m_force[3] = {0.0f, 0.0f, 0.0f};
    float m_damage = 0.0f;
    PhysicsState m_physics;
    KeyframedMotion m_keyframes;
    float m_scale[3] = {0.5f, 0.5f, 0.5f};
    PrimStore m_prims;
    GapState m_gap;
    SharedState m_shared;
    CharacterState m_character;
    Inventory m_inventory;
    std::vector<HttpReply> m_httpReplies;
    std::vector<TransferPlan> m_transfers;
    size_t m_transferNext = 0;
    AnswerPlans m_answers[3];
    std::deque<double> m_httpTimes;
    ChatThrottle m_chatThrottle;
    QString m_objectName = "Object";
    QString m_objectDesc;
    RegionSettings m_region;
    ExperienceState m_experience;
    EstateState m_estate;
    QString m_parcelMusicUrl;
    ParcelMediaState m_parcelMedia;
    QStringList m_urls;
    int m_urlCounter = 0;
    std::deque<Email> m_mail;
    int m_remotePin = 0;
    bool m_allowDrop = false;
};

// gap list 2, step 4: true when an email matches the filters of llGetNextEmail
bool emailMatches(const Email& email, const QString& address, const QString& subject);

} // namespace lsl

#endif
