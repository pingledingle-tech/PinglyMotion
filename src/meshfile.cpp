/*
 * PinglyMotion - a simple mesh file as the shape of a prop (WP-10 A1)
 * See meshfile.h.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "meshfile.h"

#include "gltfimport.h"

#include <QFile>
#include <QFileInfo>
#include <QObject>

#include <algorithm>
#include <cmath>
#include <limits>

namespace MeshFile
{

namespace
{
  Result failed(const QString& error)
  {
    Result result;
    result.error=error;
    return result;
  }

  bool isSpace(char c) { return c==' ' || c=='\t' || c=='\r' || c=='\f' || c=='\v'; }

  // the words of one line, as views into the data (no copies)
  struct Word { const char* p; int n; };

  int splitWords(const char* p,const char* end,Word* out,int max)
  {
    int count=0;
    while(p<end)
    {
      while(p<end && isSpace(*p)) p++;
      if(p>=end) break;
      const char* start=p;
      while(p<end && !isSpace(*p)) p++;
      if(count<max) out[count]=Word{start,int(p-start)};
      count++;
    }
    return count;
  }

  bool number(const Word& w,double& out)
  {
    if(w.n<1 || w.n>64) return false;
    bool ok=false;
    out=QByteArray::fromRawData(w.p,w.n).toDouble(&ok);
    return ok && std::isfinite(out) && std::fabs(out)<=MAX_COORDINATE;
  }

  bool integer(const char* p,int n,long long& out)
  {
    if(n<1 || n>12) return false;
    bool ok=false;
    out=QByteArray::fromRawData(p,n).toLongLong(&ok);
    return ok;
  }

  // a .obj corner number (from 1, or negative from the end) as an index from 0
  bool corner(const char* p,int n,qsizetype count,int& out)
  {
    long long v=0;
    if(!integer(p,n,v) || v==0) return false;
    const long long index=v>0 ? v-1 : count+v;
    if(index<0 || index>=count) return false;
    out=int(index);
    return true;
  }

  bool looksLikeGltf(const QByteArray& data)
  {
    if(data.startsWith("glTF")) return true;
    // a .gltf is a JSON object; a .obj never starts with "{"
    for(char c : data.left(64))
    {
      if(isSpace(c) || c=='\n') continue;
      if(c=='\xEF' || c=='\xBB' || c=='\xBF') continue;   // UTF-8 byte order mark
      return c=='{';
    }
    return false;
  }
}

QString fileFilter()
{
  return QObject::tr("Mesh files (*.glb *.gltf *.obj)");
}

bool isMeshFileName(const QString& fileName)
{
  const QString suffix=QFileInfo(fileName).suffix().toLower();
  return suffix==QLatin1String("glb") || suffix==QLatin1String("gltf") || suffix==QLatin1String("obj");
}

Result readObj(const QByteArray& data)
{
  if(data.isEmpty()) return failed(QObject::tr("The file is empty."));
  if(data.size()>MAX_FILE_BYTES)
    return failed(QObject::tr("The file is larger than %1 MB.").arg(MAX_FILE_BYTES/(1024*1024)));

  std::vector<float> positions;   // 3 per corner of the file
  std::vector<float> normals;     // 3 per normal of the file
  Shape shape;
  qint64 triangles=0;
  bool skippedOther=false;

  const char* p=data.constData();
  const char* end=p+data.size();
  int lineNumber=0;
  Word words[MAX_FACE_CORNERS+2];
  // the corners of one face: position and normal index (-1 for none)
  std::vector<int> facePositions,faceNormals;
  while(p<end)
  {
    const char* lineEnd=static_cast<const char*>(memchr(p,'\n',size_t(end-p)));
    if(!lineEnd) lineEnd=end;
    lineNumber++;
    const char* lineStart=p;
    p=lineEnd+1;
    const int count=splitWords(lineStart,lineEnd,words,MAX_FACE_CORNERS+2);
    if(count==0 || words[0].p[0]=='#') continue;
    const QByteArray key=QByteArray::fromRawData(words[0].p,words[0].n);
    const QString line=QString::number(lineNumber);

    if(key=="v" || key=="vn")
    {
      // a vertex may carry a fourth number (w) or a colour (three more); only x y z are used
      if(count<4) return failed(QObject::tr("Line %1: %2 needs three numbers.").arg(line,QString::fromLatin1(key)));
      double xyz[3];
      for(int i=0;i<3;i++)
        if(!number(words[i+1],xyz[i]))
          return failed(QObject::tr("Line %1: \"%2\" is not a usable number.")
                          .arg(line,QString::fromLatin1(QByteArray(words[i+1].p,std::min(words[i+1].n,20)))));
      std::vector<float>& target=key=="v" ? positions : normals;
      if(qint64(target.size())/3>=MAX_TRIANGLES*3)
        return failed(QObject::tr("The file has more than %1 corners.").arg(MAX_TRIANGLES*3));
      target.insert(target.end(),{float(xyz[0]),float(xyz[1]),float(xyz[2])});
    }
    else if(key=="f")
    {
      if(count<4) return failed(QObject::tr("Line %1: a face needs at least three corners.").arg(line));
      if(count-1>MAX_FACE_CORNERS)
        return failed(QObject::tr("Line %1: a face has more than %2 corners.").arg(line).arg(MAX_FACE_CORNERS));
      facePositions.clear();
      faceNormals.clear();
      const qsizetype positionCount=qsizetype(positions.size()/3);
      const qsizetype normalCount=qsizetype(normals.size()/3);
      for(int i=1;i<count;i++)
      {
        // v, v/t, v//n or v/t/n
        const Word& w=words[i];
        const char* slash1=static_cast<const char*>(memchr(w.p,'/',size_t(w.n)));
        const int firstLength=slash1 ? int(slash1-w.p) : w.n;
        int position=0,normal=-1;
        if(!corner(w.p,firstLength,positionCount,position))
          return failed(QObject::tr("Line %1: the face uses a corner that does not exist.").arg(line));
        if(slash1)
        {
          const char* rest=slash1+1;
          const int restLength=int(w.p+w.n-rest);
          const char* slash2=static_cast<const char*>(memchr(rest,'/',size_t(restLength)));
          if(slash2)
          {
            const char* n=slash2+1;
            const int nLength=int(w.p+w.n-n);
            if(nLength>0 && !corner(n,nLength,normalCount,normal))
              return failed(QObject::tr("Line %1: the face uses a normal that does not exist.").arg(line));
          }
        }
        facePositions.push_back(position);
        faceNormals.push_back(normal);
      }
      const qint64 add=qint64(facePositions.size())-2;
      if(triangles+add>MAX_TRIANGLES)
        return failed(QObject::tr("The mesh has more than %1 triangles. Make it simpler in Blender "
                                  "(for example with the Decimate modifier).").arg(MAX_TRIANGLES));
      triangles+=add;
      // a fan from the first corner (Blender writes flat faces, so this is right for them)
      for(size_t c=2;c<facePositions.size();c++)
      {
        const size_t pick[3]={0,c-1,c};
        QVector3D corners[3];
        for(int k=0;k<3;k++)
        {
          const size_t v=size_t(facePositions[pick[k]])*3;
          corners[k]=QVector3D(positions[v],positions[v+1],positions[v+2]);
        }
        QVector3D face=QVector3D::crossProduct(corners[1]-corners[0],corners[2]-corners[0]).normalized();
        if(face.isNull()) face=QVector3D(0,1,0);
        for(int k=0;k<3;k++)
        {
          QVector3D n=face;
          if(faceNormals[pick[k]]>=0)
          {
            const size_t ni=size_t(faceNormals[pick[k]])*3;
            n=QVector3D(normals[ni],normals[ni+1],normals[ni+2]).normalized();
            if(n.isNull()) n=face;
          }
          shape.vertices.insert(shape.vertices.end(),{corners[k].x(),corners[k].y(),corners[k].z()});
          shape.normals.insert(shape.normals.end(),{n.x(),n.y(),n.z()});
        }
      }
    }
    else if(key=="vt" || key=="o" || key=="g" || key=="s" || key=="usemtl" || key=="mtllib" || key=="vp")
      continue;   // texture corners, names, smoothing and materials are not needed
    else
      skippedOther=true;   // lines, points, curves and anything else
  }
  if(triangles==0) return failed(QObject::tr("The file has no faces to show."));
  if(skippedOther) shape.notes << QObject::tr("Lines the program does not use (for example lines, points or curves) were skipped.");
  fit(shape);
  Result result;
  result.shape=std::move(shape);
  return result;
}

Result read(const QByteArray& data)
{
  if(data.isEmpty()) return failed(QObject::tr("The file is empty."));
  if(data.size()>MAX_FILE_BYTES)
    return failed(QObject::tr("The file is larger than %1 MB.").arg(MAX_FILE_BYTES/(1024*1024)));
  if(!looksLikeGltf(data)) return readObj(data);

  const GltfImport::MeshResult gltf=GltfImport::readMesh(data);
  if(!gltf.ok()) return failed(gltf.error);
  if(qint64(gltf.mesh->positions.size()/9)>MAX_TRIANGLES)
    return failed(QObject::tr("The mesh has more than %1 triangles.").arg(MAX_TRIANGLES));
  Shape shape;
  shape.vertices=gltf.mesh->positions;
  shape.normals=gltf.mesh->normals;
  shape.notes=gltf.mesh->notes;
  fit(shape);
  Result result;
  result.shape=std::move(shape);
  return result;
}

Result readFile(const QString& fileName)
{
  QFile file(fileName);
  if(!file.exists()) return failed(QObject::tr("The file was not found."));
  // only an ordinary file: never a device or a pipe that could block or never end
  if(!QFileInfo(fileName).isFile()) return failed(QObject::tr("This is not an ordinary file."));
  if(!file.open(QIODevice::ReadOnly)) return failed(QObject::tr("The file cannot be opened."));
  if(file.size()>MAX_FILE_BYTES)
    return failed(QObject::tr("The file is larger than %1 MB.").arg(MAX_FILE_BYTES/(1024*1024)));
  const QByteArray data=file.read(MAX_FILE_BYTES+1);
  if(data.size()>MAX_FILE_BYTES)
    return failed(QObject::tr("The file is larger than %1 MB.").arg(MAX_FILE_BYTES/(1024*1024)));
  return read(data);
}

void fit(Shape& shape)
{
  const size_t n=shape.vertices.size();
  if(n<3) return;
  double low[3],high[3];
  for(int a=0;a<3;a++) { low[a]=std::numeric_limits<double>::max(); high[a]=-std::numeric_limits<double>::max(); }
  for(size_t i=0;i+2<n;i+=3)
    for(int a=0;a<3;a++)
    {
      low[a]=std::min(low[a],double(shape.vertices[i+size_t(a)]));
      high[a]=std::max(high[a],double(shape.vertices[i+size_t(a)]));
    }
  double centre[3],extent[3];
  bool flat[3];
  for(int a=0;a<3;a++)
  {
    centre[a]=(low[a]+high[a])/2.0;
    extent[a]=high[a]-low[a];
  }
  // a side is flat when it is tiny next to the largest one (a plane, also after rounding in a turn)
  const double largest=std::max({extent[0],extent[1],extent[2]});
  for(int a=0;a<3;a++) flat[a]=extent[a]<=std::max(1e-9,largest*1e-5);
  for(size_t i=0;i+2<n;i+=3)
  {
    QVector3D normal(shape.normals[i],shape.normals[i+1],shape.normals[i+2]);
    for(int a=0;a<3;a++)
    {
      // a flat side stays flat at 0; the others are stretched to -0.5..0.5
      const double v=shape.vertices[i+size_t(a)]-centre[a];
      shape.vertices[i+size_t(a)]=flat[a] ? 0.0f : float(v/extent[a]);
      // a normal follows the inverse stretch, so the light falls the same once the prop has its size
      if(!flat[a]) normal[a]=float(normal[a]*extent[a]);
    }
    normal.normalize();
    if(normal.isNull()) normal=QVector3D(0,1,0);
    for(int a=0;a<3;a++) shape.normals[i+size_t(a)]=normal[a];
  }
  for(int a=0;a<3;a++) if(flat[a]) extent[a]=0.0;
  shape.size=QVector3D(float(std::max(extent[0],MIN_SIZE_METRES)),float(std::max(extent[1],MIN_SIZE_METRES)),
                       float(std::max(extent[2],MIN_SIZE_METRES)));
}

}
