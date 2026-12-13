import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from iconkit import *


def paint(ic, shape, top=0.85, bottom=0.4, a=(20, 20), b=(108, 108), hl=None, sh=None, outline=True, opacity=1.0):
    ic.add(shape, ic.lin(a, b, [(0, top), (1, bottom)]), outline, opacity)
    if hl:
        c, r, al = hl
        ic.add(shape, ic.rad(c, r, [(0, 1.0, al), (1, 1.0, 0.0)]), False, opacity)
    if sh:
        c, r, al = sh
        ic.add(shape, ic.rad(c, r, [(0, 0.0, 0.0), (0.5, 0.0, 0.0), (1, 0.0, al)]), False, opacity)


def soft_glow(ic, c, r, strength=0.5):
    ic.add(circle(c, r, 72), ic.rad(c, r, [(0, 1.0, strength), (0.35, 1.0, strength * 0.45), (1, 1.0, 0.0)]), False)


def gleam(ic, c, r, ang=0.0):
    ic.add(star4(c, r, 0.13, ang), 1.0, False)


def mirror_x(pts, cx=64):
    return [(2 * cx - p[0], p[1]) + tuple(p[2:]) for p in pts]


# ---------- hourglass ----------

def hourglass(ic, tall=1.0, sand="stream", crack=False):
    h = 44 * tall
    glass = smooth([(-26, -h, 1), (26, -h, 1), (24, -h + 14), (13, -h * 0.35), (3.5, -2), (3.5, 2), (13, h * 0.35), (24, h - 14), (26, h, 1),
                    (-26, h, 1), (-24, h - 14), (-13, h * 0.35), (-3.5, 2), (-3.5, -2), (-13, -h * 0.35), (-24, -h + 14)], True, 0.8)
    paint(ic, glass, 0.42, 0.14, (-26, -h), (26, h), hl=((-14, -h * 0.55), 26, 0.35), outline=True)
    if sand != "empty":
        top = smooth([(-17, -h * 0.42, 1), (17, -h * 0.42, 1), (10, -h * 0.2), (3, -3, 1), (-3, -3, 1), (-10, -h * 0.2)], True, 0.6)
        paint(ic, top, 1.0, 0.7, (0, -h * 0.42), (0, 0), outline=False)
    mound = smooth([(-24, h - 2, 1), (-10, h - 14), (0, h - 19), (10, h - 14), (24, h - 2, 1)], True, 0.6)
    paint(ic, mound, 1.0, 0.62, (0, h - 19), (0, h), outline=False)
    if sand == "stream":
        ic.stroke([(0, 0), (0, h - 18)], 2.0, 1.0, 0.9)
    elif sand == "drop":
        d = smooth([(0, -1, 1), (4.5, 8), (4, 13), (0, 15.5), (-4, 13), (-4.5, 8)], True, 0.5)
        ic.add(d, ic.rad((-1, 9), 8, [(0, 1.0), (1, 0.75)]), False)
        for y in (22, 28):
            ic.add(circle((0, y), 1.4, 12), 1.0, False, 0.8)
    ic.stroke(smooth([(-19, -h + 8), (-17, -h * 0.45), (-9, -h * 0.18)], False), 2.4, 1.0, 0.55)
    if crack:
        ic.stroke([(22, -h + 10), (12, -h * 0.55), (17, -h * 0.4), (8, -h * 0.25)], 2.2, 0.0, 1.0)
        ic.stroke([(22, -h + 10), (12, -h * 0.55), (17, -h * 0.4), (8, -h * 0.25)], 0.9, 1.0, 0.8)
    for x in (-30, 30):
        paint(ic, rrect(x - 3, -h, x + 3, h, 2.5), 0.85, 0.4, (x - 3, 0), (x + 3, 0))
    for y in (-h, h):
        cap = rrect(-36, y - 6, 36, y + 6, 5.5)
        paint(ic, cap, 1.0, 0.45, (0, y - 6), (0, y + 6), hl=((-18, y - 3), 26, 0.4))


def chronobreak():
    ic = Icon("chronobreak", 3.6)
    soft_glow(ic, (60, 64), 60, 0.4)
    ic.push(translate=(54, 66), angle=math.radians(-12))
    hourglass(ic, 1.0, "stream", crack=True)
    ic.pop()
    for tip, tail, w in (((104, 22), (88, 36), 14), ((116, 52), (100, 54), 11), ((96, 6), (88, 16), 8)):
        d = norm(sub(tip, tail))
        n = perp(d)
        m = lerp(tail, tip, 0.45)
        sh = [tip, add(m, mul(n, w / 2)), tail, sub(m, mul(n, w / 2))]
        paint(ic, sh, 0.95, 0.45, add(m, mul(n, w / 2)), sub(m, mul(n, w / 2)))
    gleam(ic, (86, 30), 10)
    return ic


