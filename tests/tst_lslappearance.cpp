/*
 * PinglyMotion - tests for the appearance and other kept-only prim rules of llSetPrimitiveParams and
 * llGetPrimitiveParams in the Script Lab sandbox (builtins_detail_appearance.h)
 *
 * Shine and bump, texture mapping, normal and specular maps, alpha mode, glTF overrides, render material, point
 * light, projector, reflection probe, flexible, omega, slice, material, physics shape, click action, sit target and
 * sit flags, damage, health and collision sound. Every expected value is exact: what a new prim reads (the answers
 * the Second Life wiki gives for a face without a material), what a script reads back after setting a value, the
 * ranges, and the log entries.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QJsonArray>
#include <QJsonDocument>
#include <QTest>

#include "lslhidenav.h"

#include "scriptlab/lsl/builtins.h"
#include "scriptlab/lsl/control.h"

using namespace lsl;

class LslAppearanceTest : public QObject
{
  Q_OBJECT

  private slots:
    void newPrimDefaults();
    void themeRulesOnTheLinkSet();
    void mapsClearWithNullKey();
    void rangesAreKept();
    void gltfOverridesAndRenderMaterial();
    void sitRulesShareTheSitFlags();
    void functionsKeepTheirValue();
    void badRulesAreDebugLines();
    void oldGetStopsNoMore();
    void constantsMatchSecondLife();

  private:
    static QJsonObject run(const QString& body, const QJsonObject& extra = QJsonObject());
    static QStringList said(const QJsonObject& answer);
    static QStringList entries(const QJsonObject& answer, const QString& type);
    static QStringList stops(const QJsonObject& answer);
};

QJsonObject LslAppearanceTest::run(const QString& body, const QJsonObject& extra)
{
  const QString source = "string E; // an empty text\nsay(list l) { llOwnerSay(llList2CSV(l)); }\ndefault { state_entry() {\n" + body + "\n} }";
  QJsonObject request{{"command", "lsl_run"}, {"source", source}, {"seconds", 30}};
  for (auto it = extra.begin(); it != extra.end(); ++it) request[it.key()] = it.value();
  // "prims": one object of that many prims, the script in the root
  if (request.contains("prims"))
  {
    request["objects"] = QJsonArray{QJsonObject{{"name", "box"}, {"prims", request.take("prims")}, {"source", request.take("source")}}};
  }
  return Control::run(request);
}

QStringList LslAppearanceTest::said(const QJsonObject& answer)
{
  QStringList out;
  if (!answer["ok"].toBool()) return QStringList{"NOT OK: " + answer["error"].toString()};
  for (const QJsonValue& v : answer["log"].toArray())
    if (v.toObject()["type"].toString() == "owner_say") out << v.toObject()["text"].toString();
  return out;
}

QStringList LslAppearanceTest::entries(const QJsonObject& answer, const QString& type)
{
  QStringList out;
  for (const QJsonValue& v : answer["log"].toArray())
  {
    QJsonObject e = v.toObject();
    if (e["type"].toString() != type) continue;
    e.remove("t");
    e.remove("object");   // the one object's name, when the run has "objects"
    if (type == QLatin1String("debug")) { e.remove("line"); e.remove("column"); }
    out << QString::fromUtf8(QJsonDocument(e).toJson(QJsonDocument::Compact));
  }
  return out;
}

QStringList LslAppearanceTest::stops(const QJsonObject& answer)
{
  QStringList out;
  for (const QJsonValue& v : answer["log"].toArray())
  {
    const QString type = v.toObject()["type"].toString();
    if (type == "unsupported" || type == "error" || type == "limit") out << v.toObject()["message"].toString();
  }
  return out;
}

void LslAppearanceTest::newPrimDefaults()
{
  const QJsonObject a = run(R"lsl(
    say(llGetPrimitiveParams([PRIM_BUMP_SHINY, 0, PRIM_TEXGEN, 0, PRIM_ALPHA_MODE, 0]));
    say(llGetPrimitiveParams([PRIM_NORMAL, 0]));
    say(llGetPrimitiveParams([PRIM_SPECULAR, 0]));
    say(llGetPrimitiveParams([PRIM_POINT_LIGHT, PRIM_PROJECTOR, PRIM_REFLECTION_PROBE]));
    say(llGetPrimitiveParams([PRIM_FLEXIBLE, PRIM_OMEGA, PRIM_SLICE]));
    say(llGetPrimitiveParams([PRIM_MATERIAL, PRIM_PHYSICS_SHAPE_TYPE, PRIM_CLICK_ACTION, PRIM_ALLOW_UNSIT, PRIM_SCRIPTED_SIT_ONLY, PRIM_SIT_FLAGS, PRIM_CAST_SHADOWS]));
    say(llGetPrimitiveParams([PRIM_SIT_TARGET, PRIM_DAMAGE, PRIM_HEALTH, PRIM_COLLISION_SOUND]));
    say(llGetPrimitiveParams([PRIM_GLTF_BASE_COLOR, 0, PRIM_RENDER_MATERIAL, 0]));
    say(llGetPrimitiveParams([PRIM_NORMAL, 6, PRIM_BUMP_SHINY, 9]));
    say(llGetPrimitiveParams([PRIM_BUMP_SHINY, ALL_SIDES]));
  )lsl");
  QCOMPARE(stops(a), QStringList());
  QCOMPARE(said(a), QStringList({
    "0, 0, 0, 1, 0",
    "00000000-0000-0000-0000-000000000000, <1.000000, 1.000000, 0.000000>, <0.000000, 0.000000, 0.000000>, 0.000000",
    "00000000-0000-0000-0000-000000000000, <1.000000, 1.000000, 0.000000>, <0.000000, 0.000000, 0.000000>, 0.000000, <1.000000, 1.000000, 1.000000>, 51, 0",
    "0, <1.000000, 1.000000, 1.000000>, 1.000000, 10.000000, 0.750000, 00000000-0000-0000-0000-000000000000, 0.000000, 0.000000, 0.000000, 0, 0.000000, 0.000000, 0",
    "0, 2, 0.300000, 2.000000, 0.000000, 1.000000, <0.000000, 0.000000, 0.000000>, <0.000000, 0.000000, 0.000000>, 0.000000, 0.000000, <0.000000, 1.000000, 0.000000>",
    "3, 0, 0, 1, 0, 2, 0",
    "0, <0.000000, 0.000000, 0.000000>, <0.000000, 0.000000, 0.000000, 1.000000>, 0.000000, 0, 0.000000, 00000000-0000-0000-0000-000000000000, 1.000000",
    ", , , , , , , , , 00000000-0000-0000-0000-000000000000",
    "",   // a face the prim does not have gives nothing (the wiki)
    "0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0"}));
  QCOMPARE(entries(a, "prim"), QStringList());
}

void LslAppearanceTest::themeRulesOnTheLinkSet()
{
  // the rules a theme script (OpenCollar's Themes app) sets on every prim, then reads back from one
  const QJsonObject a = run(R"lsl(
    llSetLinkPrimitiveParamsFast(LINK_SET, [PRIM_NORMAL, ALL_SIDES, "nrm", <2, 2, 0>, <0.5, 0.25, 0>, 0.25,
      PRIM_SPECULAR, ALL_SIDES, "spc", <1, 1, 0>, <0, 0, 0>, 0, <0.5, 0.75, 0.5>, 80, 10,
      PRIM_BUMP_SHINY, ALL_SIDES, PRIM_SHINY_HIGH, PRIM_BUMP_BRICKS, PRIM_TEXGEN, 1, PRIM_TEXGEN_PLANAR,
      PRIM_GLOW, ALL_SIDES, 0.1, PRIM_FULLBRIGHT, ALL_SIDES, TRUE]);
    say(llGetLinkPrimitiveParams(2, [PRIM_NORMAL, 3, PRIM_SPECULAR, 0]));
    say(llGetLinkPrimitiveParams(1, [PRIM_BUMP_SHINY, 5, PRIM_TEXGEN, 1, PRIM_TEXGEN, 0, PRIM_GLOW, 0, PRIM_FULLBRIGHT, 0]));
  )lsl", QJsonObject{{"prims", 2}});
  QCOMPARE(stops(a), QStringList());
  QCOMPARE(entries(a, "debug"), QStringList());
  QCOMPARE(said(a), QStringList({
    "nrm, <2.000000, 2.000000, 0.000000>, <0.500000, 0.250000, 0.000000>, 0.250000, spc, <1.000000, 1.000000, 0.000000>, <0.000000, 0.000000, 0.000000>, 0.000000, <0.500000, 0.750000, 0.500000>, 80, 10",
    "3, 5, 1, 0, 0.100000, 1"}));
  const QStringList log = entries(a, "prim");
  QCOMPARE(log.size(), 12);   // six rules, two prims each
  QCOMPARE(log[0], QString(R"({"face":-1,"link":1,"offsets":[0.5,0.25],"op":"normal","repeats":[2,2],"rotation":0.25,"texture":"nrm","type":"prim"})"));
  QCOMPARE(log[1], QString(R"({"face":-1,"link":2,"offsets":[0.5,0.25],"op":"normal","repeats":[2,2],"rotation":0.25,"texture":"nrm","type":"prim"})"));
  QCOMPARE(log[2], QString(R"({"color":[0.5,0.75,0.5],"environment":10,"face":-1,"glossiness":80,"link":1,"offsets":[0,0],"op":"specular","repeats":[1,1],"rotation":0,"texture":"spc","type":"prim"})"));
  QCOMPARE(log[4], QString(R"({"bump":5,"face":-1,"link":1,"op":"bump_shiny","shiny":3,"type":"prim"})"));
  QCOMPARE(log[6], QString(R"({"face":1,"link":1,"mode":1,"op":"texgen","type":"prim"})"));
}

void LslAppearanceTest::mapsClearWithNullKey()
{
  // NULL_KEY clears a map: the other values must be there but are not kept (the wiki pages PRIM_NORMAL and PRIM_SPECULAR)
  const QJsonObject a = run(R"lsl(
    llSetPrimitiveParams([PRIM_NORMAL, 0, "n", <3, 3, 0>, <0.1, 0.1, 0>, 1.0, PRIM_SPECULAR, 0, "s", <3, 3, 0>, <0.1, 0.1, 0>, 1.0, <0, 0, 0>, 1, 2]);
    llSetPrimitiveParams([PRIM_NORMAL, 0, NULL_KEY, <9, 9, 0>, <0.5, 0.5, 0>, 2.0, PRIM_SPECULAR, 0, NULL_KEY, <9, 9, 0>, <0.5, 0.5, 0>, 2.0, <0, 0, 0>, 9, 9]);
    say(llGetPrimitiveParams([PRIM_NORMAL, 0, PRIM_SPECULAR, 0]));
  )lsl");
  QCOMPARE(said(a), QStringList({
    "00000000-0000-0000-0000-000000000000, <1.000000, 1.000000, 0.000000>, <0.000000, 0.000000, 0.000000>, 0.000000, "
    "00000000-0000-0000-0000-000000000000, <1.000000, 1.000000, 0.000000>, <0.000000, 0.000000, 0.000000>, 0.000000, <1.000000, 1.000000, 1.000000>, 51, 0"}));
  QVERIFY(entries(a, "prim").contains(R"({"face":0,"link":0,"op":"normal","texture":"00000000-0000-0000-0000-000000000000","type":"prim"})"));
}

void LslAppearanceTest::rangesAreKept()
{
  const QJsonObject a = run(R"lsl(
    llSetPrimitiveParams([PRIM_POINT_LIGHT, TRUE, <2, -1, 0.5>, 3.0, 50.0, 0.0,
      PRIM_NORMAL, 0, "n", <200, -300, 0>, <-0.5, 1.5, 0>, 0.5,
      PRIM_SPECULAR, 0, "s", <1, 1, 0>, <0, 0, 0>, 0, <1, 1, 1>, -5, 999,
      PRIM_ALPHA_MODE, 0, PRIM_ALPHA_MODE_MASK, 300, PRIM_ALPHA_MODE, 1, PRIM_ALPHA_MODE_BLEND, 100,
      PRIM_BUMP_SHINY, 0, 7, 33, PRIM_FLEXIBLE, TRUE, 9, -20.0, 20.0, -1.0, 11.0, <1, 2, 3>,
      PRIM_PROJECTOR, "proj", 5.0, -30.0, 2.0, PRIM_REFLECTION_PROBE, TRUE, 500.0, -1.0, 15,
      PRIM_DAMAGE, 250.0, 1, PRIM_HEALTH, -4.0, PRIM_SLICE, <-1, 2, 0>, PRIM_MATERIAL, 12, PRIM_PHYSICS_SHAPE_TYPE, PRIM_PHYSICS_SHAPE_CONVEX]);
    say(llGetPrimitiveParams([PRIM_POINT_LIGHT]));
    say(llGetPrimitiveParams([PRIM_NORMAL, 0]));
    say(llList2List(llGetPrimitiveParams([PRIM_SPECULAR, 0]), 5, 6));
    say(llGetPrimitiveParams([PRIM_ALPHA_MODE, 0, PRIM_ALPHA_MODE, 1, PRIM_BUMP_SHINY, 0]));
    say(llGetPrimitiveParams([PRIM_FLEXIBLE]));
    say(llGetPrimitiveParams([PRIM_PROJECTOR, PRIM_REFLECTION_PROBE]));
    say(llGetPrimitiveParams([PRIM_DAMAGE, PRIM_HEALTH, PRIM_SLICE, PRIM_MATERIAL, PRIM_PHYSICS_SHAPE_TYPE]));
  )lsl");
  QCOMPARE(entries(a, "debug"), QStringList());
  QCOMPARE(said(a), QStringList({
    "1, <1.000000, 0.000000, 0.500000>, 1.000000, 20.000000, 0.010000",
    "n, <100.000000, -100.000000, 0.000000>, <0.000000, 1.000000, 0.000000>, 0.500000",
    "0, 255",
    // the mask cutoff is kept only in mask mode; shine has two bits, bump five
    "2, 255, 1, 0, 3, 1",
    "1, 3, -10.000000, 10.000000, 0.000000, 10.000000, <1.000000, 2.000000, 3.000000>",
    "proj, 3.000000, -20.000000, 1.000000, 1, 100.000000, 0.000000, 7",
    // a material number outside 0 to 7 keeps the old one
    "100.000000, 1, 0.000000, <0.000000, 1.000000, 0.000000>, 3, 2"}));
}

void LslAppearanceTest::gltfOverridesAndRenderMaterial()
{
  const QJsonObject a = run(R"lsl(
    llSetPrimitiveParams([PRIM_GLTF_BASE_COLOR, 0, "base", <2, 2, 0>, <0.5, 0, 0>, 0.5, <1, 0.5, 0>, 0.75, PRIM_GLTF_ALPHA_MODE_MASK, 0.25, TRUE,
                          PRIM_GLTF_NORMAL, 0, E, E, E, E,
                          PRIM_GLTF_METALLIC_ROUGHNESS, 0, "mr", <1, 1, 0>, <0, 0, 0>, 0.0, 2.0, 0.5,
                          PRIM_GLTF_EMISSIVE, 1, E, <4, 4, 0>, E, 1.0, <0.2, 0.1, 0>]);
    say(llGetPrimitiveParams([PRIM_GLTF_BASE_COLOR, 0]));
    say(llGetPrimitiveParams([PRIM_GLTF_NORMAL, 0, PRIM_GLTF_METALLIC_ROUGHNESS, 0, PRIM_GLTF_EMISSIVE, 1]));
    // a material clears the overrides except repeats, offsets and rotation
    llSetPrimitiveParams([PRIM_RENDER_MATERIAL, 0, "Steel"]);
    say(llGetPrimitiveParams([PRIM_RENDER_MATERIAL, 0, PRIM_GLTF_BASE_COLOR, 0]));
    llSetPrimitiveParams([PRIM_RENDER_MATERIAL, 0, "11111111-2222-3333-4444-555555555555", PRIM_RENDER_MATERIAL, 1, "Steel"]);
    say(llGetPrimitiveParams([PRIM_RENDER_MATERIAL, 0, PRIM_RENDER_MATERIAL, 1]) + [llGetRenderMaterial(1), llIsLinkGLTFMaterial(1, 1)]);
    llSetPrimitiveParams([PRIM_RENDER_MATERIAL, 1, NULL_KEY]);
    say(llGetPrimitiveParams([PRIM_RENDER_MATERIAL, 1]));
  )lsl", QJsonObject{{"inventory", QJsonArray{QJsonObject{{"name", "Steel"}, {"type", "material"}, {"key", "aaaaaaaa-0000-0000-0000-000000000001"}}}}});
  QCOMPARE(entries(a, "debug"), QStringList());
  QCOMPARE(stops(a), QStringList());
  QCOMPARE(said(a), QStringList({
    "base, <2.000000, 2.000000, 0.000000>, <0.500000, 0.000000, 0.000000>, 0.500000, <1.000000, 0.500000, 0.000000>, 0.750000, 2, 0.250000, 1",
    ", , , , mr, <1.000000, 1.000000, 0.000000>, <0.000000, 0.000000, 0.000000>, 0.000000, 1.000000, 0.500000, , <4.000000, 4.000000, 0.000000>, , 1.000000, <0.200000, 0.100000, 0.000000>",
    "Steel, , <2.000000, 2.000000, 0.000000>, <0.500000, 0.000000, 0.000000>, 0.500000, , , , , ",
    "11111111-2222-3333-4444-555555555555, Steel, Steel, 1",
    "00000000-0000-0000-0000-000000000000"}));
}

void LslAppearanceTest::sitRulesShareTheSitFlags()
{
  // PRIM_ALLOW_UNSIT, PRIM_SCRIPTED_SIT_ONLY and PRIM_SIT_FLAGS are the bits llGetLinkSitFlags reads; PRIM_SIT_TARGET can
  // make <0, 0, 0> a sit target, which llSitTarget cannot
  const QJsonObject a = run(R"lsl(
    llSetPrimitiveParams([PRIM_SCRIPTED_SIT_ONLY, TRUE, PRIM_ALLOW_UNSIT, FALSE]);
    say([llGetLinkSitFlags(LINK_THIS)] + llGetPrimitiveParams([PRIM_ALLOW_UNSIT, PRIM_SCRIPTED_SIT_ONLY, PRIM_SIT_FLAGS]));
    llSetPrimitiveParams([PRIM_SIT_TARGET, TRUE, ZERO_VECTOR, ZERO_ROTATION]);
    say([llGetLinkSitFlags(LINK_THIS)] + llGetPrimitiveParams([PRIM_SIT_TARGET, PRIM_SIT_FLAGS]));
    llSitTarget(<0, 0, 0.5>, ZERO_ROTATION);
    say(llGetPrimitiveParams([PRIM_SIT_TARGET]));
    llSetPrimitiveParams([PRIM_SIT_FLAGS, -1]);
    say(llGetPrimitiveParams([PRIM_SIT_FLAGS, PRIM_ALLOW_UNSIT]));
    llSetPrimitiveParams([PRIM_SIT_TARGET, FALSE, <1, 2, 3>, ZERO_ROTATION]);
    say(llGetPrimitiveParams([PRIM_SIT_TARGET, PRIM_SIT_FLAGS]));
  )lsl");
  QCOMPARE(entries(a, "debug"), QStringList());
  QCOMPARE(said(a), QStringList({
    "4, 0, 1, 4",
    "5, 1, <0.000000, 0.000000, 0.000000>, <0.000000, 0.000000, 0.000000, 1.000000>, 5",
    "1, <0.000000, 0.000000, 0.500000>, <0.000000, 0.000000, 0.000000, 1.000000>",
    "55, 1",
    "0, <1.000000, 2.000000, 3.000000>, <0.000000, 0.000000, 0.000000, 1.000000>, 54"}));
}

void LslAppearanceTest::functionsKeepTheirValue()
{
  // llSetClickAction, llTargetOmega and llCollisionSound still only record, and now also keep what they set
  const QJsonObject a = run(R"lsl(
    llSetClickAction(CLICK_ACTION_SIT);
    llTargetOmega(<0, 0, 1>, 0.5, 1.0);
    llCollisionSound("thud", 2.0);
    say(llGetPrimitiveParams([PRIM_CLICK_ACTION, PRIM_OMEGA, PRIM_COLLISION_SOUND]));
    llSetPrimitiveParams([PRIM_CLICK_ACTION, CLICK_ACTION_PAY, PRIM_OMEGA, <1, 0, 0>, 2.0, 0.0, PRIM_COLLISION_SOUND, NULL_KEY, 0.5]);
    say(llGetPrimitiveParams([PRIM_CLICK_ACTION, PRIM_OMEGA, PRIM_COLLISION_SOUND]));
  )lsl");
  QCOMPARE(said(a), QStringList({
    "1, <0.000000, 0.000000, 1.000000>, 0.500000, 1.000000, thud, 1.000000",
    "3, <1.000000, 0.000000, 0.000000>, 2.000000, 0.000000, 00000000-0000-0000-0000-000000000000, 0.500000"}));
  QCOMPARE(entries(a, "recorded_only").size(), 3);
}

void LslAppearanceTest::badRulesAreDebugLines()
{
  // a wrong type: the rules before it are kept, a debug line names the rule, the rest of the list is skipped
  const QJsonObject a = run(R"lsl(
    llSetPrimitiveParams([PRIM_BUMP_SHINY, 0, 1, 2, PRIM_SPECULAR, 0, "s", <1, 1, 0>, <0, 0, 0>, 0.0, <1, 1, 1>, 1.5, 0, PRIM_TEXGEN, 0, 1]);
    llSetPrimitiveParams([PRIM_GLTF_NORMAL, 0, 5, E, E, E]);
    llSetPrimitiveParams([PRIM_RENDER_MATERIAL, 0, "no such material"]);
    llSetPrimitiveParams([PRIM_POINT_LIGHT, TRUE, <1, 1, 1>]);
    say(llGetPrimitiveParams([PRIM_BUMP_SHINY, 0, PRIM_TEXGEN, 0]));
    say(llGetPrimitiveParams([PRIM_SPECULAR]));
  )lsl");
  QCOMPARE(stops(a), QStringList());
  QCOMPARE(said(a), QStringList({"1, 2, 0", ""}));
  QCOMPARE(entries(a, "debug"), QStringList({
    R"({"channel":2147483647,"text":"llSetPrimitiveParams: bad PRIM_SPECULAR rule at list position 4: needs face, texture, repeats vector, offsets vector, rotation float, color vector, glossiness and environment integers","type":"debug"})",
    R"x({"channel":2147483647,"text":"llSetPrimitiveParams: bad PRIM_GLTF_NORMAL rule at list position 0: value 1 after the face has the wrong type (an empty text clears it)","type":"debug"})x",
    R"({"channel":2147483647,"text":"llSetPrimitiveParams: bad PRIM_RENDER_MATERIAL rule at list position 0: the material 'no such material' is not in the inventory and not a key","type":"debug"})",
    R"({"channel":2147483647,"text":"llSetPrimitiveParams: bad PRIM_POINT_LIGHT rule at list position 0: needs on/off integer, color vector, intensity, radius and falloff floats","type":"debug"})",
    R"({"channel":2147483647,"text":"llGetPrimitiveParams: the rule at list position 0 needs a face number","type":"debug"})"}));
}

void LslAppearanceTest::oldGetStopsNoMore()
{
  // OpenCollar stress test, round 2, item 10: oc_themes reads PRIM_NORMAL with llGetLinkPrimitiveParams and stopped there
  const QJsonObject a = run(R"lsl(
    list l = llGetLinkPrimitiveParams(LINK_ROOT, [PRIM_NORMAL, ALL_SIDES, PRIM_SPECULAR, ALL_SIDES]);
    say([llGetListLength(l)]);
  )lsl");
  QCOMPARE(stops(a), QStringList());
  QCOMPARE(said(a), QStringList({"66"}));   // six faces: four values of the normal map and seven of the specular map each
  // PRIM_TYPE on a box (a new shape) still stops: the sandbox has no shapes but the box
  const QJsonObject b = run("llSetPrimitiveParams([PRIM_TYPE, PRIM_TYPE_CYLINDER, 0, <0, 1, 0>, 0.0, ZERO_VECTOR, <1, 1, 0>, ZERO_VECTOR]);");
  QCOMPARE(stops(b), QStringList({"PRIM_TYPE in llSetPrimitiveParams is not supported yet in the Script Lab sandbox, so the script was stopped here."}));
}

void LslAppearanceTest::constantsMatchSecondLife()
{
  // the rule numbers of builtins_detail_appearance.h are those of Linden Lab's definitions (the keyword table)
  const QList<QPair<const char*, int>> expected = {
    {"PRIM_MATERIAL", 2}, {"PRIM_BUMP_SHINY", 19}, {"PRIM_FLEXIBLE", 21}, {"PRIM_TEXGEN", 22}, {"PRIM_POINT_LIGHT", 23}, {"PRIM_CAST_SHADOWS", 24},
    {"PRIM_PHYSICS_SHAPE_TYPE", 30}, {"PRIM_OMEGA", 32}, {"PRIM_SLICE", 35}, {"PRIM_SPECULAR", 36}, {"PRIM_NORMAL", 37}, {"PRIM_ALPHA_MODE", 38},
    {"PRIM_ALLOW_UNSIT", 39}, {"PRIM_SCRIPTED_SIT_ONLY", 40}, {"PRIM_SIT_TARGET", 41}, {"PRIM_PROJECTOR", 42}, {"PRIM_CLICK_ACTION", 43},
    {"PRIM_REFLECTION_PROBE", 44}, {"PRIM_GLTF_NORMAL", 45}, {"PRIM_GLTF_EMISSIVE", 46}, {"PRIM_GLTF_METALLIC_ROUGHNESS", 47},
    {"PRIM_GLTF_BASE_COLOR", 48}, {"PRIM_RENDER_MATERIAL", 49}, {"PRIM_SIT_FLAGS", 50}, {"PRIM_DAMAGE", 51}, {"PRIM_HEALTH", 52},
    {"PRIM_COLLISION_SOUND", 53}};
  for (const auto& e : expected)
  {
    const BuiltinConstant* c = Builtins::constant(e.first);
    QVERIFY2(c != nullptr, e.first);
    QCOMPARE(c->value.i, e.second);
  }
}

QTEST_GUILESS_MAIN(LslAppearanceTest)
#include "tst_lslappearance.moc"
