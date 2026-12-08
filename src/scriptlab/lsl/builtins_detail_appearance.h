/*
 * PinglyMotion Script Lab - LSL interpreter: the appearance and other prim rules of llSetPrimitiveParams and
 * llGetPrimitiveParams that keep state only (shine and bump, normal and specular maps, alpha mode, glTF overrides,
 * render material, point light, projector, reflection probe, flexible, omega, slice, material, physics shape,
 * click action, sit target and sit flags, damage, health and collision sound)
 *
 * Part of builtins_internal.h, which includes it after builtins_detail_prims.h; include builtins_internal.h,
 * not this file. Only for the builtins_*.cpp files.
 *
 * Nothing here is drawn: a script sets a value, reads it back, and every change is a "prim" log entry. The
 * parameter lists, ranges and the answers for a face without a material follow the Second Life wiki pages of each
 * PRIM_* constant and Linden Lab's lsl-definitions; values the wiki does not give are marked "not measured".
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_BUILTINS_DETAIL_APPEARANCE_H
#define LSL_BUILTINS_DETAIL_APPEARANCE_H

namespace lsl
{

namespace builtin_detail
{

enum
{
  PRIM_MATERIAL = 2, PRIM_BUMP_SHINY = 19, PRIM_FLEXIBLE = 21, PRIM_TEXGEN = 22, PRIM_POINT_LIGHT = 23, PRIM_CAST_SHADOWS = 24,
  PRIM_PHYSICS_SHAPE_TYPE = 30, PRIM_OMEGA = 32, PRIM_SLICE = 35, PRIM_SPECULAR = 36, PRIM_NORMAL = 37, PRIM_ALPHA_MODE = 38,
  PRIM_ALLOW_UNSIT = 39, PRIM_SCRIPTED_SIT_ONLY = 40, PRIM_SIT_TARGET = 41, PRIM_PROJECTOR = 42, PRIM_CLICK_ACTION = 43,
  PRIM_REFLECTION_PROBE = 44, PRIM_GLTF_NORMAL = 45, PRIM_GLTF_EMISSIVE = 46, PRIM_GLTF_METALLIC_ROUGHNESS = 47,
  PRIM_GLTF_BASE_COLOR = 48, PRIM_RENDER_MATERIAL = 49, PRIM_SIT_FLAGS = 50, PRIM_DAMAGE = 51, PRIM_HEALTH = 52,
  PRIM_COLLISION_SOUND = 53
};

// the sit flags a script can set (SIT_FLAG_ALLOW_UNSIT 2, _SCRIPTED_ONLY 4, _NO_COLLIDE 16, _NO_DAMAGE 32); bit 1 follows the sit target
constexpr int SIT_FLAGS_SETTABLE = 0x36;

// the name of a PRIM_* rule, for the messages
inline const char* ruleName(int rule)
{
  switch (rule)
  {
    case PRIM_MATERIAL: return "PRIM_MATERIAL";
    case 9: return "PRIM_TYPE";
    case PRIM_BUMP_SHINY: return "PRIM_BUMP_SHINY";
    case PRIM_FLEXIBLE: return "PRIM_FLEXIBLE";
    case PRIM_TEXGEN: return "PRIM_TEXGEN";
    case PRIM_POINT_LIGHT: return "PRIM_POINT_LIGHT";
    case PRIM_CAST_SHADOWS: return "PRIM_CAST_SHADOWS";
    case PRIM_PHYSICS_SHAPE_TYPE: return "PRIM_PHYSICS_SHAPE_TYPE";
    case PRIM_OMEGA: return "PRIM_OMEGA";
    case PRIM_SLICE: return "PRIM_SLICE";
    case PRIM_SPECULAR: return "PRIM_SPECULAR";
    case PRIM_NORMAL: return "PRIM_NORMAL";
    case PRIM_ALPHA_MODE: return "PRIM_ALPHA_MODE";
    case PRIM_ALLOW_UNSIT: return "PRIM_ALLOW_UNSIT";
    case PRIM_SCRIPTED_SIT_ONLY: return "PRIM_SCRIPTED_SIT_ONLY";
    case PRIM_SIT_TARGET: return "PRIM_SIT_TARGET";
    case PRIM_PROJECTOR: return "PRIM_PROJECTOR";
    case PRIM_CLICK_ACTION: return "PRIM_CLICK_ACTION";
    case PRIM_REFLECTION_PROBE: return "PRIM_REFLECTION_PROBE";
    case PRIM_GLTF_NORMAL: return "PRIM_GLTF_NORMAL";
    case PRIM_GLTF_EMISSIVE: return "PRIM_GLTF_EMISSIVE";
    case PRIM_GLTF_METALLIC_ROUGHNESS: return "PRIM_GLTF_METALLIC_ROUGHNESS";
    case PRIM_GLTF_BASE_COLOR: return "PRIM_GLTF_BASE_COLOR";
    case PRIM_RENDER_MATERIAL: return "PRIM_RENDER_MATERIAL";
    case PRIM_SIT_FLAGS: return "PRIM_SIT_FLAGS";
    case PRIM_DAMAGE: return "PRIM_DAMAGE";
    case PRIM_HEALTH: return "PRIM_HEALTH";
    case PRIM_COLLISION_SOUND: return "PRIM_COLLISION_SOUND";
    default: return nullptr;
  }
}

inline QString nullKeyText() { return QStringLiteral("00000000-0000-0000-0000-000000000000"); }

// the values after the face of each glTF override rule: s string (texture), v vector, f float, i integer
inline const char* gltfShape(int rule)
{
  switch (rule)
  {
    case PRIM_GLTF_NORMAL: return "svvf";                    // texture, repeats, offsets, rotation
    case PRIM_GLTF_EMISSIVE: return "svvfv";                 // ... and the emissive tint
    case PRIM_GLTF_METALLIC_ROUGHNESS: return "svvfff";      // ... metallic factor, roughness factor
    case PRIM_GLTF_BASE_COLOR: return "svvfvfifi";           // ... tint, alpha, alpha mode, mask cutoff, double sided
    default: return "";
  }
}

inline QJsonArray& gltfSlots(FaceState& f, int rule)
{
  switch (rule)
  {
    case PRIM_GLTF_NORMAL: return f.gltfNormal;
    case PRIM_GLTF_EMISSIVE: return f.gltfEmissive;
    case PRIM_GLTF_METALLIC_ROUGHNESS: return f.gltfMetallicRoughness;
    default: return f.gltfBaseColor;
  }
}

// one glTF value as kept on the face: null is "no override" (a script reads "")
inline QJsonValue gltfStore(QChar shape, const Value& v)
{
  if (v.type == Type::String && v.s.isEmpty() && shape != 's') return QJsonValue();
  switch (shape.toLatin1())
  {
    case 's': return v.s.isEmpty() ? QJsonValue() : QJsonValue(v.s);
    case 'i': return v.i;
    case 'f': return double(v.f[0]);
    default: return QJsonArray{double(v.f[0]), double(v.f[1]), double(v.f[2])};
  }
}

inline Value gltfRead(QChar shape, const QJsonValue& j)
{
  if (j.isNull() || j.isUndefined()) return Value::string(QString());
  switch (shape.toLatin1())
  {
    case 's': return Value::string(j.toString());
    case 'i': return Value::integer(j.toInt());
    case 'f': return Value::number(float(j.toDouble()));
    default:
    {
      const QJsonArray a = j.toArray();
      return Value::vector(float(a.at(0).toDouble()), float(a.at(1).toDouble()), float(a.at(2).toDouble()));
    }
  }
}

// the ranges of the wiki pages; a value outside is brought to the nearest end (Second Life's clamping is not measured)
inline float clampTo(float v, float lo, float hi) { return !(v > lo) ? lo : (v > hi ? hi : v); }

// a material inventory item (type 57) by name or key, as llSetRenderMaterial finds it; empty when none
inline QString materialKey(World& w, const QString& nameOrKey, bool& known)
{
  known = true;
  if (nameOrKey.isEmpty() || nameOrKey == nullKeyText()) return QString();
  if (const InventoryItem* item = w.inventory().find(nameOrKey); item && item->type == 57) return item->key;
  for (const InventoryItem& i : w.inventory().items())
    if (i.type == 57 && i.key.compare(nameOrKey, Qt::CaseInsensitive) == 0) return i.key;
  static const QRegularExpression uuid("^[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}$");
  if (uuid.match(nameOrKey).hasMatch()) return nameOrKey.toLower();
  known = false;
  return QString();
}

// The appearance rules of llSetPrimitiveParams. rules is the copy applyRules works on, i the place of the rule; have()
// checks a value's type (and turns an integer into a float where a float belongs). Answers how many list entries the
// rule used, 0 after a malformed rule (problem is then set), or -1 for a rule this file does not handle.
template <typename Have>
inline int applyAppearanceRule(World& w, double now, const QString& function, std::vector<Value>& rules, size_t i,
                               const std::vector<int>& links, Have have, QString& problem)
{
  const int rule = rules[i].i;
  const size_t n = rules.size();
  auto bad = [&](const char* name, const QString& what)
  {
    problem = QString("%1: bad %2 rule at list position %3: %4").arg(function, QString::fromLatin1(name)).arg(int(i)).arg(what);
    return 0;
  };
  auto isText = [&](size_t at) { return have(at, Type::String) || have(at, Type::Key); };
  auto f = [&](size_t at) { return rules[at].f[0]; };
  switch (rule)
  {
    case PRIM_BUMP_SHINY:
    {
      if (!have(i + 1, Type::Integer) || !have(i + 2, Type::Integer) || !have(i + 3, Type::Integer)) return bad("PRIM_BUMP_SHINY", "needs face, shiny and bump integers");
      // the texture entry keeps shine in two bits and bump in five
      const int shiny = rules[i + 2].i & 3, bump = rules[i + 3].i & 31;
      for (int link : links)
      {
        for (int face : facesOf(primOf(w, link), rules[i + 1].i)) { primOf(w, link).faces[face].shiny = shiny; primOf(w, link).faces[face].bump = bump; }
        logPrim(w, now, "bump_shiny", link, QJsonObject{{"face", rules[i + 1].i}, {"shiny", shiny}, {"bump", bump}});
      }
      return 4;
    }
    case PRIM_TEXGEN:
    {
      if (!have(i + 1, Type::Integer) || !have(i + 2, Type::Integer)) return bad("PRIM_TEXGEN", "needs face and mode integers");
      const int mode = rules[i + 2].i & 3;   // two bits in the texture entry; 0 default, 1 planar
      for (int link : links)
      {
        for (int face : facesOf(primOf(w, link), rules[i + 1].i)) primOf(w, link).faces[face].texgen = mode;
        logPrim(w, now, "texgen", link, QJsonObject{{"face", rules[i + 1].i}, {"mode", mode}});
      }
      return 3;
    }
    case PRIM_NORMAL:
    case PRIM_SPECULAR:
    {
      const bool spec = rule == PRIM_SPECULAR;
      const char* name = spec ? "PRIM_SPECULAR" : "PRIM_NORMAL";
      if (!have(i + 1, Type::Integer) || !isText(i + 2) || !have(i + 3, Type::Vector) || !have(i + 4, Type::Vector) || !have(i + 5, Type::Float))
        return bad(name, spec ? "needs face, texture, repeats vector, offsets vector, rotation float, color vector, glossiness and environment integers"
                              : "needs face, texture, repeats vector, offsets vector and rotation float");
      if (spec && (!have(i + 6, Type::Vector) || !have(i + 7, Type::Integer) || !have(i + 8, Type::Integer)))
        return bad(name, "needs face, texture, repeats vector, offsets vector, rotation float, color vector, glossiness and environment integers");
      // NULL_KEY (or an empty text) clears the map: the other values must be given but are not kept
      const QString texture = rules[i + 2].s == nullKeyText() ? QString() : rules[i + 2].s;
      MapState m;
      if (!texture.isEmpty())
      {
        m.texture = texture;
        for (int k = 0; k < 2; ++k) { m.repeats[k] = clampTo(rules[i + 3].f[k], -100.0f, 100.0f); m.offsets[k] = clampTo(rules[i + 4].f[k], 0.0f, 1.0f); }
        m.rotation = f(i + 5);
        if (spec)
        {
          for (int k = 0; k < 3; ++k) m.color[k] = clamp01(rules[i + 6].f[k]);
          m.glossiness = qBound(0, rules[i + 7].i, 255);
          m.environment = qBound(0, rules[i + 8].i, 255);
        }
      }
      for (int link : links)
      {
        for (int face : facesOf(primOf(w, link), rules[i + 1].i)) (spec ? primOf(w, link).faces[face].specular : primOf(w, link).faces[face].normal) = m;
        QJsonObject e{{"face", rules[i + 1].i}, {"texture", texture.isEmpty() ? nullKeyText() : World::clip(texture)}};
        if (!texture.isEmpty())
        {
          e["repeats"] = vecJson(m.repeats, 2);
          e["offsets"] = vecJson(m.offsets, 2);
          e["rotation"] = rnd5(m.rotation);
          if (spec) { e["color"] = vecJson(m.color); e["glossiness"] = m.glossiness; e["environment"] = m.environment; }
        }
        logPrim(w, now, spec ? "specular" : "normal", link, e);
      }
      return spec ? 9 : 6;
    }
    case PRIM_ALPHA_MODE:
    {
      if (!have(i + 1, Type::Integer) || !have(i + 2, Type::Integer) || !have(i + 3, Type::Integer)) return bad("PRIM_ALPHA_MODE", "needs face, alpha mode and mask cutoff integers");
      const int mode = qBound(0, rules[i + 2].i, 3);
      // the cutoff is kept only for PRIM_ALPHA_MODE_MASK (the wiki)
      const int cutoff = mode == 2 ? qBound(0, rules[i + 3].i, 255) : 0;
      for (int link : links)
      {
        for (int face : facesOf(primOf(w, link), rules[i + 1].i)) { primOf(w, link).faces[face].alphaMode = mode; primOf(w, link).faces[face].maskCutoff = cutoff; }
        logPrim(w, now, "alpha_mode", link, QJsonObject{{"face", rules[i + 1].i}, {"mode", mode}, {"cutoff", cutoff}});
      }
      return 4;
    }
    case PRIM_GLTF_NORMAL:
    case PRIM_GLTF_EMISSIVE:
    case PRIM_GLTF_METALLIC_ROUGHNESS:
    case PRIM_GLTF_BASE_COLOR:
    {
      const QString shape = QString::fromLatin1(gltfShape(rule));
      const char* name = ruleName(rule);
      if (!have(i + 1, Type::Integer)) return bad(name, "needs a face");
      // every value may be "" instead: that clears the override (the wiki)
      for (int k = 0; k < shape.size(); ++k)
      {
        const size_t at = i + 2 + size_t(k);
        const QChar t = shape[k];
        const bool empty = at < n && rules[at].type == Type::String && rules[at].s.isEmpty();
        const bool ok = empty || (t == 's' ? isText(at) : have(at, t == 'v' ? Type::Vector : (t == 'f' ? Type::Float : Type::Integer)));
        if (!ok) return bad(name, QString("value %1 after the face has the wrong type (an empty text clears it)").arg(k + 1));
      }
      QJsonArray given;
      for (int k = 0; k < shape.size(); ++k)
      {
        Value v = rules[i + 2 + size_t(k)];
        const QChar t = shape[k];
        if (!(v.type == Type::String && v.s.isEmpty()))
        {
          if (t == 'v' && k <= 2) for (int c = 0; c < 2; ++c) v.f[c] = k == 1 ? clampTo(v.f[c], -10000.0f, 10000.0f) : clampTo(v.f[c], -1.0f, 1.0f);
          else if (t == 'v') for (int c = 0; c < 3; ++c) v.f[c] = qMax(0.0f, v.f[c]);   // a linear colour: not below 0
          else if (t == 'f' && k >= 4) v.f[0] = clamp01(v.f[0]);    // alpha, mask cutoff, metallic and roughness: 0 to 1
          else if (t == 'i' && k == 6) v.i = qBound(0, v.i, 2);       // PRIM_GLTF_ALPHA_MODE_OPAQUE, _BLEND, _MASK
          else if (t == 'i') v.i = v.i != 0 ? 1 : 0;                  // double sided
          if (t == 's' && v.s == nullKeyText()) v.s = QString();
        }
        given.append(gltfStore(t, v));
      }
      for (int link : links)
      {
        for (int face : facesOf(primOf(w, link), rules[i + 1].i)) gltfSlots(primOf(w, link).faces[face], rule) = given;
        logPrim(w, now, QString::fromLatin1(name).mid(5).toLower(), link, QJsonObject{{"face", rules[i + 1].i}, {"values", given}});
      }
      return int(2 + shape.size());
    }
    case PRIM_RENDER_MATERIAL:
    {
      if (!have(i + 1, Type::Integer) || !isText(i + 2)) return bad("PRIM_RENDER_MATERIAL", "needs face and material");
      bool known = true;
      const QString key = materialKey(w, rules[i + 2].s, known);
      if (!known) return bad("PRIM_RENDER_MATERIAL", "the material '" + World::clip(rules[i + 2].s) + "' is not in the inventory and not a key");
      for (int link : links)
      {
        for (int face : facesOf(primOf(w, link), rules[i + 1].i))
        {
          FaceState& fs = primOf(w, link).faces[face];
          fs.renderMaterial = key;
          // setting a material clears the glTF overrides except repeats, offsets and rotation (lsl-definitions)
          for (int r : {int(PRIM_GLTF_NORMAL), int(PRIM_GLTF_EMISSIVE), int(PRIM_GLTF_METALLIC_ROUGHNESS), int(PRIM_GLTF_BASE_COLOR)})
          {
            QJsonArray& held = gltfSlots(fs, r);
            for (int k = 0; k < held.size(); ++k) if (k == 0 || k > 3) held[k] = QJsonValue();
          }
        }
        logPrim(w, now, "render_material", link, QJsonObject{{"face", rules[i + 1].i}, {"material", key.isEmpty() ? nullKeyText() : key}});
      }
      return 3;
    }
    case PRIM_POINT_LIGHT:
    {
      if (!have(i + 1, Type::Integer) || !have(i + 2, Type::Vector) || !have(i + 3, Type::Float) || !have(i + 4, Type::Float) || !have(i + 5, Type::Float))
        return bad("PRIM_POINT_LIGHT", "needs on/off integer, color vector, intensity, radius and falloff floats");
      for (int link : links)
      {
        LightState& l = primOf(w, link).light;
        l.on = rules[i + 1].i != 0 ? 1 : 0;
        for (int k = 0; k < 3; ++k) l.color[k] = clamp01(rules[i + 2].f[k]);
        l.intensity = clamp01(f(i + 3));
        l.radius = clampTo(f(i + 4), 0.1f, 20.0f);
        l.falloff = clampTo(f(i + 5), 0.01f, 2.0f);
        logPrim(w, now, "point_light", link, QJsonObject{{"on", l.on != 0}, {"color", vecJson(l.color)}, {"intensity", rnd5(l.intensity)}, {"radius", rnd5(l.radius)}, {"falloff", rnd5(l.falloff)}});
      }
      return 6;
    }
    case PRIM_PROJECTOR:
    {
      if (!isText(i + 1) || !have(i + 2, Type::Float) || !have(i + 3, Type::Float) || !have(i + 4, Type::Float))
        return bad("PRIM_PROJECTOR", "needs texture, field of view, focus and ambiance floats");
      for (int link : links)
      {
        ProjectorState& p = primOf(w, link).projector;
        p.texture = rules[i + 1].s == nullKeyText() ? QString() : rules[i + 1].s;
        // the ranges of the viewer's build floater: field of view 0 to 3, focus -20 to 20, ambiance 0 to 1
        p.fov = clampTo(f(i + 2), 0.0f, 3.0f);
        p.focus = clampTo(f(i + 3), -20.0f, 20.0f);
        p.ambiance = clamp01(f(i + 4));
        logPrim(w, now, "projector", link, QJsonObject{{"texture", p.texture.isEmpty() ? nullKeyText() : World::clip(p.texture)}, {"fov", rnd5(p.fov)}, {"focus", rnd5(p.focus)}, {"ambiance", rnd5(p.ambiance)}});
      }
      return 5;
    }
    case PRIM_REFLECTION_PROBE:
    {
      if (!have(i + 1, Type::Integer) || !have(i + 2, Type::Float) || !have(i + 3, Type::Float) || !have(i + 4, Type::Integer))
        return bad("PRIM_REFLECTION_PROBE", "needs on/off integer, ambiance and clip distance floats and a flags integer");
      for (int link : links)
      {
        ProbeState& p = primOf(w, link).probe;
        p.on = rules[i + 1].i != 0 ? 1 : 0;
        p.ambiance = clampTo(f(i + 2), 0.0f, 100.0f);
        p.clipDistance = clampTo(f(i + 3), 0.0f, 1024.0f);
        p.flags = rules[i + 4].i & 7;   // PRIM_REFLECTION_PROBE_BOX 1, _DYNAMIC 2, _MIRROR 4
        logPrim(w, now, "reflection_probe", link, QJsonObject{{"on", p.on != 0}, {"ambiance", rnd5(p.ambiance)}, {"clip_distance", rnd5(p.clipDistance)}, {"flags", p.flags}});
      }
      return 5;
    }
    case PRIM_FLEXIBLE:
    {
      if (!have(i + 1, Type::Integer) || !have(i + 2, Type::Integer) || !have(i + 3, Type::Float) || !have(i + 4, Type::Float) || !have(i + 5, Type::Float) ||
          !have(i + 6, Type::Float) || !have(i + 7, Type::Vector))
        return bad("PRIM_FLEXIBLE", "needs on/off and softness integers, gravity, friction, wind and tension floats and a force vector");
      for (int link : links)
      {
        FlexState& x = primOf(w, link).flex;
        x.on = rules[i + 1].i != 0 ? 1 : 0;
        x.softness = qBound(0, rules[i + 2].i, 3);
        x.gravity = clampTo(f(i + 3), -10.0f, 10.0f);
        x.friction = clampTo(f(i + 4), 0.0f, 10.0f);
        x.wind = clampTo(f(i + 5), 0.0f, 10.0f);
        x.tension = clampTo(f(i + 6), 0.0f, 10.0f);
        for (int k = 0; k < 3; ++k) x.force[k] = rules[i + 7].f[k];
        logPrim(w, now, "flexible", link, QJsonObject{{"on", x.on != 0}, {"softness", x.softness}, {"gravity", rnd5(x.gravity)}, {"friction", rnd5(x.friction)},
                                                     {"wind", rnd5(x.wind)}, {"tension", rnd5(x.tension)}, {"force", vecJson(x.force)}});
      }
      return 8;
    }
    case PRIM_OMEGA:
    {
      if (!have(i + 1, Type::Vector) || !have(i + 2, Type::Float) || !have(i + 3, Type::Float)) return bad("PRIM_OMEGA", "needs axis vector, spin rate and gain floats");
      for (int link : links)
      {
        PrimState& p = primOf(w, link);
        for (int k = 0; k < 3; ++k) p.omegaAxis[k] = rules[i + 1].f[k];
        p.omegaRate = f(i + 2);
        p.omegaGain = f(i + 3);
        logPrim(w, now, "omega", link, QJsonObject{{"axis", vecJson(p.omegaAxis)}, {"spin_rate", rnd5(p.omegaRate)}, {"gain", rnd5(p.omegaGain)},
                                                  {"note", "Kept only: the prim does not turn in the sandbox."}});
      }
      return 4;
    }
    case PRIM_SLICE:
    {
      if (!have(i + 1, Type::Vector)) return bad("PRIM_SLICE", "needs a vector");
      for (int link : links)
      {
        PrimState& p = primOf(w, link);
        p.slice[0] = clamp01(rules[i + 1].f[0]);
        p.slice[1] = clamp01(rules[i + 1].f[1]);
        logPrim(w, now, "slice", link, QJsonObject{{"slice", vecJson(p.slice)}, {"note", "Kept only: the prim is not cut in the sandbox."}});
      }
      return 2;
    }
    case PRIM_MATERIAL:
    case PRIM_PHYSICS_SHAPE_TYPE:
    case PRIM_CLICK_ACTION:
    case PRIM_ALLOW_UNSIT:
    case PRIM_SCRIPTED_SIT_ONLY:
    case PRIM_SIT_FLAGS:
    case PRIM_CAST_SHADOWS:
    {
      const char* name = ruleName(rule);
      if (!have(i + 1, Type::Integer)) return bad(name, "needs an integer");
      const int v = rules[i + 1].i;
      for (int link : links)
      {
        PrimState& p = primOf(w, link);
        QJsonObject e{{"value", v}};
        if (rule == PRIM_MATERIAL) { if (v >= 0 && v <= 7) p.material = v; e["value"] = p.material; }
        else if (rule == PRIM_PHYSICS_SHAPE_TYPE) { if (v >= 0 && v <= 2) p.physicsShape = v; e["value"] = p.physicsShape; }
        else if (rule == PRIM_CLICK_ACTION) p.clickAction = v;
        else if (rule == PRIM_ALLOW_UNSIT) { p.sitFlags = v != 0 ? (p.sitFlags | 2) : (p.sitFlags & ~2); e["value"] = v != 0; }
        else if (rule == PRIM_SCRIPTED_SIT_ONLY) { p.sitFlags = v != 0 ? (p.sitFlags | 4) : (p.sitFlags & ~4); e["value"] = v != 0; }
        else if (rule == PRIM_SIT_FLAGS) { p.sitFlags = v & SIT_FLAGS_SETTABLE; e["value"] = p.sitFlags; }
        else e["note"] = "PRIM_CAST_SHADOWS is deprecated and does nothing.";
        logPrim(w, now, QString::fromLatin1(name).mid(5).toLower(), link, e);
      }
      return 2;
    }
    case PRIM_SIT_TARGET:
    {
      if (!have(i + 1, Type::Integer) || !have(i + 2, Type::Vector) || !have(i + 3, Type::Rotation)) return bad("PRIM_SIT_TARGET", "needs on/off integer, offset vector and rotation");
      for (int link : links)
      {
        // unlike llSitTarget, the offset <0, 0, 0> can be a sit target here (lsl-definitions)
        PrimState& p = primOf(w, link);
        p.sitTargetSet = rules[i + 1].i != 0;
        for (int k = 0; k < 3; ++k) p.sitOffset[k] = rules[i + 2].f[k];
        for (int k = 0; k < 4; ++k) p.sitRotation[k] = rules[i + 3].f[k];
        logPrim(w, now, "sit_target", link, QJsonObject{{"set", p.sitTargetSet}, {"offset", vecJson(p.sitOffset)}, {"rotation", vecJson(p.sitRotation, 4)}});
      }
      return 4;
    }
    case PRIM_DAMAGE:
    {
      if (!have(i + 1, Type::Float) || !have(i + 2, Type::Integer)) return bad("PRIM_DAMAGE", "needs damage float and damage type integer");
      for (int link : links)
      {
        PrimState& p = primOf(w, link);
        p.damage = clampTo(f(i + 1), 0.0f, 100.0f);   // collision damage is at most 100 (the wiki)
        p.damageType = rules[i + 2].i;
        logPrim(w, now, "damage", link, QJsonObject{{"damage", rnd5(p.damage)}, {"damage_type", p.damageType}});
      }
      return 3;
    }
    case PRIM_HEALTH:
    {
      if (!have(i + 1, Type::Float)) return bad("PRIM_HEALTH", "needs a float");
      for (int link : links)
      {
        primOf(w, link).health = qMax(0.0f, f(i + 1));
        logPrim(w, now, "health", link, QJsonObject{{"health", rnd5(primOf(w, link).health)}});
      }
      return 2;
    }
    case PRIM_COLLISION_SOUND:
    {
      if (!isText(i + 1) || !have(i + 2, Type::Float)) return bad("PRIM_COLLISION_SOUND", "needs sound and volume float");
      for (int link : links)
      {
        PrimState& p = primOf(w, link);
        p.collisionSound = rules[i + 1].s == nullKeyText() ? QString() : rules[i + 1].s;
        p.collisionVolume = clamp01(f(i + 2));
        logPrim(w, now, "collision_sound", link, QJsonObject{{"sound", p.collisionSound.isEmpty() ? nullKeyText() : World::clip(p.collisionSound)}, {"volume", rnd5(p.collisionVolume)},
                                                            {"note", "Kept only: nothing is played."}});
      }
      return 3;
    }
    default: return -1;
  }
}

// The appearance rules of llGetPrimitiveParams: appends the answer to out and answers how many list entries the rule
// used (a face rule: 2), 0 after a missing face (problem is then set), or -1 for a rule this file does not handle.
inline int readAppearanceRule(World& w, const QString& function, const std::vector<Value>& rules, size_t i, int link, std::vector<Value>& out, QString& problem)
{
  const int rule = rules[i].i;
  const PrimState& p = primOf(w, link);
  auto vec = [](const float* v) { return Value::vector(v[0], v[1], v[2]); };
  auto face = [&]() -> std::vector<int>
  {
    if (i + 1 < rules.size() && rules[i + 1].type == Type::Integer) return facesOf(p, rules[i + 1].i);
    problem = QString("%1: the rule at list position %2 needs a face number").arg(function).arg(int(i));
    return {};
  };
  auto mapOut = [&](const MapState& m, bool spec)
  {
    out.push_back(Value::string(m.texture.isEmpty() ? nullKeyText() : m.texture));
    out.push_back(Value::vector(m.repeats[0], m.repeats[1], 0.0f));
    out.push_back(Value::vector(m.offsets[0], m.offsets[1], 0.0f));
    out.push_back(Value::number(m.rotation));
    if (spec) { out.push_back(vec(m.color)); out.push_back(Value::integer(m.glossiness)); out.push_back(Value::integer(m.environment)); }
  };
  switch (rule)
  {
    case PRIM_BUMP_SHINY:
    case PRIM_TEXGEN:
    case PRIM_NORMAL:
    case PRIM_SPECULAR:
    case PRIM_ALPHA_MODE:
    case PRIM_GLTF_NORMAL:
    case PRIM_GLTF_EMISSIVE:
    case PRIM_GLTF_METALLIC_ROUGHNESS:
    case PRIM_GLTF_BASE_COLOR:
    case PRIM_RENDER_MATERIAL:
    {
      const std::vector<int> faces = face();
      if (!problem.isEmpty()) return 0;
      for (int k : faces)
      {
        const FaceState& fs = p.faces[k];
        if (rule == PRIM_BUMP_SHINY) { out.push_back(Value::integer(fs.shiny)); out.push_back(Value::integer(fs.bump)); }
        else if (rule == PRIM_TEXGEN) out.push_back(Value::integer(fs.texgen));
        else if (rule == PRIM_NORMAL) mapOut(fs.normal, false);
        else if (rule == PRIM_SPECULAR) mapOut(fs.specular, true);
        else if (rule == PRIM_ALPHA_MODE) { out.push_back(Value::integer(fs.alphaMode)); out.push_back(Value::integer(fs.maskCutoff)); }
        else if (rule == PRIM_RENDER_MATERIAL)
        {
          const InventoryItem* item = nullptr;
          for (const InventoryItem& it : w.inventory().items()) if (it.type == 57 && it.key.compare(fs.renderMaterial, Qt::CaseInsensitive) == 0) { item = &it; break; }
          out.push_back(Value::string(fs.renderMaterial.isEmpty() ? nullKeyText() : (item ? item->name : fs.renderMaterial)));
        }
        else
        {
          // a face without an override reads "" for each value (not measured in Second Life)
          const QString shape = QString::fromLatin1(gltfShape(rule));
          const QJsonArray& held = gltfSlots(const_cast<FaceState&>(fs), rule);
          for (int s = 0; s < shape.size(); ++s) out.push_back(gltfRead(shape[s], held.at(s)));
        }
      }
      return 2;
    }
    case PRIM_POINT_LIGHT:
      out.push_back(Value::integer(p.light.on));
      out.push_back(vec(p.light.color));
      out.push_back(Value::number(p.light.intensity));
      out.push_back(Value::number(p.light.radius));
      out.push_back(Value::number(p.light.falloff));
      return 1;
    case PRIM_PROJECTOR:
      out.push_back(Value::string(p.projector.texture.isEmpty() ? nullKeyText() : p.projector.texture));
      out.push_back(Value::number(p.projector.fov));
      out.push_back(Value::number(p.projector.focus));
      out.push_back(Value::number(p.projector.ambiance));
      return 1;
    case PRIM_REFLECTION_PROBE:
      out.push_back(Value::integer(p.probe.on));
      out.push_back(Value::number(p.probe.ambiance));
      out.push_back(Value::number(p.probe.clipDistance));
      out.push_back(Value::integer(p.probe.flags));
      return 1;
    case PRIM_FLEXIBLE:
      out.push_back(Value::integer(p.flex.on));
      out.push_back(Value::integer(p.flex.softness));
      out.push_back(Value::number(p.flex.gravity));
      out.push_back(Value::number(p.flex.friction));
      out.push_back(Value::number(p.flex.wind));
      out.push_back(Value::number(p.flex.tension));
      out.push_back(vec(p.flex.force));
      return 1;
    case PRIM_OMEGA:
      out.push_back(vec(p.omegaAxis));
      out.push_back(Value::number(p.omegaRate));
      out.push_back(Value::number(p.omegaGain));
      return 1;
    case PRIM_SLICE: out.push_back(vec(p.slice)); return 1;
    case PRIM_MATERIAL: out.push_back(Value::integer(p.material)); return 1;
    case PRIM_PHYSICS_SHAPE_TYPE: out.push_back(Value::integer(p.physicsShape < 0 ? (p.mesh ? 2 : 0) : p.physicsShape)); return 1;
    case PRIM_CLICK_ACTION: out.push_back(Value::integer(p.clickAction)); return 1;
    case PRIM_ALLOW_UNSIT: out.push_back(Value::integer((p.sitFlags & 2) ? 1 : 0)); return 1;
    case PRIM_SCRIPTED_SIT_ONLY: out.push_back(Value::integer((p.sitFlags & 4) ? 1 : 0)); return 1;
    case PRIM_SIT_FLAGS: out.push_back(Value::integer((p.sitFlags & SIT_FLAGS_SETTABLE) | (p.sitTargetSet ? 1 : 0))); return 1;
    case PRIM_CAST_SHADOWS: out.push_back(Value::integer(0)); return 1;
    case PRIM_SIT_TARGET:
      out.push_back(Value::integer(p.sitTargetSet ? 1 : 0));
      out.push_back(vec(p.sitOffset));
      out.push_back(Value::rotation(p.sitRotation[0], p.sitRotation[1], p.sitRotation[2], p.sitRotation[3]));
      return 1;
    case PRIM_DAMAGE: out.push_back(Value::number(p.damage)); out.push_back(Value::integer(p.damageType)); return 1;
    case PRIM_HEALTH: out.push_back(Value::number(p.health)); return 1;
    case PRIM_COLLISION_SOUND:
      out.push_back(Value::string(p.collisionSound.isEmpty() ? nullKeyText() : p.collisionSound));
      out.push_back(Value::number(p.collisionVolume));
      return 1;
    default: return -1;
  }
}

} // namespace builtin_detail

} // namespace lsl

#endif