def longer_silence():
    ic = Icon("longer_silence", 3.6)
    soft_glow(ic, (64, 64), 56, 0.35)
    ic.push(translate=(64, 64), scale=0.86)
    hourglass(ic, 1.18, "drop")
    ic.pop()
    for s in (-1, 1):
        y = 64 + s * 52
        chev = smooth([(48, y - s * 3, 1), (64, y + s * 6, 1), (80, y - s * 3, 1), (80, y - s * 9, 1), (64, y, 1), (48, y - s * 9, 1)], True, 0.6)
        ic.add(chev, 1.0, False)
    return ic


def unburdened():
    ic = Icon("unburdened", 3.6)
    soft_glow(ic, (70, 54), 54, 0.32)
    for k, (y, x0, x1, w) in enumerate(((102, 30, 74, 3.2), (114, 46, 84, 2.4))):
        path = smooth([(x0, y + 2), ((x0 + x1) / 2, y), (x1, y - 8)], False, 1.0)
        ic.add(tapered(path, 0, 0, lambda t, w=w: w * math.sin(math.pi * t) ** 0.8), 1.0, False, 0.6 - 0.15 * k)
    ic.push(translate=(66, 62), angle=math.radians(38))
    feather = smooth([(0, 54, 1), (-3, 32), (-11, 24), (-19, 6), (-21, -10, 1), (-12, -4, 1), (-20, -20), (-16, -40), (-6, -55), (0, -60, 1),
                      (8, -50), (15, -32), (17, -12), (15, 4, 1), (9, -2, 1), (13, 14), (8, 26), (3, 32)], True, 0.8)
    paint(ic, feather, 0.98, 0.45, (-20, 0), (18, 0), hl=((-10, -30), 34, 0.5), sh=((-6, -20), 60, 0.35))
    ic.stroke(smooth([(0, 30), (-1, 0), (-2, -30), (-1, -52)], False), 2.2, 1.0, 0.9)
    ic.stroke([(0, 54), (-1, 30)], 3.6, 0.55, 1.0, outline=True)
    ic.pop()
    gleam(ic, (102, 16), 8)
    return ic


def bust():
    return smooth([(64, 10, 1), (78, 22), (87, 40), (88, 56), (84, 68), (99, 76), (111, 92), (115, 118, 1),
                   (13, 118, 1), (17, 92), (29, 76), (44, 68), (40, 56), (41, 40), (50, 22)], True, 1.0)


def face():
    return smooth([(64, 34), (73, 42), (75, 56), (70, 66), (64, 68), (58, 66), (53, 56), (55, 42)], True, 0.8)


def glass_prison():
    ic = Icon("glass_prison", 3.6)
    soft_glow(ic, (64, 64), 60, 0.3)
    outer = [(64, 6), (102, 24), (104, 100), (64, 122), (24, 100), (26, 24)]
    paint(ic, outer, 0.8, 0.4, (30, 10), (100, 120))
    paint(ic, [(26, 24), (46, 32), (44, 110), (24, 100)], 0.62, 0.34, (26, 30), (44, 110), outline=False)
    paint(ic, [(102, 24), (104, 100), (84, 110), (82, 32)], 0.3, 0.14, (90, 30), (100, 110), outline=False)
    paint(ic, [(64, 6), (102, 24), (82, 32), (46, 32), (26, 24)], 1.0, 0.75, (64, 6), (64, 32), outline=False)
    ic.push(translate=(0, 18), scale=0.58, pivot=(64, 64))
    ic.add([bust(), face()[::-1]], ic.lin((40, 20), (90, 118), [(0, 0.22), (1, 0.06)]), False, evenodd=True)
    ic.add(face(), 0.02, False)
    for x in (59.5, 68.5):
        ic.add(circle((x, 52), 2.6, 14), 1.0, False)
    ic.pop()
    ic.add([(34, 44), (42, 36), (60, 104), (52, 110)], 1.0, False, 0.2)
    ic.add([(68, 34), (73, 34), (49, 108), (46, 104)], 1.0, False, 0.12)
    gleam(ic, (96, 22), 8)
    return ic


def shatterpoint():
    ic = Icon("shatterpoint", 3.6)
    hit = (66, 88)
    soft_glow(ic, hit, 48, 0.5)
    paint(ic, bust(), 0.78, 0.3, (30, 20), (100, 118), hl=((48, 40), 50, 0.35), sh=((48, 40), 110, 0.5))
    ic.add(face(), 0.04, False)
    cracks = [[hit, (54, 80), (44, 84), (32, 78)], [hit, (60, 104), (52, 118)], [hit, (78, 98), (94, 100), (104, 112)],
              [hit, (80, 80), (90, 72)], [hit, (66, 74), (62, 68)]]
    for c in cracks:
        ic.stroke(c, 3.0, 0.0, 1.0)
    for c in cracks:
        ic.stroke([add(p, (0.9, -0.9)) for p in c], 0.9, 1.0, 0.7)
    for tip, tail, w in (((112, 76), (96, 82), 10), ((106, 56), (94, 68), 8), ((116, 98), (104, 94), 6)):
        d = norm(sub(tip, tail))
        n = perp(d)
        m = lerp(tail, tip, 0.45)
        paint(ic, [tip, add(m, mul(n, w / 2)), tail, sub(m, mul(n, w / 2))], 1.0, 0.5, add(m, mul(n, w / 2)), sub(m, mul(n, w / 2)))
    ic.add(star4(hit, 17, 0.12, math.radians(45)), 1.0, False)
    gleam(ic, hit, 9)
    return ic


