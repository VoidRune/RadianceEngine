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
OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else bpy.app.tempdir
SIZE = 900
LEVELS = [0.05, 0.10, 0.17, 0.26, 0.38, 0.54, 0.74]
SHOTS = {
    "run": ("Running_A", 6, 44, 8, 2.15, 0.93, -60),
    "walk": ("Walking_A", 8, 24, 4, 2.15, 0.93, 60),
    "lunge": ("Dodge_Forward", 6, 42, 7, 2.15, 0.93, 60),
    "bust": ("Idle_A", 0, 52, 2, 1.0, 1.50, 60),
    "still": ("Hero_Cast_Blink", 13, 22, 5, 2.15, 0.93, 60),
}


sc = bpy.context.scene
arm = bpy.data.objects["Hero"]
for o in list(bpy.data.objects):
    if o.type in ("LIGHT", "CAMERA"):
        bpy.data.objects.remove(o)
cam = bpy.data.objects.new("C", bpy.data.cameras.new("C"))
sc.collection.objects.link(cam)
sc.camera = cam
cam.data.type = "ORTHO"
world = bpy.data.worlds.new("W")
sc.world = world
world.use_nodes = True
world.node_tree.nodes["Background"].inputs[0].default_value = (0.02, 0.02, 0.02, 1)
sc.render.engine = "BLENDER_EEVEE_NEXT"
sc.render.film_transparent = True
sc.render.resolution_x = sc.render.resolution_y = SIZE
sc.view_settings.view_transform = "Standard"
sc.eevee.taa_render_samples = 32


def sun(name, energy):
    l = bpy.data.objects.new(name, bpy.data.lights.new(name, "SUN"))
    l.data.energy = energy
    l.data.angle = 0.2
    sc.collection.objects.link(l)
    return l


rims = [(sun("RimA", 9.0), 1, 150, 35), (sun("RimB", 4.0), -1, 140, 20), (sun("Key", 1.1), 1, 50, 50)]
if not arm.animation_data:
    arm.animation_data_create()
out = {}
for name, (act, frame, az, el, scale, z, _) in SHOTS.items():
    action = bpy.data.actions[act]
    arm.animation_data.action = action
    if action.slots:
        arm.animation_data.action_slot = action.slots[0]
    sc.frame_set(frame)
    def direction(a, e):
        a, e = math.radians(a), math.radians(e)
        return mathutils.Vector((math.sin(a) * math.cos(e), -math.cos(a) * math.cos(e), math.sin(e)))
    d = direction(az, el)
    t = mathutils.Vector((0, 0, z))
    if name == "bust":
        t = arm.matrix_world @ arm.pose.bones["head"].head
    cam.data.ortho_scale = scale
    cam.location = t + d * 6
    cam.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
    for l, sg, off, e in rims:
        l.rotation_euler = direction(az + sg * off, e).to_track_quat("Z", "Y").to_euler()
    path = os.path.join(OUT, f"hero_{name}.png")
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
    im = bpy.data.images.load(path)
    px = pixels(im, SIZE)
    lum = px[..., :3] @ np.array([0.3, 0.55, 0.15], dtype=np.float32)
    alpha = px[..., 3]
    k = 512 / SIZE
    soft = blur(lum * alpha, 4)
    out[name] = {"shape": trace(blur(alpha, 3), 0.5, 0.5, 60, k), "bands": [trace(soft, v, 0.55, 26, k) for v in LEVELS]}
    print("TRACED", name, sum(len(p) for b in out[name]["bands"] for p in b))
with open(os.path.join(HERE, "hero_shapes.json"), "w") as fh:
    json.dump(out, fh, separators=(",", ":"))
