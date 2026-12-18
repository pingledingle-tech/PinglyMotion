/*
 * PinglyMotion Script Lab - LSL interpreter: helpers for reads and state of the object itself and the prim rules
 *
 * Part of builtins_internal.h, which includes it after its own helpers; include builtins_internal.h,
 * not this file. Only for the builtins_*.cpp files.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_BUILTINS_DETAIL_OBJECTS_H
#define LSL_BUILTINS_DETAIL_OBJECTS_H

namespace lsl
{

namespace builtin_detail
{

// ---- cheap reads and state of the object itself (gap list 2, step 2)


// a link number as llGetLinkKey and llGetLinkName read it: a prim (prim > 0; LINK_THIS, 1 the root, 0 only in a
// single prim nobody sits on) or an avatar sitting on the object (sitter >= 0; numbered after the prims, in the order
// they sat, as in Second Life); neither: an invalid link
struct LinkTarget { int prim = 0; int sitter = -1; };
inline LinkTarget linkTarget(World& w, int link)
{
  LinkTarget t;
  const int count = qMax(1, w.numberOfPrims());
  if (link == LINK_THIS) t.prim = qMax(1, w.linkNumber());
  else if (link == 0) { if (count == 1 && w.sitterCount() == 0) t.prim = 1; }
  else if (link >= 1 && link <= count) t.prim = link;
  else if (link > count && link <= count + w.sitterCount()) t.sitter = link - count - 1;
  return t;
}

// llGetUsername: the legacy name in lower case with a dot ("Ann Smith" gives "ann.smith"), without the last name Resident
inline QString usernameOf(const QString& name)
{
  QStringList parts = name.trimmed().split(' ', Qt::SkipEmptyParts);
  if (parts.size() >= 2 && parts.last().compare("Resident", Qt::CaseInsensitive) == 0) parts.removeLast();
  return parts.join('.').toLower();
}

// llGetDisplayName: the display name of a new account is its name without the last name Resident ("Ann Smith" stays,
// "Ann Resident" gives "Ann"); the sandbox has no way to change it
inline QString displayNameOf(const QString& name)
{
  QStringList parts = name.trimmed().split(' ', Qt::SkipEmptyParts);
  if (parts.size() >= 2 && parts.last().compare("Resident", Qt::CaseInsensitive) == 0) parts.removeLast();
  return parts.join(' ');
}

// llGetEnv: the canned answer for a key of the Second Life wiki's list; "" for any other key.
// Values are the wiki's examples or defaults where it gives one, the sandbox's own choice where it does not.
inline QString envValue(const QString& key, const RegionSettings& r, double now)
{
  static const QHash<QString, QString> fixed = {
    {"agent_reserved", "0"}, {"region_idle", "0"}, {"region_cpu_ratio", "1"},
    {"region_object_bonus", "1.0"}, {"region_product_sku", "0"}, {"region_rating", "PG"}, {"dynamic_pathfinding", "enabled"},
    {"simulator_hostname", "sandbox.invalid"},
    {"whisper_range", "10"}, {"chat_range", "20"}, {"shout_range", "100"}, {"death_action", "0"},
    {"invulnerability_time", "0.0"}, {"damage_throttle", "0.0"}, {"health_regen_rate", QString::number(SharedState::HEALTH_REGEN_RATE)}, {"damage_limit", "0"},
    {"allow_damage_adjust", "1"}, {"restrict_combat_log", "1"}, {"restore_health", SharedState::RESTORE_HEALTH ? "1" : "0"}};
  // the region's channel, version and land kind (RegionSettings, the "region" option)
  if (key == "agent_limit" || key == "agent_unreserved") return QString::number(r.agentLimit);
  if (key == "agent_limit_max") return QString::number(r.agentLimitMax);
  if (key == "estate_id") return QString::number(r.estateId);
  if (key == "estate_name") return r.estateName;
  if (key == "region_max_prims") return QString::number(r.maxPrims);
  if (key == "region_product_name") return r.productName;
  if (key == "sim_channel") return r.simChannel;
  if (key == "sim_version") return r.simVersion;
  if (key == "region_start_time") return QString::number(r.unixStart);
  if (key == "frame_number") return QString::number(qint64(std::floor(now * 45.0)) + 1);   // 45 frames a second
  return fixed.value(key);
}


// one value of llGetObjectDetails for an object or an avatar; OBJECT_UNKNOWN_DETAIL (-1) for a flag the sandbox does
// not know (50 to 56 give canned values; 53 and 54 give five integers and are made in llGetObjectDetails)
// made: when every sandbox object was made, the start of the run (gap list 2, step 3: the region's start time)
inline Value objectDetail(const ObjectDetails& d, int flag, const QString& made)
{
  const QString NULL_KEY = "00000000-0000-0000-0000-000000000000";
  const bool av = d.avatar;
  auto vec = [](const float* v) { return Value::vector(v[0], v[1], v[2]); };
  switch (flag)
  {
    case 1: return Value::string(d.name);                                            // OBJECT_NAME
    case 2: return Value::string(av ? QString() : d.description);                    // OBJECT_DESC
    case 3: return vec(d.position);                                                  // OBJECT_POS
    case 4: return Value::rotation(d.rotation[0], d.rotation[1], d.rotation[2], d.rotation[3]);   // OBJECT_ROT
    case 5: return vec(d.velocity);                                                  // OBJECT_VELOCITY
    case 6: return Value::key(av ? d.key : d.owner);                                 // OBJECT_OWNER
    case 7: return Value::key(av ? NULL_KEY : QString(World::GROUP_KEY));            // OBJECT_GROUP
    case 8: return Value::key(av ? NULL_KEY : (d.creator.isEmpty() ? d.owner : d.creator));   // OBJECT_CREATOR: "creator", else the owner
    case 9: return Value::integer(d.runningScripts);                                 // OBJECT_RUNNING_SCRIPT_COUNT
    case 10: return Value::integer(d.totalScripts);                                  // OBJECT_TOTAL_SCRIPT_COUNT
    case 11: return Value::integer(d.runningScripts * 65536);                        // OBJECT_SCRIPT_MEMORY: 64 KB per running Mono script
    case 12: return Value::number(float(d.scriptTime));                              // OBJECT_SCRIPT_TIME (sltiming.h)
    case 13: return Value::integer(av ? 0 : d.prims);                                // OBJECT_PRIM_EQUIVALENCE
    case 14: case 15: case 16: return Value::number(av ? 0.0f : float(d.prims));     // OBJECT_SERVER_COST, _STREAMING_COST, _PHYSICS_COST
    case 17: return Value::number(0.0f);                                             // OBJECT_CHARACTER_TIME
    case 18: return Value::key(av && !d.sitRoot.isEmpty() ? d.sitRoot : d.key);      // OBJECT_ROOT
    case 19: return Value::integer(av ? 0 : d.attached);                             // OBJECT_ATTACHED_POINT
    case 20: return Value::integer(av ? 1 : (d.character ? 2 : (d.attached > 0 ? -1 : 0)));   // OBJECT_PATHFINDING_TYPE: OPT_AVATAR, OPT_CHARACTER, OPT_OTHER, OPT_LEGACY_LINKSET
    case 21: return Value::integer(av || d.attached > 0 ? 0 : d.physics);            // OBJECT_PHYSICS
    case 22: return Value::integer(av || d.attached > 0 ? 0 : d.phantom);            // OBJECT_PHANTOM
    case 23: return Value::integer(av ? 0 : d.tempOnRez);                            // OBJECT_TEMP_ON_REZ
    case 24: return Value::integer(av ? -1 : 0);                                     // OBJECT_RENDER_WEIGHT: an avatar's is unknown
    case 25: return Value::number(0.0f);                                             // OBJECT_HOVER_HEIGHT
    case 26: return Value::number(av ? 0.0f : -1.0f);                                // OBJECT_BODY_SHAPE_TYPE
    case 27: return Value::key(NULL_KEY);                                            // OBJECT_LAST_OWNER_ID: never transferred
    case 28: return Value::integer(0);                                               // OBJECT_CLICK_ACTION: CLICK_ACTION_NONE
    case 29: return Value::vector(0.0f, 0.0f, 0.0f);                                 // OBJECT_OMEGA
    case 30: return Value::integer(av ? 0 : d.prims);                                // OBJECT_PRIM_COUNT
    case 31: return Value::integer(av ? 0 : d.inventoryItems);                       // OBJECT_TOTAL_INVENTORY_COUNT
    case 32: return Value::key(av ? NULL_KEY : (d.rezzer.isEmpty() ? d.owner : d.rezzer));   // OBJECT_REZZER_KEY: the rezzing object, else the owner
    case 33: return Value::string(QString());                                        // OBJECT_GROUP_TAG
    case 34: return Value::integer(0);                                               // OBJECT_TEMP_ATTACHED
    case 35: return Value::integer(av ? qMax(0, 38 - d.attached) : 0);               // OBJECT_ATTACHED_SLOTS_AVAILABLE (38 slots)
    case 36: return Value::string(av ? QString() : made);     // OBJECT_CREATION_TIME
    case 37: return Value::integer(0);                                               // OBJECT_SELECT_COUNT
    case 38: return Value::integer(av ? 0 : d.sitters);                              // OBJECT_SIT_COUNT
    case 39: return Value::integer(0);                                               // OBJECT_ANIMATED_COUNT
    case 40: return Value::integer(av ? 1 : 0);                                      // OBJECT_ANIMATED_SLOTS_AVAILABLE
    case 41: return Value::integer(av ? 0 : -1);                                     // OBJECT_ACCOUNT_LEVEL
    case 42: return Value::integer(3);                                               // OBJECT_MATERIAL: PRIM_MATERIAL_WOOD
    case 43: return Value::number(av ? 0.0f : d.mass);                               // OBJECT_MASS
    case 44: return Value::string(d.text);                                           // OBJECT_TEXT
    case 45: return Value::string(av ? QString() : made);     // OBJECT_REZ_TIME
    case 46: return Value::integer(av ? 0 : (d.prims > 1 || d.sitters > 0 ? 1 : 0)); // OBJECT_LINK_NUMBER of the root prim
    case 47: return av ? Value::vector(0.0f, 0.0f, 0.0f) : vec(d.scale);             // OBJECT_SCALE
    case 48: return av ? Value::vector(0.0f, 0.0f, 0.0f) : vec(d.textColor);         // OBJECT_TEXT_COLOR
    case 49: return Value::number(av ? 0.0f : d.textAlpha);                          // OBJECT_TEXT_ALPHA
    case 50: return Value::number(d.health);                                         // OBJECT_HEALTH: PRIM_HEALTH (an avatar: its health)
    case 51: return Value::number(0.0f);                                             // OBJECT_DAMAGE: collision damage output
    case 52: return Value::integer(0);                                               // OBJECT_DAMAGE_TYPE: DAMAGE_TYPE_GENERIC
    case 55: return Value::integer(0);                                               // OBJECT_LOCKED
    case 56: return Value::integer(0);                                               // OBJECT_VOLUME_DETECT: llVolumeDetect is record only
    default: return Value::integer(-1);                                              // OBJECT_UNKNOWN_DETAIL
  }
}

struct RuleResult
{
  QString unsupported;   // a rule the sandbox does not run yet: the script stops with this
  QString problem;       // a malformed rule: a debug line, and the rest of the list is skipped (as Second Life does)
};

// llSetPrimitiveParams and its link forms. The rules apply to every prim of links.
inline RuleResult applyRules(World& w, double now, const QString& function, const std::vector<Value>& given, std::vector<int> links)
{
  RuleResult result;
  // Second Life takes an integer where a rule wants a float (OpenCollar writes [PRIM_TEXT, "", ZERO_VECTOR, 0]), so have() turns
  // such an integer into a float in this copy
  std::vector<Value> rules = given;
  size_t i = 0;
  const size_t n = rules.size();
  auto bad = [&](const QString& rule, const QString& what)
  {
    result.problem = QString("%1: bad %2 rule at list position %3: %4").arg(function, rule).arg(int(i)).arg(what);
  };
  auto have = [&](size_t at, Type t)
  {
    if (at < n && t == Type::Float && rules[at].type == Type::Integer) rules[at] = Value::number(float(rules[at].i));
    return at < n && rules[at].type == t;
  };
  while (i < n && result.problem.isEmpty() && result.unsupported.isEmpty())
  {
    if (rules[i].type != Type::Integer) { bad("primitive", "a rule starts with a PRIM_* integer"); break; }
    const int rule = rules[i].i;
    size_t used = 1;
    switch (rule)
    {
      case PRIM_LINK_TARGET:
        if (!have(i + 1, Type::Integer)) { bad("PRIM_LINK_TARGET", "needs a link number"); break; }
        links = primLinks(w, rules[i + 1].i);
        used = 2;
        break;
      case PRIM_POSITION:
      case PRIM_POS_LOCAL:
      case PRIM_SIZE:
        if (!have(i + 1, Type::Vector)) { bad(rule == PRIM_SIZE ? "PRIM_SIZE" : "PRIM_POSITION", "needs a vector"); break; }
        for (int link : links)
        {
          if (rule == PRIM_SIZE)
          {
            PrimState& p = primOf(w, link);
            for (int k = 0; k < 3; ++k) p.size[k] = qBound(0.01f, rules[i + 1].f[k], 64.0f);
            if (link <= 1) w.setScale(p.size);   // the root prim's size is what llGetScale answers
            logPrim(w, now, "size", link, QJsonObject{{"size", vecJson(p.size)}});
          }
          else movePrim(w, now, link, rules[i + 1].f, rule == PRIM_POS_LOCAL);
        }
        used = 2;
        break;
      case PRIM_ROTATION:
      case PRIM_ROT_LOCAL:
        if (!have(i + 1, Type::Rotation)) { bad("PRIM_ROTATION", "needs a rotation"); break; }
        for (int link : links) rotatePrim(w, now, link, quatOf(rules[i + 1]), rule == PRIM_ROT_LOCAL);
        used = 2;
        break;
      case PRIM_COLOR:
        if (!have(i + 1, Type::Integer) || !have(i + 2, Type::Vector) || !have(i + 3, Type::Float)) { bad("PRIM_COLOR", "needs face, color vector and alpha float"); break; }
        for (int link : links)
        {
          setPrimColor(w, now, link, rules[i + 1].i, rules[i + 2].f, true, rules[i + 3].f[0], true);
        }
        used = 4;
        break;
      case PRIM_TEXTURE:
        if (!have(i + 1, Type::Integer) || !(have(i + 2, Type::String) || have(i + 2, Type::Key)) || !have(i + 3, Type::Vector) || !have(i + 4, Type::Vector) || !have(i + 5, Type::Float))
        { bad("PRIM_TEXTURE", "needs face, texture, repeats vector, offsets vector and rotation float"); break; }
        for (int link : links)
        {
          const float repeats[2] = {rules[i + 3].f[0], rules[i + 3].f[1]};
          const float offsets[2] = {rules[i + 4].f[0], rules[i + 4].f[1]};
          setPrimTexture(w, now, link, rules[i + 1].i, rules[i + 2].s, repeats, offsets, rules[i + 5].f[0], true);
        }
        used = 6;
        break;
      case PRIM_TEXT:
        if (!have(i + 1, Type::String) || !have(i + 2, Type::Vector) || !have(i + 3, Type::Float)) { bad("PRIM_TEXT", "needs text, color vector and alpha float"); break; }
        for (int link : links) setPrimText(w, now, link, rules[i + 1].s, rules[i + 2].f, rules[i + 3].f[0]);
        used = 4;
        break;
      case PRIM_NAME:
      case PRIM_DESC:
        if (!have(i + 1, Type::String)) { bad(rule == PRIM_NAME ? "PRIM_NAME" : "PRIM_DESC", "needs a string"); break; }
        for (int link : links)
        {
          const QString text = rules[i + 1].s.left(rule == PRIM_NAME ? 63 : 127);
          if (link <= 1) { if (rule == PRIM_NAME) w.setObjectName(text); else w.setObjectDesc(text); }
          else if (rule == PRIM_NAME) primOf(w, link).name = text;
          else primOf(w, link).description = text;
          logPrim(w, now, rule == PRIM_NAME ? "name" : "description", link, QJsonObject{{"text", World::clip(text)}});
        }
        used = 2;
        break;
      case PRIM_FULLBRIGHT:
        if (!have(i + 1, Type::Integer) || !have(i + 2, Type::Integer)) { bad("PRIM_FULLBRIGHT", "needs face and an integer"); break; }
        for (int link : links)
        {
          for (int f : facesOf(primOf(w, link), rules[i + 1].i)) primOf(w, link).faces[f].fullbright = rules[i + 2].i != 0 ? 1 : 0;
          logPrim(w, now, "fullbright", link, QJsonObject{{"face", rules[i + 1].i}, {"value", rules[i + 2].i != 0}});
        }
        used = 3;
        break;
      case PRIM_GLOW:
        if (!have(i + 1, Type::Integer) || !have(i + 2, Type::Float)) { bad("PRIM_GLOW", "needs face and a float"); break; }
        for (int link : links)
        {
          for (int f : facesOf(primOf(w, link), rules[i + 1].i)) primOf(w, link).faces[f].glow = qBound(0.0f, rules[i + 2].f[0], 1.0f);
          logPrim(w, now, "glow", link, QJsonObject{{"face", rules[i + 1].i}, {"value", rnd5(qBound(0.0f, rules[i + 2].f[0], 1.0f))}});
        }
        used = 3;
        break;
      case PRIM_PHYSICS:
      case PRIM_PHANTOM:
      case PRIM_TEMP_ON_REZ:
        if (!have(i + 1, Type::Integer)) { bad("PRIM_PHYSICS", "needs an integer"); break; }
        for (int link : links)
        {
          PrimState& p = primOf(w, link);
          int& field = rule == PRIM_PHYSICS ? p.physics : (rule == PRIM_PHANTOM ? p.phantom : p.tempOnRez);
          field = rules[i + 1].i != 0 ? 1 : 0;
          logPrim(w, now, rule == PRIM_PHYSICS ? "physics" : (rule == PRIM_PHANTOM ? "phantom" : "temp_on_rez"), link, QJsonObject{{"value", rules[i + 1].i != 0}});
        }
        used = 2;
        break;
      case PRIM_TYPE:
      {
        // WP-10 B2: on a mesh prim Second Life ignores PRIM_TYPE without a word (the wiki); changing the shape of a box
        // is still not simulated and stops the script below. The values after the type: 6 for a box, cylinder or prism,
        // 5 for a sphere, 11 for a torus, tube or ring, 2 for a sculpt (map and sculpt type)
        bool allMesh = !links.empty();
        for (int link : links) if (!primOf(w, link).mesh) allMesh = false;
        if (allMesh)
        {
          if (!have(i + 1, Type::Integer)) { bad("PRIM_TYPE", "needs a PRIM_TYPE_* integer"); break; }
          const int type = rules[i + 1].i;
          const int values = type >= 0 && type <= 2 ? 6 : (type == 3 ? 5 : (type >= 4 && type <= 6 ? 11 : (type == 7 ? 2 : -1)));
          if (values < 0) { bad("PRIM_TYPE", "the type is not a PRIM_TYPE_* number"); break; }
          if (i + 2 + size_t(values) > n) { bad("PRIM_TYPE", "the list ends before the values of the shape"); break; }
          for (int link : links) logPrim(w, now, "type_ignored", link, QJsonObject{{"type", type}, {"note", "A mesh prim keeps its shape."}});
          used = 2 + size_t(values);
          break;
        }
      }
      [[fallthrough]];
      default:
      {
        if (rule != 9)
        {
          const int took = applyAppearanceRule(w, now, function, rules, i, links, have, result.problem);
          if (took > 0) { used = size_t(took); break; }
          if (took == 0) break;
        }
        const char* name = ruleName(rule);
        result.unsupported = QString("%1 in %2 is not supported yet in the Script Lab sandbox, so the script was stopped here.")
                               .arg(name ? QString::fromLatin1(name) : QString("The primitive rule %1").arg(rule), function);
        break;
      }
    }
    if (!result.problem.isEmpty() || !result.unsupported.isEmpty()) break;
    i += used;
  }
  return result;
}

// llGetLinkPrimitiveParams: the rules the sandbox keeps state for
inline RuleResult readRules(World& w, const QString& function, const std::vector<Value>& rules, int link, std::vector<Value>& out)
{
  RuleResult result;
  if (link < 1) return result;
  size_t i = 0;
  const size_t n = rules.size();
  auto vec = [](const float* v) { return Value::vector(v[0], v[1], v[2]); };
  while (i < n && result.problem.isEmpty() && result.unsupported.isEmpty())
  {
    if (rules[i].type != Type::Integer) { result.problem = function + ": a rule starts with a PRIM_* integer"; break; }
    const int rule = rules[i].i;
    size_t used = 1;
    const PrimState& p = primOf(w, link);
    auto needFace = [&]() -> bool
    {
      if (i + 1 < n && rules[i + 1].type == Type::Integer) { used = 2; return true; }
      result.problem = QString("%1: the rule at list position %2 needs a face number").arg(function).arg(int(i));
      return false;
    };
    switch (rule)
    {
      case PRIM_NAME: out.push_back(Value::string(link <= 1 ? w.objectName() : p.name)); break;
      case PRIM_DESC: out.push_back(Value::string(link <= 1 ? w.objectDesc() : p.description)); break;
      case PRIM_POSITION: { float pos[3]; primWorldPosition(w, link, pos); out.push_back(vec(pos)); break; }
      case PRIM_POS_LOCAL:
      {
        float pos[3];
        if (link <= 1 && w.attachPoint() == 0) w.position(pos); else for (int k = 0; k < 3; ++k) pos[k] = p.position[k];
        out.push_back(vec(pos));
        break;
      }
      case PRIM_SIZE:
      {
        float size[3];
        if (link <= 1) w.scale(size); else for (int k = 0; k < 3; ++k) size[k] = p.size[k];
        out.push_back(vec(size));
        break;
      }
      case PRIM_ROTATION: out.push_back(rotationOf(primRotation(w, link, false))); break;
      case PRIM_ROT_LOCAL: out.push_back(rotationOf(primRotation(w, link, true))); break;
      case PRIM_TEXT:
        out.push_back(Value::string(p.text));
        out.push_back(vec(p.textColor));
        out.push_back(Value::number(p.textAlpha));
        break;
      case PRIM_PHYSICS: out.push_back(Value::integer(p.physics)); break;
      case PRIM_TYPE:
        if (p.mesh)
        {
          // WP-10 B2: a mesh prim is PRIM_TYPE_SCULPT (7) with the sculpt type PRIM_SCULPT_TYPE_MESH (5); the map is the
          // mesh asset's key, which Second Life gives only to an owner with full permissions (the sandbox has no asset: NULL_KEY)
          out.push_back(Value::integer(7));
          out.push_back(Value::key("00000000-0000-0000-0000-000000000000"));
          out.push_back(Value::integer(5));
          break;
        }
        // every other sandbox prim is a plain box (PRIM_TYPE_BOX 0): the shape of a new box in Second Life, read only (setting
        // PRIM_TYPE is not supported); the order is the wiki's: type, hole shape, cut, hollow, twist, top size, top shear
        out.push_back(Value::integer(0));
        out.push_back(Value::integer(0));
        out.push_back(Value::vector(0.0f, 1.0f, 0.0f));
        out.push_back(Value::number(0.0f));
        out.push_back(Value::vector(0.0f, 0.0f, 0.0f));
        out.push_back(Value::vector(1.0f, 1.0f, 0.0f));
        out.push_back(Value::vector(0.0f, 0.0f, 0.0f));
        break;
      case PRIM_PHANTOM: out.push_back(Value::integer(p.phantom)); break;
      case PRIM_TEMP_ON_REZ: out.push_back(Value::integer(p.tempOnRez)); break;
      case PRIM_COLOR:
        if (!needFace()) break;
        for (int f : facesOf(p, rules[i + 1].i)) { out.push_back(vec(p.faces[f].color)); out.push_back(Value::number(p.faces[f].alpha)); }
        break;
      case PRIM_TEXTURE:
        if (!needFace()) break;
        for (int f : facesOf(p, rules[i + 1].i))
        {
          out.push_back(Value::string(p.faces[f].texture));
          out.push_back(Value::vector(p.faces[f].repeats[0], p.faces[f].repeats[1], 0.0f));
          out.push_back(Value::vector(p.faces[f].offsets[0], p.faces[f].offsets[1], 0.0f));
          out.push_back(Value::number(p.faces[f].rotation));
        }
        break;
      case PRIM_FULLBRIGHT:
        if (!needFace()) break;
        for (int f : facesOf(p, rules[i + 1].i)) out.push_back(Value::integer(p.faces[f].fullbright));
        break;
      case PRIM_GLOW:
        if (!needFace()) break;
        for (int f : facesOf(p, rules[i + 1].i)) out.push_back(Value::number(p.faces[f].glow));
        break;
      default:
      {
        const int took = readAppearanceRule(w, function, rules, i, link, out, result.problem);
        if (took > 0) { used = size_t(took); break; }
        if (took == 0) break;
        const char* name = ruleName(rule);
        result.unsupported = QString("%1 in %2 is not supported yet in the Script Lab sandbox, so the script was stopped here.")
                               .arg(name ? QString::fromLatin1(name) : QString("The primitive rule %1").arg(rule), function);
        break;
      }
    }
    if (!result.problem.isEmpty() || !result.unsupported.isEmpty()) break;
    i += used;
  }
  return result;
}

} // namespace builtin_detail

} // namespace lsl

#endif
