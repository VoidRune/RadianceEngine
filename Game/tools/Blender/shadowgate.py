import bpy
import bmesh
import math
import os
import random
import sys
from mathutils import Matrix, Vector

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import assetkit as kit
import propkit as pk
import stations

NAME = 'ShadowGate'
HALF = 1.05
SPRING = 2.1
DEPTH = 0.5
BAND = 0.42
PILLAR_STONES = 5
VOUSSOIRS = 9


def transformed(bm, matrix):
    bmesh.ops.transform(bm, matrix=matrix, verts=bm.verts[:])
    return bm


def chip(bm, rng, chips, depth):
    lo = Vector((min(v.co.x for v in bm.verts), min(v.co.y for v in bm.verts), min(v.co.z for v in bm.verts)))
    hi = Vector((max(v.co.x for v in bm.verts), max(v.co.y for v in bm.verts), max(v.co.z for v in bm.verts)))
    center = (lo + hi) * 0.5
    half = (hi - lo) * 0.5
    for _ in range(chips):
        sign = Vector((rng.choice((-1.0, 1.0)), rng.choice((-1.0, 1.0)), rng.choice((-1.0, 1.0))))
        corner = center + Vector((sign.x * half.x, sign.y * half.y, sign.z * half.z))
        normal = Vector((sign.x * rng.uniform(0.4, 1.0), sign.y * rng.uniform(0.4, 1.0), sign.z * rng.uniform(0.4, 1.0))).normalized()
        kit.cut(bm, corner - normal * depth * rng.uniform(0.6, 1.3), normal)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    return bm


