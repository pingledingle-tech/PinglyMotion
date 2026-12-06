/*
 * PinglyMotion – retargeting core: what the two retarget files share (retarget.cpp, retargetmotion.cpp)
 *
 * The Second Life joint table and a few small skeleton checks. Only for those two files.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef PINGLYMOTION_RETARGET_INTERNAL_H
#define PINGLYMOTION_RETARGET_INTERNAL_H

#include "retarget.h"
#include "mathutil.h"
#include "rotation.h"

#include <QHash>
#include <QObject>
#include <QSet>
#include <QVector3D>

#include <algorithm>
#include <cmath>


namespace Retarget
{

using AnimFile::Animation;
using AnimFile::Channel;
using AnimFile::Joint;
using AnimFile::JointKind;
using AnimFile::RotationOrder;

namespace
{
  constexpr double PI=3.14159265358979323846;

  // ---------------------------------------------------------------------
  // the Second Life side: the joints that take part in retargeting
  // ---------------------------------------------------------------------

  struct SlJoint
  {
    QString chain;     // canonical chain, for example "upperarm.L"
    QString name;      // Second Life name, for example "mShoulderLeft"
    QString oldName;   // the name in the old 19 joint files (bin/data/TPose.bvh), may be empty
    QString aim;       // the SL joint this bone points to in the rest pose, empty for an end
  };

  [[maybe_unused]] QVector<SlJoint> makeSlTable()
  {
    QVector<SlJoint> t;
    t << SlJoint{"pelvis","mPelvis","hip","mTorso"}
      << SlJoint{"spine","mTorso","abdomen","mChest"}
      << SlJoint{"spine","mChest","chest","mNeck"}
      << SlJoint{"neck","mNeck","neck","mHead"}
      << SlJoint{"head","mHead","head",""};

    const char* sides[2][3]={{"Left","l","L"},{"Right","r","R"}};
    for(const auto& s : sides)
    {
      const QString S=QString::fromLatin1(s[0]);
      const QString o=QString::fromLatin1(s[1]);
      const QString X=QString::fromLatin1(s[2]);
      t << SlJoint{"clavicle."+X,"mCollar"+S,o+"Collar","mShoulder"+S}
        << SlJoint{"upperarm."+X,"mShoulder"+S,o+"Shldr","mElbow"+S}
        << SlJoint{"lowerarm."+X,"mElbow"+S,o+"ForeArm","mWrist"+S}
        << SlJoint{"hand."+X,"mWrist"+S,o+"Hand",""}
        << SlJoint{"thigh."+X,"mHip"+S,o+"Thigh","mKnee"+S}
        << SlJoint{"calf."+X,"mKnee"+S,o+"Shin","mAnkle"+S}
        << SlJoint{"foot."+X,"mAnkle"+S,o+"Foot","mFoot"+S}
        << SlJoint{"toe."+X,"mFoot"+S,"",""};
      for(const char* f : {"Thumb","Index","Middle","Ring","Pinky"})
      {
        const QString F=QString::fromLatin1(f);
        const QString chain="finger."+F.toLower()+"."+X;
        t << SlJoint{chain,"mHand"+F+"1"+S,"","mHand"+F+"2"+S}
          << SlJoint{chain,"mHand"+F+"2"+S,"","mHand"+F+"3"+S}
          << SlJoint{chain,"mHand"+F+"3"+S,"",""};
      }
    }
    return t;
  }

  [[maybe_unused]] const QVector<SlJoint>& slTable()
  {
    static const QVector<SlJoint> table=makeSlTable();
    return table;
  }

  [[maybe_unused]] QString stripAvatarPrefix(const QString& name)
  {
    if(name.startsWith(QLatin1String("avatar_"),Qt::CaseInsensitive)) return name.mid(7);
    return name;
  }

  // index into slTable(), or -1
  [[maybe_unused]] int slIndex(const QString& jointName)
  {
    const QString n=stripAvatarPrefix(jointName);
    if(n.isEmpty() || n.size()>MAX_NAME_LENGTH) return -1;
    const QVector<SlJoint>& t=slTable();
    for(int i=0;i<t.size();i++)
    {
      if(n.compare(t[i].name,Qt::CaseInsensitive)==0) return i;
      if(!t[i].oldName.isEmpty() && n.compare(t[i].oldName,Qt::CaseInsensitive)==0) return i;
    }
    return -1;
  }

  [[maybe_unused]] const QStringList& requiredChains()
  {
    static const QStringList list{"pelvis","spine","head",
                                  "upperarm.L","lowerarm.L","hand.L","thigh.L","calf.L","foot.L",
                                  "upperarm.R","lowerarm.R","hand.R","thigh.R","calf.R","foot.R"};
    return list;
  }

  // a chain name for messages, for example "left upper arm"
  [[maybe_unused]] QString readableChain(const QString& chain)
  {
    static const QHash<QString,QString> words{
      {"pelvis",QObject::tr("pelvis")},{"spine",QObject::tr("spine")},
      {"neck",QObject::tr("neck")},{"head",QObject::tr("head")},
      {"clavicle",QObject::tr("collar")},{"upperarm",QObject::tr("upper arm")},
      {"lowerarm",QObject::tr("lower arm")},{"hand",QObject::tr("hand")},
      {"thigh",QObject::tr("thigh")},{"calf",QObject::tr("lower leg")},
      {"foot",QObject::tr("foot")},{"toe",QObject::tr("toe")}};
    QString base=chain;
    QString side;
    if(chain.endsWith(QLatin1String(".L"))) { base.chop(2); side=QObject::tr("left")+' '; }
    else if(chain.endsWith(QLatin1String(".R"))) { base.chop(2); side=QObject::tr("right")+' '; }
    if(base.startsWith(QLatin1String("finger.")))
      return side+QObject::tr("%1 finger").arg(base.mid(7));
    return side+words.value(base,base);
  }

  // ---------------------------------------------------------------------
  // bone name vocabulary
  // ---------------------------------------------------------------------

  // whole words a joint name may start with "l" or "r" in front of (CMU's "lfemur")
  [[maybe_unused]] const QSet<QString>& bodyWords()
  {
    static const QSet<QString> words{
      "femur","tibia","foot","toes","toe","humerus","radius","ulna","wrist","hand","clavicle",
      "collar","shoulder","shldr","thigh","shin","calf","knee","forearm","uparm","upperarm",
      "lowerarm","hip","hipjoint","fingers","thumb","index","middle","ring","pinky","arm","leg",
      "upleg","upperleg","lowerleg","ankle","elbow","ball","toebase"};
    return words;
  }

  [[maybe_unused]] bool isNumber(const QString& token)
  {
    if(token.isEmpty()) return false;
    for(QChar c : token) if(!c.isDigit()) return false;
    return true;
  }
}

namespace
{
  [[maybe_unused]] bool isAncestor(const Animation& anim,int ancestor,int joint)
  {
    int j=joint;
    int guard=0;
    while(j>=0 && guard++<=AnimFile::MAX_JOINTS)
    {
      if(j==ancestor) return true;
      j=anim.joints[j].parent;
    }
    return false;
  }

  [[maybe_unused]] int commonAncestor(const Animation& anim,int a,int b)
  {
    int j=a;
    int guard=0;
    while(j>=0 && guard++<=AnimFile::MAX_JOINTS)
    {
      if(isAncestor(anim,j,b)) return j;
      j=anim.joints[j].parent;
    }
    return -1;
  }

  [[maybe_unused]] bool sameName(const QString& a,const QString& b)
  {
    return stripAvatarPrefix(a).compare(stripAvatarPrefix(b),Qt::CaseInsensitive)==0;
  }

  // a quick look at the structure before matching (the full check is validate())
  [[maybe_unused]] bool structureUsable(const Animation& anim)
  {
    const int n=anim.joints.size();
    if(n<1 || n>AnimFile::MAX_JOINTS) return false;
    for(int i=0;i<n;i++)
    {
      const int p=anim.joints[i].parent;
      if(i==0 ? p!=-1 : (p<0 || p>=i)) return false;
    }
    return true;
  }
}

}

#endif
