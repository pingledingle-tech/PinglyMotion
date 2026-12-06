/*
 * PinglyMotion - glTF import: the decoder for EXT_meshopt_compression (animation data)
 *
 * Written from the published format description, no code was copied.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "gltfmeshopt.h"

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

namespace GltfImport
{
namespace Meshopt
{
namespace
{

  constexpr int GROUP=16;            // values per byte group
  constexpr int MAX_BLOCK=256;       // elements per block
  constexpr int BLOCK_BYTES=8192;    // largest size of the data of one block
  constexpr int TAIL_MIN=32;         // version 0: the tail has at least this many bytes

  struct Cursor
  {
    const uint8_t* p;
    const uint8_t* end;
    bool take(size_t n,const uint8_t*& out)
    {
      if(size_t(end-p)<n) return false;
      out=p;
      p+=n;
      return true;
    }
  };

  // one group of 16 bytes, coded with 0, 2, 4 or 8 bits per value
  bool decodeGroup(Cursor& c,uint8_t* out,int bitsLog2)
  {
    const uint8_t* in=nullptr;
    switch(bitsLog2)
    {
      case 0:
        std::memset(out,0,GROUP);
        return true;
      case 1:   // 2 bits: 4 bytes of codes, then the bytes for the value 3
      case 2:   // 4 bits: 8 bytes of codes, then the bytes for the value 15
      {
        const int codeBytes=bitsLog2==1 ? 4 : 8;
        const int perByte=bitsLog2==1 ? 4 : 2;
        const int bits=bitsLog2==1 ? 2 : 4;
        const int sentinel=(1<<bits)-1;
        if(!c.take(size_t(codeBytes),in)) return false;
        for(int i=0;i<codeBytes;i++)
          for(int j=0;j<perByte;j++)
          {
            const int v=(in[i]>>(8-bits*(j+1)))&sentinel;
            if(v==sentinel)
            {
              const uint8_t* extra=nullptr;
              if(!c.take(1,extra)) return false;
              out[i*perByte+j]=*extra;
            }
            else out[i*perByte+j]=uint8_t(v);
          }
        return true;
      }
      default:  // 8 bits: 16 plain bytes
        if(!c.take(GROUP,in)) return false;
        std::memcpy(out,in,GROUP);
        return true;
    }
  }

  // `size` bytes (a multiple of 16) for one byte lane of a block
  bool decodeBytes(Cursor& c,uint8_t* out,int size)
  {
    const int groups=size/GROUP;
    const uint8_t* header=nullptr;
    if(!c.take(size_t((groups+3)/4),header)) return false;
    for(int g=0;g<groups;g++)
      if(!decodeGroup(c,out+g*GROUP,(header[g/4]>>((g%4)*2))&3)) return false;
    return true;
  }

  inline uint8_t unzigzag8(uint8_t v) { return uint8_t((0-(v&1))^(v>>1)); }

  inline int16_t roundToShort(float v)
  {
    return int16_t(int(v*32767.0f+(v>=0.0f ? 0.5f : -0.5f)));
  }

  void filterQuaternion(uint8_t* data,int count)
  {
    const float scale=1.0f/std::sqrt(2.0f);
    for(int i=0;i<count;i++)
    {
      int16_t in[4];
      for(int k=0;k<4;k++) in[k]=qFromLittleEndian<int16_t>(data+i*8+k*2);
      const int maxc=in[3]&3;
      const float range=scale/float(in[3]|3);
      const float x=float(in[0])*range,y=float(in[1])*range,z=float(in[2])*range;
      const float ww=1.0f-x*x-y*y-z*z;
      const float w=std::sqrt(ww>=0.0f ? ww : 0.0f);
      int16_t out[4];
      out[(maxc+1)&3]=roundToShort(x);
      out[(maxc+2)&3]=roundToShort(y);
      out[(maxc+3)&3]=roundToShort(z);
      out[maxc]=roundToShort(w);
      for(int k=0;k<4;k++) qToLittleEndian(out[k],data+i*8+k*2);
    }
  }

  void filterExponential(uint8_t* data,int count,int stride)
  {
    const int words=count*stride/4;
    for(int i=0;i<words;i++)
    {
      const int32_t v=qFromLittleEndian<int32_t>(data+i*4);
      const int exponent=v>>24;                                  // signed, top 8 bits
      const int mantissa=int32_t(uint32_t(v)<<8)>>8;             // signed, low 24 bits
      const float f=std::ldexp(float(mantissa),exponent);
      uint32_t bits;
      std::memcpy(&bits,&f,4);
      qToLittleEndian(bits,data+i*4);
    }
  }

}

QByteArray decodeAttributes(const char* data,qint64 size,int count,int stride,Filter filter,QString& error)
{
  error.clear();
  if(count<1 || stride<4 || stride>256 || stride%4)
  {
    error=QObject::tr("The compressed data has a size that is not allowed.");
    return QByteArray();
  }
  if(filter==Filter::Octahedral)
  {
    error=QObject::tr("The compressed data uses a filter that is not supported (OCTAHEDRAL).");
    return QByteArray();
  }
  if(filter==Filter::Quaternion && stride!=8)
  {
    error=QObject::tr("The compressed data has a size that is not allowed.");
    return QByteArray();
  }
  if(size<1 || size>INT32_MAX)
  {
    error=QObject::tr("The compressed data is broken.");
    return QByteArray();
  }

  Cursor c{reinterpret_cast<const uint8_t*>(data),reinterpret_cast<const uint8_t*>(data)+size};
  const uint8_t header=*c.p++;
  if((header&0xf0)!=0xa0)
  {
    error=QObject::tr("The compressed data is broken (wrong start).");
    return QByteArray();
  }
  if((header&0x0f)!=0)
  {
    error=QObject::tr("The compressed data uses a newer format version, which is not supported.");
    return QByteArray();
  }
  // the tail: the first vertex values for the delta coding, in its last stride bytes
  const size_t tail=std::max(size_t(stride),size_t(TAIL_MIN));
  if(size_t(c.end-c.p)<tail)
  {
    error=QObject::tr("The compressed data is too short.");
    return QByteArray();
  }
  uint8_t last[256];
  std::memcpy(last,c.end-stride,size_t(stride));
  const uint8_t* blocksEnd=c.end-tail;
  c.end=blocksEnd;

  QByteArray result(qsizetype(count)*stride,'\0');
  uint8_t* out=reinterpret_cast<uint8_t*>(result.data());
  const int blockMax=std::min((BLOCK_BYTES/stride)&~(GROUP-1),MAX_BLOCK);
  std::vector<uint8_t> lane(size_t(blockMax)+GROUP);

  for(int first=0;first<count;)
  {
    const int n=std::min(blockMax,count-first);
    const int padded=(n+GROUP-1)&~(GROUP-1);
    for(int k=0;k<stride;k++)
    {
      if(!decodeBytes(c,lane.data(),padded))
      {
        error=QObject::tr("The compressed data is broken (it ends too early).");
        return QByteArray();
      }
      uint8_t p=last[k];
      for(int i=0;i<n;i++)
      {
        p=uint8_t(p+unzigzag8(lane[size_t(i)]));
        out[size_t(first+i)*size_t(stride)+size_t(k)]=p;
      }
      last[k]=p;
    }
    first+=n;
  }
  if(c.p!=blocksEnd)
  {
    error=QObject::tr("The compressed data is broken (wrong length).");
    return QByteArray();
  }

  if(filter==Filter::Quaternion) filterQuaternion(out,count);
  else if(filter==Filter::Exponential) filterExponential(out,count,stride);
  return result;
}

}
}