def swift_runes():
    ic = Icon("swift_runes", 3.6)
    c = (64, 64)
    soft_glow(ic, c, 48, 0.45)
    arc = [polar(c, 47 - 6 * k / 100, math.radians(140 + 290 * k / 100)) for k in range(101)]
    band = tapered(arc, 0, 0, lambda t: 0.4 + 6.5 * t ** 1.3)
    ic.add(band, ic.lin(arc[0], arc[-1], [(0, 0.35), (1, 1.0)]))
    head = arc[-1]
    ic.add(circle(head, 7.5, 28), ic.rad(add(head, (-2, -2)), 9, [(0, 1.0), (1, 0.8)]))
    top, rgt, bot, lft, mid = (64, 30), (86, 62), (64, 98), (42, 62), (64, 62)
    ic.add([top, rgt, bot, lft], 0.3)
    paint(ic, [top, mid, lft], 1.0, 0.75, top, lft, outline=False)
    paint(ic, [top, rgt, mid], 0.7, 0.5, top, rgt, outline=False)
    paint(ic, [lft, mid, bot], 0.55, 0.32, lft, bot, outline=False)
    paint(ic, [mid, rgt, bot], 0.28, 0.12, rgt, bot, outline=False)
    gleam(ic, (55, 46), 7)
    return ic


def comet_shape(ic, head, d, R, L):
    d = norm(d)
    back = mul(d, -1)
    n = perp(d)
    def drop(r, l):
        tip = add(head, mul(back, l))
        pts = [tip + (1,)]
        for t, w in ((0.6, 0.42), (0.3, 0.78), (0.08, 1.0)):
            pts.append(add(add(head, mul(back, l * t)), mul(n, r * w)))
        for a in (60, 30, 0, -30, -60):
            ang = math.radians(a)
            pts.append(add(head, add(mul(d, r * math.cos(ang)), mul(n, r * math.sin(ang)))))
        for t, w in ((0.08, 1.0), (0.3, 0.78), (0.6, 0.42)):
            pts.append(add(add(head, mul(back, l * t)), mul(n, -r * w)))
        return smooth(pts, True, 0.8)
    paint(ic, drop(R * 1.55, L), 0.62, 0.22, head, add(head, mul(back, L)))
    paint(ic, drop(R * 1.2, L * 0.68), 0.88, 0.55, head, add(head, mul(back, L * 0.68)), outline=False)
    paint(ic, drop(R * 0.95, L * 0.4), 1.0, 0.85, head, add(head, mul(back, L * 0.4)), outline=False)
    rock = smooth([add(head, polar((0, 0), R * f, math.radians(a))) for a, f in ((0, 1.0), (55, 0.92), (115, 1.0), (180, 0.95), (235, 1.0), (300, 0.9))], True, 0.6)
    lit = add(head, mul(d, R * 0.75))
    ic.stroke(rock + rock[:2], max(3.0, R * 0.3), 0.0, 1.0)
    paint(ic, rock, 0.42, 0.1, lit, sub(head, mul(d, R)), hl=(lit, R * 1.15, 0.7), outline=False)
    ic.add(circle(add(head, add(mul(d, R * 0.35), mul(perp(d), R * 0.3))), R * 0.2, 14), 1.0, False, 0.7)


def twin_comets():
    ic = Icon("twin_comets", 3.6)
    d = (-0.62, 0.78)
    comet_shape(ic, (36, 46), d, 8.5, 42)
    comet_shape(ic, (60, 92), d, 13, 62)
    return ic