def sector(r0, r1, a0, a1, depth, center, steps=4):
    bm = bmesh.new()
    rings = []
    for i in range(steps + 1):
        a = a0 + (a1 - a0) * i / steps
        c, s = math.cos(a), math.sin(a)
        rings.append([bm.verts.new((center[0] + c * r, y, center[1] + s * r)) for r, y in ((r0, -depth * 0.5), (r1, -depth * 0.5), (r1, depth * 0.5), (r0, depth * 0.5))])
    bm.faces.new(rings[0])
    bm.faces.new(list(reversed(rings[-1])))
    for lower, upper in zip(rings, rings[1:]):
        for k in range(4):
            bm.faces.new((lower[k], lower[(k + 1) % 4], upper[(k + 1) % 4], upper[k]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    return bm


def jitter(rng, amount, center):
    return Matrix.Translation(center) @ Matrix.Rotation(rng.uniform(-amount, amount), 4, 'X') @ Matrix.Rotation(rng.uniform(-amount, amount), 4, 'Y') @ Matrix.Rotation(rng.uniform(-amount, amount), 4, 'Z') @ Matrix.Translation(-center)


def frame(m, target, rng):
    stones = []
    for side in (-1.0, 1.0):
        z = 0.0
        plinth = pk.chipped((0.86, 0.82, 0.34), rng, chips=3, depth=0.07, center=(side * (HALF + 0.24), 0.0, 0.17))
        stones.append(transformed(plinth, jitter(rng, 0.03, Vector((side * (HALF + 0.24), 0.0, 0.17)))))
        z = 0.32
        heights = [rng.uniform(0.8, 1.2) for _ in range(PILLAR_STONES)]
        scale = (SPRING - z) / sum(heights)
        for index, h in enumerate(heights):
            h *= scale
            width = BAND + rng.uniform(-0.03, 0.06) + (0.05 if index % 2 == 0 else 0.0)
            center = Vector((side * (HALF + width * 0.5 + rng.uniform(-0.04, 0.05)), rng.uniform(-0.05, 0.05), z + h * 0.5))
            bm = pk.chipped((width, DEPTH + rng.uniform(-0.04, 0.1), h - 0.012), rng, chips=rng.randint(3, 5), depth=0.1, center=tuple(center))
            stones.append(transformed(bm, jitter(rng, 0.06, center)))
            z += h
    span = math.pi / VOUSSOIRS
    for index in range(VOUSSOIRS):
        a0 = index * span + 0.006
        a1 = (index + 1) * span - 0.006
        keystone = index == VOUSSOIRS // 2
        outer = HALF + BAND + (0.16 if keystone else rng.uniform(-0.03, 0.06))
        bm = sector(HALF - (0.04 if keystone else 0.0), outer, a0, a1, DEPTH + (0.08 if keystone else rng.uniform(-0.02, 0.04)), (0.0, SPRING))
        mid = (a0 + a1) * 0.5
        center = Vector((math.cos(mid) * (HALF + BAND * 0.5), 0.0, SPRING + math.sin(mid) * (HALF + BAND * 0.5)))
        chip(bm, rng, rng.randint(3, 4), 0.09)
        stones.append(transformed(bm, jitter(rng, 0.05, center)))
    for _ in range(6):
        side = rng.choice((-1.0, 1.0))
        size = (rng.uniform(0.16, 0.32), rng.uniform(0.14, 0.28), rng.uniform(0.1, 0.2))
        center = (side * rng.uniform(HALF + 0.75, HALF + 1.25), rng.uniform(-0.55, 0.55), size[2] * 0.4)
        stones.append(transformed(pk.chipped(size, rng, chips=3, depth=0.05, center=center), jitter(rng, 0.4, Vector(center))))
    parts = [pk.part(f'GateStone{i}', bm, target, m['stone'], rng=rng, bevel=(0.025, 2, 30.0)) for i, bm in enumerate(stones)]
    return kit.join(parts, 'Frame')


def shard(rng, base, direction, length, radius):
    bm = stations.crystal_shard(radius, length, sides=rng.choice((5, 6)), tip=rng.uniform(0.3, 0.5), rng=rng)
    axis = Vector(direction).normalized()
    rotation = Vector((0.0, 0.0, 1.0)).rotation_difference(axis).to_matrix().to_4x4()
    return transformed(bm, Matrix.Translation(base) @ rotation @ Matrix.Rotation(rng.uniform(0.0, 6.28), 4, 'Z'))


def crown(m, target, rng):
    shards = []
    count = 9
    for i in range(count):
        t = (i + 0.5) / count
        angle = math.pi * (0.04 + 0.92 * t) + rng.uniform(-0.05, 0.05)
        out = Vector((math.cos(angle), 0.0, math.sin(angle)))
        base = Vector((0.0, rng.uniform(-0.12, 0.12), SPRING)) + out * (HALF + BAND - 0.08)
        top = 1.0 - abs(t - 0.5) * 1.4
        length = rng.uniform(0.3, 0.8) + 0.55 * top * top
        lean = Vector((rng.uniform(-0.3, 0.3), rng.uniform(-0.5, 0.5), rng.uniform(-0.2, 0.2)))
        shards.append(shard(rng, base, out + lean, length, rng.uniform(0.06, 0.1) + 0.04 * top))
    for side in (-1.0, 1.0):
        for k in range(3):
            base = Vector((side * (HALF + BAND + rng.uniform(-0.05, 0.05)), rng.uniform(-0.2, 0.2), rng.uniform(0.6, 1.8)))
            shards.append(shard(rng, base, Vector((side, rng.uniform(-0.6, 0.6), rng.uniform(0.2, 0.8))), rng.uniform(0.25, 0.5), rng.uniform(0.04, 0.07)))
        for k in range(4):
            base = Vector((side * rng.uniform(HALF + 0.3, HALF + 0.9), rng.uniform(-0.5, 0.5), 0.0))
            shards.append(shard(rng, base, Vector((side * rng.uniform(0.1, 0.6), rng.uniform(-0.4, 0.4), 1.0)), rng.uniform(0.3, 0.75), rng.uniform(0.05, 0.1)))
    parts = [pk.part(f'GateShard{i}', bm, target, m['shard'], rng=rng) for i, bm in enumerate(shards)]
    for obj in parts:
        obj.data.shade_flat()
    return kit.join(parts, 'Shards')


def build(target):
    rng = random.Random(61)
    m = {
        'stone': pk.stone_material('GateStone', light=(0.1, 0.094, 0.112), dark=(0.028, 0.026, 0.034), moss=0.0, bake_size=1024),
        'shard': pk.crystal_material('GateShard', core=(0.3, 0.2, 0.85), shell=(0.008, 0.006, 0.016), strength=1.1, bake_size=512, veins=0.07, cells=6.0, thickness=0.06, translucency=0.5),
    }
    return [frame(m, target, rng), crown(m, target, rng)]


def main():
    args = pk.options()
    kit.reset()
    target = kit.collection('Export')
    objects = build(target)
    pk.unwrap_all(objects, {'GateShard': 0.006})
    if args.get('--out'):
        pk.export(objects, args['--out'], NAME, ao_distance=0.45)
    if args.get('--preview'):
        pk.ground_preview(8.0)
        pk.preview(objects, args['--preview'], 'shadowgate', fill=1.05)


if __name__ == '__main__':
    main()
