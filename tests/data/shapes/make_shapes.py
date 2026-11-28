#!/usr/bin/env python3
"""Makes the synthetic shape XML files in this folder (WP-02 part B tests).

Nothing here comes from a real avatar: the bones and collision volumes are the
default ones of bin/data/firestorm/avatar_skeleton.xml, with the legs made 4 %
longer, and the rig boxes (joint_rig_info) are the collision volumes grown by
1.5 cm, with 3 cm of "shoe" under the feet. The tmin values of the pose files
are chosen so the hover method of docs/research/HOVER_AND_POSE_HEIGHT.md gives
its worked examples: Lay -9.5 cm and Kne +4.7 cm with a stand hover of -1.9.

Run from the repository root: python3 tests/data/shapes/make_shapes.py
"""
import os
import xml.etree.ElementTree as ET

ROOT = os.path.dirname(os.path.abspath(__file__))
SKELETON = os.path.join(ROOT, '..', '..', '..', 'bin', 'data', 'firestorm', 'avatar_skeleton.xml')
LEG = {'mHipLeft', 'mHipRight', 'mKneeLeft', 'mKneeRight', 'mAnkleLeft', 'mAnkleRight'}
FEET = ('mAnkle', 'mFoot', 'mToe')


def vec(text):
    return [float(v) for v in text.split()]


def fmt(v):
    return ' '.join('%.6f' % x for x in v)


def read():
    tree = ET.parse(SKELETON)
    bones, volumes = [], []

    def walk(node, parent, at):
        for child in node:
            if child.tag == 'bone':
                pos = vec(child.get('pos'))
                if child.get('name') in LEG and child.get('name') not in ('mHipLeft', 'mHipRight'):
                    pos = [p * 1.04 for p in pos]
                world = [a + b for a, b in zip(at, pos)] if parent else [0.0, 0.0, 0.0]
                bones.append((child.get('name'), pos, world))
                walk(child, child.get('name'), world)
            elif child.tag == 'collision_volume':
                volumes.append((child.get('name'), parent, vec(child.get('pos')), vec(child.get('scale'))))
    walk(tree.getroot(), None, [0.0, 0.0, 0.0])
    return bones, volumes


def write(name, bones, volumes, boxes):
    lines = ['<?xml version="1.0" encoding="US-ASCII" standalone="yes"?>',
             '<linden_genepool version="1.0">',
             '<archetype name="Synthetic Test Shape">',
             '\t<param id="198" name="heel_height" display="Heel Height" value="1.000" u8="255" type="shoes" wearable="shoes" group="0"/>',
             '\t<param id="503" name="platform_height" display="Platform Height" value="0.500" u8="191" type="shoes" wearable="shoes" group="0"/>',
             '\t<param id="11001" name="AvatarHoverOffsetZ" display="Hover" value="0.000" u8="127" type="shape" wearable="shape" group="0"/>',
             '\t<param id="33" name="height" display="Height" value="0.000" u8="127" type="shape" wearable="shape" group="0"/>',
             '\t<texture te="0" uuid="00000000-0000-0000-0000-000000000000"/>',
             '\t\t<root name="mRoot" position="0.000000 0.000000 0.000000" scale="1.000000 1.000000 1.000000"/>']
    for bone, pos, _ in bones:
        lines.append('\t\t<bone name="%s" position="%s" scale="1.000000 1.000000 1.000000"/>' % (bone, fmt(pos)))
    for volume, _, pos, scale in volumes:
        lines.append('\t\t<collision_volume name="%s" position="%s" scale="%s"/>' % (volume, fmt(pos), fmt(scale)))
    lines.append('\t\t<joint_offset name="mHandIndex1Left" position="0.010000 0.000000 0.000000" mesh_id="00000000-0000-0000-0000-000000000000" count="1" distinct="1"/>')
    for i, (bone, box) in enumerate(boxes):
        lines.append('\t\t<joint_rig_info num="%d" name="%s" min="%s" max="%s" tmin="%s" tmax="%s"/>'
                     % (i, bone, fmt(box[0]), fmt(box[1]), fmt(box[2]), fmt(box[3])))
    lines += ['\t</archetype>', '</linden_genepool>', '']
    with open(os.path.join(ROOT, name), 'w', newline='\n') as f:
        f.write('\n'.join(lines))


def main():
    bones, volumes = read()
    world = {b: w for b, _, w in bones}
    local = {}
    for volume, bone, pos, scale in volumes:
        lo = [p - s - 0.015 for p, s in zip(pos, scale)]
        hi = [p + s + 0.015 for p, s in zip(pos, scale)]
        if bone.startswith(FEET):
            lo[2] -= 0.03
        if bone in local:
            lo = [min(a, b) for a, b in zip(lo, local[bone][0])]
            hi = [max(a, b) for a, b in zip(hi, local[bone][1])]
        local[bone] = (lo, hi)
    order = [b for b, _, _ in bones if b in local]

    # standing: the root is placed so the lowest foot box is at -1.217 m (the worked example)
    foot_low = min(world[b][2] + local[b][0][2] for b in order if b.startswith(FEET))
    root = -1.217 - foot_low

    def box(bone, low=None):
        lo, hi = local[bone]
        tmin = [world[bone][k] + lo[k] for k in range(3)]
        tmax = [world[bone][k] + hi[k] for k in range(3)]
        tmin[2] += root
        tmax[2] += root
        if low is not None:
            tmax[2] += low - tmin[2]
            tmin[2] = low
        return (lo, hi, tmin, tmax)

    write('synthetic_stand.xml', bones, volumes, [(b, box(b)) for b in order])
    # Lay: everything near -1.14 m; a hand is the lowest point at -1.141
    write('synthetic_lay.xml', bones, volumes,
          [(b, box(b, -1.141 if b == 'mWristLeft' else -1.120)) for b in order])
    # Kne: the boots point back and lie lowest (-1.360), the knee box is the lowest of thighs and lower legs (-1.283)
    kne = {'mKneeLeft': -1.283, 'mKneeRight': -1.270, 'mHipLeft': -1.200, 'mHipRight': -1.200}
    write('synthetic_kne.xml', bones, volumes,
          [(b, box(b, -1.360 if b.startswith(FEET) else kne.get(b, -1.000))) for b in order])


if __name__ == '__main__':
    main()
