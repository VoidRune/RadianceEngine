import json
import math
import os
import sys

import bpy
import mathutils
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from tracekit import blur, pixels, trace

OUT = sys.argv[sys.argv.index("--") + 1]
VIEW = 900
SIZE = 1200
LEVELS = [0.04, 0.07, 0.11, 0.16, 0.22, 0.30, 0.40, 0.52, 0.66, 0.82]

bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene


def material(name, color, metal, rough):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*color, 1)
    b.inputs["Metallic"].default_value = metal
    b.inputs["Roughness"].default_value = rough
    return m


def lathe(name, profile, mat, at=(0, 0, 0), steps=64):
    verts, faces = [], []
    for r, z in profile:
        for k in range(steps):
            a = 2 * math.pi * k / steps
            verts.append((at[0] + r * math.cos(a), at[1] + r * math.sin(a), at[2] + z))
    for i in range(len(profile) - 1):
        for k in range(steps):
            n = (k + 1) % steps
            faces.append((i * steps + k, i * steps + n, (i + 1) * steps + n, (i + 1) * steps + k))
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    me.validate()
    o = bpy.data.objects.new(name, me)
    sc.collection.objects.link(o)
    me.materials.append(mat)
    bpy.context.view_layer.objects.active = o
    o.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.normals_make_consistent()
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.shade_smooth_by_angle(angle=0.7)
    o.select_set(False)
    return o


brass = material("brass", (0.75, 0.75, 0.75), 1.0, 0.24)
clear = material("glass", (0.5, 0.5, 0.5), 0.0, 0.1)
grain = material("sand", (0.7, 0.7, 0.7), 0.0, 0.9)

cap = [(0, 0), (0.88, 0), (0.93, 0.03), (0.94, 0.07), (0.93, 0.11), (0.88, 0.14), (0.85, 0.15), (0.85, 0.22), (0.82, 0.26), (0.79, 0.27), (0, 0.27)]
frame = [lathe("foot", cap, brass, (0, 0, -1.17)), lathe("head", [(r, -z) for r, z in cap], brass, (0, 0, 1.17))]
post = [(0.0, -0.93), (0.085, -0.93), (0.085, -0.88), (0.06, -0.85), (0.04, -0.80), (0.034, -0.4), (0.04, -0.12), (0.07, -0.08), (0.05, -0.04), (0.085, 0.0), (0.05, 0.04), (0.07, 0.08), (0.04, 0.12), (0.034, 0.4), (0.04, 0.80), (0.06, 0.85), (0.085, 0.88), (0.085, 0.93), (0.0, 0.93)]
for k in range(3):
    a = math.radians(-90 + 60 + 120 * k)
    frame.append(lathe(f"post{k}", [(r * 1.7, z) for r, z in post], brass, (0.63 * math.cos(a), 0.63 * math.sin(a), 0), 24))
bulb = lambda z: 0.045 + 0.475 * math.sin(min(1, abs(z) / 0.86) * math.pi * 0.62) ** 1.25 * (1 if abs(z) < 0.7 else 1 - ((abs(z) - 0.7) / 0.2) ** 2 * 0.22)
zs = [i / 60 * 0.9 for i in range(-60, 61)]
glass = [lathe("bulbs", [(bulb(z), z) for z in zs], clear)]
top = [(0, 0.02)] + [(bulb(z) * 0.93, z) for z in [0.02 + i * 0.02 for i in range(21)]] + [(0.2, 0.40), (0, 0.36)]
low = [(0, -0.9)] + [(bulb(z) * 0.95, z) for z in [-0.9 + i * 0.02 for i in range(15)]] + [(0.2, -0.5), (0.06, -0.42), (0, -0.40)]
sand = [lathe("top", top, grain), lathe("low", low, grain)]

cam = bpy.data.objects.new("C", bpy.data.cameras.new("C"))
sc.collection.objects.link(cam)
sc.camera = cam
cam.data.lens = 88 * VIEW / SIZE
el = math.radians(11)
cam.location = (0, -6.0 * math.cos(el), 6.0 * math.sin(el))
cam.rotation_euler = (math.pi / 2 - el, 0, 0)
w = bpy.data.worlds.new("W")
sc.world = w
w.use_nodes = True
env = w.node_tree.nodes.new("ShaderNodeTexEnvironment")
env.image = bpy.data.images.load(os.path.join(bpy.utils.system_resource("DATAFILES", path="studiolights/world"), "studio.exr"))
w.node_tree.links.new(env.outputs[0], w.node_tree.nodes["Background"].inputs[0])
w.node_tree.nodes["Background"].inputs[1].default_value = 0.55
for e, az, up in ((3.0, -55, 35), (5.0, 150, 25)):
    l = bpy.data.objects.new("S", bpy.data.lights.new("S", "SUN"))
    l.data.energy = e
    a, b = math.radians(az), math.radians(up)
    l.rotation_euler = mathutils.Vector((math.sin(a) * math.cos(b), -math.cos(a) * math.cos(b), math.sin(b))).to_track_quat("Z", "Y").to_euler()
    sc.collection.objects.link(l)
sc.render.engine = "CYCLES"
sc.cycles.samples = 128
sc.cycles.use_denoising = False
sc.render.film_transparent = True
sc.render.resolution_x = sc.render.resolution_y = SIZE
sc.view_settings.view_transform = "Standard"

out = {}
k = 512 / VIEW
margin = (SIZE - VIEW) / 2 * k
place = lambda loops: [[[round(x - margin, 1), round(y - margin, 1)] for x, y in p] for p in loops]
for name, show in (("back", [frame[3]]), ("foot", [frame[0]]), ("frame", [frame[1], frame[2], frame[4]]), ("glass", glass), ("sand", sand)):
    for o in frame + glass + sand:
        o.hide_render = o not in show and (o not in frame or show[0] not in frame)
        o.visible_camera = o in show
    path = os.path.join(OUT, f"hour_{name}.png")
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
    px = pixels(bpy.data.images.load(path), SIZE)
    lum = px[..., :3].mean(axis=2) * px[..., 3]
    soft = blur(lum, 3)
    out[name] = {"shape": place(trace(blur(px[..., 3], 2), 0.5, 0.45, 30, k)), "bands": [place(trace(soft, v, 0.5, 18, k)) for v in LEVELS]}
with open(os.path.join(HERE, "hourglass_shapes.json"), "w") as fh:
    json.dump(out, fh, separators=(",", ":"))
print("TRACED")
