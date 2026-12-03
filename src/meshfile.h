/*
 * PinglyMotion - a simple mesh file as the shape of a prop (WP-10 A1)
 *
 * Reads the shape of a mesh that someone made in Blender (or another 3D
 * program) so a prop can show it: a .glb or .gltf file (through
 * GltfImport::readMesh, data inside the file only) or a .obj file (our own
 * small reader below). Only the triangles are read: no pictures, materials or
 * colours, and a mesh that bends with a skeleton is shown standing still.
 *
 * The shape is fitted like a Second Life mesh prim: centred in its bounding
 * box and stretched on each axis to a box of size 1 (-0.5 to 0.5, the same
 * as the program's cube), and its real size is kept in `size`. The prop then
 * gets that size as its Size, so it shows at its real size and can be made
 * bigger or smaller like any prop.
 *
 * Axes and units: glTF is Y up and in metres, which are the 3D view's axes
 * (Second Life's x, y, z are the view's z, x, y). Blender's .obj export uses
 * the same axes by default (forward -Z, up Y). Units are taken as metres.
 *
 * Safety: the whole file is read into memory once and checked against the
 * limits below before more memory is used; every number must be finite, every
 * face corner must point at a corner that exists. Nothing else on the disk is
 * opened (a .obj's material library and a .gltf's separate .bin are not
 * read; the .gltf case refuses the file with a clear message).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef MESHFILE_H
#define MESHFILE_H

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector3D>

#include <optional>
#include <vector>

namespace MeshFile
{
  constexpr qint64 MAX_FILE_BYTES=64*1024*1024;
  constexpr qint64 MAX_TRIANGLES=500000;
  constexpr int MAX_FACE_CORNERS=256;         // corners of one .obj face (it is cut into triangles)
  constexpr double MAX_COORDINATE=1.0e6;      // in file units
  // a side that is thinner than this (a flat plane) gets this size, in metres
  constexpr double MIN_SIZE_METRES=0.02;

  struct Shape
  {
    // three corners per triangle, three numbers per corner, inside the box -0.5 to 0.5
    std::vector<float> vertices;
    std::vector<float> normals;   // as many numbers, unit length
    QVector3D size;               // the real size in metres (width x, height y, depth z)
    QStringList notes;            // what was skipped, for the user

    int triangleCount() const { return int(vertices.size()/9); }
  };

  struct Result
  {
    std::optional<Shape> shape;
    QString error;                // why the file cannot be used, for the user

    bool ok() const { return shape.has_value(); }
  };

  // the file types that can be read, for a file dialog
  QString fileFilter();
  // true for a name ending in .glb, .gltf or .obj (any case)
  bool isMeshFileName(const QString& fileName);

  // a .obj file from memory: v, vn and f lines (f with 3 or more corners of the forms
  // v, v/t, v//n, v/t/n, also negative numbers); other lines are skipped
  Result readObj(const QByteArray& data);
  // .glb/.gltf (found from the bytes: a GLB header or a JSON object) or .obj (anything else)
  Result read(const QByteArray& data);
  // reads the file (at most MAX_FILE_BYTES) and then read()
  Result readFile(const QString& fileName);

  // centre the triangles in their box and fit each axis to -0.5..0.5; size gets the real size
  void fit(Shape& shape);
}

#endif
