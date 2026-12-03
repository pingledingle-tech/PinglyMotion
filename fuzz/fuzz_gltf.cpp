/*
 * PinglyMotion - fuzz target for the glTF import (src/gltfimport.*, issue #12)
 *
 * Feeds any bytes through the whole import: GltfImport::read(), sampling to
 * frames (toSource) with both rest poses, and retargeting onto a small
 * Second Life skeleton. It must never crash or hang, a refused file must give
 * a reason, and every accepted result must keep the rules of a parsed
 * animation (Retarget::validate: joint and frame limits, finite numbers).
 *
 * The same bytes also go through the mesh reader of WP-10 A1 (GltfImport::readMesh
 * and MeshFile::read, which also takes them as a .obj file): a refused file must give
 * a reason, an accepted shape must be whole triangles of finite numbers inside the
 * box -0.5..0.5, with a usable size. The start files mesh_* are meshes.
 *
 * And through the reader of meshes that bend with the skeleton (WP-10 A2:
 * GltfImport::readRiggedMesh, then WornMesh::fromRigged with a few Second Life
 * joint names): an accepted mesh must have four joints and weights per corner,
 * every joint inside its list and weights that add up to 1; the converted mesh
 * must have parts of at most 65535 corners, every index and joint inside its list.
 * The start file mesh_rigged_sleeve.glb is examples/meshes/sleeve.glb.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "animfile.h"
#include "gltfimport.h"
#include "meshfile.h"
#include "wornmesh.h"
#include "retarget.h"

static void check(bool ok)
{
  if (!ok) abort();
}

// the old 19 joint Second Life skeleton (the names of bin/data/TPose.bvh), Y up, one frame
static const AnimFile::Animation& target()
{
  static const AnimFile::Animation anim = [] {
    const char* text =
      "HIERARCHY\nROOT hip\n{\nOFFSET 0 0 0\nCHANNELS 6 Xposition Yposition Zposition Xrotation Zrotation Yrotation\n"
      "JOINT abdomen\n{\nOFFSET 0 3.4 0\nCHANNELS 3 Xrotation Zrotation Yrotation\n"
      "JOINT chest\n{\nOFFSET 0 8.5 -0.7\nCHANNELS 3 Xrotation Zrotation Yrotation\n"
      "JOINT neck\n{\nOFFSET 0 10.3 -0.3\nCHANNELS 3 Xrotation Zrotation Yrotation\n"
      "JOINT head\n{\nOFFSET 0 3.1 0\nCHANNELS 3 Xrotation Zrotation Yrotation\nEnd Site\n{\nOFFSET 0 3.1 0\n}\n}\n}\n"
      "JOINT lCollar\n{\nOFFSET 3.4 6.7 -0.8\nCHANNELS 3 Yrotation Zrotation Xrotation\n"
      "JOINT lShldr\n{\nOFFSET 3.4 0 0\nCHANNELS 3 Zrotation Yrotation Xrotation\n"
      "JOINT lForeArm\n{\nOFFSET 10.1 0 0\nCHANNELS 3 Yrotation Zrotation Xrotation\n"
      "JOINT lHand\n{\nOFFSET 8.1 0 0\nCHANNELS 3 Zrotation Yrotation Xrotation\nEnd Site\n{\nOFFSET 4 0 0\n}\n}\n}\n}\n}\n"
      "JOINT rCollar\n{\nOFFSET -3.4 6.7 -0.8\nCHANNELS 3 Yrotation Zrotation Xrotation\n"
      "JOINT rShldr\n{\nOFFSET -3.4 0 0\nCHANNELS 3 Zrotation Yrotation Xrotation\n"
      "JOINT rForeArm\n{\nOFFSET -10.1 0 0\nCHANNELS 3 Yrotation Zrotation Xrotation\n"
      "JOINT rHand\n{\nOFFSET -8.1 0 0\nCHANNELS 3 Zrotation Yrotation Xrotation\nEnd Site\n{\nOFFSET -4 0 0\n}\n}\n}\n}\n}\n"
      "}\n}\n"
      "JOINT lThigh\n{\nOFFSET 4.1 -1.4 1.3\nCHANNELS 3 Xrotation Zrotation Yrotation\n"
      "JOINT lShin\n{\nOFFSET -2 -18.9 0\nCHANNELS 3 Xrotation Zrotation Yrotation\n"
      "JOINT lFoot\n{\nOFFSET 0.3 -17.9 -1\nCHANNELS 3 Xrotation Yrotation Zrotation\nEnd Site\n{\nOFFSET 0 -2 6\n}\n}\n}\n}\n"
      "JOINT rThigh\n{\nOFFSET -4.1 -1.4 1.3\nCHANNELS 3 Xrotation Zrotation Yrotation\n"
      "JOINT rShin\n{\nOFFSET 2 -18.9 0\nCHANNELS 3 Xrotation Zrotation Yrotation\n"
      "JOINT rFoot\n{\nOFFSET -0.3 -17.9 -1\nCHANNELS 3 Xrotation Yrotation Zrotation\nEnd Site\n{\nOFFSET 0 -2 6\n}\n}\n}\n}\n"
      "}\nMOTION\nFrames: 1\nFrame Time: 0.04\n";
    QByteArray bvh(text);
    for (int i = 0; i < 6 + 18 * 3; i++) bvh += "0 ";
    bvh += "\n";
    const AnimFile::Result r = AnimFile::parseBvh(bvh);
    if (!r.ok()) abort();
    return *r.animation;
  }();
  return anim;
}

static void checkSource(const GltfImport::SourceResult& s)
{
  if (!s.ok())
  {
    check(!s.error.isEmpty());
    return;
  }
  check(s.error.isEmpty());
  const AnimFile::Animation& a = *s.animation;
  check(Retarget::validate(a, true).isEmpty());
  check(a.joints.size() >= 1 && a.joints.size() <= GltfImport::MAX_JOINTS);
  check(a.frames >= 1 && a.frames <= GltfImport::MAX_FRAMES);
}

static void checkMesh(const QByteArray& bytes)
{
  const GltfImport::MeshResult m = GltfImport::readMesh(bytes);
  if (m.ok())
  {
    check(m.error.isEmpty());
    check(m.mesh->positions.size() % 9 == 0 && m.mesh->positions.size() == m.mesh->normals.size());
    check(qint64(m.mesh->positions.size() / 9) <= GltfImport::MAX_MESH_TRIANGLES);
  }
  else check(!m.error.isEmpty());

  const MeshFile::Result r = MeshFile::read(bytes);
  if (!r.ok())
  {
    check(!r.error.isEmpty());
    return;
  }
  check(r.error.isEmpty());
  const MeshFile::Shape& s = *r.shape;
  check(s.vertices.size() % 9 == 0 && !s.vertices.empty() && s.vertices.size() == s.normals.size());
  check(s.triangleCount() <= MeshFile::MAX_TRIANGLES);
  for (float v : s.vertices) check(std::isfinite(v) && v >= -0.5001f && v <= 0.5001f);
  for (float v : s.normals) check(std::isfinite(v) && std::fabs(v) <= 1.0001f);
  for (int a = 0; a < 3; a++)
    check(std::isfinite(s.size[a]) && s.size[a] >= float(MeshFile::MIN_SIZE_METRES) * 0.999f && s.size[a] <= 2.1e6f);
}

static void checkRigged(const QByteArray& bytes)
{
  const GltfImport::RiggedResult r = GltfImport::readRiggedMesh(bytes);
  if (!r.ok())
  {
    check(!r.error.isEmpty());
    return;
  }
  check(r.error.isEmpty());
  const GltfImport::RiggedMeshData& m = *r.mesh;
  const size_t corners = m.positions.size() / 3;
  check(m.positions.size() % 9 == 0 && corners > 0 && m.normals.size() == m.positions.size());
  check(qint64(corners / 3) <= GltfImport::MAX_MESH_TRIANGLES);
  check(m.joints.size() == corners * 4 && m.weights.size() == corners * 4);
  check(m.jointBindPositions.size() == m.jointNodes.size() && !m.jointNodes.isEmpty());
  check(m.nodeNames.size() == m.nodeParents.size());
  for (int node : m.jointNodes) check(node >= 0 && node < m.nodeNames.size());
  for (quint16 j : m.joints) check(j < m.jointNodes.size());
  for (size_t c = 0; c < corners; c++)
  {
    float sum = 0.0f;
    for (int k = 0; k < 4; k++)
    {
      const float w = m.weights[c * 4 + size_t(k)];
      check(std::isfinite(w) && w >= 0.0f && w <= 1.0001f);
      sum += w;
    }
    check(std::fabs(sum - 1.0f) < 1e-3f);
  }

  static const QHash<QString, QString> known = {
    {"mpelvis", "mPelvis"}, {"hip", "mPelvis"}, {"mtorso", "mTorso"}, {"mchest", "mChest"},
    {"mshoulderleft", "mShoulderLeft"}, {"melbowleft", "mElbowLeft"}, {"mwristleft", "mWristLeft"},
    {"mshoulderright", "mShoulderRight"}, {"mhipleft", "mHipLeft"}, {"mhipright", "mHipRight"},
    {"mcollarleft", "mCollarLeft"}, {"mcollarright", "mCollarRight"}};
  const WornMesh::Result w = WornMesh::fromRigged(m, known);
  if (!w.ok())
  {
    check(!w.error.isEmpty());
    return;
  }
  check(w.quarterTurns >= 0 && w.quarterTurns <= 3);
  int total = 0;
  for (const PMMesh::Part& part : w.mesh->parts)
  {
    const int n = part.vertices.size();
    check(n > 0 && n <= WornMesh::MAX_PART_VERTICES && n % 3 == 0);
    check(part.normals.size() == n && part.indices.size() == n);
    check(part.joints.size() == n * PMMesh::INFLUENCES && part.weights.size() == n * PMMesh::INFLUENCES);
    for (quint16 i : part.indices) check(int(i) < n);
    for (quint8 j : part.joints) check(int(j) < w.mesh->joints.size());
    for (const QVector3D& v : part.vertices) check(std::isfinite(v.x()) && std::isfinite(v.y()) && std::isfinite(v.z()));
    total += n;
  }
  check(size_t(total) == corners);
  for (const QString& name : w.mesh->joints) check(known.values().contains(name));
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
  const QByteArray bytes(reinterpret_cast<const char*>(data), static_cast<qsizetype>(size));
  checkMesh(bytes);
  checkRigged(bytes);
  const GltfImport::ReadResult r = GltfImport::read(bytes);
  if (!r.ok())
  {
    check(!r.error.isEmpty());
    return 0;
  }
  check(r.error.isEmpty());
  const GltfImport::Document& doc = *r.document;
  check(doc.nodes.size() <= GltfImport::MAX_NODES);
  check(doc.skins.size() <= GltfImport::MAX_SKINS);
  check(doc.animations.size() <= GltfImport::MAX_ANIMATIONS);

  for (int a = 0; a < doc.animations.size() && a < 2; a++)
  {
    const GltfImport::Clip& clip = doc.animations[a];
    check(clip.start >= 0.0 && clip.end >= clip.start && clip.end <= GltfImport::MAX_KEY_TIME);
    GltfImport::Options options;
    options.animation = a;
    // keep each input fast: at most about 300 frames
    const double length = clip.end - clip.start;
    if (length * options.framesPerSecond > 300.0)
      options.framesPerSecond = std::max(GltfImport::MIN_FRAMES_PER_SECOND, 300.0 / length);
    checkSource(GltfImport::toSource(doc, options));
    options.restPose = GltfImport::RestPose::BindMatrices;
    checkSource(GltfImport::toSource(doc, options));

    options.restPose = GltfImport::RestPose::Nodes;
    const GltfImport::Result imported = GltfImport::importAnimation(bytes, target(), options);
    if (imported.ok())
    {
      check(imported.error.isEmpty());
      check(imported.animation->joints.size() == target().joints.size());
      check(Retarget::validate(*imported.animation, true).isEmpty());
    }
    else check(!imported.error.isEmpty());
  }
  return 0;
}
