/*
 * PinglyMotion Script Lab - LSL interpreter: pathfinding and the god-mode functions (WP-08 gap job)
 *
 * Moved out of builtins_gap.cpp when that file passed about 1200 lines (code review of 8 Dec 2026; docs/DEV.md: a source
 * file that passes about 1200 lines is split). The pathfinding model is in pathfinding.h; see builtins.cpp for the tables.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "builtins_internal.h"
#include "pathfinding.h"

namespace lsl
{

using namespace builtin_detail;

Value Interpreter::callBuiltinPathfinding(Fn fn, const QString& name, std::vector<Value>& a, bool& handled)
{
  Q_UNUSED(name);
  handled = true;
  const qint32 DEBUG_CHANNEL = 0x7FFFFFFF;
  auto debug = [&](const QString& text)
  {
    m_world.log(m_now, QJsonObject{{"type", "debug"}, {"channel", DEBUG_CHANNEL}, {"text", text}});
  };
  auto pathfindingDebug = debug;
  // one log entry of a pathfinding function: what the sandbox did (or why nothing happened)
  auto pathfindingNote = [&](const QString& function, const QString& text)
  {
    if (!m_world.logFull()) m_world.log(m_now, QJsonObject{{"type", "pathfinding"}, {"function", function}, {"note", "Simulated: " + text + "."}});
  };
  // a pathfinding call on an object that is no character: Second Life shows the owner this error and the script goes on, with
  // no path_update (rezless measured on the beta grid; llExecCharacterCmd names itself llExecPathingCmd there)
  auto noCharacter = [&](const QString& function)
  {
    debug("You must call llCreateCharacter before " + function + ".");
  };
  // path_update goes to every script in the root prim of the character, whichever prim asked (rezless measured)
  auto pathUpdate = [&](int type)
  {
    if (!m_world.routePathUpdate(type)) pathUpdateEvent(type);
  };

  switch (fn)
  {
    // -------------------------------------------- pathfinding (simulated: one flat region, no obstacles, no navmesh)
    case Fn::CreateCharacter:
    case Fn::UpdateCharacter:
    {
      CharacterState& c = m_world.character();
      const QString fname = fn == Fn::CreateCharacter ? "llCreateCharacter" : "llUpdateCharacter";
      if (fn == Fn::UpdateCharacter && !c.exists) { pathfindingNote(fname, "the object is not a pathfinding character, so nothing changes"); return Value(); }
      // llUpdateCharacter changes only the settings it names. A second llCreateCharacter starts again from the defaults but keeps
      // the character's radius and length (rezless measured: the speed fell back to the default, the size stayed)
      CharacterState t = c;
      if (fn == Fn::CreateCharacter)
      {
        t = CharacterState();
        if (c.exists) { t.radius = c.radius; t.length = c.length; }
      }
      const QString error = Pathfinding::applyCharacterOptions(t, a[0].list);
      if (!error.isEmpty()) { pathfindingDebug(fname + ": " + error); return Value(); }
      t.exists = true;
      c = t;
      if (!m_world.logFull())
        m_world.log(m_now, QJsonObject{{"type", "pathfinding"}, {"function", fname}, {"speed", c.desiredSpeed}, {"max_speed", c.maxSpeed},
                                       {"note", "Simulated: the sandbox keeps the settings; it moves the character in a straight line at its desired speed."}});
      return Value();
    }
    case Fn::DeleteCharacter:
    {
      m_world.character() = CharacterState();
      return Value();
    }
    case Fn::NavigateTo:
    {
      CharacterState& c = m_world.character();
      if (!c.exists) { noCharacter("llNavigateTo"); return Value(); }
      const QString error = Pathfinding::applyNavigateOptions(c, a[1].list);
      if (!error.isEmpty()) { pathfindingDebug("llNavigateTo: " + error); return Value(); }
      float here[3];
      m_world.position(here);
      const float goal[3] = {a[0].f[0], a[0].f[1], a[0].f[2]};
      c.mode = CharacterState::None;
      if (!Pathfinding::insideRegion(here)) { pathUpdate(Pathfinding::PU_FAILURE_INVALID_START); return Value(); }
      // the sandbox region has no neighbour (llEdgeOfWorld is TRUE), so a goal outside it is no goal
      if (!Pathfinding::insideRegion(goal)) { pathUpdate(Pathfinding::PU_FAILURE_INVALID_GOAL); return Value(); }
      c.mode = CharacterState::Navigate;
      c.points = {{goal[0], goal[1], goal[2]}};
      c.slowdownSent = false;
      pathfindingNote("llNavigateTo", "walking in a straight line (the sandbox has no navmesh); the character moves in \"step\" inputs");
      return Value();
    }
    case Fn::PatrolPoints:
    {
      CharacterState& c = m_world.character();
      if (!c.exists) { noCharacter("llPatrolPoints"); return Value(); }
      std::vector<std::array<float, 3>> points;
      for (const Value& v : a[0].list)
      {
        if (v.type != Type::Vector) { pathfindingDebug("llPatrolPoints: the list must hold only vectors"); return Value(); }
        points.push_back({v.f[0], v.f[1], v.f[2]});
      }
      if (points.size() < 2) { pathfindingDebug("llPatrolPoints: at least two positions are needed"); return Value(); }
      const QString error = Pathfinding::applyPatrolOptions(c, a[1].list);
      if (!error.isEmpty()) { pathfindingDebug("llPatrolPoints: " + error); return Value(); }
      c.mode = CharacterState::Patrol;
      c.points = points;
      c.next = 0;
      pathfindingNote("llPatrolPoints", "walking the points in order and starting again at the first (a guess); nothing is raised on the way");
      return Value();
    }
    case Fn::WanderWithin:
    {
      CharacterState& c = m_world.character();
      if (!c.exists) { noCharacter("llWanderWithin"); return Value(); }
      const QString error = Pathfinding::applyWanderOptions(c, a[2].list);
      if (!error.isEmpty()) { pathfindingDebug("llWanderWithin: " + error); return Value(); }
      c.mode = CharacterState::Wander;
      for (int i = 0; i < 3; ++i) { c.origin[i] = a[0].f[i]; c.halfExtent[i] = std::fabs(a[1].f[i]); }
      float first[3] = {c.origin[0], c.origin[1], c.origin[2]};
      for (int i = 0; i < 2; ++i)
      {
        c.random = c.random * 1664525u + 1013904223u;
        const float r = float(c.random >> 8) / 16777216.0f;
        first[i] = qBound(1.0f, c.origin[i] + (r * 2.0f - 1.0f) * c.halfExtent[i], Pathfinding::REGION_SIZE - 1.0f);
      }
      c.points = {{first[0], first[1], first[2]}};
      pathfindingNote("llWanderWithin", "walking to random points of the box (the same ones in every run); nothing is raised on the way");
      return Value();
    }
    case Fn::Pursue:
    case Fn::Evade:
    {
      const QString fname = fn == Fn::Pursue ? "llPursue" : "llEvade";
      CharacterState& c = m_world.character();
      if (!c.exists) { noCharacter(fname); return Value(); }
      if (fn == Fn::Pursue)
      {
        const QString error = Pathfinding::applyPursueOptions(c, a[1].list);
        if (!error.isEmpty()) { pathfindingDebug(fname + ": " + error); return Value(); }
      }
      ObjectDetails d;
      if (!m_world.details(a[0].s, d)) { c.mode = CharacterState::None; pathUpdate(Pathfinding::PU_FAILURE_TARGET_GONE); return Value(); }
      c.target = a[0].s;
      c.mode = fn == Fn::Pursue ? CharacterState::Pursue : CharacterState::Evade;
      c.reachedSent = false;
      c.spottedSent = false;
      pathfindingNote(fname, fn == Fn::Pursue ? "walking toward the target (PURSUIT_INTERCEPT and PURSUIT_FUZZ_FACTOR are kept, not used)"
                                             : "walking away from the target; open ground has nowhere to hide, so only PU_EVADE_SPOTTED comes");
      return Value();
    }
    case Fn::FleeFrom:
    {
      CharacterState& c = m_world.character();
      if (!c.exists) { noCharacter("llFleeFrom"); return Value(); }
      if (!(a[1].f[0] > 0.0f)) return Value();
      c.mode = CharacterState::Flee;
      for (int i = 0; i < 3; ++i) c.from[i] = a[0].f[i];
      c.fleeDistance = double(a[1].f[0]);
      pathfindingNote("llFleeFrom", "walking straight away from the position until the distance is reached (PU_GOAL_REACHED is a guess)");
      return Value();
    }
    case Fn::ExecCharacterCmd:
    {
      CharacterState& c = m_world.character();
      if (!c.exists) { noCharacter("llExecPathingCmd"); return Value(); }
      if (a[0].i == 0 || a[0].i == 2) { c.mode = CharacterState::None; pathfindingNote("llExecCharacterCmd", "stopped"); }
      else if (a[0].i == 1)
      {
        const std::vector<Value>& o = a[1].list;
        if (o.empty() || (o[0].type != Type::Float && o[0].type != Type::Integer))
        {
          pathfindingDebug("llExecCharacterCmd: CHARACTER_CMD_JUMP needs the height as the first option");
          return Value();
        }
        ++c.jumps;
        pathfindingNote("llExecCharacterCmd", "jump recorded; the sandbox does not move the character up");
      }
      return Value();
    }
    case Fn::GetClosestNavPoint:
    {
      double radius = 20.0;
      const QString error = Pathfinding::checkNavPointOptions(a[1].list, &radius);
      if (!error.isEmpty()) { pathfindingDebug("llGetClosestNavPoint: " + error); return Value::makeList({}); }
      const float point[3] = {a[0].f[0], a[0].f[1], a[0].f[2]};
      float found[3];
      if (!Pathfinding::closestNavPoint(point, m_world.region().ground, radius, found)) return Value::makeList({});
      return Value::makeList({Value::vector(found[0], found[1], found[2])});
    }
    case Fn::GetStaticPath:
    {
      // [waypoints..., status]: the lsl-definitions say the answer uses the PU_ codes; the sandbox's navmesh is the flat region
      // a radius outside 0.125 .. 5 gives an empty list (rezless measured: -1, 0.1 and 6 gave [], 0.125 and 5 an answer)
      if (!(a[2].f[0] >= 0.125f && a[2].f[0] <= 5.0f)) return Value::makeList({});
      const QString error = Pathfinding::checkStaticPathOptions(a[3].list);
      if (!error.isEmpty()) { pathfindingDebug("llGetStaticPath: " + error); return Value::makeList({Value::integer(Pathfinding::PU_FAILURE_OTHER)}); }
      const float start[3] = {a[0].f[0], a[0].f[1], a[0].f[2]}, end[3] = {a[1].f[0], a[1].f[1], a[1].f[2]};
      if (!Pathfinding::insideRegion(start)) return Value::makeList({Value::integer(Pathfinding::PU_FAILURE_INVALID_START)});
      if (!Pathfinding::insideRegion(end)) return Value::makeList({Value::integer(Pathfinding::PU_FAILURE_INVALID_GOAL)});
      const float ground = m_world.region().ground;
      return Value::makeList({Value::vector(start[0], start[1], ground), Value::vector(end[0], end[1], ground), Value::integer(Pathfinding::PU_GOAL_REACHED)});
    }

    // -------------------------------------------- god mode (the owner of a sandbox object never has the god bit)
    case Fn::GodLikeRezObject:
    case Fn::SetInventoryPermMask:
    case Fn::SetObjectPermMask:
    {
      const char* fname = fn == Fn::GodLikeRezObject ? "llGodLikeRezObject" : (fn == Fn::SetInventoryPermMask ? "llSetInventoryPermMask" : "llSetObjectPermMask");
      QJsonArray args;
      for (const Value& v : a) args.append(v.type == Type::Integer ? QJsonValue(v.i) : QJsonValue(World::clip(toLslString(v))));
      if (!m_world.logFull())
        m_world.log(m_now, QJsonObject{{"type", "god_mode"}, {"function", QString::fromLatin1(fname)}, {"args", args},
                                       {"note", "Simulated: only a god-mode account can use this function and the sandbox owner has no god bit, so nothing happens (what Second Life does for a non-god owner was not measured)."}});
      return Value();
    }

    default:
      break;
  }
  handled = false;
  return Value();
}

} // namespace lsl
