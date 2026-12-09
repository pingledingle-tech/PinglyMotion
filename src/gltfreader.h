/*
 * PinglyMotion - glTF import: the file reader that gltfimport.cpp and gltfimportmesh.cpp share
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef PINGLYMOTION_GLTFREADER_H
#define PINGLYMOTION_GLTFREADER_H

#include "gltfimport.h"
#include "gltfimport_internal.h"

#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QStringList>
#include <QVector>
#include <QtEndian>

#include <vector>

namespace GltfImport
{
namespace detail
{
  constexpr quint32 GLB_MAGIC=0x46546C67;       // "glTF"
  constexpr quint32 CHUNK_JSON=0x4E4F534A;      // "JSON"
  constexpr quint32 CHUNK_BIN=0x004E4942;       // "BIN\0"

  // component types of accessors
  constexpr int TYPE_BYTE=5120;
  constexpr int TYPE_UNSIGNED_BYTE=5121;
  constexpr int TYPE_SHORT=5122;
  constexpr int TYPE_UNSIGNED_SHORT=5123;
  constexpr int TYPE_UNSIGNED_INT=5125;
  constexpr int TYPE_FLOAT=5126;

  // a text from the file, safe to show in a message
  inline QString shown(const QString& text)
  {
    QString s;
    for(const QChar c : text)
    {
      if(s.size()>=64) { s+=QStringLiteral("..."); break; }
      s+=(c.isPrint() ? c : QChar('?'));
    }
    return s;
  }


  inline quint32 le32(const char* p)
  {
    return qFromLittleEndian<quint32>(reinterpret_cast<const uchar*>(p));
  }

  struct Buffer
  {
    const char* data=nullptr;
    qint64 size=0;     // the declared byteLength (never more than the real bytes)
    bool fallback=false;   // an empty stand-in for uncompressed data (EXT_meshopt_compression)
  };

  struct View
  {
    int buffer=0;
    qint64 offset=0;
    qint64 length=0;
    int stride=0;      // 0 when not given
    const char* data=nullptr;   // the first byte of the view (inside a buffer, or in decoded data)
  };

  class Reader
  {
  public:
    explicit Reader(const QByteArray& data) : m_data(data) {}

    ReadResult run();
    MeshResult runMesh();
    RiggedResult runRigged();

  private:
    // the steps both run() and runMesh() take: size, GLB chunks, JSON, asset, buffers
    bool prepare(QJsonObject& root);
    bool readIndices(int index,int vertexCount,std::vector<quint32>& out);
    // rigged set: only skinned meshes, with their joints and weights (readRiggedMesh)
    bool readMeshes(const QJsonObject& root,const Document& doc,MeshData& out,RiggedMeshData* rigged=nullptr);
    // JOINTS_0: whole numbers (unsigned byte or short, not normalised), four per corner, each below jointCount
    bool readJoints(int index,int vertexCount,int jointCount,std::vector<quint16>& out);
    bool fail(const QString& message)
    {
      if(m_error.isEmpty()) m_error=message;
      return false;
    }

    bool splitGlb(QByteArray& json);
    bool checkJsonDepth(const QByteArray& json);
    bool readAsset(const QJsonObject& root);
    bool readBuffers(const QJsonObject& root);
    bool view(int index,View& v);
    bool meshoptView(int index,const QJsonObject& ext,View& v);
    bool readAccessor(int index,const QStringList& types,bool allowNormalized,
                      int minCount,int maxCount,std::vector<float>& out,int& count,int& components);
    bool readNodes(const QJsonObject& root,Document& doc);
    bool readSkins(const QJsonObject& root,Document& doc);
    bool readAnimations(const QJsonObject& root,Document& doc);
    bool readSampler(const QJsonObject& sampler,Path path,Channel& channel);

    // JSON helpers; all of them set the error when they fail
    bool index(const QJsonValue& v,int count,const QString& what,int& out);
    bool integer(const QJsonValue& v,qint64 max,const QString& what,qint64& out);
    bool numbers(const QJsonValue& v,int n,const QString& what,float* out);
    bool array(const QJsonObject& o,const char* key,int max,const QString& what,QJsonArray& out);

    const QByteArray& m_data;
    QString m_error;
    bool m_glb=false;
    qint64 m_binOffset=-1;
    qint64 m_binLength=0;
    std::vector<QByteArray> m_decoded;   // buffers from data: URIs
    std::vector<QByteArray> m_meshopt;   // decoded compressed views (EXT_meshopt_compression)
    QHash<int,int> m_meshoptIndex;       // buffer view -> index in m_meshopt
    qint64 m_meshoptBytes=0;
    QVector<Buffer> m_buffers;
    QJsonArray m_views;
    QJsonArray m_accessors;
    qint64 m_floats=0;                   // key data read so far
  };
}
}

#endif
