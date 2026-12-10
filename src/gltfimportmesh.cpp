/*
 * PinglyMotion - glTF import: the mesh part of the reader (split out of gltfimport.cpp, behaviour unchanged)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "gltfreader.h"
#include "gltfmeshopt.h"
#include "mathutil.h"

#include <QObject>
#include <QSet>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <vector>

namespace GltfImport
{

namespace detail
{
  using MathUtil::finite;

  MeshResult Reader::runMesh()
  {
    MeshResult result;
    auto failed=[&]() { result.error=m_error.isEmpty() ? QObject::tr("The file cannot be read.") : m_error; return result; };

    QJsonObject root;
    if(!prepare(root)) return failed();
    Document doc;
    if(!readNodes(root,doc) || !readSkins(root,doc)) return failed();
    MeshData mesh;
    if(!readMeshes(root,doc,mesh)) return failed();
    result.mesh=std::move(mesh);
    return result;
  }

  RiggedResult Reader::runRigged()
  {
    RiggedResult result;
    auto failed=[&]() { result.error=m_error.isEmpty() ? QObject::tr("The file cannot be read.") : m_error; return result; };

    QJsonObject root;
    if(!prepare(root)) return failed();
    Document doc;
    if(!readNodes(root,doc) || !readSkins(root,doc)) return failed();
    if(doc.skins.isEmpty())
    {
      m_error=QObject::tr("The file has no skeleton weights, so it cannot bend with the skeleton. "
                          "In Blender, give the mesh an Armature modifier with the Second Life skeleton and export again.");
      return failed();
    }
    MeshData unused;
    RiggedMeshData rigged;
    if(!readMeshes(root,doc,unused,&rigged)) return failed();
    result.mesh=std::move(rigged);
    return result;
  }

  bool Reader::readJoints(int i,int vertexCount,int jointCount,std::vector<quint16>& out)
  {
    if(i<0 || i>=m_accessors.size()) return fail(QObject::tr("A list of numbers (accessor) does not exist."));
    const QJsonObject o=m_accessors.at(i).toObject();
    const QString what=QObject::tr("Accessor %1").arg(i);
    if(o.contains(QLatin1String("sparse")))
      return fail(QObject::tr("The file uses sparse lists of numbers, which are not supported."));
    if(!o.contains(QLatin1String("bufferView"))) return fail(what+QObject::tr(" has no data."));
    int viewIndex=0;
    if(!index(o.value(QLatin1String("bufferView")),m_views.size(),what+QObject::tr(": the buffer view"),viewIndex)) return false;
    View v;
    if(!view(viewIndex,v)) return false;
    if(o.value(QLatin1String("type")).toString()!=QLatin1String("VEC4"))
      return fail(what+QObject::tr(" has the wrong type (%1).").arg(shown(o.value(QLatin1String("type")).toString())));
    if(o.value(QLatin1String("normalized")).toBool(false))
      return fail(what+QObject::tr(" has a number type that is not allowed here."));
    qint64 componentType=0;
    if(!integer(o.value(QLatin1String("componentType")),99999,what+QObject::tr(": the number type"),componentType)) return false;
    int size=0;
    switch(int(componentType))
    {
      case TYPE_UNSIGNED_BYTE: size=1; break;
      case TYPE_UNSIGNED_SHORT: size=2; break;
      default: return fail(what+QObject::tr(" has a number type that is not allowed here."));
    }
    qint64 n=0;
    if(!integer(o.value(QLatin1String("count")),MAX_KEYS,what+QObject::tr(": the count"),n)) return false;
    if(n!=vertexCount) return fail(what+QObject::tr(" has not one set of joints per corner."));
    qint64 offset=0;
    if(o.contains(QLatin1String("byteOffset")) &&
       !integer(o.value(QLatin1String("byteOffset")),MAX_FILE_BYTES,what+QObject::tr(": the offset"),offset)) return false;
    const qint64 element=4*size;
    const qint64 stride=v.stride ? v.stride : element;
    if(stride<element) return fail(what+QObject::tr(" overlaps itself (the stride is too small)."));
    if(n<1 || offset+(n-1)*stride+element>v.length) return fail(what+QObject::tr(" ends outside its buffer view."));
    const qint64 floats=n*4;
    if(m_floats+floats>MAX_DECODED_FLOATS)
      return fail(QObject::tr("The mesh data is too big (more than %1 numbers).").arg(MAX_DECODED_FLOATS));
    m_floats+=floats;
    out.resize(static_cast<size_t>(floats));
    const uchar* base=reinterpret_cast<const uchar*>(v.data+offset);
    for(qint64 e=0;e<n;e++)
    {
      const uchar* p=base+e*stride;
      for(int c=0;c<4;c++)
      {
        const quint32 value=size==1 ? p[c] : qFromLittleEndian<quint16>(p+c*2);
        if(value>=quint32(jointCount)) return fail(what+QObject::tr(" names a joint that the skin does not have."));
        out[static_cast<size_t>(e*4+c)]=quint16(value);
      }
    }
    return true;
  }

  // the corner numbers of a primitive: whole numbers (not normalised), each below vertexCount
  bool Reader::readIndices(int i,int vertexCount,std::vector<quint32>& out)
  {
    if(i<0 || i>=m_accessors.size()) return fail(QObject::tr("A list of numbers (accessor) does not exist."));
    const QJsonObject o=m_accessors.at(i).toObject();
    const QString what=QObject::tr("Accessor %1").arg(i);
    if(o.contains(QLatin1String("sparse")))
      return fail(QObject::tr("The file uses sparse lists of numbers, which are not supported."));
    if(!o.contains(QLatin1String("bufferView"))) return fail(what+QObject::tr(" has no data."));
    int viewIndex=0;
    if(!index(o.value(QLatin1String("bufferView")),m_views.size(),what+QObject::tr(": the buffer view"),viewIndex)) return false;
    View v;
    if(!view(viewIndex,v)) return false;
    if(o.value(QLatin1String("type")).toString()!=QLatin1String("SCALAR"))
      return fail(what+QObject::tr(" has the wrong type (%1).").arg(shown(o.value(QLatin1String("type")).toString())));
    qint64 componentType=0;
    if(!integer(o.value(QLatin1String("componentType")),99999,what+QObject::tr(": the number type"),componentType)) return false;
    int size=0;
    switch(int(componentType))
    {
      case TYPE_UNSIGNED_BYTE: size=1; break;
      case TYPE_UNSIGNED_SHORT: size=2; break;
      case TYPE_UNSIGNED_INT: size=4; break;
      default: return fail(what+QObject::tr(" has a number type that is not allowed here."));
    }
    qint64 n=0;
    if(!integer(o.value(QLatin1String("count")),MAX_MESH_TRIANGLES*3,what+QObject::tr(": the count"),n)) return false;
    qint64 offset=0;
    if(o.contains(QLatin1String("byteOffset")) &&
       !integer(o.value(QLatin1String("byteOffset")),MAX_FILE_BYTES,what+QObject::tr(": the offset"),offset)) return false;
    // indices are tightly packed (a stride is only allowed for vertex data)
    if(n<1 || offset+n*size>v.length) return fail(what+QObject::tr(" ends outside its buffer view."));
    const qint64 floats=n;
    if(m_floats+floats>MAX_DECODED_FLOATS)
      return fail(QObject::tr("The mesh data is too big (more than %1 numbers).").arg(MAX_DECODED_FLOATS));
    m_floats+=floats;
    out.resize(static_cast<size_t>(n));
    const uchar* base=reinterpret_cast<const uchar*>(v.data+offset);
    for(qint64 e=0;e<n;e++)
    {
      quint32 value=0;
      if(size==1) value=base[e];
      else if(size==2) value=qFromLittleEndian<quint16>(base+e*2);
      else value=qFromLittleEndian<quint32>(base+e*4);
      if(value>=quint32(vertexCount)) return fail(what+QObject::tr(" names a corner that does not exist."));
      out[static_cast<size_t>(e)]=value;
    }
    return true;
  }

  bool Reader::readMeshes(const QJsonObject& root,const Document& doc,MeshData& out,RiggedMeshData* rigged)
  {
    QJsonArray meshes;
    if(!array(root,"meshes",MAX_MESHES,QObject::tr("meshes"),meshes)) return false;
    if(meshes.isEmpty()) return fail(QObject::tr("The file has no mesh."));
    QJsonArray nodeList;
    if(!array(root,"nodes",MAX_NODES,QObject::tr("nodes"),nodeList)) return false;

    // the nodes of the scene that is shown: "scene", else the first scene, else every root node
    QVector<int> roots;
    QJsonArray scenes;
    if(!array(root,"scenes",MAX_NODES,QObject::tr("scenes"),scenes)) return false;
    if(!scenes.isEmpty())
    {
      int sceneIndex=0;
      if(root.contains(QLatin1String("scene")) &&
         !index(root.value(QLatin1String("scene")),scenes.size(),QObject::tr("The scene"),sceneIndex)) return false;
      QJsonArray sceneNodes;
      if(!array(scenes.at(sceneIndex).toObject(),"nodes",MAX_NODES,QObject::tr("nodes of the scene"),sceneNodes)) return false;
      for(const QJsonValue& value : sceneNodes)
      {
        int node=0;
        if(!index(value,doc.nodes.size(),QObject::tr("A node of the scene"),node)) return false;
        if(doc.nodes[node].parent>=0) return fail(QObject::tr("Node %1 is in the scene but is not a root node.").arg(node));
        if(roots.contains(node)) return fail(QObject::tr("Node %1 is in the scene twice.").arg(node));
        roots << node;
      }
    }
    else
    {
      for(int i=0;i<doc.nodes.size();i++)
        if(doc.nodes[i].parent<0) roots << i;
    }

    // every node of the scene with its place in the scene (parents before children)
    struct Placed { int node; QMatrix4x4 world; };
    std::vector<Placed> placed;
    std::vector<Placed> stack;
    for(int r=roots.size()-1;r>=0;r--)
    {
      const Node& n=doc.nodes[roots[r]];
      stack.push_back({roots[r],trs(n.translation,n.rotation,n.scale)});
    }
    while(!stack.empty())
    {
      const Placed p=stack.back();
      stack.pop_back();
      placed.push_back(p);
      const Node& n=doc.nodes[p.node];
      for(int c=n.children.size()-1;c>=0;c--)
      {
        const Node& child=doc.nodes[n.children[c]];
        stack.push_back({n.children[c],p.world*trs(child.translation,child.rotation,child.scale)});
      }
    }

    qint64 triangles=0;
    bool skinned=false,skippedModes=false,shapeKeys=false,staticLeftOut=false,moreJoints=false,noWeight=false;
    // rigged: the joints of every skin in the list of all joints (rigged->jointNodes)
    QHash<int,int> jointIndex;   // node -> index into jointNodes
    QVector<QVector<int>> skinJoints(doc.skins.size());
    for(const Placed& p : placed)
    {
      const QJsonObject nodeObject=nodeList.at(p.node).toObject();
      if(!nodeObject.contains(QLatin1String("mesh"))) continue;
      const int skinIndex=doc.nodes[p.node].skin;
      if(rigged && skinIndex<0) { staticLeftOut=true; continue; }
      if(rigged && skinJoints[skinIndex].isEmpty())
      {
        for(int node : doc.skins[skinIndex].joints)
        {
          if(!jointIndex.contains(node))
          {
            jointIndex.insert(node,rigged->jointNodes.size());
            rigged->jointNodes << node;
          }
          skinJoints[skinIndex] << jointIndex.value(node);
        }
      }
      int meshIndex=0;
      if(!index(nodeObject.value(QLatin1String("mesh")),meshes.size(),QObject::tr("The mesh of node %1").arg(p.node),meshIndex)) return false;
      const QJsonObject mesh=meshes.at(meshIndex).toObject();
      QJsonArray primitives;
      if(!array(mesh,"primitives",MAX_PRIMITIVES,QObject::tr("parts of one mesh"),primitives)) return false;

      // a skinned mesh is stored in the pose it was bound in; its node's own place is not used (glTF rule)
      QMatrix4x4 world=p.world;
      if(doc.nodes[p.node].skin>=0) { world=QMatrix4x4(); skinned=true; }
      const QMatrix3x3 normalMatrix=world.normalMatrix();

      for(int k=0;k<primitives.size();k++)
      {
        const QString what=QObject::tr("Part %1 of mesh %2").arg(k).arg(meshIndex);
        if(!primitives.at(k).isObject()) return fail(what+QObject::tr(" is not an object."));
        const QJsonObject primitive=primitives.at(k).toObject();
        const QJsonObject extensions=primitive.value(QLatin1String("extensions")).toObject();
        if(extensions.contains(QLatin1String("KHR_draco_mesh_compression")))
          return fail(QObject::tr("The mesh is compressed with Draco, which is not supported. "
                                  "In Blender, export again with Compression switched off."));
        qint64 mode=4;
        if(primitive.contains(QLatin1String("mode")) &&
           !integer(primitive.value(QLatin1String("mode")),6,what+QObject::tr(": the mode"),mode)) return false;
        if(mode<4) { skippedModes=true; continue; }   // points and lines have no surface
        if(primitive.contains(QLatin1String("targets"))) shapeKeys=true;

        const QJsonObject attributes=primitive.value(QLatin1String("attributes")).toObject();
        if(!attributes.contains(QLatin1String("POSITION"))) return fail(what+QObject::tr(" has no corner positions."));
        int accessor=0,count=0,components=0;
        std::vector<float> positions;
        if(!index(attributes.value(QLatin1String("POSITION")),m_accessors.size(),what+QObject::tr(": the positions"),accessor)) return false;
        if(!readAccessor(accessor,{QStringLiteral("VEC3")},false,1,MAX_KEYS,positions,count,components)) return false;
        for(float f : positions)
          if(std::fabs(f)>MAX_COORDINATE) return fail(what+QObject::tr(" has a corner too far away."));
        std::vector<float> normals;
        if(attributes.contains(QLatin1String("NORMAL")))
        {
          int normalCount=0;
          if(!index(attributes.value(QLatin1String("NORMAL")),m_accessors.size(),what+QObject::tr(": the normals"),accessor)) return false;
          if(!readAccessor(accessor,{QStringLiteral("VEC3")},true,1,MAX_KEYS,normals,normalCount,components)) return false;
          if(normalCount!=count) return fail(what+QObject::tr(" has not one normal per corner."));
        }
        // rigged: four joints and weights per corner
        std::vector<quint16> cornerJoints;
        std::vector<float> cornerWeights;
        if(rigged)
        {
          if(!attributes.contains(QLatin1String("JOINTS_0")) || !attributes.contains(QLatin1String("WEIGHTS_0")))
            return fail(what+QObject::tr(" has no joint weights (JOINTS_0 and WEIGHTS_0)."));
          if(attributes.contains(QLatin1String("JOINTS_1"))) moreJoints=true;
          if(!index(attributes.value(QLatin1String("JOINTS_0")),m_accessors.size(),what+QObject::tr(": the joints"),accessor)) return false;
          if(!readJoints(accessor,count,skinJoints[skinIndex].size(),cornerJoints)) return false;
          int weightCount=0;
          if(!index(attributes.value(QLatin1String("WEIGHTS_0")),m_accessors.size(),what+QObject::tr(": the weights"),accessor)) return false;
          if(!readAccessor(accessor,{QStringLiteral("VEC4")},true,1,MAX_KEYS,cornerWeights,weightCount,components)) return false;
          if(weightCount!=count) return fail(what+QObject::tr(" has not one set of weights per corner."));
        }
        std::vector<quint32> corners;
        if(primitive.contains(QLatin1String("indices")))
        {
          if(!index(primitive.value(QLatin1String("indices")),m_accessors.size(),what+QObject::tr(": the corner list"),accessor)) return false;
          if(!readIndices(accessor,count,corners)) return false;
        }
        else
        {
          corners.resize(static_cast<size_t>(count));
          for(int c=0;c<count;c++) corners[static_cast<size_t>(c)]=quint32(c);
        }

        // the triangles of this part as corner numbers
        std::vector<quint32> list;
        const size_t m=corners.size();
        if(mode==4)
        {
          if(m%3) return fail(what+QObject::tr(" has a corner list that is not whole triangles."));
          list=std::move(corners);
        }
        else if(m>=3)
        {
          list.reserve((m-2)*3);
          for(size_t c=2;c<m;c++)
          {
            if(mode==5)   // strip: every other triangle turns the other way
            {
              if(c%2==0) { list.push_back(corners[c-2]); list.push_back(corners[c-1]); }
              else { list.push_back(corners[c-1]); list.push_back(corners[c-2]); }
            }
            else { list.push_back(corners[0]); list.push_back(corners[c-1]); }   // fan
            list.push_back(corners[c]);
          }
        }
        const qint64 add=qint64(list.size()/3);
        if(triangles+add>MAX_MESH_TRIANGLES)
          return fail(QObject::tr("The meshes have more than %1 triangles. Make them simpler in Blender "
                                  "(for example with the Decimate modifier).").arg(MAX_MESH_TRIANGLES));
        triangles+=add;

        for(size_t t=0;t+2<list.size();t+=3)
        {
          QVector3D corner[3],normal[3];
          for(int c=0;c<3;c++)
          {
            const size_t v=size_t(list[t+size_t(c)])*3;
            corner[c]=world.map(QVector3D(positions[v],positions[v+1],positions[v+2]));
            if(!normals.empty())
            {
              const QVector3D n(normals[v],normals[v+1],normals[v+2]);
              normal[c]=QVector3D(normalMatrix(0,0)*n.x()+normalMatrix(0,1)*n.y()+normalMatrix(0,2)*n.z(),
                                  normalMatrix(1,0)*n.x()+normalMatrix(1,1)*n.y()+normalMatrix(1,2)*n.z(),
                                  normalMatrix(2,0)*n.x()+normalMatrix(2,1)*n.y()+normalMatrix(2,2)*n.z());
            }
          }
          for(int c=0;c<3;c++)
            if(!finite(corner[c]) || std::fabs(corner[c].x())>MAX_COORDINATE || std::fabs(corner[c].y())>MAX_COORDINATE ||
               std::fabs(corner[c].z())>MAX_COORDINATE)
              return fail(what+QObject::tr(" has a corner too far away."));
          const QVector3D face=QVector3D::crossProduct(corner[1]-corner[0],corner[2]-corner[0]).normalized();
          for(int c=0;c<3;c++)
          {
            QVector3D n=normals.empty() ? face : normal[c].normalized();
            if(!finite(n) || n.isNull()) n=face.isNull() ? QVector3D(0,1,0) : face;
            if(!rigged)
            {
              out.positions.insert(out.positions.end(),{corner[c].x(),corner[c].y(),corner[c].z()});
              out.normals.insert(out.normals.end(),{n.x(),n.y(),n.z()});
              continue;
            }
            rigged->positions.insert(rigged->positions.end(),{corner[c].x(),corner[c].y(),corner[c].z()});
            rigged->normals.insert(rigged->normals.end(),{n.x(),n.y(),n.z()});
            const size_t v=size_t(list[t+size_t(c)])*4;
            float sum=0.0f;
            for(int k=0;k<4;k++)
            {
              const float w=cornerWeights[v+size_t(k)];
              if(w>0.0f) sum+=w;
            }
            for(int k=0;k<4;k++)
            {
              const float w=cornerWeights[v+size_t(k)];
              rigged->joints.push_back(quint16(skinJoints[skinIndex][cornerJoints[v+size_t(k)]]));
              // the weights are made to add up to 1; a corner without any weight follows its first joint
              rigged->weights.push_back(sum>0.0f ? (w>0.0f ? w/sum : 0.0f) : (k==0 ? 1.0f : 0.0f));
            }
            if(!(sum>0.0f)) noWeight=true;
          }
        }
      }
    }
    if(rigged)
    {
      if(rigged->positions.empty())
        return fail(staticLeftOut ? QObject::tr("No mesh in the file is bound to a skeleton, so nothing can bend with it.")
                                  : QObject::tr("The file has no triangles to show."));
      // where each joint is in the bind pose: from its bind matrix, else from the node tree
      std::vector<QMatrix4x4> nodeWorld(size_t(doc.nodes.size()));
      std::vector<char> done(size_t(doc.nodes.size()),0);
      std::function<const QMatrix4x4&(int)> worldOf=[&](int i) -> const QMatrix4x4&
      {
        if(!done[size_t(i)])
        {
          const Node& n=doc.nodes[i];
          const QMatrix4x4 local=trs(n.translation,n.rotation,n.scale);
          nodeWorld[size_t(i)]=n.parent>=0 ? worldOf(n.parent)*local : local;
          done[size_t(i)]=1;
        }
        return nodeWorld[size_t(i)];
      };
      rigged->jointBindPositions.fill(QVector3D(),rigged->jointNodes.size());
      QVector<bool> found(rigged->jointNodes.size(),false);
      for(const Skin& skin : doc.skins)
      {
        for(int j=0;j<skin.joints.size();j++)
        {
          const int g=jointIndex.value(skin.joints[j],-1);
          if(g<0 || found[g]) continue;
          QVector3D at;
          bool invertible=false;
          if(!skin.inverseBind.empty())
          {
            const QMatrix4x4 bind=skin.inverseBind[size_t(j)].inverted(&invertible);
            if(invertible) at=bind.map(QVector3D());
          }
          if(!invertible) at=worldOf(skin.joints[j]).map(QVector3D());
          if(!finite(at)) at=QVector3D();
          rigged->jointBindPositions[g]=at;
          found[g]=true;
        }
      }
      for(const Node& n : doc.nodes)
      {
        rigged->nodeNames << n.name;
        rigged->nodeParents << n.parent;
      }
      if(staticLeftOut) addNote(rigged->notes,QObject::tr("A mesh that is not bound to the skeleton was left out."));
      if(moreJoints) addNote(rigged->notes,QObject::tr("Corners that follow more than four joints follow only the first four."));
      if(noWeight) addNote(rigged->notes,QObject::tr("Some corners had no weight and follow their first joint."));
      if(skippedModes) addNote(rigged->notes,QObject::tr("Points and lines were skipped; only surfaces are shown."));
      if(shapeKeys) addNote(rigged->notes,QObject::tr("Shape keys were skipped; the base shape is shown."));
      return true;
    }
    if(triangles==0) return fail(QObject::tr("The file has no triangles to show."));
    if(skinned) addNote(out.notes,QObject::tr("A mesh is made to bend with a skeleton; it is shown standing still, in the pose it was made in."));
    if(skippedModes) addNote(out.notes,QObject::tr("Points and lines were skipped; only surfaces are shown."));
    if(shapeKeys) addNote(out.notes,QObject::tr("Shape keys were skipped; the base shape is shown."));
    return true;
  }
}

}
