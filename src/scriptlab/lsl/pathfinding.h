/*
 * PinglyMotion Script Lab - the simulated pathfinding character (WP-08, the last 12 LSL functions)
 *
 * What the sandbox has: one flat region with no obstacles and no navmesh. Every point of the region is walkable, every
 * straight line is free, so a "path" is the straight line. A character moves in the Sandbox's "step" input at its
 * desired speed (acceleration, turning and the character's size are kept but not used) and raises path_update.
 *
 * Nothing here was measured by us in Second Life. A few answers follow measurements of the rezless project (the error without a
 * character, path_update only in the root prim, a second llCreateCharacter, the llGetStaticPath radius); the rest is simulated.
 * docs/LSL_GAP_FUNCTIONS.md says which; where Second Life's behaviour could not be known without the real grid, it says "guess".
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_PATHFINDING_H
#define LSL_PATHFINDING_H

#include <array>
#include <functional>
#include <vector>

#include <QString>

#include "ast.h"

namespace lsl
{

struct CharacterState
{
  enum Mode { None, Navigate, Patrol, Wander, Pursue, Evade, Flee };

  bool exists = false;                  // llCreateCharacter was called (and not llDeleteCharacter)

  // CHARACTER_* settings; the defaults are the lsl-definitions defaults
  double desiredSpeed = 6.0;            // CHARACTER_DESIRED_SPEED, 0.2 .. 40
  double maxSpeed = 20.0;               // CHARACTER_MAX_SPEED, 1 .. 40
  double maxAccel = 20.0;               // kept, not used
  double maxDecel = 30.0;               // used for the distance at which PU_SLOWDOWN_DISTANCE_REACHED comes
  double turnSpeed = 6.0;               // kept, not used
  double turnRadius = 1.25;             // kept, not used
  double radius = 0.5;                  // CHARACTER_RADIUS 0.125 .. 5 (the lsl-definitions give no default; kept, not used)
  double length = 2.0;                  // CHARACTER_LENGTH, never below 2 * radius + 0.1 (kept, not used)
  int type = 4;                         // CHARACTER_TYPE_NONE
  int avoidance = 5;                    // AVOID_CHARACTERS | AVOID_DYNAMIC_OBSTACLES (kept, not used)
  int orientation = 0;                  // VERTICAL (kept, not used)
  bool stayWithinParcel = false;        // kept: the sandbox has one parcel, the whole region
  bool accountForSkippedFrames = true;  // kept, not used

  Mode mode = None;
  std::vector<std::array<float, 3>> points;   // Navigate: the goal; Patrol: the waypoints
  size_t next = 0;                      // Patrol, Wander: the waypoint the character walks to
  bool slowdownSent = false;            // Navigate: PU_SLOWDOWN_DISTANCE_REACHED came for this walk
  bool pauseAtWaypoints = false;        // PATROL_PAUSE_AT_WAYPOINTS / WANDER_PAUSE_AT_WAYPOINTS, kept, not used
  bool forceDirect = false;             // FORCE_DIRECT_PATH, kept (a straight line in any case)
  QString target;                       // Pursue, Evade: the key followed or avoided
  float offset[3] = {0.0f, 0.0f, 0.0f}; // Pursue: PURSUIT_OFFSET
  double tolerance = 1.0;               // Pursue: PURSUIT_GOAL_TOLERANCE
  bool intercept = false;               // Pursue: PURSUIT_INTERCEPT, kept, not used
  double fuzz = 0.0;                    // Pursue: PURSUIT_FUZZ_FACTOR, kept, not used
  bool reachedSent = false;             // Pursue: PU_GOAL_REACHED came since the character last left the goal
  bool spottedSent = false;             // Evade: PU_EVADE_SPOTTED came
  float from[3] = {0.0f, 0.0f, 0.0f};   // Flee: the position to get away from
  double fleeDistance = 0.0;            // Flee: how far to get away
  float origin[3] = {0.0f, 0.0f, 0.0f}; // Wander: the box
  float halfExtent[3] = {0.0f, 0.0f, 0.0f};
  unsigned random = 1;                  // Wander: the next number of the sandbox's own sequence (the same in every run)
  int jumps = 0;                        // CHARACTER_CMD_JUMP calls (recorded; the sandbox does not move the character up)
};

namespace Pathfinding
{
  // the CharacterPathUpdateType values
  enum
  {
    PU_SLOWDOWN_DISTANCE_REACHED = 0, PU_GOAL_REACHED = 1, PU_FAILURE_INVALID_START = 2, PU_FAILURE_INVALID_GOAL = 3,
    PU_FAILURE_UNREACHABLE = 4, PU_FAILURE_TARGET_GONE = 5, PU_FAILURE_NO_VALID_DESTINATION = 6, PU_EVADE_HIDDEN = 7,
    PU_EVADE_SPOTTED = 8, PU_FAILURE_NO_NAVMESH = 9, PU_FAILURE_DYNAMIC_PATHFINDING_DISABLED = 10, PU_FAILURE_PARCEL_UNREACHABLE = 11, PU_FAILURE_OTHER = 1000000
  };

  constexpr float REGION_SIZE = 256.0f;

  // the position is inside the region the object stands in
  bool insideRegion(const float p[3]);

  // llCreateCharacter and llUpdateCharacter options: pairs of a CHARACTER_* constant and a value. A value outside its range is
  // cut to it. Returns an empty string when the list is fine, else a plain text and the character is left as it was.
  QString applyCharacterOptions(CharacterState& c, const std::vector<Value>& options);
  // llNavigateTo, llPatrolPoints, llPursue, llWanderWithin option lists; error text as above
  QString applyNavigateOptions(CharacterState& c, const std::vector<Value>& options);
  QString applyPatrolOptions(CharacterState& c, const std::vector<Value>& options);
  QString applyPursueOptions(CharacterState& c, const std::vector<Value>& options);
  QString applyWanderOptions(CharacterState& c, const std::vector<Value>& options);
  // a list of GCNP_* or CHARACTER_TYPE options of llGetClosestNavPoint and llGetStaticPath
  QString checkNavPointOptions(const std::vector<Value>& options, double* radius, bool pairsOnly = false);
  QString checkStaticPathOptions(const std::vector<Value>& options);

  // llGetClosestNavPoint: the sandbox's navmesh is the whole flat region, so the closest point is the position cut into the
  // region (on the ground when the position is below it). Empty when it is farther away than the radius.
  bool closestNavPoint(const float point[3], float ground, double radius, float out[3]);

  // what a "step" input of dt seconds does to the character at position pos (changed in place). The lookup answers a position
  // for a key (false: no such avatar or object). events are the path_update types to raise, in order.
  struct Outcome
  {
    std::vector<int> events;
    float velocity[3] = {0.0f, 0.0f, 0.0f};
    QString note;                       // for the log: what the character does
  };
  using Lookup = std::function<bool(const QString& key, float pos[3])>;
  Outcome step(CharacterState& c, float pos[3], double dt, const Lookup& lookup);

  const char* modeName(CharacterState::Mode mode);
}

}   // namespace lsl

#endif
