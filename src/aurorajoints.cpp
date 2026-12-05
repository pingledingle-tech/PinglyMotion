/*
 * PinglyMotion - joints on and off for the live link to Aurora (see aurorajoints.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "aurorajoints.h"

#include "bvhnode.h"

#include <QJsonArray>

namespace AuroraJoints
{

QJsonObject leaveOut(const QJsonObject& pose,const QSet<QString>& off)
{
  if(off.isEmpty()) return pose;
  QJsonObject result=pose;
  QJsonObject rotations=pose.value(QStringLiteral("rotations")).toObject();
  for(const QString& name : off)
    rotations.remove(name);
  result[QStringLiteral("rotations")]=rotations;
  if(off.contains(positionTrack()))
    result.remove(QStringLiteral("positions"));
  return result;
}

void holdStill(AnimFile::Animation& model,const QSet<QString>& off)
{
  if(off.isEmpty() || model.frames<2 || model.valuesPerFrame<=0) return;
  const size_t perFrame=size_t(model.valuesPerFrame);
  if(model.values.size()<perFrame*size_t(model.frames)) return;
  const bool positionOff=off.contains(positionTrack());
  for(const AnimFile::Joint& joint : model.joints)
  {
    if(joint.kind==AnimFile::JointKind::EndSite) continue;
    const bool rotationOff=off.contains(joint.name);
    if(!rotationOff && !positionOff) continue;
    for(int k=0;k<joint.channels.size();k++)
    {
      const bool position=AnimFile::isPosition(joint.channels[k]);
      if(position ? !positionOff : !rotationOff) continue;
      const size_t index=size_t(joint.firstValue+k);
      if(index>=perFrame) continue;
      const float first=model.values[index];
      for(int frame=1;frame<model.frames;frame++)
        model.values[size_t(frame)*perFrame+index]=first;
    }
  }
}

namespace
{
  void collect(BVHNode* node,QStringList& names)
  {
    if(!node || node->type==BVH_END) return;
    names<<node->name();
    for(int i=0;i<node->numChildren();i++)
      collect(node->child(i),names);
  }
}

QStringList limb(BVHNode* node)
{
  QStringList names;
  if(!node) return names;
  if(node->type==BVH_POS) return {positionTrack()};
  collect(node,names);
  return names;
}

}
