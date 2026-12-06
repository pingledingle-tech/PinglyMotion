/*
 * PinglyMotion - glTF import: the decoder for EXT_meshopt_compression (animation data)
 *
 * Used by the glTF reader (gltfimport.cpp) only.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef PINGLYMOTION_GLTFMESHOPT_H
#define PINGLYMOTION_GLTFMESHOPT_H

#include <QByteArray>
#include <QString>

namespace GltfImport
{
namespace Meshopt
{
  // Decoder for the glTF extension EXT_meshopt_compression, for animation data
  // (the Mesh2Motion clips are such files, issue #27). Supported: mode
  // ATTRIBUTES, format version 0, filters NONE, QUATERNION and EXPONENTIAL;
  // everything else is refused with a reason. It never reads outside its
  // input; the caller checks the size of the output against the limits first.
  // Written from the published format description, no code was copied.
  enum class Filter { None, Octahedral, Quaternion, Exponential };

  // the decoded attribute data of count elements of stride bytes; empty with error set when it cannot be read
  QByteArray decodeAttributes(const char* data,qint64 size,int count,int stride,Filter filter,QString& error);
}
}

#endif
