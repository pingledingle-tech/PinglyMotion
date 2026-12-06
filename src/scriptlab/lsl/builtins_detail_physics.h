/*
 * PinglyMotion Script Lab - LSL interpreter: helpers for llCastRay, land, scale, statistics and physics
 *
 * Part of builtins_internal.h, which includes it after its own helpers; include builtins_internal.h,
 * not this file. Only for the builtins_*.cpp files.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_BUILTINS_DETAIL_PHYSICS_H
#define LSL_BUILTINS_DETAIL_PHYSICS_H

namespace lsl
{

namespace builtin_detail
{

// ---- steps 13 to 15: llCastRay, llModifyLand and llScaleByFactor
//
// llCastRay (Second Life wiki). Every object is one box: the smallest box along the region's axes round all its prims
// (the same box as llGetBoundingBox); an avatar is a box of the sandbox's avatar size; the ground is the flat plane at
// llGround inside the region. A ray that starts inside a box does not hit it (the wiki says so for the script's own
// prim). Hits come nearest first (the wiki gives no order). Worn objects are not hit.
struct RayHit
{
  double t = 0.0;
  QString key;
  int link = 0;
  float pos[3] = {0.0f, 0.0f, 0.0f};
  float normal[3] = {0.0f, 0.0f, 0.0f};
};

// slab test of the segment start + t * delta, t from 0 to 1, against the box lo..hi; false when it misses or starts inside
inline bool rayBox(const float start[3], const float delta[3], const float lo[3], const float hi[3], double& tEnter, float normal[3])
{
  double t0 = -1.0e30, t1 = 1.0e30;
  int axis = 0;
  double sign = 1.0;
  for (int k = 0; k < 3; ++k)
  {
    if (delta[k] == 0.0f)
    {
      if (start[k] < lo[k] || start[k] > hi[k]) return false;
      continue;
    }
    double a = (double(lo[k]) - start[k]) / delta[k], b = (double(hi[k]) - start[k]) / delta[k];
    double enterSign = delta[k] > 0.0f ? -1.0 : 1.0;   // the face hit when entering: the one the ray comes from
    if (a > b) std::swap(a, b);
    if (a > t0) { t0 = a; axis = k; sign = enterSign; }
    if (b < t1) t1 = b;
    if (t0 > t1) return false;
  }
  if (t0 < 0.0 || t0 > 1.0) return false;   // starts inside (or behind) the box, or stops short of it
  tEnter = t0;
  normal[0] = normal[1] = normal[2] = 0.0f;
  normal[axis] = float(sign);
  return true;
}

// the list llCastRay answers (see the function table above); options are checked first
inline Value castRay(World& w, const float start[3], const float end[3], const std::vector<Value>& options, Interpreter* it)
{
  Q_UNUSED(it);
  int reject = 0, flags = 0, maxHits = 1;
  bool phantom = false;
  const Value unknown = Value::makeList(std::vector<Value>{Value::integer(-1)});   // RCERR_UNKNOWN
  if (options.size() % 2 != 0) return unknown;
  for (size_t i = 0; i + 1 < options.size(); i += 2)
  {
    if (options[i].type != Type::Integer || options[i + 1].type != Type::Integer) return unknown;
    const int v = options[i + 1].i;
    switch (options[i].i)
    {
      case 0: reject = v; break;                                // RC_REJECT_TYPES
      case 1: phantom = v != 0; break;                          // RC_DETECT_PHANTOM
      case 2: flags = v; break;                                 // RC_DATA_FLAGS
      case 3: maxHits = qBound(1, v, 256); break;               // RC_MAX_HITS
      default: return unknown;
    }
  }
  if ((reject & 15) == 15) return Value();   // caller raises the runtime error (rejecting every type)
  const float delta[3] = {end[0] - start[0], end[1] - start[1], end[2] - start[2]};
  std::vector<RayHit> hits;
  auto consider = [&](const ObjectDetails& d, const float lo[3], const float hi[3])
  {
    RayHit h;
    if (!rayBox(start, delta, lo, hi, h.t, h.normal)) return;
    h.key = d.key;
    h.link = (!d.avatar && d.prims > 1) ? 1 : 0;
    for (int k = 0; k < 3; ++k) h.pos[k] = float(double(start[k]) + h.t * double(delta[k]));
    hits.push_back(h);
  };
  for (const QString& key : w.objectKeys())
  {
    ObjectDetails d;
    if (!w.details(key, d) || d.avatar || d.attached > 0) continue;
    const bool ghost = d.phantom != 0;
    if (ghost && !phantom) continue;
    if (!(ghost && phantom))
    {
      if (d.physics && (reject & 2)) continue;
      if (!d.physics && (reject & 4)) continue;
    }
    float lo[3], hi[3];
    for (int k = 0; k < 3; ++k) { lo[k] = d.position[k] + d.boundMin[k]; hi[k] = d.position[k] + d.boundMax[k]; }
    consider(d, lo, hi);
  }
  if (!(reject & 1))
  {
    for (const QString& key : w.agents())
    {
      ObjectDetails d;
      if (!w.details(key, d) || !d.avatar) continue;
      const float half[3] = {RegionSettings::AVATAR_WIDTH / 2, RegionSettings::AVATAR_DEPTH / 2, d.height / 2};
      float lo[3], hi[3];
      for (int k = 0; k < 3; ++k) { lo[k] = d.position[k] - half[k]; hi[k] = d.position[k] + half[k]; }
      consider(d, lo, hi);
    }
  }
  if (!(reject & 8) && delta[2] != 0.0f && start[0] >= 0.0f && start[0] <= RegionSettings::SIZE && start[1] >= 0.0f && start[1] <= RegionSettings::SIZE)
  {
    const double g = double(w.region().ground);
    const double t = (g - double(start[2])) / double(delta[2]);
    const float x = float(double(start[0]) + t * double(delta[0])), y = float(double(start[1]) + t * double(delta[1]));
    if (t >= 0.0 && t <= 1.0 && x >= 0.0f && x <= RegionSettings::SIZE && y >= 0.0f && y <= RegionSettings::SIZE)
    {
      RayHit h;
      h.t = t;
      h.key = QStringLiteral("00000000-0000-0000-0000-000000000000");
      h.pos[0] = x; h.pos[1] = y; h.pos[2] = float(g);
      h.normal[2] = 1.0f;
      hits.push_back(h);
    }
  }
  std::stable_sort(hits.begin(), hits.end(), [](const RayHit& a, const RayHit& b) { return a.t < b.t; });
  if (int(hits.size()) > maxHits) hits.resize(size_t(maxHits));
  std::vector<Value> out;
  for (const RayHit& h : hits)
  {
    out.push_back(Value::key(h.key));
    if (flags & 4) out.push_back(Value::integer(h.link));
    out.push_back(Value::vector(h.pos[0], h.pos[1], h.pos[2]));
    if (flags & 1) out.push_back(Value::vector(h.normal[0], h.normal[1], h.normal[2]));
  }
  out.push_back(Value::integer(int(hits.size())));
  return Value::makeList(std::move(out));
}

// llModifyLand: record only (the sandbox's ground stays flat, so llGround does not change). Nothing happens, and
// the entry says why, when the action is not 0 to 5, the brush is not 0 to 2, or the parcel belongs to somebody else
// than the object's owner. The place is the object's (a prim's place for a linked one is not modelled).
inline void modifyLand(World& w, double now, int action, int brush)
{
  static const char* const ACTIONS[] = {"level", "raise", "lower", "smooth", "noise", "revert"};
  static const double SIDES[] = {2.0, 4.0, 8.0};
  QString result = "ok";
  if (action < 0 || action > 5 || brush < 0 || brush > 2) result = "bad_value";
  else if (!w.region().parcelOwner.isEmpty() && w.region().parcelOwner != w.ownerKey()) result = "not_owner";
  float here[3];
  w.position(here);
  if (w.logFull()) return;
  QJsonObject e{{"type", "land_edit"}, {"action", action}, {"brush", brush}, {"position", vecJson(here)}, {"result", result}};
  if (action >= 0 && action <= 5) e["name"] = ACTIONS[action];
  if (brush >= 0 && brush <= 2) e["size_m"] = SIDES[brush];
  w.log(now, e);
}

// llScaleByFactor, llGetMinScaleFactor and llGetMaxScaleFactor. The wiki's limits: every prim side 0.01 to 64 m and a
// child's distance from the root at most 54 m. The sandbox lets a factor reach a limit with a small tolerance (1e-5,
// relative), so a factor read back from llGetMinScaleFactor or llGetMaxScaleFactor works (the wiki warns that it may not).
struct ScaleExtent
{
  float smallest = 0.0f, largest = 0.0f, farChild = 0.0f;
};

inline ScaleExtent scaleExtent(World& w)
{
  ScaleExtent e;
  const int count = qMax(1, w.numberOfPrims());
  bool first = true;
  for (int link = 1; link <= count; ++link)
  {
    float size[3];
    if (link == 1) w.scale(size); else for (int k = 0; k < 3; ++k) size[k] = primOf(w, link).size[k];
    for (int k = 0; k < 3; ++k)
    {
      if (first || size[k] < e.smallest) e.smallest = size[k];
      if (first || size[k] > e.largest) e.largest = size[k];
      first = false;
    }
    if (link > 1)
    {
      const float* p = primOf(w, link).position;
      e.farChild = qMax(e.farChild, std::sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]));
    }
  }
  return e;
}

inline float minScaleFactor(World& w)
{
  const ScaleExtent e = scaleExtent(w);
  return e.smallest > 0.0f ? 0.01f / e.smallest : 0.0f;
}

inline float maxScaleFactor(World& w)
{
  const ScaleExtent e = scaleExtent(w);
  float m = e.largest > 0.0f ? 64.0f / e.largest : 0.0f;
  if (e.farChild > 0.0f) m = qMin(m, 54.0f / e.farChild);
  return m;
}

inline int scaleByFactor(World& w, double now, float factor)
{
  if (!(factor > 0.0f) || !std::isfinite(factor)) return 0;
  if ((w.primStore().status & 0x1) || w.keyframes().active()) return 0;   // physical, or in keyframed motion
  const ScaleExtent e = scaleExtent(w);
  const double tol = 1.0e-5;
  if (double(e.smallest) * factor < 0.01 * (1.0 - tol) || double(e.largest) * factor > 64.0 * (1.0 + tol)) return 0;
  if (double(e.farChild) * factor > 54.0 * (1.0 + tol)) return 0;
  const int count = qMax(1, w.numberOfPrims());
  for (int link = 1; link <= count; ++link)
  {
    PrimState& p = primOf(w, link);
    if (link == 1) w.scale(p.size);   // the root's size is the object's scale
    for (int k = 0; k < 3; ++k) p.size[k] = qBound(0.01f, p.size[k] * factor, 64.0f);
    if (link == 1) { w.setScale(p.size); logPrim(w, now, "size", link, QJsonObject{{"size", vecJson(p.size)}, {"factor", rnd5(factor)}}); continue; }
    for (int k = 0; k < 3; ++k) p.position[k] *= factor;
    logPrim(w, now, "size", link, QJsonObject{{"size", vecJson(p.size)}, {"position", vecJson(p.position)}, {"factor", rnd5(factor)}});
  }
  return 1;
}

// llListStatistics: only integers and floats count; an empty list (or none numeric) gives 0.0. The wiki does not say
// how an even count gives the median (the mean of the two middle values here), whether STD_DEV is sample or
// population (sample, n - 1: it matches the wiki's example; 0.0 for one value), or what GEOMETRIC_MEAN gives for
// values whose product is negative (its page contradicts itself; 0.0 here, 0.0 too when a value is 0).
inline float listStatistics(int mode, const std::vector<Value>& items)
{
  std::vector<double> v;
  for (const Value& x : items)
  {
    if (x.type == Type::Integer) v.push_back(double(x.i));
    else if (x.type == Type::Float) v.push_back(double(x.f[0]));
  }
  const size_t n = v.size();
  if (n == 0) return 0.0f;
  double sum = 0.0, sq = 0.0;
  for (double d : v) { sum += d; sq += d * d; }
  const double mn = *std::min_element(v.begin(), v.end());
  const double mx = *std::max_element(v.begin(), v.end());
  const double mean = sum / double(n);
  switch (mode)
  {
    case 0: return float(mx - mn);
    case 1: return float(mn);
    case 2: return float(mx);
    case 3: return float(mean);
    case 4:
    {
      std::sort(v.begin(), v.end());
      return float(n % 2 ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) / 2.0);
    }
    case 5:
    {
      if (n < 2) return 0.0f;
      double dev = 0.0;
      for (double d : v) dev += (d - mean) * (d - mean);
      return float(std::sqrt(dev / double(n - 1)));
    }
    case 6: return float(sum);
    case 7: return float(sq);
    case 8: return float(n);
    case 9:
    {
      int negatives = 0;
      double logs = 0.0;
      for (double d : v)
      {
        if (d == 0.0) return 0.0f;
        if (d < 0.0) ++negatives;
        logs += std::log(std::fabs(d));
      }
      if (negatives % 2) return 0.0f;
      return float(std::exp(logs / double(n)));
    }
    default: return 0.0f;
  }
}

// llXorBase64 (and llXorBase64Strings, whose old bug the wiki does not describe: same here) and
// llXorBase64StringsCorrect (the key ends at its first NUL byte, as the wiki says): decode both, xor with the repeating
// key, encode. An empty key returns the first string unchanged.
inline QString xorBase64(const QString& text, const QString& key, bool nulEndsKey)
{
  QByteArray k = QByteArray::fromBase64(key.toLatin1(), QByteArray::IgnoreBase64DecodingErrors);
  if (nulEndsKey) { const int z = k.indexOf('\0'); if (z >= 0) k.truncate(z); }
  if (k.isEmpty()) return text;
  QByteArray d = QByteArray::fromBase64(text.toLatin1(), QByteArray::IgnoreBase64DecodingErrors);
  for (int i = 0; i < d.size(); ++i) d[i] = char(d[i] ^ k[i % k.size()]);
  return QString::fromLatin1(d.toBase64());
}

// llModPow: all three arguments are unsigned 32-bit values (the wiki); the result is read back as a signed integer.
// A modulus of 0 gives 0 (not documented).
inline int modPow(int a, int b, int c)
{
  const quint64 m = quint32(c);
  if (m == 0) return 0;
  quint64 base = quint32(a) % m, result = 1 % m;
  quint32 e = quint32(b);
  while (e)
  {
    if (e & 1) result = result * base % m;
    base = base * base % m;
    e >>= 1;
  }
  return int(qint32(quint32(result)));
}

// llSetForce records the force on the object (turned into region axes when local); llGetForce reads it back
inline void setObjectForce(World& w, double now, const float force[3], bool local)
{
  float turned[3];
  if (local)
  {
    const PrimState& r = primOf(w, 1);
    rotVec(Quat{r.rotation[0], r.rotation[1], r.rotation[2], r.rotation[3]}, force, turned);
  }
  else for (int i = 0; i < 3; ++i) turned[i] = force[i];
  w.setForce(turned);
  if (w.logFull()) return;
  w.log(now, QJsonObject{{"type", "velocity"}, {"op", "force"}, {"force", vecJson(turned)}});
}

// llSetVelocity sets the velocity directly (no physics check, as llApplyImpulse makes none)
inline void setObjectVelocity(World& w, double now, const float velocity[3], bool local)
{
  float turned[3];
  if (local)
  {
    const PrimState& r = primOf(w, 1);
    rotVec(Quat{r.rotation[0], r.rotation[1], r.rotation[2], r.rotation[3]}, velocity, turned);
  }
  else for (int i = 0; i < 3; ++i) turned[i] = velocity[i];
  w.setVelocity(turned);
  if (w.logFull()) return;
  w.log(now, QJsonObject{{"type", "velocity"}, {"op", "set"}, {"velocity", vecJson(turned)}});
}

// ---- step 18: physics reads and settings

// a vector the script gave, turned by the object's rotation when it is local (as llSetForce does)
inline void turnedByObject(World& w, bool local, const float in[3], float out[3])
{
  if (local)
  {
    const PrimState& r = primOf(w, 1);
    rotVec(Quat{r.rotation[0], r.rotation[1], r.rotation[2], r.rotation[3]}, in, out);
  }
  else for (int i = 0; i < 3; ++i) out[i] = in[i];
}

// llSetTorque and llSetForceAndTorque keep the torque (and the force) as records, as llSetForce does: the motion model does not use them
inline void setObjectTorque(World& w, double now, const float* force, const float torque[3], bool local)
{
  float t[3], f[3] = {0.0f, 0.0f, 0.0f};
  turnedByObject(w, local, torque, t);
  float* store = w.physics().torque;
  for (int i = 0; i < 3; ++i) store[i] = t[i];
  if (force) { turnedByObject(w, local, force, f); w.setForce(f); }
  if (w.logFull()) return;
  QJsonObject e{{"type", "velocity"}, {"op", force ? "force_torque" : "torque"}, {"torque", vecJson(t)}};
  if (force) e["force"] = vecJson(f);
  w.log(now, e);
}

inline void setObjectAngularVelocity(World& w, double now, const float omega[3], bool local)
{
  float t[3];
  turnedByObject(w, local, omega, t);
  for (int i = 0; i < 3; ++i) w.physics().omega[i] = t[i];
  if (w.logFull()) return;
  w.log(now, QJsonObject{{"type", "velocity"}, {"op", "angular_velocity"}, {"omega", vecJson(t)}});
}

// llSetPhysicsMaterial: the mask says which of the four values are set (DENSITY 1, FRICTION 2, RESTITUTION 4, GRAVITY_MULTIPLIER 8).
// The wiki gives the ranges and does not say what an outside value does: the sandbox cuts it to the range (a value that is not a number
// is left out). Silently nothing in an attachment, as the wiki says.
inline void setPhysicsMaterial(World& w, double now, int mask, const float values[4])
{
  if (w.attachPoint() > 0) return;
  // values in the order of the call: gravity multiplier, restitution, friction, density; place in the stored list: the same
  static const int FLAGS[4] = {8, 4, 2, 1};
  static const float LOW[4] = {-1.0f, 0.0f, 0.0f, 1.0f}, HIGH[4] = {28.0f, 1.0f, 255.0f, 22587.0f};
  PhysicsState& p = w.physics();
  for (int i = 0; i < 4; ++i)
    if ((mask & FLAGS[i]) && values[i] == values[i]) p.material[i] = qBound(LOW[i], values[i], HIGH[i]);
  if (w.logFull()) return;
  w.log(now, QJsonObject{{"type", "physics"}, {"op", "material"}, {"mask", mask & 15}, {"material", vecJson(p.material, 4)}});
}

// llGetCenterOfMass: a physical root gives the centre of mass of the linkset, every prim a box of the same density (llGetMass); every other
// call gives the prim's own position (the wiki: a non-physical object gives llGetPos(); a child prim its own centre)
inline void centerOfMass(World& w, float out[3])
{
  const int count = qMax(1, w.numberOfPrims());
  const int link = qMax(1, w.linkNumber());
  if (link > 1 || !(w.primStore().status & 0x1))
  {
    primWorldPosition(w, link, out);
    return;
  }
  float root[3];
  w.scale(root);
  double total = 0.0, sum[3] = {0.0, 0.0, 0.0};
  for (int l = 1; l <= count; ++l)
  {
    const float* size = l == 1 ? root : primOf(w, l).size;
    const double m = double(size[0]) * size[1] * size[2];
    float p[3];
    primWorldPosition(w, l, p);
    total += m;
    for (int i = 0; i < 3; ++i) sum[i] += m * p[i];
  }
  for (int i = 0; i < 3; ++i) out[i] = total > 0.0 ? float(sum[i] / total) : 0.0f;
}

// ---- third gap list run, steps 7 to 9

// llSetDamage keeps the damage (the wiki: -100.0 full heal to 100.0 instant kill); a value outside is cut to that range
inline void setObjectDamage(World& w, double now, float damage)
{
  const bool nan = !(damage == damage);
  const float shown = nan ? 0.0f : qBound(-100.0f, damage, 100.0f);
  w.setDamage(shown);
  if (w.logFull()) return;
  QJsonObject e{{"type", "damage"}, {"damage", rnd5(shown)}};
  if (nan || shown != damage) e["note"] = "The damage is limited to -100.0 (full heal) to 100.0 (instant kill).";
  w.log(now, e);
}

// llSetKeyframedMotion(keyframes, options). Follows the wiki; where it is silent the choices are noted in CONTROL.md.
inline void setKeyframedMotion(World& w, double now, const std::vector<Value>& keys, const std::vector<Value>& opts)
{
  auto refuse = [&](const QString& text) {
    if (w.logFull()) return;
    w.log(now, QJsonObject{{"type", "debug"}, {"channel", qint32(0x7FFFFFFF)}, {"text", "llSetKeyframedMotion: " + text}});
    w.log(now, QJsonObject{{"type", "keyframed"}, {"op", "refused"}, {"applied", false}, {"note", text}});
  };
  // the options: flag and value pairs
  if (opts.size() % 2 != 0) return refuse("the options are pairs of a KFM_ flag and its value.");
  int mode = KeyframedMotion::MODE_FORWARD, data = KeyframedMotion::DATA_ROTATION | KeyframedMotion::DATA_TRANSLATION, command = -1;
  for (size_t i = 0; i < opts.size(); i += 2)
  {
    if (opts[i].type != Type::Integer || opts[i + 1].type != Type::Integer) return refuse("each option is an integer flag and an integer value.");
    const int flag = opts[i].i, value = opts[i + 1].i;
    if (flag == 0)
    {
      if (value < 0 || value > 2) return refuse("KFM_COMMAND is KFM_CMD_PLAY, KFM_CMD_STOP or KFM_CMD_PAUSE.");
      command = value;
    }
    else if (flag == 1)
    {
      if (value < 0 || value > 3) return refuse("KFM_MODE is KFM_FORWARD, KFM_LOOP, KFM_PING_PONG or KFM_REVERSE.");
      mode = value;
    }
    else if (flag == 2)
    {
      if (value < 1 || value > 3) return refuse("KFM_DATA is KFM_ROTATION, KFM_TRANSLATION or both together.");
      data = value;
    }
    else return refuse("unknown option " + QString::number(flag) + ".");
  }
  if (command >= 0 && opts.size() != 2) return refuse("KFM_COMMAND must be the only option.");
  if (command >= 0 && !keys.empty()) return refuse("KFM_COMMAND cannot be used in the call that sets the keyframes.");
  // where it works: the root prim of a non-physical object that is not worn
  if (w.attachPoint() > 0) return refuse("it does not work in an attachment.");
  if (w.primStore().status & 0x1) return refuse("it works only on non-physical objects.");
  if (w.linkNumber() > 1) return refuse("it works only on the root prim of a linkset.");
  KeyframedMotion& k = w.keyframes();
  if (command >= 0)
  {
    static const char* const names[] = {"play", "stop", "pause"};
    const bool had = k.active();
    if (had)
    {
      if (command == 0) k.playing = true;
      else
      {
        k.playing = false;
        if (command == 1) k.reset();
      }
    }
    if (w.logFull()) return;
    QJsonObject e{{"type", "keyframed"}, {"op", "command"}, {"command", names[command]}, {"applied", had}};
    if (!had) e["note"] = "There is no keyframed motion to control.";
    w.log(now, e);
    return;
  }
  if (keys.empty())
  {
    const bool had = k.active();
    k = KeyframedMotion();
    if (w.logFull()) return;
    w.log(now, QJsonObject{{"type", "keyframed"}, {"op", "clear"}, {"applied", had}});
    return;
  }
  const bool hasMove = data & KeyframedMotion::DATA_TRANSLATION, hasTurn = data & KeyframedMotion::DATA_ROTATION;
  const size_t stride = size_t((hasMove ? 1 : 0) + (hasTurn ? 1 : 0) + 1);
  if (keys.size() % stride != 0)
    return refuse(QString("the keyframe list has %1 element(s); every keyframe takes %2 (%3).")
                    .arg(keys.size()).arg(stride).arg(hasMove && hasTurn ? "position, rotation, time" : (hasMove ? "position, time" : "rotation, time")));
  std::vector<KeyframedMotion::Frame> frames;
  double total = 0.0;
  for (size_t at = 0; at < keys.size(); at += stride)
  {
    KeyframedMotion::Frame f;
    const int n = int(at / stride) + 1;
    size_t j = at;
    if (hasMove)
    {
      if (keys[j].type != Type::Vector) return refuse(QString("keyframe %1 needs a vector (the move).").arg(n));
      for (int i = 0; i < 3; ++i) f.move[i] = keys[j].f[i];
      ++j;
    }
    if (hasTurn)
    {
      if (keys[j].type != Type::Rotation) return refuse(QString("keyframe %1 needs a rotation (the turn).").arg(n));
      for (int i = 0; i < 4; ++i) f.turn[i] = keys[j].f[i];
      ++j;
    }
    if (keys[j].type != Type::Float && keys[j].type != Type::Integer) return refuse(QString("keyframe %1 needs a float (the time in seconds).").arg(n));
    f.time = keys[j].type == Type::Float ? double(keys[j].f[0]) : double(keys[j].i);
    if (!(f.time >= 0.1)) return refuse(QString("keyframe %1: the time must be at least 0.1 seconds.").arg(n));
    for (int i = 0; i < 3; ++i)
      if (!std::isfinite(f.move[i])) return refuse(QString("keyframe %1: the move is not a number.").arg(n));
    const double len = std::sqrt(double(f.move[0]) * f.move[0] + double(f.move[1]) * f.move[1] + double(f.move[2]) * f.move[2]);
    if (len / f.time > 250.0) return refuse(QString("keyframe %1: %2 m in %3 s is faster than 250 m/s.").arg(n).arg(rnd5(float(len))).arg(rnd5(float(f.time))));
    const double norm = std::sqrt(double(f.turn[0]) * f.turn[0] + double(f.turn[1]) * f.turn[1] + double(f.turn[2]) * f.turn[2] + double(f.turn[3]) * f.turn[3]);
    if (!(norm > 1.0e-6) || !std::isfinite(norm)) return refuse(QString("keyframe %1: the rotation has no length (use ZERO_ROTATION for no turn).").arg(n));
    if (!hasTurn) { f.turn[0] = f.turn[1] = f.turn[2] = 0.0f; f.turn[3] = 1.0f; }
    total += f.time;
    frames.push_back(f);
  }
  k = KeyframedMotion();
  k.frames = std::move(frames);
  k.mode = mode;
  k.data = data;
  k.playing = true;
  k.reset();
  if (w.logFull()) return;
  static const char* const modes[] = {"forward", "loop", "ping_pong", "reverse"};
  w.log(now, QJsonObject{{"type", "keyframed"}, {"op", "set"}, {"applied", true}, {"frames", int(k.frames.size())},
                         {"mode", modes[mode]}, {"data", data}, {"seconds", rnd5(float(total))}});
}

// llCreateLink and llBreakAllLinks need PERMISSION_CHANGE_LINKS, granted by the owner (the wiki)
inline bool changeLinksAllowed(World& w, double now, qint32 permissions, const QString& permissionKey)
{
  QString problem;
  if (!(permissions & 0x80)) problem = "Script trying to change links but PERMISSION_CHANGE_LINKS permission not set!";
  else if (permissionKey != w.ownerKey()) problem = "Script trying to change links but PERMISSION_CHANGE_LINKS was not granted by the owner!";
  if (problem.isEmpty()) return true;
  if (!w.logFull()) w.log(now, QJsonObject{{"type", "debug"}, {"channel", qint32(0x7FFFFFFF)}, {"text", problem}});
  return false;
}

// llSetBuoyancy: 0 (full gravity) to 1 (floats); the sandbox clamps to this range (Second Life allows other values)
inline void setObjectBuoyancy(World& w, double now, float b)
{
  const float clamped = qBound(0.0f, b, 1.0f);
  w.setBuoyancy(clamped);
  if (w.logFull()) return;
  w.log(now, QJsonObject{{"type", "velocity"}, {"op", "buoyancy"}, {"buoyancy", rnd5(clamped)}});
}

inline Quat primRotation(World& w, int link, bool local)
{
  const PrimState& r = primOf(w, 1);
  const Quat root{r.rotation[0], r.rotation[1], r.rotation[2], r.rotation[3]};
  if (link <= 1) return root;
  const PrimState& p = primOf(w, link);
  const Quat own{p.rotation[0], p.rotation[1], p.rotation[2], p.rotation[3]};
  return local ? own : lslMul(own, root);
}

inline void rotatePrim(World& w, double now, int link, const Quat& worldOrLocal, bool local)
{
  PrimState& p = primOf(w, link);
  const Quat q = normalized(worldOrLocal);
  Quat store = q;
  if (link > 1 && !local)
  {
    const PrimState& r = primOf(w, 1);
    store = lslMul(q, conj(Quat{r.rotation[0], r.rotation[1], r.rotation[2], r.rotation[3]}));
  }
  p.rotation[0] = store.x; p.rotation[1] = store.y; p.rotation[2] = store.z; p.rotation[3] = store.s;
  const float shown[4] = {store.x, store.y, store.z, store.s};
  logPrim(w, now, "rotation", link, QJsonObject{{"rotation", vecJson(shown, 4)}});
}

} // namespace builtin_detail

} // namespace lsl

#endif
