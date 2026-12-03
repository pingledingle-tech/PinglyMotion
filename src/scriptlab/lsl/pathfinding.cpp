/*
 * PinglyMotion Script Lab - the simulated pathfinding character. See pathfinding.h for what the model is (and is not).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "pathfinding.h"

#include <cmath>

#include <QtGlobal>

namespace lsl
{
namespace Pathfinding
{

namespace
{

enum class Kind { Float, Bool, Int, Vector };

struct OptionDef
{
  int key;
  Kind kind;
  double lo, hi;
  const char* name;
};

// a pair list is validated as a whole before anything changes; a value outside its range is cut to it
struct Pair { int key; const OptionDef* def; Value value; };

QString readPairs(const std::vector<Value>& options, const OptionDef* defs, size_t count, std::vector<Pair>& out)
{
  if (options.size() % 2 != 0) return QStringLiteral("the option list must be pairs of a constant and its value");
  for (size_t i = 0; i < options.size(); i += 2)
  {
    if (options[i].type != Type::Integer) return QStringLiteral("option %1 is not a constant").arg(i / 2 + 1);
    const OptionDef* def = nullptr;
    for (size_t k = 0; k < count; ++k) if (defs[k].key == options[i].i) def = &defs[k];
    if (!def) return QStringLiteral("option %1 (%2) is not known here").arg(i / 2 + 1).arg(options[i].i);
    const Value& v = options[i + 1];
    const bool number = v.type == Type::Float || v.type == Type::Integer;
    if ((def->kind == Kind::Vector && v.type != Type::Vector) || (def->kind != Kind::Vector && !number))
      return QStringLiteral("%1 has a value of the wrong type").arg(QString::fromLatin1(def->name));
    out.push_back({options[i].i, def, v});
  }
  return QString();
}

double numberOf(const Value& v) { return v.type == Type::Integer ? double(v.i) : double(v.f[0]); }

double clamped(const Pair& p)
{
  return qBound(p.def->lo, numberOf(p.value), p.def->hi);
}

double distance(const float a[3], const float b[3])
{
  const double dx = double(a[0]) - b[0], dy = double(a[1]) - b[1], dz = double(a[2]) - b[2];
  return std::sqrt(dx * dx + dy * dy + dz * dz);
}

float nextRandom(CharacterState& c)
{
  c.random = c.random * 1664525u + 1013904223u;
  return float(c.random >> 8) / 16777216.0f;
}

const OptionDef CHARACTER_OPTIONS[] = {
  {1, Kind::Float, 0.2, 40.0, "CHARACTER_DESIRED_SPEED"}, {2, Kind::Float, 0.125, 5.0, "CHARACTER_RADIUS"},
  {3, Kind::Float, 0.0, 10.0, "CHARACTER_LENGTH"}, {4, Kind::Int, 0, 1, "CHARACTER_ORIENTATION"},
  {5, Kind::Int, 0, 7, "CHARACTER_AVOIDANCE_MODE"}, {6, Kind::Int, 0, 4, "CHARACTER_TYPE"},
  {8, Kind::Float, 0.5, 40.0, "CHARACTER_MAX_ACCEL"}, {9, Kind::Float, 0.5, 60.0, "CHARACTER_MAX_DECEL"},
  {10, Kind::Float, 0.1, 10.0, "CHARACTER_MAX_TURN_RADIUS"}, {12, Kind::Float, 0.02, 40.0, "CHARACTER_DESIRED_TURN_SPEED"},
  {13, Kind::Float, 1.0, 40.0, "CHARACTER_MAX_SPEED"}, {14, Kind::Bool, 0, 1, "CHARACTER_ACCOUNT_FOR_SKIPPED_FRAMES"},
  {15, Kind::Bool, 0, 1, "CHARACTER_STAY_WITHIN_PARCEL"}};

const OptionDef NAVIGATE_OPTIONS[] = {{1, Kind::Bool, 0, 1, "FORCE_DIRECT_PATH"}};
const OptionDef PATROL_OPTIONS[] = {{0, Kind::Bool, 0, 1, "PATROL_PAUSE_AT_WAYPOINTS"}};
const OptionDef WANDER_OPTIONS[] = {{0, Kind::Bool, 0, 1, "WANDER_PAUSE_AT_WAYPOINTS"}};
const OptionDef PURSUE_OPTIONS[] = {
  {1, Kind::Vector, 0, 0, "PURSUIT_OFFSET"}, {3, Kind::Float, 0.0, 1.0, "PURSUIT_FUZZ_FACTOR"},
  {4, Kind::Bool, 0, 1, "PURSUIT_INTERCEPT"}, {5, Kind::Float, 0.25, 10.0, "PURSUIT_GOAL_TOLERANCE"}};
const OptionDef NAVPOINT_OPTIONS[] = {
  {0, Kind::Float, 0.0, 1.0e6, "GCNP_RADIUS"}, {1, Kind::Bool, 0, 1, "GCNP_STATIC"}, {2, Kind::Bool, 0, 1, "GCNP_GET_WALKABILITY"},
  {6, Kind::Int, 0, 4, "CHARACTER_TYPE"}};
const OptionDef STATICPATH_OPTIONS[] = {{6, Kind::Int, 0, 4, "CHARACTER_TYPE"}};

}   // namespace

bool insideRegion(const float p[3])
{
  return p[0] >= 0.0f && p[0] < REGION_SIZE && p[1] >= 0.0f && p[1] < REGION_SIZE;
}

QString applyCharacterOptions(CharacterState& c, const std::vector<Value>& options)
{
  std::vector<Pair> pairs;
  const QString error = readPairs(options, CHARACTER_OPTIONS, sizeof(CHARACTER_OPTIONS) / sizeof(CHARACTER_OPTIONS[0]), pairs);
  if (!error.isEmpty()) return error;
  CharacterState t = c;
  for (const Pair& p : pairs)
  {
    const double v = clamped(p);
    switch (p.key)
    {
      case 1: t.desiredSpeed = v; break;
      case 2: t.radius = v; break;
      case 3: t.length = v; break;
      case 4: t.orientation = int(v); break;
      case 5: t.avoidance = int(v); break;
      case 6: t.type = int(v); break;
      case 8: t.maxAccel = v; break;
      case 9: t.maxDecel = v; break;
      case 10: t.turnRadius = v; break;
      case 12: t.turnSpeed = v; break;
      case 13: t.maxSpeed = v; break;
      case 14: t.accountForSkippedFrames = v != 0.0; break;
      case 15: t.stayWithinParcel = numberOf(p.value) != 0.0; break;
      default: break;
    }
  }
  if (t.length < 2.0 * t.radius + 0.1) t.length = 2.0 * t.radius + 0.1;   // the lsl-definitions text of CHARACTER_LENGTH
  c = t;
  return QString();
}

QString applyNavigateOptions(CharacterState& c, const std::vector<Value>& options)
{
  std::vector<Pair> pairs;
  const QString error = readPairs(options, NAVIGATE_OPTIONS, 1, pairs);
  if (!error.isEmpty()) return error;
  c.forceDirect = false;
  for (const Pair& p : pairs) c.forceDirect = numberOf(p.value) != 0.0;
  return QString();
}

QString applyPatrolOptions(CharacterState& c, const std::vector<Value>& options)
{
  std::vector<Pair> pairs;
  const QString error = readPairs(options, PATROL_OPTIONS, 1, pairs);
  if (!error.isEmpty()) return error;
  c.pauseAtWaypoints = false;
  for (const Pair& p : pairs) c.pauseAtWaypoints = numberOf(p.value) != 0.0;
  return QString();
}

QString applyWanderOptions(CharacterState& c, const std::vector<Value>& options)
{
  std::vector<Pair> pairs;
  const QString error = readPairs(options, WANDER_OPTIONS, 1, pairs);
  if (!error.isEmpty()) return error;
  c.pauseAtWaypoints = false;
  for (const Pair& p : pairs) c.pauseAtWaypoints = numberOf(p.value) != 0.0;
  return QString();
}

QString applyPursueOptions(CharacterState& c, const std::vector<Value>& options)
{
  std::vector<Pair> pairs;
  const QString error = readPairs(options, PURSUE_OPTIONS, sizeof(PURSUE_OPTIONS) / sizeof(PURSUE_OPTIONS[0]), pairs);
  if (!error.isEmpty()) return error;
  c.offset[0] = c.offset[1] = c.offset[2] = 0.0f;
  c.fuzz = 0.0;
  c.intercept = false;
  c.tolerance = 1.0;
  for (const Pair& p : pairs)
  {
    switch (p.key)
    {
      case 1: for (int i = 0; i < 3; ++i) c.offset[i] = p.value.f[i]; break;
      case 3: c.fuzz = clamped(p); break;
      case 4: c.intercept = numberOf(p.value) != 0.0; break;
      case 5: c.tolerance = clamped(p); break;
      default: break;
    }
  }
  return QString();
}

QString checkNavPointOptions(const std::vector<Value>& options, double* radius, bool)
{
  std::vector<Pair> pairs;
  const QString error = readPairs(options, NAVPOINT_OPTIONS, sizeof(NAVPOINT_OPTIONS) / sizeof(NAVPOINT_OPTIONS[0]), pairs);
  if (!error.isEmpty()) return error;
  *radius = 20.0;   // GCNP_RADIUS default of the lsl-definitions
  for (const Pair& p : pairs) if (p.key == 0) *radius = clamped(p);
  return QString();
}

QString checkStaticPathOptions(const std::vector<Value>& options)
{
  std::vector<Pair> pairs;
  return readPairs(options, STATICPATH_OPTIONS, 1, pairs);
}

bool closestNavPoint(const float point[3], float ground, double radius, float out[3])
{
  // the whole flat region is walkable: the closest point is the position cut into the region, on the ground
  out[0] = qBound(0.0f, point[0], REGION_SIZE - 0.001f);
  out[1] = qBound(0.0f, point[1], REGION_SIZE - 0.001f);
  out[2] = ground;
  return distance(point, out) <= radius;
}

const char* modeName(CharacterState::Mode mode)
{
  switch (mode)
  {
    case CharacterState::Navigate: return "navigate";
    case CharacterState::Patrol: return "patrol";
    case CharacterState::Wander: return "wander";
    case CharacterState::Pursue: return "pursue";
    case CharacterState::Evade: return "evade";
    case CharacterState::Flee: return "flee";
    default: return "none";
  }
}

namespace
{

// walks toward goal by at most `reach` metres; returns the metres walked and sets the direction (unit, or zero at the goal)
double walkToward(float pos[3], const float goal[3], double reach, float dir[3])
{
  const double d = distance(pos, goal);
  if (d < 1.0e-6) { dir[0] = dir[1] = dir[2] = 0.0f; return 0.0; }
  for (int i = 0; i < 3; ++i) dir[i] = float((double(goal[i]) - pos[i]) / d);
  const double walked = qMin(reach, d);
  for (int i = 0; i < 3; ++i) pos[i] = walked >= d ? goal[i] : float(double(pos[i]) + double(dir[i]) * walked);
  return walked;
}

void setVelocity(Outcome& o, const float dir[3], double speed, double walked, double dt)
{
  // the speed the character had over this step (a step that ends at the goal is slower than the desired speed)
  const double v = dt > 0.0 ? walked / dt : 0.0;
  Q_UNUSED(speed);
  for (int i = 0; i < 3; ++i) o.velocity[i] = float(double(dir[i]) * v);
}

float clampToRegion(float v) { return qBound(1.0f, v, REGION_SIZE - 1.0f); }

}   // namespace

Outcome step(CharacterState& c, float pos[3], double dt, const Lookup& lookup)
{
  Outcome out;
  if (!c.exists || c.mode == CharacterState::None || !(dt > 0.0)) return out;
  const double speed = qMin(c.desiredSpeed, c.maxSpeed);
  out.note = QString::fromLatin1(modeName(c.mode));
  double reach = speed * dt;
  float dir[3] = {0.0f, 0.0f, 0.0f};
  double walkedTotal = 0.0;
  float lastDir[3] = {0.0f, 0.0f, 0.0f};

  switch (c.mode)
  {
    case CharacterState::Navigate:
    {
      const float* goal = c.points[0].data();
      const double slowdown = speed * speed / (2.0 * c.maxDecel);
      const double walked = walkToward(pos, goal, reach, dir);
      walkedTotal = walked;
      for (int i = 0; i < 3; ++i) lastDir[i] = dir[i];
      const double left = distance(pos, goal);
      if (!c.slowdownSent && left <= slowdown) { out.events.push_back(PU_SLOWDOWN_DISTANCE_REACHED); c.slowdownSent = true; }
      if (left < 1.0e-6) { out.events.push_back(PU_GOAL_REACHED); c.mode = CharacterState::None; }
      break;
    }
    case CharacterState::Patrol:
    case CharacterState::Wander:
    {
      // keeps walking from waypoint to waypoint; nothing is raised (a guess: the lsl-definitions name no event for it)
      for (int guard = 0; guard < 64 && reach > 1.0e-9; ++guard)
      {
        float goal[3];
        if (c.mode == CharacterState::Patrol) { const auto& p = c.points[c.next % c.points.size()]; goal[0] = p[0]; goal[1] = p[1]; goal[2] = p[2]; }
        else if (c.points.empty()) { c.points.push_back({pos[0], pos[1], pos[2]}); continue; }
        else { const auto& p = c.points[0]; goal[0] = p[0]; goal[1] = p[1]; goal[2] = p[2]; }
        const double walked = walkToward(pos, goal, reach, dir);
        reach -= walked;
        walkedTotal += walked;
        if (walked > 0.0) for (int i = 0; i < 3; ++i) lastDir[i] = dir[i];
        if (distance(pos, goal) < 1.0e-6)
        {
          if (c.mode == CharacterState::Patrol) c.next = (c.next + 1) % c.points.size();
          else
          {
            // a new point of the box, in the order of the sandbox's own number sequence; the ground height stays the origin's
            float n[3];
            for (int i = 0; i < 2; ++i) n[i] = clampToRegion(c.origin[i] + (nextRandom(c) * 2.0f - 1.0f) * c.halfExtent[i]);
            n[2] = c.origin[2];
            c.points[0] = {n[0], n[1], n[2]};
          }
        }
      }
      break;
    }
    case CharacterState::Pursue:
    {
      float tpos[3];
      if (!lookup(c.target, tpos)) { out.events.push_back(PU_FAILURE_TARGET_GONE); c.mode = CharacterState::None; break; }
      float goal[3];
      for (int i = 0; i < 3; ++i) goal[i] = tpos[i] + c.offset[i];
      const double d = distance(pos, goal);
      if (d <= c.tolerance)
      {
        if (!c.reachedSent) { out.events.push_back(PU_GOAL_REACHED); c.reachedSent = true; }
        break;
      }
      c.reachedSent = false;
      // stops at the edge of the tolerance circle, not on the target
      float stop[3];
      for (int i = 0; i < 3; ++i) stop[i] = float(double(goal[i]) + (double(pos[i]) - goal[i]) / d * c.tolerance * 0.999);
      const double walked = walkToward(pos, stop, reach, dir);
      walkedTotal = walked;
      for (int i = 0; i < 3; ++i) lastDir[i] = dir[i];
      if (distance(pos, goal) <= c.tolerance) { out.events.push_back(PU_GOAL_REACHED); c.reachedSent = true; }
      break;
    }
    case CharacterState::Evade:
    case CharacterState::Flee:
    {
      float from[3];
      if (c.mode == CharacterState::Evade)
      {
        if (!lookup(c.target, from)) { out.events.push_back(PU_FAILURE_TARGET_GONE); c.mode = CharacterState::None; break; }
        // open ground has no corner to hide behind, so the pursuer is in sight at once and always: spotted, never hidden
        if (!c.spottedSent) { out.events.push_back(PU_EVADE_SPOTTED); c.spottedSent = true; }
      }
      else for (int i = 0; i < 3; ++i) from[i] = c.from[i];
      double dx = double(pos[0]) - from[0], dy = double(pos[1]) - from[1];
      double d = std::sqrt(dx * dx + dy * dy);
      if (d < 1.0e-6) { dx = 1.0; dy = 0.0; d = 1.0; }   // standing on it: away along +x
      if (c.mode == CharacterState::Flee && d >= c.fleeDistance) { out.events.push_back(PU_GOAL_REACHED); c.mode = CharacterState::None; break; }
      double move = reach;
      if (c.mode == CharacterState::Flee) move = qMin(move, c.fleeDistance - d);
      const float before[3] = {pos[0], pos[1], pos[2]};
      pos[0] = clampToRegion(float(double(pos[0]) + dx / d * move));
      pos[1] = clampToRegion(float(double(pos[1]) + dy / d * move));
      walkedTotal = distance(before, pos);
      if (walkedTotal > 0.0) for (int i = 0; i < 3; ++i) lastDir[i] = float((double(pos[i]) - before[i]) / walkedTotal);
      if (c.mode == CharacterState::Flee)
      {
        const double after = std::sqrt((double(pos[0]) - from[0]) * (double(pos[0]) - from[0]) + (double(pos[1]) - from[1]) * (double(pos[1]) - from[1]));
        if (after >= c.fleeDistance - 1.0e-3) { out.events.push_back(PU_GOAL_REACHED); c.mode = CharacterState::None; }
        else if (walkedTotal < 1.0e-6) { out.events.push_back(PU_FAILURE_NO_VALID_DESTINATION); c.mode = CharacterState::None; }   // the edge of the region
      }
      break;
    }
    default:
      break;
  }
  setVelocity(out, lastDir, speed, walkedTotal, dt);
  return out;
}

}   // namespace Pathfinding
}   // namespace lsl
