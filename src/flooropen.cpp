/*
 * PinglyMotion - put the body on the floor of the open animation, see flooropen.h
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "flooropen.h"

#include "animation.h"
#include "bvh.h"
#include "floorfit.h"

#include <QObject>

#include <cmath>

namespace FloorOpen
{

QMap<int,FrameData> shiftPositions(const QMap<int,FrameData>& positions,double shift)
{
  QMap<int,FrameData> out=positions;
  bool later=false;
  for(auto it=out.begin();it!=out.end();++it)
  {
    if(it.key()<1) continue;
    QVector3D p=it->position();
    p.setY(p.y()+float(shift));
    it->setPosition(p);
    later=true;
  }
  if(!later && out.contains(0))
  {
    const FrameData& first=out.value(0);
    QVector3D p=first.position();
    p.setY(p.y()+float(shift));
    out.insert(1,FrameData(1,p,first.rotation()));
  }
  return out;
}

Outcome apply(BVH& bvh,Animation* anim)
{
  Outcome outcome;
  if(!anim)
  {
    outcome.error=QObject::tr("Open an animation first.");
    return outcome;
  }
  const AnimFile::Animation before=bvh.snapshot(anim,AnimFile::Format::Bvh);
  const FloorFit::Measure m=FloorFit::measure(before,1);
  if(!m.ok())
  {
    outcome.error=m.error;
    return outcome;
  }
  outcome.gap=m.gap;
  outcome.lowestPart=m.lowestPart;
  outcome.lowestFrame=m.lowestFrame+1;
  if(std::fabs(m.gap)<=FloorFit::TOLERANCE) return outcome;

  Animation::Snapshot state=anim->snapshot();
  if(state.keys.isEmpty() || !state.keys[0].contains(0))
  {
    outcome.error=QObject::tr("The hip has no position in frame 1.");
    return outcome;
  }
  state.keys[0]=shiftPositions(state.keys[0],-m.gap);
  outcome.shift=-m.gap;
  anim->restore(state);
  anim->setDirty(true);
  return outcome;
}

}
