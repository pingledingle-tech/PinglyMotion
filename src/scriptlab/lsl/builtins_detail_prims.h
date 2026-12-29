/*
 * PinglyMotion Script Lab - LSL interpreter: helpers for prim media, HTTP, prims, the region and the estate
 *
 * Part of builtins_internal.h, which includes it after its own helpers; include builtins_internal.h,
 * not this file. Only for the builtins_*.cpp files.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_BUILTINS_DETAIL_PRIMS_H
#define LSL_BUILTINS_DETAIL_PRIMS_H

namespace lsl
{

namespace builtin_detail
{

// ---- prim media (gap list 2, step 5): record only, nothing is fetched or played
// the PRIM_MEDIA_* parameter numbers and the STATUS_* answers of Second Life
enum
{
  PRIM_MEDIA_ALT_IMAGE_ENABLE = 0, PRIM_MEDIA_CONTROLS = 1, PRIM_MEDIA_CURRENT_URL = 2, PRIM_MEDIA_HOME_URL = 3,
  PRIM_MEDIA_AUTO_LOOP = 4, PRIM_MEDIA_AUTO_PLAY = 5, PRIM_MEDIA_AUTO_SCALE = 6, PRIM_MEDIA_AUTO_ZOOM = 7,
  PRIM_MEDIA_FIRST_CLICK_INTERACT = 8, PRIM_MEDIA_WIDTH_PIXELS = 9, PRIM_MEDIA_HEIGHT_PIXELS = 10,
  PRIM_MEDIA_WHITELIST_ENABLE = 11, PRIM_MEDIA_WHITELIST = 12, PRIM_MEDIA_PERMS_INTERACT = 13, PRIM_MEDIA_PERMS_CONTROL = 14
};
enum
{
  STATUS_OK = 0, STATUS_MALFORMED_PARAMS = 1000, STATUS_TYPE_MISMATCH = 1001, STATUS_BOUNDS_ERROR = 1002, STATUS_NOT_FOUND = 1003,
  STATUS_WHITELIST_FAILED = 2001
};
const int MEDIA_MAX_URL = 1024, MEDIA_MAX_PIXELS = 2048, MEDIA_MAX_WHITELIST_COUNT = 64, MEDIA_MAX_WHITELIST_SIZE = 1024;

inline const char* mediaStatusName(int code)
{
  switch (code)
  {
    case STATUS_OK: return "STATUS_OK";
    case STATUS_MALFORMED_PARAMS: return "STATUS_MALFORMED_PARAMS";
    case STATUS_TYPE_MISMATCH: return "STATUS_TYPE_MISMATCH";
    case STATUS_BOUNDS_ERROR: return "STATUS_BOUNDS_ERROR";
    case STATUS_NOT_FOUND: return "STATUS_NOT_FOUND";
    case STATUS_WHITELIST_FAILED: return "STATUS_WHITELIST_FAILED";
    default: return "STATUS_ERROR";
  }
}

// the host of an address: no scheme, no user, no port, no path, lower case
inline QString mediaHost(const QString& url)
{
  QString h = url.trimmed();
  const int scheme = h.indexOf("://");
  if (scheme >= 0) h = h.mid(scheme + 3);
  for (const char c : {'/', '?', '#'}) { const int k = h.indexOf(QChar(c)); if (k >= 0) h = h.left(k); }
  const int at = h.lastIndexOf('@');
  if (at >= 0) h = h.mid(at + 1);
  const int colon = h.indexOf(':');
  if (colon >= 0) h = h.left(colon);
  return h.toLower();
}

// true when the address passes the whitelist: its host is a listed host or a sub-domain of one (sandbox rule: the host
// is compared, not the path)
inline bool mediaWhitelistAllows(const QString& whitelist, const QString& url)
{
  const QString host = mediaHost(url);
  for (const QString& entry : whitelist.split(',', Qt::SkipEmptyParts))
  {
    QString e = mediaHost(entry);
    if (e.startsWith("*.")) e = e.mid(2);
    if (!e.isEmpty() && (host == e || host.endsWith("." + e))) return true;
  }
  return false;
}

// the first problem in a list of PRIM_MEDIA_* rules, as a STATUS_* number; STATUS_OK when every rule is fine
inline int checkMediaRules(const std::vector<Value>& rules)
{
  if (rules.size() % 2 != 0) return STATUS_MALFORMED_PARAMS;
  for (size_t i = 0; i < rules.size(); i += 2)
  {
    if (rules[i].type != Type::Integer) return STATUS_TYPE_MISMATCH;
    const int id = rules[i].i;
    const Value& v = rules[i + 1];
    switch (id)
    {
      case PRIM_MEDIA_CURRENT_URL:
      case PRIM_MEDIA_HOME_URL:
        if (v.type != Type::String) return STATUS_TYPE_MISMATCH;
        if (v.s.toUtf8().size() > MEDIA_MAX_URL) return STATUS_BOUNDS_ERROR;
        break;
      case PRIM_MEDIA_WHITELIST:
        if (v.type != Type::String) return STATUS_TYPE_MISMATCH;
        if (v.s.toUtf8().size() > MEDIA_MAX_WHITELIST_SIZE || v.s.split(',', Qt::SkipEmptyParts).size() > MEDIA_MAX_WHITELIST_COUNT)
          return STATUS_BOUNDS_ERROR;
        break;
      case PRIM_MEDIA_ALT_IMAGE_ENABLE: case PRIM_MEDIA_AUTO_LOOP: case PRIM_MEDIA_AUTO_PLAY: case PRIM_MEDIA_AUTO_SCALE:
      case PRIM_MEDIA_AUTO_ZOOM: case PRIM_MEDIA_FIRST_CLICK_INTERACT: case PRIM_MEDIA_WHITELIST_ENABLE:
        if (v.type != Type::Integer) return STATUS_TYPE_MISMATCH;
        break;
      case PRIM_MEDIA_CONTROLS:
        if (v.type != Type::Integer) return STATUS_TYPE_MISMATCH;
        if (v.i < 0 || v.i > 1) return STATUS_BOUNDS_ERROR;
        break;
      case PRIM_MEDIA_WIDTH_PIXELS:
      case PRIM_MEDIA_HEIGHT_PIXELS:
        if (v.type != Type::Integer) return STATUS_TYPE_MISMATCH;
        if (v.i < 0 || v.i > MEDIA_MAX_PIXELS) return STATUS_BOUNDS_ERROR;
        break;
      case PRIM_MEDIA_PERMS_INTERACT:
      case PRIM_MEDIA_PERMS_CONTROL:
        if (v.type != Type::Integer) return STATUS_TYPE_MISMATCH;
        if (v.i < 0 || v.i > 7) return STATUS_BOUNDS_ERROR;
        break;
      default: return STATUS_MALFORMED_PARAMS;
    }
  }
  return STATUS_OK;
}

inline void applyMediaRules(MediaState& m, const std::vector<Value>& rules)
{
  for (size_t i = 0; i + 1 < rules.size(); i += 2)
  {
    const Value& v = rules[i + 1];
    switch (rules[i].i)
    {
      case PRIM_MEDIA_ALT_IMAGE_ENABLE: m.altImageEnable = v.i != 0; break;
      case PRIM_MEDIA_CONTROLS: m.controls = v.i; break;
      case PRIM_MEDIA_CURRENT_URL: m.currentUrl = v.s; break;
      case PRIM_MEDIA_HOME_URL: m.homeUrl = v.s; break;
      case PRIM_MEDIA_AUTO_LOOP: m.autoLoop = v.i != 0; break;
      case PRIM_MEDIA_AUTO_PLAY: m.autoPlay = v.i != 0; break;
      case PRIM_MEDIA_AUTO_SCALE: m.autoScale = v.i != 0; break;
      case PRIM_MEDIA_AUTO_ZOOM: m.autoZoom = v.i != 0; break;
      case PRIM_MEDIA_FIRST_CLICK_INTERACT: m.firstClickInteract = v.i != 0; break;
      case PRIM_MEDIA_WIDTH_PIXELS: m.widthPixels = v.i; break;
      case PRIM_MEDIA_HEIGHT_PIXELS: m.heightPixels = v.i; break;
      case PRIM_MEDIA_WHITELIST_ENABLE: m.whitelistEnable = v.i != 0; break;
      case PRIM_MEDIA_WHITELIST: m.whitelist = v.s; break;
      case PRIM_MEDIA_PERMS_INTERACT: m.permsInteract = v.i; break;
      case PRIM_MEDIA_PERMS_CONTROL: m.permsControl = v.i; break;
      default: break;
    }
  }
}

inline Value mediaValue(const MediaState& m, int id)
{
  switch (id)
  {
    case PRIM_MEDIA_ALT_IMAGE_ENABLE: return Value::integer(m.altImageEnable);
    case PRIM_MEDIA_CONTROLS: return Value::integer(m.controls);
    case PRIM_MEDIA_CURRENT_URL: return Value::string(m.currentUrl);
    case PRIM_MEDIA_HOME_URL: return Value::string(m.homeUrl);
    case PRIM_MEDIA_AUTO_LOOP: return Value::integer(m.autoLoop);
    case PRIM_MEDIA_AUTO_PLAY: return Value::integer(m.autoPlay);
    case PRIM_MEDIA_AUTO_SCALE: return Value::integer(m.autoScale);
    case PRIM_MEDIA_AUTO_ZOOM: return Value::integer(m.autoZoom);
    case PRIM_MEDIA_FIRST_CLICK_INTERACT: return Value::integer(m.firstClickInteract);
    case PRIM_MEDIA_WIDTH_PIXELS: return Value::integer(m.widthPixels);
    case PRIM_MEDIA_HEIGHT_PIXELS: return Value::integer(m.heightPixels);
    case PRIM_MEDIA_WHITELIST_ENABLE: return Value::integer(m.whitelistEnable);
    case PRIM_MEDIA_WHITELIST: return Value::string(m.whitelist);
    case PRIM_MEDIA_PERMS_INTERACT: return Value::integer(m.permsInteract);
    default: return Value::integer(m.permsControl);
  }
}

// ---- llHTTPRequest (step 9b-9)
// the HTTP_* parameter flags of Second Life
enum
{
  HTTP_METHOD = 0, HTTP_MIMETYPE = 1, HTTP_BODY_MAXLENGTH = 2, HTTP_VERIFY_CERT = 3, HTTP_VERBOSE_THROTTLE = 4, HTTP_CUSTOM_HEADER = 5,
  HTTP_PRAGMA_NO_CACHE = 6, HTTP_USER_AGENT = 7, HTTP_ACCEPT = 8, HTTP_EXTENDED_ERROR = 9
};
const int HTTP_MAX_BODY_LENGTH = 16384;       // the largest HTTP_BODY_MAXLENGTH (Mono)
const int HTTP_DEFAULT_BODY_LENGTH = 2048;
const int HTTP_MAX_HEADER_CHARS = 4096;       // all custom headers together
// llLinksetDataFindKeys and llLinksetDataDeleteFound: the wiki says a longer pattern fails
const int LINKSET_PATTERN_MAX_CHARS = 800;
const int HTTP_THROTTLE_REQUESTS = 25;        // per object ...
const double HTTP_THROTTLE_SECONDS = 20.0;    // ... in this many seconds
// llEmail (gap list 2, step 4): the bytes of address, subject, header and message together, and the script's sleep
const qint64 EMAIL_MAX_BYTES = 4096;
const double EMAIL_DELAY = 20.0;

inline const char* httpFlagName(int flag)
{
  static const char* names[] = {"HTTP_METHOD", "HTTP_MIMETYPE", "HTTP_BODY_MAXLENGTH", "HTTP_VERIFY_CERT", "HTTP_VERBOSE_THROTTLE",
                                "HTTP_CUSTOM_HEADER", "HTTP_PRAGMA_NO_CACHE", "HTTP_USER_AGENT", "HTTP_ACCEPT", "HTTP_EXTENDED_ERROR"};
  return flag >= 0 && flag <= HTTP_EXTENDED_ERROR ? names[flag] : "";
}

// a URL llHTTPRequest takes: http:// or https://, a host, and no spaces or control characters
inline bool httpUrlValid(const QString& url)
{
  int rest = 0;
  if (url.startsWith("http://", Qt::CaseInsensitive)) rest = 7;
  else if (url.startsWith("https://", Qt::CaseInsensitive)) rest = 8;
  else return false;
  if (url.size() <= rest || url[rest] == '/') return false;
  for (const QChar c : url)
    if (c.isSpace() || c.category() == QChar::Other_Control) return false;
  return true;
}

// at most max UTF-8 bytes of text, never cut inside a character
inline QString utf8Prefix(const QString& text, int max)
{
  return Utf8Cut::prefix(text, max);
}

// the animation states llSetAnimationOverride knows
inline bool knownAnimationState(const QString& s)
{
  static const QStringList states = {"Crouching", "CrouchWalking", "Falling Down", "Flying", "FlyingSlow", "Hovering", "Hovering Down", "Hovering Up",
                                     "Jumping", "Landing", "PreJumping", "Running", "Sitting", "Sitting on Ground", "Soft Landing", "Standing",
                                     "Standing Up", "Striding", "Taking Off", "Turning Left", "Turning Right", "Walking"};
  return states.contains(s);
}

inline double rnd5(float v) { return std::round(double(v) * 100000.0) / 100000.0; }
inline QJsonArray vecJson(const float* v, int n = 3)
{
  QJsonArray a;
  for (int i = 0; i < n; ++i) a.append(rnd5(v[i]));
  return a;
}

// Second Life's rotation product: a * b applies a, then b (the same as the interpreter's)
inline Quat lslMul(const Quat& a, const Quat& b)
{
  return Quat{b.s * a.x + b.x * a.s + b.y * a.z - b.z * a.y, b.s * a.y + b.y * a.s + b.z * a.x - b.x * a.z,
              b.s * a.z + b.z * a.s + b.x * a.y - b.y * a.x, b.s * a.s - b.x * a.x - b.y * a.y - b.z * a.z};
}
inline Quat conj(const Quat& q) { return Quat{-q.x, -q.y, -q.z, q.s}; }
// a vector turned by a rotation (v * q in LSL), length kept
inline void rotVec(const Quat& q, const float v[3], float out[3])
{
  const float tx = 2.0f * (q.y * v[2] - q.z * v[1]), ty = 2.0f * (q.z * v[0] - q.x * v[2]), tz = 2.0f * (q.x * v[1] - q.y * v[0]);
  out[0] = v[0] + q.s * tx + (q.y * tz - q.z * ty);
  out[1] = v[1] + q.s * ty + (q.z * tx - q.x * tz);
  out[2] = v[2] + q.s * tz + (q.x * ty - q.y * tx);
}

// the links a LINK_* value or number reaches in this object, as link numbers from 1
inline std::vector<int> primLinks(World& w, int link)
{
  const int count = qMax(1, w.numberOfPrims());
  const int own = qMax(1, w.linkNumber());
  std::vector<int> out;
  if (link == LINK_THIS) out.push_back(own);
  else if (link == LINK_SET) for (int i = 1; i <= count; ++i) out.push_back(i);
  else if (link == LINK_ALL_OTHERS) { for (int i = 1; i <= count; ++i) if (i != own) out.push_back(i); }
  else if (link == LINK_ALL_CHILDREN) for (int i = 2; i <= count; ++i) out.push_back(i);
  else if (link == 0) { if (count == 1) out.push_back(1); }
  else if (link >= 1 && link <= count) out.push_back(link);
  return out;
}

inline PrimState& primOf(World& w, int link) { return w.primStore().prim(link, qMax(1, w.numberOfPrims())); }
// the number a log entry shows: 0 for the one prim of a single-prim object, as in Second Life
inline int shownLink(World& w, int link) { return w.numberOfPrims() <= 1 ? 0 : link; }

inline void logPrim(World& w, double now, const QString& op, int link, QJsonObject extra)
{
  if (w.logFull()) return;
  extra["type"] = "prim";
  extra["op"] = op;
  extra["link"] = shownLink(w, link);
  w.log(now, extra);
}

// the faces a face number reaches (ALL_SIDES: every face; a number outside the prim's faces: none)
inline std::vector<int> facesOf(const PrimState& p, int face)
{
  std::vector<int> out;
  const int count = qBound(1, p.faceCount, PrimState::MAX_FACES);
  if (face == ALL_SIDES) for (int i = 0; i < count; ++i) out.push_back(i);
  else if (face >= 0 && face < count) out.push_back(face);
  return out;
}

inline float clamp01(float v) { return !(v > 0.0f) ? 0.0f : (v > 1.0f ? 1.0f : v); }

inline void setPrimColor(World& w, double now, int link, int face, const float color[3], bool hasColor, float alpha, bool hasAlpha)
{
  PrimState& p = primOf(w, link);
  for (int f : facesOf(p, face))
  {
    if (hasColor) for (int i = 0; i < 3; ++i) p.faces[f].color[i] = clamp01(color[i]);
    if (hasAlpha) p.faces[f].alpha = clamp01(alpha);
  }
  QJsonObject e{{"face", face}};
  if (hasColor) e["color"] = vecJson(color);
  if (hasAlpha) e["alpha"] = rnd5(clamp01(alpha));
  logPrim(w, now, hasColor ? "color" : "alpha", link, e);
}

inline void setPrimTexture(World& w, double now, int link, int face, const QString& texture, const float repeats[2], const float offsets[2], float rotation, bool full)
{
  PrimState& p = primOf(w, link);
  for (int f : facesOf(p, face))
  {
    p.faces[f].texture = texture;
    if (full)
    {
      for (int i = 0; i < 2; ++i) { p.faces[f].repeats[i] = repeats[i]; p.faces[f].offsets[i] = offsets[i]; }
      p.faces[f].rotation = rotation;
    }
  }
  QJsonObject e{{"face", face}, {"texture", World::clip(texture)}};
  if (full) { e["repeats"] = vecJson(repeats, 2); e["offsets"] = vecJson(offsets, 2); e["rotation"] = rnd5(rotation); }
  logPrim(w, now, "texture", link, e);
}

inline void setPrimText(World& w, double now, int link, const QString& text, const float color[3], float alpha)
{
  PrimState& p = primOf(w, link);
  p.text = text.left(254);
  for (int i = 0; i < 3; ++i) p.textColor[i] = clamp01(color[i]);
  p.textAlpha = clamp01(alpha);
  logPrim(w, now, "text", link, QJsonObject{{"text", World::clip(p.text)}, {"color", vecJson(p.textColor)}, {"alpha", rnd5(p.textAlpha)}});
}

// where a prim is in the region (the root: the object's place; a child: the root's place plus its offset turned by the root's rotation)
inline void primWorldPosition(World& w, int link, float out[3])
{
  float root[3];
  w.position(root);
  if (link <= 1) { for (int i = 0; i < 3; ++i) out[i] = root[i]; return; }
  const PrimState& r = primOf(w, 1);
  float turned[3];
  rotVec(Quat{r.rotation[0], r.rotation[1], r.rotation[2], r.rotation[3]}, primOf(w, link).position, turned);
  for (int i = 0; i < 3; ++i) out[i] = root[i] + turned[i];
}

// a rezzed object moves at most 10 m per call (llSetPos), stays inside the region, and a worn one only records the offset
inline void movePrim(World& w, double now, int link, const float target[3], bool local)
{
  PrimState& p = primOf(w, link);
  if (link <= 1)
  {
    if (w.attachPoint() > 0)
    {
      for (int i = 0; i < 3; ++i) p.position[i] = target[i];
      logPrim(w, now, "position", link, QJsonObject{{"position", vecJson(target)}, {"note", "Worn: the offset from the avatar is recorded; llGetPos does not change."}});
      return;
    }
    if (target[0] < 0.0f || target[0] > 256.0f || target[1] < 0.0f || target[1] > 256.0f || target[2] < 0.0f || target[2] > 4096.0f)
    {
      logPrim(w, now, "position", link, QJsonObject{{"position", vecJson(target)}, {"note", "The target is outside the region: the object did not move."}});
      return;
    }
    float here[3], next[3];
    w.position(here);
    float d[3] = {target[0] - here[0], target[1] - here[1], target[2] - here[2]};
    const float dist = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    const float scale = dist > 10.0f ? 10.0f / dist : 1.0f;
    for (int i = 0; i < 3; ++i) next[i] = here[i] + d[i] * scale;
    w.setPosition(next);
    QJsonObject e{{"position", vecJson(next)}};
    if (scale < 1.0f) e["note"] = "A rezzed object moves at most 10 m per call; it moved 10 m towards the target.";
    logPrim(w, now, "position", link, e);
    return;
  }
  if (local) for (int i = 0; i < 3; ++i) p.position[i] = target[i];
  else
  {
    float root[3], rel[3], un[3];
    w.position(root);
    for (int i = 0; i < 3; ++i) rel[i] = target[i] - root[i];
    const PrimState& r = primOf(w, 1);
    rotVec(conj(Quat{r.rotation[0], r.rotation[1], r.rotation[2], r.rotation[3]}), rel, un);
    for (int i = 0; i < 3; ++i) p.position[i] = un[i];
  }
  logPrim(w, now, "position", link, QJsonObject{{"position", vecJson(p.position)}, {"local", true}});
}

// second gap list, step 6, part 3: llApplyImpulse changes the velocity at once by impulse / mass (the same mass
// formula as llGetMass); "local" turns the impulse by the root's rotation first, as llSetPos's local flag does.
// No llSetStatus(STATUS_PHYSICS) check: the sandbox's simplification, the same as llGetMass makes no such check.
inline void applyImpulse(World& w, double now, const float impulse[3], bool local)
{
  float turned[3];
  if (local)
  {
    const PrimState& r = primOf(w, 1);
    rotVec(Quat{r.rotation[0], r.rotation[1], r.rotation[2], r.rotation[3]}, impulse, turned);
  }
  else for (int i = 0; i < 3; ++i) turned[i] = impulse[i];
  float rootSize[3];
  w.scale(rootSize);
  const float mass = w.primStore().mass(rootSize, qMax(1, w.numberOfPrims()));
  float v[3];
  w.velocity(v);
  for (int i = 0; i < 3; ++i) v[i] += mass > 0.0f ? turned[i] / mass : 0.0f;
  w.setVelocity(v);
  if (w.logFull()) return;
  w.log(now, QJsonObject{{"type", "velocity"}, {"op", "impulse"}, {"impulse", vecJson(turned)}, {"mass", rnd5(mass)}, {"velocity", vecJson(v)}});
}

// third gap list run, step 4: llSetRegionPos moves the whole object to a region position with no 10 m limit (the wiki
// documents none). FALSE (and no move) for a worn object, a physical one (STATUS_PHYSICS) and a target outside
// x and y -10..266 and z 0..4096. Not modelled: the ground snap for a target below the terrain.
// step 19: llGetSimStats. A healthy, quiet region with canned numbers (the same in every run); the agent and script counts are
// the world's own. A number that is no SIM_STAT_* gives 0.0 (the wiki does not say).
// 15 Dec 2026: with the timing option's dips, the frame rate and frame time at simulated time now follow the dip
inline float simStat(const World& w, int stat, double now)
{
  const bool dip = w.region().timing.fpsAt(now) < SlTiming::HEALTHY_FPS;
  switch (stat)
  {
    case 0: return 0.0f;                          // SIM_STAT_PCT_CHARS_STEPPED: no pathfinding characters
    case 1: return float(w.region().fpsAt(now));  // SIM_STAT_PHYSICS_FPS: the same as llGetRegionFPS
    case 2: return 10.0f;                         // SIM_STAT_AGENT_UPDATES
    case 3: return dip ? float(1000.0 / w.region().fpsAt(now)) : 22.0f;   // SIM_STAT_FRAME_MS
    case 4: return 0.5f;                          // SIM_STAT_NET_MS
    case 5: return 4.0f;                          // SIM_STAT_OTHER_MS
    case 6: return 1.5f;                          // SIM_STAT_PHYSICS_MS
    case 7: return 1.0f;                          // SIM_STAT_AGENT_MS
    case 8: return 0.25f;                         // SIM_STAT_IMAGE_MS
    case 9: return 2.0f;                          // SIM_STAT_SCRIPT_MS
    case 10: return float(w.agents().size());     // SIM_STAT_AGENT_COUNT
    case 11: return 0.0f;                         // SIM_STAT_CHILD_AGENT_COUNT
    case 12: return float(w.scriptCount());       // SIM_STAT_ACTIVE_SCRIPT_COUNT
    case 13: return 120.0f;                       // SIM_STAT_PACKETS_IN
    case 14: return 150.0f;                       // SIM_STAT_PACKETS_OUT
    case 15: return 0.0f;                         // SIM_STAT_ASSET_DOWNLOADS
    case 16: return 0.0f;                         // SIM_STAT_ASSET_UPLOADS
    case 17: return 0.0f;                         // SIM_STAT_UNACKED_BYTES
    case 18: return 0.5f;                         // SIM_STAT_PHYSICS_STEP_MS
    case 19: return 0.25f;                        // SIM_STAT_PHYSICS_SHAPE_MS
    case 20: return 0.25f;                        // SIM_STAT_PHYSICS_OTHER_MS
    case 21: return 500.0f;                       // SIM_STAT_SCRIPT_EPS
    case 22: return 10.0f;                        // SIM_STAT_SPARE_MS
    case 23: return 5.0f;                         // SIM_STAT_SLEEP_MS
    case 24: return 0.25f;                        // SIM_STAT_IO_PUMP_MS
    case 25: return float(w.region().timing.scriptsRun);   // SIM_STAT_SCRIPT_RUN_PCT: 100 (every script ran) or the timing option's scripts_run
    case 26: return 0.0f;                         // SIM_STAT_AI_MS
    default: return 0.0f;
  }
}

// step 19: llManageEstateAccess. permissions and permissionKey are the script's (PERMISSION_SILENT_ESTATE_MANAGEMENT, 0x4000,
// granted by the owner, means the owner is not told). True on success.
inline bool manageEstateAccess(World& w, double now, int permissions, const QString& permissionKey, int action, const QString& id)
{
  static const QString DEFAULT_ESTATE_OWNER = "a2e76fcd-9360-4f6d-a924-000000000001";   // the owner of a plain World and of the Sandbox
  static const QRegularExpression uuid("^[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}$");
  static const QString NULL_KEY = "00000000-0000-0000-0000-000000000000";
  const qint32 DEBUG_CHANNEL = 0x7FFFFFFF;
  EstateState& e = w.estate();
  const QString owner = w.ownerKey();
  auto note = [&](const QString& text) { w.log(now, QJsonObject{{"type", "debug"}, {"channel", DEBUG_CHANNEL}, {"text", text}}); };
  while (!e.calls.empty() && e.calls.front() <= now - EstateState::THROTTLE_SECONDS) e.calls.pop_front();
  if (int(e.calls.size()) >= EstateState::THROTTLE_CALLS) return false;
  e.calls.push_back(now);
  QStringList* list = nullptr;
  bool add = false;
  switch (action)
  {
    case 0x4: list = &e.allowedAgents; add = true; break;
    case 0x8: list = &e.allowedAgents; break;
    case 0x10: list = &e.allowedGroups; add = true; break;
    case 0x20: list = &e.allowedGroups; break;
    case 0x40: list = &e.bannedAgents; add = true; break;
    case 0x80: list = &e.bannedAgents; break;
    default: return false;
  }
  if (!uuid.match(id).hasMatch() || id == NULL_KEY) return false;
  if (e.mainland)
  {
    note("llManageEstateAccess does not work on mainland");
    return false;
  }
  const QString estateOwner = e.owner.isEmpty() ? DEFAULT_ESTATE_OWNER : e.owner;
  if (owner != estateOwner && !e.managers.contains(owner))
  {
    note("llManageEstateAccess object owner must manage estate.");
    return false;
  }
  bool changed;
  if (add)
  {
    changed = !list->contains(id);
    if (changed) list->append(id);
  }
  else changed = list->removeAll(id) > 0;
  const bool silent = (permissions & 0x4000) && permissionKey == owner;
  if (!w.logFull())
    w.log(now, QJsonObject{{"type", "estate_access"}, {"action", action}, {"id", id}, {"changed", changed}, {"owner_notified", !silent}});
  return true;
}

inline int setRegionPos(World& w, double now, const float target[3])
{
  const char* refused = nullptr;
  if (w.attachPoint() > 0) refused = "Worn: an attachment cannot be moved with llSetRegionPos.";
  else if (w.primStore().status & 0x1) refused = "The object is physical: llSetRegionPos does nothing.";
  else if (!(target[0] >= -10.0f && target[0] <= 266.0f && target[1] >= -10.0f && target[1] <= 266.0f && target[2] >= 0.0f && target[2] <= 4096.0f))
    refused = "The target is outside the allowed range (x and y -10 to 266, z 0 to 4096): the object did not move.";
  if (refused)
  {
    logPrim(w, now, "position", 1, QJsonObject{{"position", vecJson(target)}, {"note", refused}});
    return 0;
  }
  w.setPosition(target);
  logPrim(w, now, "position", 1, QJsonObject{{"position", vecJson(target)}});
  return 1;
}

} // namespace builtin_detail

} // namespace lsl

#endif