def ice_shrapnel():
    ic = Icon("ice_shrapnel", 3.6)
    hit = (64, 50)
    soft_glow(ic, hit, 50, 0.45)
    def spike(base, w, h, ang, top):
        ic.push(translate=base, angle=ang)
        out = [(-w / 2, 0), (-w / 2, -h * 0.82), top[0], top[1], (w / 2, -h * 0.86), (w / 2, 0)]
        ridge = (w * 0.08, 0)
        paint(ic, out, 0.9, 0.5, (0, -h), (0, 0))
        paint(ic, [ridge, (top[1][0], top[1][1]), (w / 2, -h * 0.86), (w / 2, 0)], 0.38, 0.16, (0, -h), (0, 0), outline=False)
        ic.stroke([(-w * 0.28, -6), (-w * 0.28, -h * 0.7)], 2.2, 1.0, 0.55)
        ic.pop()
    spike((36, 118), 15, 36, math.radians(-20), ((-3, -36), (3, -38)))
    spike((92, 118), 14, 32, math.radians(18), ((-3, -32), (3, -34)))
    spike((64, 120), 24, 62, 0.0, ((-6, -54), (5, -64)))
    for ang, r, L, w in ((-150, 20, 16, 8), (-115, 22, 18, 9), (-80, 24, 20, 10), (-45, 22, 18, 9), (-12, 20, 15, 7)):
        a = math.radians(ang)
        tail = polar(hit, r, a)
        tip = polar(hit, r + L, a)
        n = perp((math.cos(a), math.sin(a)))
        m = lerp(tail, tip, 0.45)
        paint(ic, [tip, add(m, mul(n, w / 2)), tail, sub(m, mul(n, w / 2))], 1.0, 0.5, add(m, mul(n, w / 2)), sub(m, mul(n, w / 2)))
    ic.add(star4(hit, 16, 0.12), 1.0, False)
    gleam(ic, hit, 8, math.radians(45))
    return ic


def comet_spell():
    ic = Icon("comet", 3.8)
    soft_glow(ic, (52, 80), 52, 0.4)
    comet_shape(ic, (48, 82), (-0.62, 0.78), 18, 92)
    for p, r in (((84, 70), 2.4), ((70, 40), 1.8), ((96, 52), 1.6)):
        ic.add(circle(p, r, 12), 1.0, False)
    return ic


def crystal_sword():
    ic = Icon("crystal_sword", 3.8)
    soft_glow(ic, (68, 58), 58, 0.4)
    for p, r in (((30, 46), 4.5), ((98, 92), 3.5), ((40, 24), 2.6)):
        ic.add([add(p, (0, -r * 1.6)), add(p, (r, 0)), add(p, (0, r * 1.6)), add(p, (-r, 0))], 0.9)
    ic.push(translate=(64, 64), angle=math.radians(45))
    blade = [(0, -60), (8, -44), (7, 14), (0, 18), (-7, 14), (-8, -44)]
    paint(ic, blade, 0.9, 0.5, (0, -60), (0, 18))
    paint(ic, [(0, -60), (8, -44), (7, 14), (0, 18)], 0.42, 0.18, (0, -60), (0, 18), outline=False)
    ic.add([(0, -60), (-8, -44), (-7, 14), (-4, 16), (-4, -42)], ic.rad((-4, -40), 40, [(0, 1.0, 0.6), (1, 1.0, 0.0)]), False)
    guard = smooth([(-26, 18, 1), (-10, 14), (0, 11), (10, 14), (26, 18, 1), (10, 24), (0, 26), (-10, 24)], True, 0.6)
    paint(ic, guard, 1.0, 0.45, (0, 11), (0, 26), hl=((-8, 15), 18, 0.4))
    paint(ic, rrect(-3.5, 24, 3.5, 42, 2.5), 0.6, 0.25, (-3.5, 0), (3.5, 0))
    pommel = [(0, 40), (6, 47), (0, 55), (-6, 47)]
    paint(ic, pommel, 1.0, 0.45, (-6, 40), (6, 55))
    ic.pop()
    gleam(ic, (99, 25), 9)
    return ic




def fire_drop(ic, head, d, R, L, outline=True):
    d = norm(d)
    back = mul(d, -1)
    n = perp(d)
    at = lambda t, w: add(add(head, mul(back, L * t)), mul(n, w))
    def drop(r, l, tongues):
        k = l / L
        side = []
        if tongues:
            side += [(0.6 * k, 0.18 * r, 1), (0.86 * k, 0.6 * r, 1), (0.5 * k, 0.78 * r)]
        else:
            side += [(0.62 * k, 0.5 * r)]
        side += [(0.3 * k, 0.9 * r), (0.08 * k, 1.0 * r)]
        pts = [add(head, mul(back, l)) + (1,)]
        pts += [at(t, w) + tuple(x[2:]) for x in side for t, w in [x[:2]]]
        for a in (60, 30, 0, -30, -60):
            ang = math.radians(a)
            pts.append(add(head, add(mul(d, r * math.cos(ang)), mul(n, r * math.sin(ang)))))
        pts += [at(t, -w) + tuple(x[2:]) for x in reversed(side) for t, w in [x[:2]]]
        return smooth(pts, True, 0.8)
    paint(ic, drop(R * 1.3, L, True), 0.62, 0.22, head, add(head, mul(back, L)), outline=outline)
    paint(ic, drop(R * 0.98, L * 0.62, False), 0.9, 0.55, head, add(head, mul(back, L * 0.62)), outline=False)
    ic.add(circle(add(head, mul(back, R * 0.1)), R * 0.62, 24), ic.rad(add(head, mul(d, R * 0.2)), R * 0.8, [(0, 1.0), (1, 0.85)]), False)


