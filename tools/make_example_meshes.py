#!/usr/bin/env python3
"""Write the example meshes in examples/meshes/ (WP-10 A1 and A2).

The program reads simple meshes as props: .glb, .gltf (data inside the file)
and .obj, as Blender exports them. These examples are made by this script
(not by Blender), in the same form a Blender export has: metres, Y up, the
front facing +Z (Blender's -Y), quads in the .obj, one mesh with normals and
corner numbers in the .glb. The stool is the same shape in both files.

sleeve.glb (WP-10 A2) is a mesh that bends with the skeleton: a sleeve round
the left arm, bound to a piece of the Second Life skeleton (mPelvis to
mWristLeft, and the right collar and shoulder) with joints and weights, as an
export from Blender with a Second Life rig (Avastar, Bento Buddy) has them.
The joint places come from bin/data/skin_joints.txt.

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


INCH = 39.3700787          # BVH units (inches) per metre
PELVIS_HEIGHT = 1.067015   # the pelvis above the feet, metres (src/avatarskin.cpp)
SLEEVE_JOINTS = ["mPelvis", "mTorso", "mChest", "mCollarLeft", "mShoulderLeft", "mElbowLeft", "mWristLeft",
                 "mCollarRight", "mShoulderRight"]
SLEEVE_PARENTS = [-1, 0, 1, 2, 3, 4, 5, 2, 7]


def skeleton_places(path):
    """SL name -> place in metres on the glTF axes (x left, y up, z front, feet at 0)."""
    places = {}
    with open(path) as f:
        for line in f:
            fields = line.split()
            if len(fields) != 7 or fields[0].startswith("#"):
                continue
            x, y, z = (float(v) / INCH for v in fields[4:7])
            places[fields[1]] = (x, y + PELVIS_HEIGHT, z)
    return places


def write_sleeve(path, joints_file):
    import math
    places = skeleton_places(joints_file)
    world = [places[name] for name in SLEEVE_JOINTS]
    shoulder, elbow, wrist = world[4], world[5], world[6]
    # a tube along the arm (the arm points along +x): rings from the shoulder to the wrist
    sides, rings, radius = 12, 9, 0.055
    x0, x1 = shoulder[0], wrist[0]
    positions, normals, joints, weights, indices = [], [], [], [], []
    for r in range(rings):
        x = x0 + (x1 - x0) * r / (rings - 1)
        # the upper arm follows the shoulder, the forearm the elbow, blended round the elbow
        t = min(1.0, max(0.0, (x - (elbow[0] - 0.06)) / 0.12))
        for k in range(sides):
            a = 2 * math.pi * k / sides
            ny, nz = math.cos(a), math.sin(a)
            positions += [x, shoulder[1] + radius * ny, shoulder[2] + radius * nz]
            normals += [0.0, ny, nz]
            joints += [4, 5, 0, 0]
            weights += [1.0 - t, t, 0.0, 0.0]
    for r in range(rings - 1):
        for k in range(sides):
            a, b = r * sides + k, r * sides + (k + 1) % sides
            c, d = a + sides, b + sides
            indices += [a, c, b, b, c, d]
    count = len(positions) // 3
    nodes = []
    for i, name in enumerate(SLEEVE_JOINTS):
        parent = SLEEVE_PARENTS[i]
        offset = [world[i][c] - (world[parent][c] if parent >= 0 else 0.0) for c in range(3)]
        node = {"name": name, "translation": offset}
        children = [j for j, p in enumerate(SLEEVE_PARENTS) if p == i]
        if children:
            node["children"] = children
        nodes.append(node)
    nodes.append({"name": "Sleeve", "mesh": 0, "skin": 0})
    # inverse bind matrices: the joints are not turned, so each is a move back from the joint (column by column)
    ibm = []
    for p in world:
        ibm += [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -p[0], -p[1], -p[2], 1]
    blobs = [struct.pack("<%df" % len(positions), *positions), struct.pack("<%df" % len(normals), *normals),
             struct.pack("<%dB" % len(joints), *joints), struct.pack("<%df" % len(weights), *weights),
             struct.pack("<%dH" % len(indices), *indices), struct.pack("<%df" % len(ibm), *ibm)]
    views, binary = [], b""
    for blob in blobs:
        while len(binary) % 4:
            binary += b"\0"
        views.append({"buffer": 0, "byteOffset": len(binary), "byteLength": len(blob)})
        binary += blob
    while len(binary) % 4:
        binary += b"\0"
    low = [min(positions[i::3]) for i in range(3)]
    high = [max(positions[i::3]) for i in range(3)]
    doc = {
        "asset": {"version": "2.0", "generator": "PinglyMotion tools/make_example_meshes.py"},
        "scene": 0,
        "scenes": [{"name": "Scene", "nodes": [0, len(SLEEVE_JOINTS)]}],
        "nodes": nodes,
        "skins": [{"name": "Armature", "joints": list(range(len(SLEEVE_JOINTS))), "inverseBindMatrices": 5,
                   "skeleton": 0}],
        "meshes": [{"name": "Sleeve", "primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "JOINTS_0": 2,
                                                                    "WEIGHTS_0": 3}, "indices": 4}]}],
        "accessors": [
            {"bufferView": 0, "componentType": 5126, "count": count, "type": "VEC3", "min": low, "max": high},
            {"bufferView": 1, "componentType": 5126, "count": count, "type": "VEC3"},
            {"bufferView": 2, "componentType": 5121, "count": count, "type": "VEC4"},
            {"bufferView": 3, "componentType": 5126, "count": count, "type": "VEC4"},
            {"bufferView": 4, "componentType": 5123, "count": len(indices), "type": "SCALAR"},
            {"bufferView": 5, "componentType": 5126, "count": len(world), "type": "MAT4"},
        ],
        "bufferViews": views,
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


def main():
    folder = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "examples", "meshes")
    os.makedirs(folder, exist_ok=True)
    write_obj(os.path.join(folder, "stool.obj"))
    write_glb(os.path.join(folder, "stool.glb"))
    write_sleeve(os.path.join(folder, "sleeve.glb"),
                 os.path.join(os.path.dirname(__file__), "..", "bin", "data", "skin_joints.txt"))


if __name__ == "__main__":
    main()
