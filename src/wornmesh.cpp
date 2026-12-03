/*
 * PinglyMotion - a mesh that bends with the skeleton (WP-10 A2). See wornmesh.h.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "wornmesh.h"

#include <QObject>
#include <QVector3D>

#include <cmath>

namespace WornMesh
{

QString collisionVolumeJoint(const QString& name)
{
  // the collision volumes of the Second Life skeleton (avatar_skeleton.xml) and the joint each hangs on
  static const QHash<QString,QString> volumes={
    {"PELVIS","mPelvis"},{"BUTT","mPelvis"},
    {"BELLY","mTorso"},{"LEFT_HANDLE","mTorso"},{"RIGHT_HANDLE","mTorso"},{"LOWER_BACK","mTorso"},
    {"CHEST","mChest"},{"LEFT_PEC","mChest"},{"RIGHT_PEC","mChest"},{"UPPER_BACK","mChest"},
    {"NECK","mNeck"},{"HEAD","mHead"},
    {"L_CLAVICLE","mCollarLeft"},{"L_UPPER_ARM","mShoulderLeft"},{"L_LOWER_ARM","mElbowLeft"},{"L_HAND","mWristLeft"},
    {"R_CLAVICLE","mCollarRight"},{"R_UPPER_ARM","mShoulderRight"},{"R_LOWER_ARM","mElbowRight"},{"R_HAND","mWristRight"},
    {"L_UPPER_LEG","mHipLeft"},{"L_LOWER_LEG","mKneeLeft"},{"L_FOOT","mAnkleLeft"},
    {"R_UPPER_LEG","mHipRight"},{"R_LOWER_LEG","mKneeRight"},{"R_FOOT","mAnkleRight"},
  };
  return volumes.value(name.trimmed().toUpper());
}

QString slName(const QString& name,const QHash<QString,QString>& known)
{
  const QString key=name.trimmed().toLower();
  if(key.isEmpty()) return QString();
  const QString direct=known.value(key);
  if(!direct.isEmpty()) return direct;
  const QString volume=collisionVolumeJoint(name);
  if(!volume.isEmpty() && known.contains(volume.toLower())) return volume;
  return QString();
}

namespace
{
  // turns a point of the file round its up axis by quarter turns (+x towards -z per quarter, see quarterTurn())
  QVector3D turned(const QVector3D& v,int quarters)
  {
    switch(quarters&3)
    {
      case 1: return QVector3D(v.z(),v.y(),-v.x());
      case 2: return QVector3D(-v.x(),v.y(),-v.z());
      case 3: return QVector3D(-v.z(),v.y(),v.x());
      default: return v;
    }
  }

  // file axes once turned (x left, y up, z front, as the 3D view) -> Second Life (x front, y left, z up)
  QVector3D toSl(const QVector3D& v)
  {
    return QVector3D(v.z(),v.x(),v.y());
  }

  bool finite(const QVector3D& v)
  {
    return std::isfinite(v.x()) && std::isfinite(v.y()) && std::isfinite(v.z());
  }
}

Result fromRigged(const GltfImport::RiggedMeshData& data,const QHash<QString,QString>& known)
{
  Result result;
  const int corners=int(data.positions.size()/3);
  const int jointCount=data.jointNodes.size();
  const int nodeCount=data.nodeNames.size();
  if(corners<3 || corners%3 || data.normals.size()!=data.positions.size()
     || data.joints.size()!=size_t(corners)*GltfImport::RIGGED_INFLUENCES
     || data.weights.size()!=data.joints.size() || data.jointBindPositions.size()!=jointCount
     || data.nodeParents.size()!=nodeCount || jointCount<1)
  {
    result.error=QObject::tr("The mesh data is not complete.");
    return result;
  }

  // the SL joint each joint of the file follows; exact: its own name is known
  QVector<QString> jointSl(jointCount);
  QVector<bool> exact(jointCount,false);
  int unknown=0;
  for(int g=0;g<jointCount;g++)
  {
    int node=data.jointNodes[g];
    if(node<0 || node>=nodeCount) { result.error=QObject::tr("The mesh data is not complete."); return result; }
    int steps=0;
    while(node>=0 && node<nodeCount && steps++<=nodeCount)
    {
      const QString sl=slName(data.nodeNames[node],known);
      if(!sl.isEmpty())
      {
        jointSl[g]=sl;
        exact[g]=steps==1;
        break;
      }
      node=data.nodeParents[node];
    }
    if(!exact[g]) unknown++;
  }
  bool anyKnown=false;
  for(const QString& sl : jointSl) if(!sl.isEmpty()) anyKnown=true;
  if(!anyKnown)
  {
    result.error=QObject::tr("The skeleton in this file does not use Second Life joint names (mPelvis, mTorso, mShoulderLeft ...). "
                             "Rig the mesh in Blender to the Second Life skeleton (for example with Avastar or Bento Buddy) and export again.");
    return result;
  }
  if(unknown>0)
    result.notes << QObject::tr("%n joint(s) with names the program does not know follow the nearest known joint above them.","",unknown);

  // which way the figure faces: the left joints must be on the figure's left (+x of the view)
  static const char* const pairs[][2]={
    {"mHipLeft","mHipRight"},{"mShoulderLeft","mShoulderRight"},{"mCollarLeft","mCollarRight"},
    {"mElbowLeft","mElbowRight"},{"mKneeLeft","mKneeRight"},{"mWristLeft","mWristRight"},{"mAnkleLeft","mAnkleRight"},
    {"mEyeLeft","mEyeRight"}};
  QHash<QString,QVector3D> exactBind;
  for(int g=0;g<jointCount;g++)
    if(exact[g] && !exactBind.contains(jointSl[g]) && finite(data.jointBindPositions[g])) exactBind.insert(jointSl[g],data.jointBindPositions[g]);
  QVector3D across;
  for(const auto& pair : pairs)
  {
    const QString left=QString::fromLatin1(pair[0]),right=QString::fromLatin1(pair[1]);
    if(exactBind.contains(left) && exactBind.contains(right)) across+=exactBind.value(left)-exactBind.value(right);
  }
  int quarters=0;
  if(std::fabs(across.x())+std::fabs(across.z())>1.0e-6f)
  {
    // the turn that brings "across" closest to +x: 0 keeps x, 1 brings +z, 2 brings -x, 3 brings -z there
    const float options[4]={across.x(),across.z(),-across.x(),-across.z()};
    for(int k=1;k<4;k++) if(options[k]>options[quarters]) quarters=k;
  }
  result.quarterTurns=quarters;
  if(quarters!=0) result.notes << QObject::tr("The mesh faced another way and was turned to face the front.");

  // move the mesh so its pelvis is at the program's pelvis
  QVector3D shift;
  if(exactBind.contains(QStringLiteral("mPelvis")))
  {
    shift=QVector3D(0.0f,PELVIS_HEIGHT,0.0f)-turned(exactBind.value(QStringLiteral("mPelvis")),quarters);
    if(!finite(shift)) shift=QVector3D();
    if(shift.length()>0.05f) result.notes << QObject::tr("The mesh was moved to fit the figure's pelvis.");
  }

  PMMesh mesh;
  QHash<QString,int> used;
  auto useJoint=[&](const QString& sl) -> int
  {
    const auto it=used.constFind(sl);
    if(it!=used.constEnd()) return it.value();
    const int index=mesh.joints.size();
    mesh.joints << sl;
    used.insert(sl,index);
    return index;
  };
  if(jointCount>255)
  {
    result.error=QObject::tr("The skeleton has too many joints.");
    return result;
  }

  bool unweighted=false;
  PMMesh::Part part;
  auto finishPart=[&]()
  {
    if(part.vertices.isEmpty()) return;
    part.name=QObject::tr("Mesh %1").arg(mesh.parts.size()+1);
    mesh.parts << part;
    part=PMMesh::Part();
  };
  for(int c=0;c<corners;c++)
  {
    if(part.vertices.size()+3>MAX_PART_VERTICES && c%3==0) finishPart();
    const size_t at=size_t(c)*3;
    QVector3D position(data.positions[at],data.positions[at+1],data.positions[at+2]);
    QVector3D normal(data.normals[at],data.normals[at+1],data.normals[at+2]);
    position=toSl(turned(position,quarters)+shift);
    normal=toSl(turned(normal,quarters));
    if(!finite(position)) { result.error=QObject::tr("The mesh has a corner that is not a number."); return result; }
    if(!finite(normal) || normal.isNull()) normal=QVector3D(0.0f,0.0f,1.0f);

    // the four joints of the corner by SL joint: joints the program does not know are left out,
    // two joints of the file that follow the same SL joint are added together
    int chosen[PMMesh::INFLUENCES];
    float weights[PMMesh::INFLUENCES]={0.0f,0.0f,0.0f,0.0f};
    int filled=0;
    float sum=0.0f;
    for(int k=0;k<GltfImport::RIGGED_INFLUENCES;k++)
    {
      const size_t i=size_t(c)*GltfImport::RIGGED_INFLUENCES+size_t(k);
      const float w=data.weights[i];
      const int g=data.joints[i];
      if(!(w>0.0f) || g<0 || g>=jointCount || jointSl[g].isEmpty()) continue;
      const int joint=useJoint(jointSl[g]);
      int slot=-1;
      for(int s=0;s<filled;s++) if(chosen[s]==joint) slot=s;
      if(slot<0) { slot=filled++; chosen[slot]=joint; }
      weights[slot]+=w;
      sum+=w;
    }
    if(filled==0)
    {
      // nothing it follows is known: it follows the pelvis
      chosen[0]=useJoint(known.value(QStringLiteral("mpelvis"),QStringLiteral("mPelvis")));
      weights[0]=sum=1.0f;
      filled=1;
      unweighted=true;
    }
    part.vertices << position;
    part.normals << normal.normalized();
    for(int k=0;k<PMMesh::INFLUENCES;k++)
    {
      part.joints << quint8(k<filled ? chosen[k] : chosen[0]);
      part.weights << (k<filled ? weights[k]/sum : 0.0f);
    }
    part.indices << quint16(part.vertices.size()-1);
  }
  finishPart();
  if(unweighted) result.notes << QObject::tr("Some corners follow no known joint and follow the pelvis.");
  result.notes+=data.notes;
  result.mesh=std::move(mesh);
  return result;
}

}