def crystal_blade(ic, at, angle, scale=1.0, guard=True):
    ic.push(translate=at, angle=angle, scale=scale)
    blade = [(0, -60), (8, -44), (7, 14), (0, 18), (-7, 14), (-8, -44)]
    paint(ic, blade, 0.9, 0.5, (0, -60), (0, 18))
    paint(ic, [(0, -60), (8, -44), (7, 14), (0, 18)], 0.42, 0.18, (0, -60), (0, 18), outline=False)
    ic.add([(0, -60), (-8, -44), (-7, 14), (-4, 16), (-4, -42)], ic.rad((-4, -40), 40, [(0, 1.0, 0.6), (1, 1.0, 0.0)]), False)
    if guard:
        g = smooth([(-26, 18, 1), (-10, 14), (0, 11), (10, 14), (26, 18, 1), (10, 24), (0, 26), (-10, 24)], True, 0.6)
        paint(ic, g, 1.0, 0.45, (0, 11), (0, 26), hl=((-8, 15), 18, 0.4))
        paint(ic, rrect(-3.5, 24, 3.5, 42, 2.5), 0.6, 0.25, (-3.5, 0), (3.5, 0))
        paint(ic, [(0, 40), (6, 47), (0, 55), (-6, 47)], 1.0, 0.45, (-6, 40), (6, 55))
    ic.pop()


def two_tone(ic, pts_lit, pts_dark, a, b, lit=(1.0, 0.6), dark=(0.42, 0.16)):
    paint(ic, pts_lit, lit[0], lit[1], a, b)
    paint(ic, pts_dark, dark[0], dark[1], a, b)


def diamond(ic, tip, tail, w, lit=(1.0, 0.55), dark=(0.45, 0.18)):
    d = norm(sub(tip, tail))
    n = perp(d)
    m = lerp(tail, tip, 0.45)
    a, b = add(m, mul(n, w / 2)), sub(m, mul(n, w / 2))
    up = a if dot(n, LIGHT) > 0 else b
    dn = b if up is a else a
    ic.add([tip, a, tail, b], 0.3)
    paint(ic, [tip, up, tail], lit[0], lit[1], tip, tail, outline=False)
    paint(ic, [tip, tail, dn], dark[0], dark[1], tip, tail, outline=False)


def heart(c, s):
    x, y = c
    return smooth([(x, y + 34 * s, 1), (x - 22 * s, y + 12 * s), (x - 34 * s, y - 6 * s), (x - 30 * s, y - 24 * s), (x - 16 * s, y - 31 * s),
                   (x - 4 * s, y - 25 * s), (x, y - 18 * s, 1), (x + 4 * s, y - 25 * s), (x + 16 * s, y - 31 * s), (x + 30 * s, y - 24 * s),
                   (x + 34 * s, y - 6 * s), (x + 22 * s, y + 12 * s)], True, 0.8)


def ember_bolt():
    ic = Icon("ember_bolt", 3.8)
    soft_glow(ic, (78, 50), 50, 0.45)
    fire_drop(ic, (82, 44), (0.78, -0.62), 16, 84)
    for p, r in (((104, 66), 2.2), ((96, 82), 1.6), ((60, 30), 1.8)):
        ic.add(circle(p, r, 12), 1.0, False)
    return ic


def ice_spear():
    ic = Icon("ice_spear", 3.8)
    soft_glow(ic, (72, 54), 54, 0.4)
    for tip, tail, w in (((26, 92), (14, 108), 7), ((40, 110), (30, 122), 5)):
        diamond(ic, tip, tail, w)
    ic.push(translate=(64, 64), angle=math.radians(45))
    paint(ic, [(-5.5, -26), (5.5, -26), (5, 46), (-5, 46)], 0.75, 0.35, (-5.5, 0), (5.5, 0))
    diamond(ic, (0, 60), (0, 40), 13)
    head_l = [(0, -66), (-17, -34), (0, -18)]
    head_r = [(0, -66), (0, -18), (17, -34)]
    ic.add([(0, -66), (-17, -34), (0, -18), (17, -34)], 0.3)
    paint(ic, head_l, 1.0, 0.65, (0, -62), (0, -22), outline=False)
    paint(ic, head_r, 0.45, 0.18, (0, -62), (0, -22), outline=False)
    ic.stroke([(-4, -54), (-9, -36)], 2.2, 1.0, 0.8)
    ic.pop()
    gleam(ic, (107, 21), 10)
    return ic


def arc_lightning():
    ic = Icon("arc_lightning", 3.8)
    a, b, c = (20, 98), (58, 34), (108, 84)
    soft_glow(ic, b, 44, 0.4)
    soft_glow(ic, c, 34, 0.35)
    def bolt(p, q, offsets, w):
        n = perp(norm(sub(q, p)))
        pts = [p] + [add(lerp(p, q, t), mul(n, o)) for t, o in offsets] + [q]
        return pts, tapered(pts, 0, 0, lambda t: w * (0.55 + 0.45 * math.sin(math.pi * t)))
    for p, q, offs, w in ((a, b, ((0.3, 9), (0.52, -7), (0.75, 8)), 8.0), (b, c, ((0.28, -9), (0.5, 7), (0.74, -8)), 7.0)):
        pts, band = bolt(p, q, offs, w)
        ic.add(band, ic.lin(p, q, [(0, 0.7), (1, 0.9)]))
        ic.stroke(pts, 2.6, 1.0, 1.0)
    pts, band = bolt(b, (88, 20), ((0.5, 5),), 3.6)
    ic.add(band, 0.75, True, 0.9)
    for p, r in ((b, 15), (c, 13), (a, 9)):
        ic.add(star4(p, r, 0.12), 1.0, False)
    return ic


