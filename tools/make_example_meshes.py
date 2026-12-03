#!/usr/bin/env python3
"""Write the example meshes in examples/meshes/ (WP-10 A1).

The program reads simple meshes as props: .glb, .gltf (data inside the file)
and .obj, as Blender exports them. These examples are made by this script
(not by Blender), in the same form a Blender export has: metres, Y up, the
front facing +Z (Blender's -Y), quads in the .obj, one mesh with normals and
corner numbers in the .glb. The stool is the same shape in both files.

Usage: python3 tools/make_example_meshes.py [folder]   (default examples/meshes)

Standard library only. Licensed under the GNU General Public License version 2 or later.
"""

import base64
import json
import os
import struct
import sys

# the stool: a seat and four legs, each a box (centre x y z, size x y z), in metres
SEAT_HEIGHT = 0.45
BOXES = [((0.0, SEAT_HEIGHT - 0.025, 0.0), (0.40, 0.05, 0.40))]
for sx in (-1, 1):
    for sz in (-1, 1):
        BOXES.append(((sx * 0.17, (SEAT_HEIGHT - 0.05) / 2, sz * 0.17), (0.04, SEAT_HEIGHT - 0.05, 0.04)))

# the six faces of a box: normal and four corners (counter-clockwise seen from outside)
FACES = [
    ((1, 0, 0), [(1, -1, -1), (1, 1, -1), (1, 1, 1), (1, -1, 1)]),
    ((-1, 0, 0), [(-1, -1, 1), (-1, 1, 1), (-1, 1, -1), (-1, -1, -1)]),
    ((0, 1, 0), [(-1, 1, -1), (-1, 1, 1), (1, 1, 1), (1, 1, -1)]),
    ((0, -1, 0), [(-1, -1, 1), (-1, -1, -1), (1, -1, -1), (1, -1, 1)]),
    ((0, 0, 1), [(-1, -1, 1), (1, -1, 1), (1, 1, 1), (-1, 1, 1)]),
    ((0, 0, -1), [(1, -1, -1), (-1, -1, -1), (-1, 1, -1), (1, 1, -1)]),
]


def quads():
    """Every face of every box: (normal, [four corners])."""
    for (cx, cy, cz), (wx, wy, wz) in BOXES:
        for normal, corners in FACES:
            yield normal, [(cx + x * wx / 2, cy + y * wy / 2, cz + z * wz / 2) for x, y, z in corners]


def write_obj(path):
    lines = ["# PinglyMotion example mesh: a stool (made by tools/make_example_meshes.py)",
             "# metres, Y up, front +Z, as Blender's OBJ export writes it", "o Stool"]
    faces = []
    v = 0
    for n, (normal, corners) in enumerate(quads()):
        for x, y, z in corners:
            lines.append("v %.6f %.6f %.6f" % (x, y, z))
        lines.append("vn %.4f %.4f %.4f" % normal)
        faces.append("f " + " ".join("%d/%d/%d" % (v + i + 1, i + 1, n + 1) for i in range(4)))
        v += 4
    lines += ["vt 0 0", "vt 1 0", "vt 1 1", "vt 0 1", "s 0"] + faces
    with open(path, "w", newline="\n") as f:
        f.write("\n".join(lines) + "\n")


def write_glb(path):
    positions, normals, indices = [], [], []
    for normal, corners in quads():
        first = len(positions) // 3
        for c in corners:
            positions += c
            normals += normal
        indices += [first, first + 1, first + 2, first, first + 2, first + 3]
    pos = struct.pack("<%df" % len(positions), *positions)
    nor = struct.pack("<%df" % len(normals), *normals)
    ind = struct.pack("<%dH" % len(indices), *indices)
    while len(ind) % 4:
        ind += b"\0"
    binary = pos + nor + ind
    count = len(positions) // 3
    low = [min(positions[i::3]) for i in range(3)]
    high = [max(positions[i::3]) for i in range(3)]
    doc = {
        "asset": {"version": "2.0", "generator": "PinglyMotion tools/make_example_meshes.py"},
        "scene": 0,
        "scenes": [{"name": "Scene", "nodes": [0]}],
        "nodes": [{"name": "Stool", "mesh": 0}],
        "meshes": [{"name": "Stool", "primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1}, "indices": 2}]}],
        "accessors": [
            {"bufferView": 0, "componentType": 5126, "count": count, "type": "VEC3", "min": low, "max": high},
            {"bufferView": 1, "componentType": 5126, "count": count, "type": "VEC3"},
            {"bufferView": 2, "componentType": 5123, "count": len(indices), "type": "SCALAR"},
        ],
        "bufferViews": [
            {"buffer": 0, "byteOffset": 0, "byteLength": len(pos), "target": 34962},
            {"buffer": 0, "byteOffset": len(pos), "byteLength": len(nor), "target": 34962},
            {"buffer": 0, "byteOffset": len(pos) + len(nor), "byteLength": len(indices) * 2, "target": 34963},
        ],
        "buffers": [{"byteLength": len(binary)}],
    }
    text = json.dumps(doc, separators=(",", ":")).encode()
    while len(text) % 4:
        text += b" "
    total = 12 + 8 + len(text) + 8 + len(binary)
    with open(path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, total))
        f.write(struct.pack("<II", len(text), 0x4E4F534A) + text)
        f.write(struct.pack("<II", len(binary), 0x004E4942) + binary)
    # the same file as .gltf with the data inside (a base64 data: address)
    doc["buffers"] = [{"byteLength": len(binary),
                       "uri": "data:application/octet-stream;base64," + base64.b64encode(binary).decode()}]
    with open(os.path.splitext(path)[0] + ".gltf", "w", newline="\n") as f:
        json.dump(doc, f, indent=1)
        f.write("\n")


def main():
    folder = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "examples", "meshes")
    os.makedirs(folder, exist_ok=True)
    write_obj(os.path.join(folder, "stool.obj"))
    write_glb(os.path.join(folder, "stool.glb"))


if __name__ == "__main__":
    main()
