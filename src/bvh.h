/*
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software Foundation,
 * Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
 *
 * Copyright (C) 2006 by Vinay Pulim.
 * All rights reserved.
 *
 */

#ifndef BVH_H
#define BVH_H

#include <QtCore>
#include <memory>
#include <QTextStream>

#include "bvhnode.h"
#include "animation.h"
#include "animfile.h"

class BVHNode;
class Animation;
namespace AnimFile { struct Animation; }

class BVH
{
  public:

    BVH();
    ~BVH();

    void setChannelLimits(BVHNode* node,BVHChannelType type,double min,double max) const;
    // reads the joint limits; the result has an empty title when all was well,
    // otherwise the title and text of the error for the window to show
    Animation::LoadProblem parseLimFile(BVHNode* root,const QString& limFile) const;

    void setNumFrames(int numFrames);
    int numFrames() const;

    // what the write functions answer: error is empty when the file was written; when it
    // could not be written an existing file is left as it was
    struct WriteResult
    {
      QString error;
      bool ok() const { return error.isEmpty(); }
    };
    WriteResult bvhWrite(Animation* root,const QString& file);
    // what is written to a file: the animation as the plain data model of animfile.h
    AnimFile::Animation snapshot(Animation* anim,AnimFile::Format format);
    // one frame as a small BVH for the Aurora link: neutral frame, then the pose twice
    QString bvhPoseText(Animation* anim,int frame);
    // the pose of one frame for Aurora's "pose" message: {"rotations":{joint:[x,y,z,w]},
    // "positions":{"hip":[x,y,z]}}, in Second Life's avatar axes (X forward, Y left, Z up),
    // rotations relative to the rest pose, the hip offset from frame 0 in metres
    QJsonObject bvhPoseQuaternions(Animation* anim,int frame);
    void bvhPoseNodeQuaternions(BVHNode* node,int frame,QJsonObject& rotations);
    BVHNode* bvhFindNode(BVHNode* root,const QString& name) const;

    void bvhGetChannelLimits(BVHNode* node, BVHChannelType type, double *min, double *max);
    void bvhResetIK(BVHNode* root);

    const QString bvhGetName(BVHNode* node,int index);
    int bvhGetIndex(BVHNode* node,const QString& name);

    void bvhGetFrameData(BVHNode* node,int frame);
    void bvhSetFrameData(BVHNode* node,int frame);

    // opens a .bvh or .avm file with the new parser (src/animfile.*), or a
    // .dingle file with its reader (src/dingle.*); returns NULL with the
    // reason in lastError when the file cannot be opened. With data, those bytes
    // are parsed instead of reading the file (file still gives the name and type),
    // so a caller that has checked the bytes parses exactly what it checked.
    BVHNode* animRead(const QString& file,const QString& limFile,const QByteArray* data=nullptr);

    // what a read gives back, and owns: the joint tree and the position pseudo node.
    // A failed read has both empty, so nothing is left behind (code audit item C16).
    struct ReadResult
    {
      std::unique_ptr<BVHNode> root;
      std::unique_ptr<BVHNode> position;
      bool ok() const { return root!=nullptr; }
    };
    // like animRead(), but the result owns the nodes: lastLoadedPositionNode is then
    // empty, the other lastLoaded... values are set as after animRead()
    ReadResult animOpen(const QString& file,const QString& limFile,const QByteArray* data=nullptr);

    WriteResult dingleWrite(Animation* root,const QString& file);
    WriteResult animWrite(Animation* root,const QString& file);
    void bvhDelete(BVHNode* node);

    // Bento: rebuild a loaded animation on the reference skeleton, so every
    // animation has the same joints in the same order
    BVHNode* conformToSkeleton(BVHNode* loaded,BVHNode* reference);
    // number of nodes (joints and End Sites) in a tree
    static int countNodes(BVHNode* node);

    // what checkFile() answers: error is empty when the file can be opened
    struct CheckResult
    {
      QString error;
      bool ok() const { return error.isEmpty(); }
    };

    // reads the whole file and says, with the reason in error, if it
    // is not an animation PinglyMotion can open; nothing is kept
    // (with data: checks those bytes instead of reading the file, see animRead())
    static CheckResult checkFile(const QString& file,const QByteArray* data=nullptr);

    // why the last animRead() returned NULL
    QString lastError;
    // the problem the last read had with the limits file (empty title: none)
    Animation::LoadProblem lastLimitsProblem;

    QStringList bvhTypeName;
    QStringList bvhChannelName;
    int lastLoadedNumberOfFrames;
    // a .dingle file from a newer version, or with keys this program does not know:
    // they are lost when it is saved again (set by animRead, 0 and false for other files)
    int lastLoadedIgnoredKeys=0;
    bool lastLoadedNewerVersion=false;
    // the "extensions" object of a .dingle file (the wave example's notes, UX phase 3c);
    // empty for other files
    QJsonObject lastLoadedExtensions;
    // the props of a .dingle file (empty for other files and for files made without props)
    QList<PropRecord> lastLoadedProps;
    int lastLoadedLoopIn;
    int lastLoadedLoopOut;
    float lastLoadedAvatarScale;
    double lastLoadedFrameTime;
    Animation::FigureType lastLoadedFigureType;
    BVHNode* lastLoadedPositionNode;

    int nodeCount;

    QList<QVector3D> rotationCopyBuffer;
    QVector3D positionCopyBuffer;

  protected:
    // animRead() and animOpen() read the file with this; the position node stays in lastLoadedPositionNode
    BVHNode* readFile(const QString& file,const QString& limFile,const QByteArray* data);

    // remember if the loaded animation is in old or new AVM format
    bool havePositionKeys;

    QStringList validNodes;
    // maps every known joint name or alias to the name used in PinglyMotion
    QHash<QString,QString> jointAliases;

    void loadBentoJoints();

    void startRead();
    BVHNode* finishRead(BVHNode* root,const QString& limFile);
    // the joint tree from the new parser's data model; storedPositions: a
    // position key takes the stored position of its frame (.dingle), not the
    // root's key frames interpolated (.avm, as the old program did, #62)
    BVHNode* buildTree(const AnimFile::Animation& anim,bool storedPositions=false);
    BVHNode* copySkeletonNode(BVHNode* reference,BVHNode* loaded);
    BVHNode* findLoadedNode(BVHNode* loaded,const QString& name) const;
    BVHNode* positionNode;

    // remembers the first reason the file cannot be read; always returns false
    bool failed(const QString& reason);

    // removes all unknown nodes from the animation
    void removeNoSLNodes(BVHNode* root);

    const QString bvhGetNameHelper(BVHNode* node,int index);
    int bvhGetIndexHelper(BVHNode* node,const QString& name);

    void bvhGetFrameDataHelper(BVHNode* node,int frame);
    void bvhSetFrameDataHelper(BVHNode* node,int frame);

    int pasteIndex;
};

#endif