def hex_shield():
    ic = Icon("hex_shield", 3.8)
    soft_glow(ic, (64, 64), 60, 0.4)
    R = 17.5
    centers = [(64, 64)] + [polar((64, 64), R * math.sqrt(3) * 1.04, math.radians(30 + 60 * k)) for k in range(6)]
    def hexagon(c, r):
        return [polar(c, r, math.radians(60 * k)) for k in range(6)]
    for i, c in enumerate(centers):
        lit = 0.5 + 0.35 * max(-1.0, min(1.0, dot(norm(sub((44, 40), c)) if i else (0.7, 0.7), (0.7, 0.7))))
        paint(ic, hexagon(c, R), lit + 0.15, lit - 0.25, add(c, (-R, -R)), add(c, (R, R)), hl=(add(c, (-6, -6)), R * 1.3, 0.4))
        ic.add(hexagon(c, R * 0.62), ic.lin(add(c, (-R, -R)), add(c, (R, R)), [(0, 1.0, 0.35), (1, 1.0, 0.0)]), False)
    cr = centers[2]
    ic.stroke([add(cr, (-9, -8)), add(cr, (-2, -2)), add(cr, (-4, 5)), add(cr, (5, 10))], 2.2, 0.0, 1.0)
    gleam(ic, add(centers[4], (-4, -4)), 8)
    return ic


def earth_spike():
    ic = Icon("earth_spike", 3.8)
    soft_glow(ic, (72, 52), 50, 0.3)
    ground = smooth([(6, 104, 1), (30, 98), (52, 102), (76, 96), (100, 101), (122, 98, 1), (122, 124, 1), (6, 124, 1)], True, 0.8)
    paint(ic, ground, 0.5, 0.18, (0, 96), (0, 124), hl=((34, 100), 30, 0.25))
    tip = (100, 10)
    bl, br, ridge = (38, 108), (82, 106), (66, 108)
    ic.add([bl, tip, br], 0.3)
    paint(ic, [bl, tip, ridge], 0.95, 0.5, tip, (50, 108), outline=False)
    paint(ic, [ridge, tip, br], 0.4, 0.14, tip, (76, 108), outline=False)
    ic.stroke([(56, 70), (62, 62), (60, 54), (68, 44)], 2.0, 0.15, 0.9)
    ic.stroke([(26, 112), (36, 106), (34, 100)], 2.4, 0.0, 1.0)
    ic.stroke([(92, 110), (100, 106), (106, 110)], 2.4, 0.0, 1.0)
    for pts in (((24, 70), (34, 64), (38, 74), (28, 80)), ((106, 56), (116, 52), (118, 62), (110, 66)), ((18, 46), (24, 42), (26, 50))):
        ic.add(list(pts), ic.lin(pts[0], pts[2], [(0, 0.85), (1, 0.35)]))
    return ic


def flame_body(c, s):
    x, y = c
    return smooth([(x + 2 * s, y - 30 * s, 1), (x + 10 * s, y - 14 * s), (x + 16 * s, y + 2 * s), (x + 13 * s, y + 13 * s), (x, y + 18 * s),
                   (x - 13 * s, y + 13 * s), (x - 16 * s, y + 2 * s), (x - 12 * s, y - 10 * s), (x - 7 * s, y - 6 * s, 1), (x - 6 * s, y - 18 * s)], True, 0.7)


def ashlings():
    ic = Icon("ashlings", 3.6)
    soft_glow(ic, (64, 76), 56, 0.4)
    for c, s in (((96, 46), 0.82), ((30, 88), 0.78), ((66, 82), 1.15)):
        body = flame_body(c, s)
        paint(ic, body, 1.0, 0.5, (c[0], c[1] - 30 * s), (c[0], c[1] + 18 * s), hl=((c[0] - 4 * s, c[1] + 2 * s), 18 * s, 0.6))
        for ex in (-5.5, 5.5):
            ic.add(ellipse((c[0] + ex * s, c[1] + 3 * s), 2.6 * s, 3.6 * s, 0.0, 16), 0.04, False)
    ic.stroke(smooth([(70, 66), (80, 50), (88, 46)], False), 2.0, 1.0, 0.45)
    for p, r in (((50, 40), 1.8), ((112, 78), 2.0), ((20, 60), 1.5)):
        ic.add(circle(p, r, 12), 1.0, False)
    return ic


