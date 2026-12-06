/*
 * PinglyMotion – retargeting core (issue #16, step 1); see retarget.h
 *
 * The design follows Mesh2Motion's retargeting pipeline
 * (https://github.com/Mesh2Motion/mesh2motion-app, MIT licence). No code was
 * copied; it is written from the idea, with Qt maths and Second Life slots.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include "retarget.h"
#include "mathutil.h"
#include "rotation.h"
#include "retarget_internal.h"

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


// -------------------------------------------------------------------------
// part 1: names
// -------------------------------------------------------------------------

QStringList tokenize(const QString& name)
{
  QStringList out;
  if(name.isEmpty() || name.size()>MAX_NAME_LENGTH) return out;

  QString n=name;
  const int cut=std::max(n.lastIndexOf(':'),n.lastIndexOf('|'));
  if(cut>=0) n=n.mid(cut+1);

  QString current;
  auto flush=[&]()
  {
    if(!current.isEmpty()) out << current.toLower();
    current.clear();
  };
  for(int i=0;i<n.size();i++)
  {
    const QChar c=n[i];
    if(!c.isLetterOrNumber() || c.unicode()>127)
    {
      flush();
      continue;
    }
    if(!current.isEmpty())
    {
      const QChar p=current.back();
      bool split=false;
      if(p.isDigit()!=c.isDigit()) split=true;
      else if(p.isLower() && c.isUpper()) split=true;
      else if(p.isUpper() && c.isUpper() && i+1<n.size() && n[i+1].isLower()) split=true;
      if(split) flush();
    }
    current+=c;
  }
  flush();
  return out;
}

NameInfo analyseName(const QString& name)
{
  NameInfo info;
  QStringList raw=tokenize(name);
  if(raw.isEmpty())
  {
    info.reason=QObject::tr("no usable name");
    return info;
  }

  // drop rig prefixes: mixamorig, Bip01, DEF-, ORG-, CC_Base_, the "m" of SL names …
  static const QSet<QString> dropWords{"mixamorig","bip","biped","def","org","armature","jnt","bn","avatar","sk"};
  QStringList tokens;
  for(int i=0;i<raw.size();i++)
  {
    const QString& t=raw[i];
    if(dropWords.contains(t))
    {
      // "Bip01", "mixamorig1": the number belongs to the prefix
      if((t=="bip" || t=="mixamorig") && i+1<raw.size() && isNumber(raw[i+1])) i++;
      continue;
    }
    if(t=="cc" && i+1<raw.size() && raw[i+1]=="base") { i++; continue; }
    if(t=="m" && i==0 && raw.size()>1) continue;
    tokens << t;
  }

  // the side, only when it stands alone (or in front of a known body word, CMU's "lfemur")
  static const QSet<QString> leftWords{"l","left","lft"};
  static const QSet<QString> rightWords{"r","right","rt","rgt"};
  QStringList rest;
  for(const QString& t : tokens)
  {
    Side found=Side::None;
    QString word=t;
    if(leftWords.contains(t)) { found=Side::Left; word.clear(); }
    else if(rightWords.contains(t)) { found=Side::Right; word.clear(); }
    else if(t.size()>2 && (t[0]=='l' || t[0]=='r') && !bodyWords().contains(t) && bodyWords().contains(t.mid(1)))
    {
      found=(t[0]=='l') ? Side::Left : Side::Right;
      word=t.mid(1);
    }
    if(found!=Side::None)
    {
      if(info.side==Side::None) info.side=found;
      else if(info.side!=found)
      {
        info.reason=QObject::tr("both sides in the name");
        info.side=Side::None;
        return info;
      }
    }
    if(!word.isEmpty()) rest << word;
  }
  info.tokens=rest;
  const QSet<QString> ts(rest.begin(),rest.end());
  auto has=[&](const char* w) { return ts.contains(QString::fromLatin1(w)); };

  // refused on purpose: these bones must never drive the SL skeleton
  if(has("twist") || has("roll"))
  {
    info.refused=true;
    info.reason=QObject::tr("twist bone");
    return info;
  }
  for(const char* w : {"ik","fk","pole","ctrl","ctl","control","controller","target","mch","helper","driver","handle"})
  {
    if(has(w))
    {
      info.refused=true;
      info.reason=QObject::tr("control bone");
      return info;
    }
  }
  for(const char* w : {"end","nub","tip","site"})
  {
    if(has(w))
    {
      info.refused=true;
      info.reason=QObject::tr("end bone");
      return info;
    }
  }

  QString slot;
  bool sided=true;
  if(has("palm") || has("metacarpal") || has("meta") || has("carpal"))
  {
    info.reason=QObject::tr("palm bone");
    return info;
  }
  else if(has("thumb")) slot="finger.thumb";
  else if(has("index")) slot="finger.index";
  else if(has("middle") || has("mid")) slot="finger.middle";
  else if(has("ring")) slot="finger.ring";
  else if(has("pinky") || has("pinkie") || has("little")) slot="finger.pinky";
  else if(has("finger"))
  {
    // 3ds Max Biped: Finger0 is the thumb, Finger1 the index … Finger01 is the
    // second segment of the thumb
    static const char* fingers[5]={"thumb","index","middle","ring","pinky"};
    for(const QString& t : rest)
    {
      if(isNumber(t))
      {
        const int f=t[0].digitValue();
        if(f>=0 && f<5) slot=QStringLiteral("finger.")+QString::fromLatin1(fingers[f]);
        break;
      }
    }
    if(slot.isEmpty())
    {
      info.reason=QObject::tr("finger bone without a finger name");
      return info;
    }
  }
  else if(has("hand") || has("wrist")) slot="hand";
  else if(has("forearm") || has("lowerarm") || has("elbow") || has("radius") || has("ulna") ||
          ((has("fore") || has("lower") || has("low")) && has("arm"))) slot="lowerarm";
  else if(has("upperarm") || has("humerus") || has("shldr") || has("uparm") || has("arm")) slot="upperarm";
  else if(has("clavicle") || has("collar") || has("collarbone")) slot="clavicle";
  else if(has("shoulder")) slot="shoulder";
  else if(has("thigh") || has("femur") || has("upleg") || has("upperleg") ||
          ((has("up") || has("upper")) && has("leg"))) slot="thigh";
  else if(has("calf") || has("shin") || has("knee") || has("tibia") || has("lowerleg") || has("crus") || has("leg"))
    slot="calf";
  else if(has("toe") || has("toes") || has("toebase") || has("ball")) slot="toe";
  else if(has("foot") || has("ankle")) slot="foot";
  else if((has("hip") || has("hipjoint")) && info.side!=Side::None) slot="hipside";
  else
  {
    sided=false;
    if(has("neck") || has("lowerneck") || has("upperneck")) slot="neck";
    else if(has("head") && !has("top")) slot="head";
    else if(has("spine") || has("chest") || has("abdomen") || has("torso") || has("back") ||
            has("lowerback") || has("upperback") || has("thorax") || has("upperchest") ||
            has("belly") || has("stomach")) slot="spine";
    else if(has("pelvis") || has("hips") || has("hip")) slot="pelvis";
  }

  if(slot.isEmpty())
  {
    info.reason=QObject::tr("unknown bone");
    return info;
  }
  if(sided && info.side==Side::None)
  {
    info.reason=QObject::tr("no side (left or right) in the name");
    return info;
  }
  if(!sided && info.side!=Side::None)
  {
    info.reason=QObject::tr("a side on a bone of the middle of the body");
    return info;
  }
  info.slot=slot;
  return info;
}

QString slChain(const QString& jointName)
{
  const int i=slIndex(jointName);
  return i<0 ? QString() : slTable()[i].chain;
}

// -------------------------------------------------------------------------
// part 2: chains
// -------------------------------------------------------------------------

QVector<QPair<int,int>> pairChain(int sourceCount,int targetCount,ChainAlign align)
{
  QVector<QPair<int,int>> pairs;
  if(sourceCount<=0 || targetCount<=0 || sourceCount>MAX_PAIRS || targetCount>MAX_PAIRS) return pairs;

  if(align==ChainAlign::FromRoot || sourceCount==1 || targetCount==1)
  {
    const int n=std::min(sourceCount,targetCount);
    for(int i=0;i<n;i++) pairs << qMakePair(i,i);
    return pairs;
  }

  // spread: first with first, last with last, the rest evenly between
  if(sourceCount>=targetCount)
  {
    for(int t=0;t<targetCount;t++)
    {
      const int s=static_cast<int>(std::lround(double(t)*(sourceCount-1)/(targetCount-1)));
      pairs << qMakePair(s,t);
    }
  }
  else
  {
    for(int s=0;s<sourceCount;s++)
    {
      const int t=static_cast<int>(std::lround(double(s)*(targetCount-1)/(sourceCount-1)));
      pairs << qMakePair(s,t);
    }
  }
  return pairs;
}


// -------------------------------------------------------------------------
// known skeletons
// -------------------------------------------------------------------------

namespace
{
  // the joint names that tell NVIDIA Kimodo's SOMA 77-joint skeleton from
  // others (Mixamo also has "LeftLeg", but there it is the lower leg and it
  // has no "LeftShin"); names and tree as written by Kimodo's BVH export
  bool looksLikeSoma77(const Animation& source)
  {
    auto parentName=[&](const QString& name) -> QString
    {
      const int i=source.findJoint(name);
      if(i<0) return QStringLiteral("?");
      const int p=source.joints[i].parent;
      return p<0 ? QString() : source.joints[p].name;
    };
    for(const char* n : {"Hips","Spine1","Spine2","Chest","Neck1","Neck2","Head"})
      if(source.findJoint(QString::fromLatin1(n))<0) return false;
    if(parentName("Spine1")!="Hips" || parentName("Spine2")!="Spine1" || parentName("Chest")!="Spine2" ||
       parentName("Neck1")!="Chest" || parentName("Neck2")!="Neck1" || parentName("Head")!="Neck2") return false;
    for(const char* sideText : {"Left","Right"})
    {
      const QString S=QString::fromLatin1(sideText);
      if(parentName(S+"Shoulder")!="Chest" || parentName(S+"Arm")!=S+"Shoulder" ||
         parentName(S+"ForeArm")!=S+"Arm" || parentName(S+"Hand")!=S+"ForeArm" ||
         parentName(S+"Leg")!="Hips" || parentName(S+"Shin")!=S+"Leg" ||
         parentName(S+"Foot")!=S+"Shin" || parentName(S+"ToeBase")!=S+"Foot") return false;
    }
    return true;
  }

  // the chain key of a SOMA 77 joint ("thigh.L"), or empty with the reason
  // why it is left out
  QString soma77Key(const QString& name,QString& reason)
  {
    static const QHash<QString,QString> middle{
      {"Hips","pelvis"},{"Spine1","spine"},{"Spine2","spine"},{"Chest","spine"},
      {"Neck1","neck"},{"Neck2","neck"},{"Head","head"}};
    if(middle.contains(name)) return middle.value(name);
    if(name==QLatin1String("Root"))
    {
      reason=QObject::tr("wrapper joint at the origin, not a bone of the body");
      return QString();
    }
    if(name.endsWith(QLatin1String("End")))
    {
      reason=QObject::tr("end joint, no bone follows it");
      return QString();
    }
    if(name==QLatin1String("Jaw") || name==QLatin1String("LeftEye") || name==QLatin1String("RightEye"))
    {
      reason=QObject::tr("face joint, not part of the body");
      return QString();
    }

    QString X;
    QString rest;
    if(name.startsWith(QLatin1String("Left"))) { X=QStringLiteral(".L"); rest=name.mid(4); }
    else if(name.startsWith(QLatin1String("Right"))) { X=QStringLiteral(".R"); rest=name.mid(5); }
    else
    {
      reason=QObject::tr("unknown bone");
      return QString();
    }
    static const QHash<QString,QString> limbs{
      {"Shoulder","clavicle"},{"Arm","upperarm"},{"ForeArm","lowerarm"},{"Hand","hand"},
      {"Leg","thigh"},{"Shin","calf"},{"Foot","foot"},{"ToeBase","toe"}};
    if(limbs.contains(rest)) return limbs.value(rest)+X;
    if(rest.startsWith(QLatin1String("Hand")) && rest.size()>5)
    {
      const QString finger=rest.mid(4,rest.size()-5);
      const int segment=rest.right(1).toInt();
      static const QStringList fingers{"Thumb","Index","Middle","Ring","Pinky"};
      if(fingers.contains(finger) && segment>=1)
      {
        // the thumb has three joints like Second Life's; the other fingers have
        // four, and the first of them sits in the palm
        if(finger!=QLatin1String("Thumb") && segment==1)
        {
          reason=QObject::tr("palm bone");
          return QString();
        }
        return QStringLiteral("finger.")+finger.toLower()+X;
      }
    }
    reason=QObject::tr("unknown bone");
    return QString();
  }

  // ---- the HumanML3D / SMPL 22-joint skeleton (MoMask and similar) ----

  // the two ways the 22 joints are named in BVH files: as MoMask's BVH export
  // writes them (Mixamo style words without a prefix), and with SMPL's own
  // joint names ("pelvis", "left_hip"; also "Left_hip", "L_Hip", "m_avg_L_Hip")
  enum class SmplNames { None, Bvh, Smpl };

  // the SMPL joint names in SMPL order with their parent, and the chain key
  struct SmplJoint { const char* name; const char* parent; const char* key; };
  const SmplJoint SMPL22[]={
    {"pelvis",nullptr,"pelvis"},
    {"left_hip","pelvis","thigh.L"},{"right_hip","pelvis","thigh.R"},
    {"spine1","pelvis","spine"},
    {"left_knee","left_hip","calf.L"},{"right_knee","right_hip","calf.R"},
    {"spine2","spine1","spine"},
    {"left_ankle","left_knee","foot.L"},{"right_ankle","right_knee","foot.R"},
    {"spine3","spine2","spine"},
    {"left_foot","left_ankle","toe.L"},{"right_foot","right_ankle","toe.R"},
    {"neck","spine3","neck"},
    {"left_collar","spine3","clavicle.L"},{"right_collar","spine3","clavicle.R"},
    {"head","neck","head"},
    {"left_shoulder","left_collar","upperarm.L"},{"right_shoulder","right_collar","upperarm.R"},
    {"left_elbow","left_shoulder","lowerarm.L"},{"right_elbow","right_shoulder","lowerarm.R"},
    {"left_wrist","left_elbow","hand.L"},{"right_wrist","right_elbow","hand.R"}};

  // a joint name as one of the SMPL names above, or empty
  QString smplCanonical(const QString& name,SmplNames names)
  {
    if(names==SmplNames::Bvh)
    {
      // MoMask's names (visualization/data/template.bvh of momask-codes), exact case
      static const QHash<QString,QString> bvh{
        {"Hips","pelvis"},{"Spine","spine1"},{"Spine1","spine2"},{"Spine2","spine3"},
        {"Neck","neck"},{"Head","head"},
        {"LeftUpLeg","left_hip"},{"LeftLeg","left_knee"},{"LeftFoot","left_ankle"},{"LeftToe","left_foot"},
        {"RightUpLeg","right_hip"},{"RightLeg","right_knee"},{"RightFoot","right_ankle"},{"RightToe","right_foot"},
        {"LeftShoulder","left_collar"},{"LeftArm","left_shoulder"},{"LeftForeArm","left_elbow"},{"LeftHand","left_wrist"},
        {"RightShoulder","right_collar"},{"RightArm","right_shoulder"},{"RightForeArm","right_elbow"},{"RightHand","right_wrist"}};
      return bvh.value(name);
    }
    if(names==SmplNames::Smpl)
    {
      QString n=name.toLower();
      if(n.startsWith(QLatin1String("m_avg_"))) n=n.mid(6);
      if(n.startsWith(QLatin1String("l_"))) n=QStringLiteral("left_")+n.mid(2);
      else if(n.startsWith(QLatin1String("r_"))) n=QStringLiteral("right_")+n.mid(2);
      for(const SmplJoint& j : SMPL22)
        if(n==QLatin1String(j.name)) return n;
    }
    return QString();
  }

  // the joint for each SMPL name, when the source has all 22 with SMPL's tree;
  // every other joint must be a wrapper root above the pelvis or a leaf (a
  // hand end such as SMPL 24's "left_hand"), so a rig with real finger chains
  // is not taken for SMPL and keeps its fingers
  bool smplJoints(const Animation& source,SmplNames names,QHash<QString,int>& joints)
  {
    joints.clear();
    const int n=source.joints.size();
    for(int i=0;i<n;i++)
    {
      if(source.joints[i].kind==JointKind::EndSite) continue;
      const QString c=smplCanonical(source.joints[i].name,names);
      if(c.isEmpty()) continue;
      if(joints.contains(c)) return false;
      joints.insert(c,i);
    }
    if(joints.size()!=22) return false;
    for(const SmplJoint& j : SMPL22)
    {
      const int i=joints.value(QLatin1String(j.name));
      const int p=source.joints[i].parent;
      if(j.parent)
      {
        if(p!=joints.value(QLatin1String(j.parent))) return false;
      }
      // the pelvis is the root, or the only child of a wrapper root
      else if(p>=0 && (p!=0 || source.joints[0].parent!=-1)) return false;
    }
    const int pelvis=joints.value(QStringLiteral("pelvis"));
    for(int i=0;i<n;i++)
    {
      const Joint& j=source.joints[i];
      if(j.kind==JointKind::EndSite || !smplCanonical(j.name,names).isEmpty()) continue;
      if(i==0 && source.joints[pelvis].parent==0) continue;
      for(int k=i+1;k<n;k++)
        if(source.joints[k].parent==i && source.joints[k].kind!=JointKind::EndSite) return false;
    }
    return true;
  }

  SmplNames smplNamesOf(const Animation& source)
  {
    QHash<QString,int> joints;
    if(smplJoints(source,SmplNames::Bvh,joints)) return SmplNames::Bvh;
    if(smplJoints(source,SmplNames::Smpl,joints)) return SmplNames::Smpl;
    return SmplNames::None;
  }

  // the chain key of a joint of an SMPL 22 source ("thigh.L"), or empty with
  // the reason why it is left out
  QString smpl22Key(const Animation& source,int joint,SmplNames names,QString& reason)
  {
    const QString c=smplCanonical(source.joints[joint].name,names);
    for(const SmplJoint& j : SMPL22)
      if(c==QLatin1String(j.name)) return QString::fromLatin1(j.key);
    if(joint==0 && source.joints[0].parent==-1)
      reason=QObject::tr("wrapper joint above the pelvis, not a bone of the body");
    else
      reason=QObject::tr("not one of the 22 SMPL body joints (SMPL has no fingers)");
    return QString();
  }
}

KnownSkeleton detectKnownSkeleton(const Animation& source)
{
  if(source.joints.isEmpty() || source.joints.size()>AnimFile::MAX_JOINTS) return KnownSkeleton::None;
  if(looksLikeSoma77(source)) return KnownSkeleton::Soma77;
  if(smplNamesOf(source)!=SmplNames::None) return KnownSkeleton::Smpl22;
  return KnownSkeleton::None;
}

QString knownSkeletonName(KnownSkeleton skeleton)
{
  switch(skeleton)
  {
    case KnownSkeleton::Soma77: return QObject::tr("SOMA 77 (NVIDIA Kimodo)");
    case KnownSkeleton::Smpl22: return QObject::tr("SMPL 22 (HumanML3D, MoMask)");
    case KnownSkeleton::None: break;
  }
  return QString();
}

Mapping mapSkeletons(const Animation& source,const Animation& target)
{
  Mapping m;
  if(!structureUsable(source) || !structureUsable(target))
  {
    m.missingRequired=QStringList{QObject::tr("a usable skeleton")};
    return m;
  }

  const int ns=source.joints.size();
  const int nt=target.joints.size();
  m.bones.resize(ns);
  for(int i=0;i<ns;i++) m.bones[i].joint=i;

  // the chains of the target skeleton, in table order
  QHash<QString,QVector<int>> targetChains;
  {
    QVector<QPair<int,int>> order;   // (table index, target joint)
    for(int t=0;t<nt;t++)
    {
      if(target.joints[t].kind==JointKind::EndSite) continue;
      const int i=slIndex(target.joints[t].name);
      if(i>=0) order << qMakePair(i,t);
    }
    std::sort(order.begin(),order.end());
    for(const auto& o : order)
    {
      QVector<int>& chain=targetChains[slTable()[o.first].chain];
      // a second joint with the same SL name is not used
      bool seen=false;
      for(int t : chain) if(slIndex(target.joints[t].name)==o.first) seen=true;
      if(!seen) chain << o.second;
    }
  }

  // does the source already use SL names? Then it is mapped name by name.
  int bonesInSource=0;
  int slNamed=0;
  for(int s=0;s<ns;s++)
  {
    if(source.joints[s].kind==JointKind::EndSite) continue;
    bonesInSource++;
    const QString& name=source.joints[s].name;
    bool found=slIndex(name)>=0;
    for(int t=0;t<nt && !found;t++)
      if(target.joints[t].kind!=JointKind::EndSite && sameName(name,target.joints[t].name)) found=true;
    if(found) slNamed++;
  }
  m.direct=bonesInSource>0 && slNamed*2>=bonesInSource;

  QVector<char> targetUsed(nt,0);
  QHash<QString,QVector<int>> sourceChains;

  if(m.direct)
  {
    for(int s=0;s<ns;s++)
    {
      BoneMatch& b=m.bones[s];
      const Joint& js=source.joints[s];
      if(js.kind==JointKind::EndSite) { b.reason=QObject::tr("end site"); continue; }
      const int si=slIndex(js.name);
      int found=-1;
      for(int t=0;t<nt && found<0;t++)
      {
        const Joint& jt=target.joints[t];
        if(jt.kind==JointKind::EndSite || targetUsed[t]) continue;
        if(sameName(js.name,jt.name) || (si>=0 && slIndex(jt.name)==si)) found=t;
      }
      if(found<0) { b.reason=QObject::tr("not in the target skeleton"); continue; }
      targetUsed[found]=1;
      b.target=found;
      b.status=MatchStatus::Matched;
      b.chain=slChain(target.joints[found].name);
      m.pairs << qMakePair(s,found);
      if(!b.chain.isEmpty()) sourceChains[b.chain] << s;
    }
  }
  else
  {
    // layer 1: names (a known skeleton by its fixed table)
    m.known=detectKnownSkeleton(source);
    const SmplNames smplNames=(m.known==KnownSkeleton::Smpl22) ? smplNamesOf(source) : SmplNames::None;
    QVector<QString> key(ns);
    for(int s=0;s<ns;s++)
    {
      BoneMatch& b=m.bones[s];
      const Joint& js=source.joints[s];
      if(js.kind==JointKind::EndSite) { b.reason=QObject::tr("end site"); continue; }
      if(m.known==KnownSkeleton::Soma77)
      {
        key[s]=soma77Key(js.name,b.reason);
        continue;
      }
      if(m.known==KnownSkeleton::Smpl22)
      {
        key[s]=smpl22Key(source,s,smplNames,b.reason);
        continue;
      }
      const NameInfo info=analyseName(js.name);
      if(info.refused) { b.status=MatchStatus::Refused; b.reason=info.reason; continue; }
      if(info.slot.isEmpty()) { b.reason=info.reason; continue; }
      key[s]=info.slot;
      if(info.side==Side::Left) key[s]+=QLatin1String(".L");
      else if(info.side==Side::Right) key[s]+=QLatin1String(".R");
    }

    auto hasDescendantWith=[&](int s,const QString& k)
    {
      for(int d=s+1;d<ns;d++)
        if(key[d]==k && isAncestor(source,s,d)) return true;
      return false;
    };

    // layer 2: the tree. "shoulder" is the collar when an upper arm follows it.
    for(int s=0;s<ns;s++)
    {
      for(const char* x : {".L",".R"})
      {
        const QString X=QString::fromLatin1(x);
        if(key[s]=="shoulder"+X)
          key[s]=hasDescendantWith(s,"upperarm"+X) ? "clavicle"+X : "upperarm"+X;
        else if(key[s]=="hipside"+X)
        {
          if(hasDescendantWith(s,"thigh"+X))
          {
            key[s].clear();
            m.bones[s].reason=QObject::tr("hip offset bone");
          }
          else key[s]="thigh"+X;
        }
      }
    }

    auto firstWith=[&](const QString& k)
    {
      int best=-1;
      for(int s=0;s<ns;s++)
        if(key[s]==k && (best<0 || source.joints[s].depth<source.joints[best].depth)) best=s;
      return best;
    };

    // no pelvis by name: the joint where both legs meet (Rigify's first "spine")
    if(firstWith("pelvis")<0)
    {
      const int l=firstWith("thigh.L");
      const int r=firstWith("thigh.R");
      if(l>=0 && r>=0)
      {
        const int p=commonAncestor(source,l,r);
        if(p>=0 && p!=l && p!=r) key[p]="pelvis";
      }
    }

    // no head by name: the spine bones above the joint where the arms meet are
    // the neck, and the last of them is the head (Rigify's "spine.004" … "spine.006")
    if(firstWith("head")<0)
    {
      int l=firstWith("clavicle.L");
      if(l<0) l=firstWith("upperarm.L");
      int r=firstWith("clavicle.R");
      if(r<0) r=firstWith("upperarm.R");
      if(l>=0 && r>=0)
      {
        const int chest=commonAncestor(source,l,r);
        QVector<int> above;
        for(int s=0;s<ns;s++)
          if(key[s]=="spine" && chest>=0 && s!=chest && isAncestor(source,chest,s)) above << s;
        if(!above.isEmpty())
        {
          std::stable_sort(above.begin(),above.end(),[&](int a,int b)
                           { return source.joints[a].depth<source.joints[b].depth; });
          const bool hasNeck=firstWith("neck")>=0;
          for(int i=0;i<above.size();i++)
          {
            if(i==above.size()-1) key[above[i]]="head";
            else key[above[i]]=hasNeck ? QString() : QStringLiteral("neck");
          }
        }
      }
    }

    // the chains, from the root down; a bone that is not below the one before is left out
    QHash<QString,QVector<int>> candidates;
    for(int s=0;s<ns;s++) if(!key[s].isEmpty()) candidates[key[s]] << s;
    for(auto it=candidates.begin();it!=candidates.end();++it)
    {
      QVector<int> list=it.value();
      std::stable_sort(list.begin(),list.end(),[&](int a,int b)
                       { return source.joints[a].depth<source.joints[b].depth; });
      QVector<int> chain;
      for(int s : list)
      {
        if(chain.isEmpty() || isAncestor(source,chain.last(),s))
        {
          chain << s;
          m.bones[s].chain=it.key();
          m.bones[s].segment=chain.size()-1;
        }
        else m.bones[s].reason=QObject::tr("a second bone for the same place");
      }
      sourceChains[it.key()]=chain;
    }

    // layer 3: pair the chains
    for(auto it=sourceChains.cbegin();it!=sourceChains.cend();++it)
    {
      const QVector<int>& sc=it.value();
      const QVector<int> tc=targetChains.value(it.key());
      if(tc.isEmpty())
      {
        for(int s : sc) m.bones[s].reason=QObject::tr("the target skeleton has no joint for it");
        continue;
      }
      const ChainAlign align=(it.key()=="spine") ? ChainAlign::Spread : ChainAlign::FromRoot;
      for(const auto& p : pairChain(sc.size(),tc.size(),align))
      {
        const int s=sc[p.first];
        const int t=tc[p.second];
        if(targetUsed[t]) continue;
        targetUsed[t]=1;
        m.bones[s].target=t;
        m.bones[s].status=MatchStatus::Matched;
        m.pairs << qMakePair(s,t);
      }
      for(int s : sc)
        if(m.bones[s].target<0 && m.bones[s].reason.isEmpty())
          m.bones[s].reason=QObject::tr("an extra bone in the chain; its turn is passed on");
    }
    std::sort(m.pairs.begin(),m.pairs.end());
  }

  updateMissing(m,target);
  return m;
}

void updateMissing(Mapping& m,const Animation& target)
{
  m.missingRequired.clear();
  m.missingTarget.clear();
  if(!structureUsable(target))
  {
    m.missingRequired=QStringList{QObject::tr("a usable skeleton")};
    return;
  }
  const int nt=target.joints.size();
  for(const QString& chain : requiredChains())
  {
    bool inTarget=false;
    for(int t=0;t<nt;t++)
      if(target.joints[t].kind!=JointKind::EndSite && slChain(target.joints[t].name)==chain) inTarget=true;
    bool inSource=false;
    for(const auto& p : m.pairs)
      if(p.second>=0 && p.second<nt && slChain(target.joints[p.second].name)==chain) inSource=true;
    if(!inTarget) m.missingTarget << readableChain(chain);
    else if(!inSource) m.missingRequired << readableChain(chain);
  }
}

}
