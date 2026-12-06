/*
 * PinglyMotion - glTF import: sampling the animation and making the source animation (toSource, importAnimation)
 *
 * Part of the glTF 2.0 animation import (issue #12, gltfimport.h); gltfimport.cpp reads and checks the file.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "gltfimport.h"
#include "mathutil.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QGenericMatrix>
#include <QObject>
#include <QSet>
#include <QtEndian>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <vector>
#include "gltfimport_internal.h"

namespace GltfImport
{

using detail::addNote;

namespace detail
{
QMatrix4x4 trs(const QVector3D& t,const QQuaternion& r,const QVector3D& s)
{
  QMatrix4x4 m;
  m.translate(t);
  m.rotate(r);
  m.scale(s);
  return m;
}
}

namespace
{
  using MathUtil::finite;
  using detail::trs;

  // ---------------------------------------------------------------------
  // sampling
  // ---------------------------------------------------------------------

  QQuaternion slerpShort(QQuaternion a,QQuaternion b,float s)
  {
    float dot=QQuaternion::dotProduct(a,b);
    if(dot<0.0f) { b=-b; dot=-dot; }
    if(dot>0.9995f) return (a*(1.0f-s)+b*s).normalized();
    const float theta=std::acos(std::min(dot,1.0f));
    const float sinTheta=std::sin(theta);
    return (a*(std::sin((1.0f-s)*theta)/sinTheta)+b*(std::sin(s*theta)/sinTheta)).normalized();
  }

  // the value of a channel at time t: n numbers into out
  void sample(const Channel& ch,double t,float* out)
  {
    const int n=ch.components();
    const int keys=int(ch.times.size());
    const bool cubic=ch.interpolation==Interpolation::CubicSpline;
    auto value=[&](int k) { return ch.values.data()+static_cast<size_t>(cubic ? 3*k+1 : k)*n; };
    if(keys==1 || t<=ch.times.front()) { std::copy(value(0),value(0)+n,out); return; }
    if(t>=ch.times.back()) { std::copy(value(keys-1),value(keys-1)+n,out); return; }
    // the last key at or before t
    const int k=int(std::upper_bound(ch.times.begin(),ch.times.end(),float(t))-ch.times.begin())-1;
    const int k0=std::clamp(k,0,keys-2);
    const double t0=ch.times[k0],t1=ch.times[k0+1];
    const float s=float(std::clamp((t-t0)/(t1-t0),0.0,1.0));
    const float* v0=value(k0);
    const float* v1=value(k0+1);
    switch(ch.interpolation)
    {
      case Interpolation::Step:
        std::copy(v0,v0+n,out);
        return;
      case Interpolation::Linear:
        if(n==4)
        {
          const QQuaternion q=slerpShort(QQuaternion(v0[3],v0[0],v0[1],v0[2]),QQuaternion(v1[3],v1[0],v1[1],v1[2]),s);
          out[0]=q.x(); out[1]=q.y(); out[2]=q.z(); out[3]=q.scalar();
        }
        else for(int c=0;c<n;c++) out[c]=v0[c]+(v1[c]-v0[c])*s;
        return;
      case Interpolation::CubicSpline:
      {
        const float dt=float(t1-t0);
        const float* b0=ch.values.data()+static_cast<size_t>(3*k0+2)*n;   // out-tangent of k0
        const float* a1=ch.values.data()+static_cast<size_t>(3*(k0+1))*n; // in-tangent of k0+1
        const float s2=s*s,s3=s2*s;
        const float h00=2*s3-3*s2+1,h10=s3-2*s2+s,h01=-2*s3+3*s2,h11=s3-s2;
        for(int c=0;c<n;c++) out[c]=h00*v0[c]+h10*dt*b0[c]+h01*v1[c]+h11*dt*a1[c];
        if(n==4)
        {
          const double len=std::sqrt(double(out[0])*out[0]+double(out[1])*out[1]+double(out[2])*out[2]+double(out[3])*out[3]);
          if(len>1e-6 && std::isfinite(len)) for(int c=0;c<4;c++) out[c]=float(out[c]/len);
          else std::copy(v0,v0+n,out);
        }
        return;
      }
    }
  }

  // the turn part of a matrix (columns normalised); false if it has none
  bool rotationOf(const QMatrix4x4& m,QQuaternion& q)
  {
    QVector3D col[3];
    for(int c=0;c<3;c++)
    {
      col[c]=m.column(c).toVector3D();
      const float len=col[c].length();
      if(!std::isfinite(len) || len<1e-8f) return false;
      col[c]/=len;
    }
    if(QVector3D::dotProduct(QVector3D::crossProduct(col[0],col[1]),col[2])<=0.0f) return false;
    QMatrix3x3 r;
    for(int row=0;row<3;row++)
      for(int c=0;c<3;c++) r(row,c)=col[c][row];
    q=QQuaternion::fromRotationMatrix(r).normalized();
    return std::isfinite(q.scalar()) && std::isfinite(q.x()) && std::isfinite(q.y()) && std::isfinite(q.z());
  }

  QString checkDocument(const Document& doc)
  {
    const int n=doc.nodes.size();
    if(n>MAX_NODES) return QObject::tr("The file has too many nodes.");
    for(int i=0;i<n;i++)
    {
      const int p=doc.nodes[i].parent;
      if(p<-1 || p>=n || p==i) return QObject::tr("The node tree is broken.");
    }
    // loops
    for(int i=0;i<n;i++)
    {
      int k=i,steps=0;
      while(k>=0)
      {
        if(++steps>MAX_NODE_DEPTH+1) return QObject::tr("The nodes are nested too deeply or form a loop.");
        k=doc.nodes[k].parent;
      }
    }
    for(const Skin& s : doc.skins)
    {
      if(s.joints.isEmpty() || s.joints.size()>MAX_JOINTS) return QObject::tr("A skin has no joints or too many.");
      for(int j : s.joints) if(j<0 || j>=n) return QObject::tr("A skin names a node that does not exist.");
      if(!s.inverseBind.empty() && int(s.inverseBind.size())!=s.joints.size())
        return QObject::tr("A skin has the wrong number of bind matrices.");
    }
    for(const Clip& c : doc.animations)
    {
      if(c.channels.size()>MAX_CHANNELS) return QObject::tr("An animation has too many channels.");
      for(const Channel& ch : c.channels)
      {
        if(ch.node<0 || ch.node>=n) return QObject::tr("An animation moves a node that does not exist.");
        const size_t keys=ch.times.size();
        const size_t per=ch.interpolation==Interpolation::CubicSpline ? 3 : 1;
        if(keys<1 || keys>size_t(MAX_KEYS) || ch.values.size()!=keys*per*size_t(ch.components()))
          return QObject::tr("An animation channel has the wrong number of values.");
        for(size_t k=0;k<keys;k++)
          if(!(ch.times[k]>=0.0f && ch.times[k]<=MAX_KEY_TIME) || (k>0 && !(ch.times[k]>ch.times[k-1])))
            return QObject::tr("The key times do not rise.");
        for(float v : ch.values) if(!std::isfinite(v)) return QObject::tr("An animation value is not finite.");
      }
    }
    return QString();
  }
}

SourceResult toSource(const Document& doc,const Options& options)
{
  SourceResult r;
  auto failed=[&](const QString& error) { r.error=error; r.animation.reset(); return r; };

  const QString broken=checkDocument(doc);
  if(!broken.isEmpty()) return failed(broken);
  if(doc.animations.isEmpty()) return failed(QObject::tr("The file has no animation."));
  if(options.animation<0 || options.animation>=doc.animations.size())
    return failed(QObject::tr("The chosen animation does not exist."));
  if(!(options.framesPerSecond>=MIN_FRAMES_PER_SECOND && options.framesPerSecond<=MAX_FRAMES_PER_SECOND))
    return failed(QObject::tr("The frame rate must be from %1 to %2 frames per second.")
                  .arg(MIN_FRAMES_PER_SECOND).arg(MAX_FRAMES_PER_SECOND));
  const Clip& clip=doc.animations[options.animation];
  r.notes=clip.ignored;
  if(clip.channels.isEmpty()) return failed(QObject::tr("The animation has no turn or move keys."));

  const int n=doc.nodes.size();
  auto isAncestor=[&](int a,int b)    // a is an ancestor of b (or b itself)
  {
    for(int k=b;k>=0;k=doc.nodes[k].parent) if(k==a) return true;
    return false;
  };

  // the joints: the skin's, or without a skin every animated node and the
  // nodes between them
  QVector<int> joints;
  const Skin* skin=nullptr;
  if(!doc.skins.isEmpty())
  {
    if(options.skin<0 || options.skin>=doc.skins.size()) return failed(QObject::tr("The chosen skin does not exist."));
    skin=&doc.skins[options.skin];
    joints=skin->joints;
  }
  else
  {
    QSet<int> set;
    for(const Channel& ch : clip.channels) set.insert(ch.node);
    joints=QVector<int>(set.begin(),set.end());
    std::sort(joints.begin(),joints.end());
    addNote(r.notes,QObject::tr("The file has no skin; the animated nodes are used as the skeleton."));
  }
  if(options.restPose==RestPose::BindMatrices && (!skin || skin->inverseBind.empty()))
    return failed(QObject::tr("The file has no bind pose (no inverse bind matrices)."));

  // the roots of the joints; with more than one, their nearest common
  // ancestor joins as the root, or an empty root at the origin
  QVector<char> inSet(n,0);
  for(int j : joints) inSet[j]=1;
  auto jointParent=[&](int node)
  {
    for(int k=doc.nodes[node].parent;k>=0;k=doc.nodes[k].parent) if(inSet[k]) return k;
    return -1;
  };
  QVector<int> roots;
  for(int j : joints) if(jointParent(j)<0) roots << j;
  bool virtualRoot=false;
  if(roots.size()>1)
  {
    int common=-1;
    for(int k=roots[0];k>=0 && common<0;k=doc.nodes[k].parent)
    {
      bool all=true;
      for(int other : roots) if(!isAncestor(k,other)) { all=false; break; }
      if(all) common=k;
    }
    if(common>=0)
    {
      joints.prepend(common);
      inSet[common]=1;
    }
    else virtualRoot=true;
  }
  const int total=joints.size()+(virtualRoot ? 1 : 0);
  if(total>MAX_JOINTS) return failed(QObject::tr("The skeleton has more than %1 joints.").arg(MAX_JOINTS));

  // depth first order: index -1 stands for the empty root
  QHash<int,QVector<int>> kids;   // node (or -1) -> joint nodes below it, in skin order
  for(int j : joints)
  {
    if(!inSet[j]) continue;
    const int p=jointParent(j);
    kids[p<0 && virtualRoot ? -1 : p] << j;
  }
  QVector<int> order;              // node index or -1
  QVector<int> parentOf;           // index into order
  {
    QVector<QPair<int,int>> stack; // (node, parent position)
    if(virtualRoot) stack << qMakePair(-1,-1);
    else stack << qMakePair(roots.size()>1 ? joints.front() : roots.front(),-1);
    while(!stack.isEmpty())
    {
      const auto top=stack.takeLast();
      const int pos=order.size();
      order << top.first;
      parentOf << top.second;
      const QVector<int> below=kids.value(top.first);
      for(int i=below.size()-1;i>=0;i--)
        if(below[i]!=top.first) stack << qMakePair(below[i],pos);
      if(order.size()>total) return failed(QObject::tr("The skeleton is broken."));
    }
  }
  if(order.size()!=total) return failed(QObject::tr("The joints of the skin do not form one tree."));

  // the nodes whose transforms are needed: the joints and all their ancestors
  QVector<char> needed(n,0);
  for(int node : order)
    for(int k=node;k>=0 && !needed[k];k=doc.nodes[k].parent) needed[k]=1;
  QVector<int> nodeOrder;          // parents before children
  {
    QVector<int> depth(n,-1);
    for(int i=0;i<n;i++)
    {
      if(!needed[i]) continue;
      int d=0;
      for(int k=doc.nodes[i].parent;k>=0;k=doc.nodes[k].parent) d++;
      depth[i]=d;
      nodeOrder << i;
    }
    std::stable_sort(nodeOrder.begin(),nodeOrder.end(),[&](int a,int b) { return depth[a]<depth[b]; });
  }

  // channels by node
  QHash<int,const Channel*> rotationChannel,translationChannel;
  int unused=0;
  for(const Channel& ch : clip.channels)
  {
    if(!needed[ch.node]) { unused++; continue; }
    (ch.path==Path::Rotation ? rotationChannel : translationChannel).insert(ch.node,&ch);
  }
  if(unused) addNote(r.notes,QObject::tr("%n animation channel(s) move nodes outside the skeleton and are ignored.","",unused));
  bool movesJoint=false;
  for(int node : order) if(node>=0 && (rotationChannel.contains(node) || translationChannel.contains(node))) movesJoint=true;
  if(!movesJoint && order.size()>0)
  {
    bool moves=false;
    for(int node : nodeOrder) if(rotationChannel.contains(node) || translationChannel.contains(node)) moves=true;
    if(!moves) return failed(QObject::tr("The animation does not move any joint of the skeleton."));
  }

  // frames, checked before anything is allocated for them
  const double length=clip.end-clip.start;
  const double frameCount=std::floor(length*options.framesPerSecond+0.5)+1.0;
  if(!std::isfinite(frameCount) || frameCount>MAX_FRAMES)
    return failed(QObject::tr("The animation is too long: more than %1 frames at %2 frames per second.")
                  .arg(MAX_FRAMES).arg(options.framesPerSecond));
  const int frames=int(frameCount);
  if(length>SL_MAX_SECONDS)
    addNote(r.notes,QObject::tr("The animation is longer than %1 seconds; Second Life does not accept that on upload.")
            .arg(SL_MAX_SECONDS));

  // world transforms of the needed nodes at one time (time < 0: rest pose)
  std::vector<QMatrix4x4> world(static_cast<size_t>(n));
  std::vector<QQuaternion> worldTurn(static_cast<size_t>(n));
  auto pose=[&](double time)
  {
    for(int i : nodeOrder)
    {
      const Node& node=doc.nodes[i];
      QVector3D t=node.translation;
      QQuaternion q=node.rotation;
      if(time>=0.0)
      {
        float v[4];
        if(const Channel* ch=translationChannel.value(i,nullptr)) { sample(*ch,time,v); t=QVector3D(v[0],v[1],v[2]); }
        if(const Channel* ch=rotationChannel.value(i,nullptr)) { sample(*ch,time,v); q=QQuaternion(v[3],v[0],v[1],v[2]); }
      }
      const QMatrix4x4 local=trs(t,q,node.scale);
      const int p=node.parent;
      world[i]=p>=0 ? world[p]*local : local;
      worldTurn[i]=p>=0 ? (worldTurn[p]*q).normalized() : q.normalized();
    }
  };

  // the rest pose of every joint, in world space
  const int nj=order.size();
  std::vector<QQuaternion> restTurn(static_cast<size_t>(nj));
  std::vector<QVector3D> restPos(static_cast<size_t>(nj));
  pose(-1.0);
  if(options.restPose==RestPose::Nodes)
  {
    for(int j=0;j<nj;j++)
      if(order[j]>=0)
      {
        restTurn[j]=worldTurn[order[j]];
        restPos[j]=world[order[j]].column(3).toVector3D();
      }
  }
  else
  {
    // the mesh node that uses this skin places the bind pose in the world
    QMatrix4x4 meshWorld;
    for(int i=0;i<n;i++)
      if(doc.nodes[i].skin==options.skin)
      {
        QMatrix4x4 m;
        for(int k=i;k>=0;k=doc.nodes[k].parent)
          m=trs(doc.nodes[k].translation,doc.nodes[k].rotation,doc.nodes[k].scale)*m;
        meshWorld=m;
        break;
      }
    for(int j=0;j<nj;j++)
    {
      const int node=order[j];
      if(node<0) continue;
      const int s=int(skin->joints.indexOf(node));
      if(s<0)
      {
        // the common ancestor that was added: its own rest pose
        restTurn[j]=worldTurn[node];
        restPos[j]=world[node].column(3).toVector3D();
        continue;
      }
      bool invertible=false;
      const QMatrix4x4 bind=meshWorld*skin->inverseBind[static_cast<size_t>(s)].inverted(&invertible);
      if(!invertible || !rotationOf(bind,restTurn[j]))
        return failed(QObject::tr("A bind matrix of the skin is not usable."));
      restPos[j]=bind.column(3).toVector3D();
    }
  }
  for(int j=0;j<nj;j++)
    if(!finite(restPos[j]) || restPos[j].length()>MAX_COORDINATE)
      return failed(QObject::tr("The rest pose has positions that are not usable."));

  // the BVH style skeleton
  AnimFile::Animation anim;
  anim.format=AnimFile::Format::Bvh;
  anim.joints.resize(nj);
  int values=0;
  for(int j=0;j<nj;j++)
  {
    AnimFile::Joint& joint=anim.joints[j];
    const int node=order[j];
    joint.name=node>=0 ? doc.nodes[node].name : QStringLiteral("Root");
    if(joint.name.trimmed().isEmpty()) joint.name=QStringLiteral("node%1").arg(node);
    joint.parent=parentOf[j];
    joint.kind=j==0 ? AnimFile::JointKind::Root : AnimFile::JointKind::Joint;
    joint.depth=j==0 ? 0 : anim.joints[joint.parent].depth+1;
    if(joint.depth>AnimFile::MAX_DEPTH) return failed(QObject::tr("The joints are nested too deeply."));
    const QVector3D offset=j==0 ? QVector3D() : restPos[j]-restPos[joint.parent];
    for(int c=0;c<3;c++) joint.offset[c]=offset[c];
    joint.firstValue=values;
    if(j==0 || (node>=0 && translationChannel.contains(node)))
      joint.channels << AnimFile::Channel::XPosition << AnimFile::Channel::YPosition << AnimFile::Channel::ZPosition;
    joint.channels << AnimFile::Channel::XRotation << AnimFile::Channel::YRotation << AnimFile::Channel::ZRotation;
    values+=joint.channels.size();
  }
  anim.frames=frames;
  anim.frameTime=1.0/options.framesPerSecond;
  anim.valuesPerFrame=values;
  anim.loopOut=frames;
  anim.values.assign(static_cast<size_t>(frames)*static_cast<size_t>(values),0.0f);

  std::vector<QQuaternion> restInv(static_cast<size_t>(nj));
  for(int j=0;j<nj;j++) restInv[j]=restTurn[j].conjugated();
  std::vector<QQuaternion> bvhWorld(static_cast<size_t>(nj));
  std::vector<QVector3D> pos(static_cast<size_t>(nj));
  for(int f=0;f<frames;f++)
  {
    const double time=std::min(clip.start+f/options.framesPerSecond,clip.end);
    pose(time);
    float* row=anim.values.data()+static_cast<size_t>(f)*static_cast<size_t>(values);
    for(int j=0;j<nj;j++)
    {
      const int node=order[j];
      // the turn away from the rest pose, in world space
      bvhWorld[j]=node>=0 ? (worldTurn[node]*restInv[j]).normalized() : QQuaternion();
      pos[j]=node>=0 ? world[node].column(3).toVector3D() : QVector3D();
      const AnimFile::Joint& joint=anim.joints[j];
      const int p=joint.parent;
      const QQuaternion local=p>=0 ? (bvhWorld[p].conjugated()*bvhWorld[j]).normalized() : bvhWorld[j];
      float angles[3];
      Retarget::quaternionToEuler(local,AnimFile::RotationOrder::XYZ,angles);
      int c=0;
      if(joint.channels.size()==6)
      {
        QVector3D move=pos[j];
        if(p>=0)
          move=bvhWorld[p].conjugated().rotatedVector(pos[j]-pos[p])-
               QVector3D(float(joint.offset[0]),float(joint.offset[1]),float(joint.offset[2]));
        for(;c<3;c++) row[joint.firstValue+c]=move[c];
      }
      for(int a=0;a<3;a++) row[joint.firstValue+c+a]=angles[a];
    }
  }
  for(float v : anim.values)
    if(!std::isfinite(v) || std::fabs(v)>MAX_COORDINATE)
      return failed(QObject::tr("The animation has positions that are not usable."));

  const QString invalid=Retarget::validate(anim,true);
  if(!invalid.isEmpty()) return failed(QObject::tr("The animation cannot be used: %1").arg(invalid));
  r.animation=std::move(anim);
  return r;
}

Result importAnimation(const QByteArray& data,const AnimFile::Animation& target,const Options& options)
{
  Result result;
  const ReadResult read=GltfImport::read(data);
  if(!read.ok()) { result.error=read.error; return result; }
  const SourceResult source=toSource(*read.document,options);
  result.notes=source.notes;
  if(!source.ok()) { result.error=source.error; return result; }
  Retarget::Result retargeted=Retarget::retarget(*source.animation,target,options.retarget);
  result.mapping=retargeted.mapping;
  if(!retargeted.ok()) { result.error=retargeted.error; return result; }
  result.animation=std::move(retargeted.animation);
  return result;
}

}