def siphon():
    ic = Icon("siphon", 3.8)
    c = (64, 70)
    soft_glow(ic, c, 50, 0.45)
    spiral = [polar(c, 52 - 34 * k / 100, math.radians(200 + 300 * k / 100)) for k in range(101)]
    ic.add(tapered(spiral, 0, 0, lambda t: 1.0 + 5.0 * t), ic.lin(spiral[0], spiral[-1], [(0, 0.35), (1, 0.95)]), True, 0.95)
    drop = smooth([(64, 40, 1), (74, 56), (80, 70), (77, 82), (64, 90), (51, 82), (48, 70), (54, 56)], True, 0.7)
    paint(ic, drop, 0.95, 0.4, (52, 44), (78, 90), hl=((58, 62), 18, 0.6))
    ic.stroke(smooth([(56, 60), (54, 70), (57, 78)], False), 2.4, 1.0, 0.8)
    for k in (30, 60):
        p = spiral[k]
        ic.add(smooth([add(p, (0, -5, )) + (1,), add(p, (3.4, 1)), add(p, (0, 4)), add(p, (-3.4, 1))], True, 0.4), 1.0, False)
    return ic


def vampirism():
    ic = Icon("vampirism", 3.8)
    soft_glow(ic, (64, 70), 52, 0.4)
    h = heart((64, 66), 1.12)
    paint(ic, h, 0.85, 0.3, (30, 32), (96, 104), hl=((46, 44), 30, 0.55), sh=((46, 44), 90, 0.4))
    for sx in (-1, 1):
        x = 64 + sx * 15
        fang = smooth([(x - 7, 14, 1), (x + 7, 14, 1), (x + 4, 30), (x + sx * 1.0, 50, 1), (x - 4, 30)], True, 0.6)
        paint(ic, fang, 1.0, 0.68, (x, 14), (x, 50))
    for p, sc in (((79, 54), 1.0), ((49, 54), 0.8)):
        ic.add(smooth([(p[0], p[1] - 3, 1), (p[0] + 3 * sc, p[1] + 3), (p[0], p[1] + 7 * sc), (p[0] - 3 * sc, p[1] + 3)], True, 0.4), 0.06, False, 0.85)
    drop = smooth([(64, 104, 1), (69, 113), (68, 119), (64, 122), (60, 119), (59, 113)], True, 0.4)
    paint(ic, drop, 0.9, 0.4, (60, 104), (68, 122))
    return ic


def last_stand():
    ic = Icon("last_stand", 3.8)
    soft_glow(ic, (64, 60), 56, 0.45)
    ic.push(translate=(64, 58), scale=0.95)
    blade = [(0, -54), (9, -38), (8, 40), (-8, 40), (-9, -38)]
    paint(ic, blade, 0.95, 0.5, (0, -54), (0, 40))
    paint(ic, [(0, -54), (9, -38), (8, 40), (0, 40)], 0.45, 0.2, (0, -54), (0, 40), outline=False)
    ic.pop()
    crack = [(64, 52), (60, 62), (67, 72), (61, 84), (66, 96), (64, 104)]
    left = heart((64, 78), 0.95)
    paint(ic, sorted_heart_half(left, crack, -1), 0.85, 0.3, (36, 50), (64, 108), hl=((48, 66), 22, 0.5))
    paint(ic, sorted_heart_half(left, crack, 1), 0.6, 0.18, (64, 50), (94, 108))
    for p, r in (((30, 40), 2.2), ((100, 44), 2.0), ((96, 24), 1.6)):
        ic.add(circle(p, r, 12), 1.0, False)
    return ic


def sorted_heart_half(outline, crack, side):
    c0, c1 = crack[0], crack[-1]
    i0 = min(range(len(outline)), key=lambda i: length(sub(outline[i], c0)))
    i1 = min(range(len(outline)), key=lambda i: length(sub(outline[i], c1)))
    n = len(outline)
    def walk(a, b, step):
        out, i = [], a
        while True:
            out.append(outline[i])
            if i == b:
                return out
            i = (i + step) % n
    arc1 = walk(i1, i0, 1)
    arc2 = walk(i1, i0, -1)
    pick = arc1 if (sum(p[0] for p in arc1) / len(arc1) - 64) * side > 0 else arc2
    shift = (side * 3.0, 0.0)
    return [add(p, shift) for p in pick] + [add(p, shift) for p in crack]


def riposte():
    ic = Icon("riposte", 3.8)
    soft_glow(ic, (72, 50), 50, 0.45)
    crystal_blade(ic, (50, 70), math.radians(22), 0.92)
    hit = (74, 22)
    fire_drop(ic, (100, 42), (-0.8, -0.6), 8, 30)
    for ang, L in ((-150, 14), (-110, 12), (-70, 10)):
        a = math.radians(ang)
        diamond(ic, polar(hit, 10 + L, a), polar(hit, 10, a), L * 0.55)
    ic.add(star4(hit, 20, 0.11, math.radians(10)), 1.0, False)
    gleam(ic, hit, 8, math.radians(55))
    return ic


# id, function, kind, colour (rgb hex), name, subject line for the image generator
PILOT = [
    ("chronobreak", chronobreak, "card", 0x6FF3FF, "Chronobreak", "a tilted ornate hourglass with a polished metal frame and blue glass; one crack runs across the upper glass and three large glass shards break away to the upper right; glowing sand frozen mid-fall"),
    ("longer_silence", longer_silence, "card", 0x6FF3FF, "Longer Silence", "a tall slender hourglass with a metal frame; a single glowing drop of sand hangs frozen at the narrow neck; a small chevron above and below pushes outward, as if time is being stretched"),
    ("unburdened", unburdened, "card", 0x6FF3FF, "Unburdened", "a single large white feather drifting diagonally upward, lifted by two soft wind streaks beneath it; light and weightless"),
    ("glass_prison", glass_prison, "card", 0x6FF3FF, "Glass Prison", "a dark hooded figure with two glowing eyes sealed inside a tall faceted crystal block; cold glass reflections across the front face"),
    ("shatterpoint", shatterpoint, "card", 0x6FF3FF, "Shatterpoint", "the head and shoulders of a hooded figure made of glass, struck in the chest: bright white cracks spread from one impact point and three shards break off to the right; NOT a ring, NOT a portal"),
    ("swift_runes", swift_runes, "card", 0x7FD6FF, "Swift Runes", "a faceted blue mana gem with one fast glowing sweep curling around it like a quick brushstroke, ending in a bright spark; no rune symbols, no rings"),
    ("twin_comets", twin_comets, "card", 0xFF8C3A, "Twin Comets", "two flaming comets diving toward the lower left on parallel paths, a large one in front and a smaller one behind; each has a glowing rock head and a fiery tail"),
    ("ice_shrapnel", ice_shrapnel, "card", 0x8CD8FF, "Ice Shrapnel", "a tall ice spike rising from two smaller crystals; its broken tip bursts into five sharp ice shards fanning outward with a bright flash"),
    ("comet", comet_spell, "spell", 0xFF8C3A, "Comet", "one huge flaming comet diving toward the lower left, molten glowing rock head inside a teardrop of fire, a few embers"),
    ("crystal_sword", crystal_sword, "spell", 0x6BFFDB, "Crystal Sword", "a floating sword made entirely of teal crystal, blade pointing to the upper right, faceted blade with one lit edge, crystal crossguard, a few small crystal flecks drifting around it; a single sword, no orbit rings"),
    ("ember_bolt", ember_bolt, "spell", 0xFF8A4A, "Ember Bolt", "a small fast fire bolt streaking to the upper right, bright hot core with a short swept flame tail and two wisps of fire trailing behind; no rock"),
    ("ice_spear", ice_spear, "spell", 0x8CD8FF, "Ice Spear", "a heavy spear made entirely of ice flying to the upper right, a large faceted crystal spearhead, a thick ice shaft ending in a small crystal point, two frost shards trailing; not an arrow, no feathers or fins"),
    ("arc_lightning", arc_lightning, "spell", 0xC9A6FF, "Arc Lightning", "a jagged lightning bolt that leaps from a spark at the lower left to a burst at the top, then jumps down to a second burst on the right; violet-white electricity"),
    ("hex_shield", hex_shield, "spell", 0x7FE8FF, "Hex Shield", "a shield made of seven glowing hexagonal energy cells in a honeycomb, slightly curved toward the viewer; one cell is cracked"),
    ("earth_spike", earth_spike, "spell", 0xD9A066, "Earth Spike", "a massive angular spike of rock bursting diagonally out of cracked ground, with three rock chunks flung into the air"),
    ("ashlings", ashlings, "spell", 0xFF8A4A, "Ashlings", "three small cute spirits of living flame with dark eyes, one big in front, one small at the left, one hopping in the air at the right; playful"),
    ("siphon", siphon, "card", 0x7FA8FF, "Siphon", "a glowing blue mana droplet with a spiral stream of mana being drawn into it from outside, two small drops riding the stream"),
    ("vampirism", vampirism, "card", 0xFF6F7F, "Vampirism", "a glossy red heart bitten from above by two white vampire fangs, a drop of blood falling below it"),
    ("last_stand", last_stand, "card", 0xFF6F7F, "Last Stand", "a heart split down the middle by a crack, with a sword blade rising straight up behind it; defiant, embers rising"),
    ("riposte", riposte, "card", 0x6BFFDB, "Riposte", "a teal crystal sword angled upward deflecting an incoming bolt at its tip; the bolt shatters into three shards with a bright flash"),
]


if __name__ == "__main__":
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    for key, f, *_ in PILOT:
        ic = f()
        ic.name = key
        with open(os.path.join(out, key + ".svg"), "w", encoding="utf-8") as fh:
            fh.write(ic.svg())
