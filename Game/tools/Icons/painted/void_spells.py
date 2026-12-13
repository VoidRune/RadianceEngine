from kit import *
from ice_spells import mist, hooded, ellipse_

VBG = ("#2c1258", "#120726", "#05020c")
OBS = ["#020104", "#0a0713", "#171024", "#2a1d44", "#523a8c", "#a88af0", "#f2eaff"]
VOID = ["#020106", "#0c0420", "#250c50", "#4f1fa0", "#8f48ec", "#cf9dff", "#ffffff"]


def swirl(s, c, r0, r1, n, pal, turn, seed, sy=1.0, rot_=0.0, w=(2, 8), lo=0.3, hi=0.95, a0=0.0, a1=6.2832, front=None, blend=True, grow=False, op=(0.45, 0.95)):
    """Strokes that spiral round a centre; front=True/False keeps one half of a tilted disk."""
    rnd = random.Random(seed)
    cr, sr = math.cos(rot_), math.sin(rot_)
    s.open(**({"style": "mix-blend-mode:screen"} if blend else {}))
    for _ in range(n):
        a = rnd.uniform(a0, a1)
        r = rnd.uniform(r0, r1)
        tr = turn * rnd.uniform(0.5, 1.2)
        pull = rnd.uniform(0.02, 0.22) * (1 if not grow else -1)
        pts, keep = [], []
        for j in range(19):
            t = j / 18
            q = a + tr * t
            rr = r * (1 - pull * t)
            x, y = rr * math.cos(q), rr * math.sin(q)
            keep.append(y)
            pts.append((c[0] + x * cr - y * sy * sr, c[1] + x * sr + y * sy * cr))
        if front is not None and (keep[9] > 0) != front:
            continue
        h = 1 - (r - r0) / max(1, r1 - r0)
        s.path(taper(pts, rnd.uniform(*w), lambda t: math.sin(math.pi * clamp(t * 0.94 + 0.04)) ** 0.8), ramp(pal, lo + (hi - lo) * clamp(h + rnd.uniform(-0.25, 0.2))), opacity=f"{rnd.uniform(*op):.2f}")
    s.close()


def orb(s, c, R, seed, pal=VOID, rim=-0.4, stars=70, hot=1.0):
    """Ball of void: starry dark inside, lit limb, bright crescent toward angle rim."""
    o = circle(c, R, 80)
    s.path(circle(c, R * 1.06, 60), pal[4], filter=s.blur(round(R * 0.13, 1)), opacity=0.9)
    s.path(o, s.rad(c, R, [(0, "#010005"), (0.55, pal[1]), (0.84, pal[2]), (0.95, pal[3]), (1, pal[4])], (c[0] - R * 0.22 * math.cos(rim), c[1] - R * 0.22 * math.sin(rim))))
    s.clipto(o)
    s.path(o, s.rad(c, R, [(0, pal[4], 0.7), (0.6, pal[3], 0.6), (1, pal[4], 0.3)]), filter=s.mottle(1.5 / R, 2.4 / R, seed, 6, 0.54, 4, R * 0.015), opacity=0.75)
    s.path(o, s.rad(c, R, [(0, "#ff7ad8", 0.5), (0.7, pal[4], 0.4), (1, pal[4], 0)]), filter=s.mottle(1.2 / R, 2.0 / R, seed + 7, 7, 0.58, 4, R * 0.02), opacity=0.6)
    rnd = random.Random(seed)
    dots(s, [(*polar(c, R * 0.92 * math.sqrt(rnd.random()), rnd.uniform(0, 6.283)), rnd.choice((0.5, 1, 1, 1.5, 2)) * max(0.6, R / 110), rnd.choice(("#ffffff", pal[5], "#ffb8ee")), rnd.choice((0.6, 1))) for _ in range(stars)])
    s.path(o, "none", stroke=pal[4], stroke_width=R * 0.16, filter=s.blur(round(R * 0.06, 1)), opacity=0.9)
    s.close()
    arc = [polar(c, R * 0.985, rim + math.radians(a)) for a in range(-104, 105, 5)]
    s.path(taper(arc, R * 0.22), pal[5], filter=s.blur(round(R * 0.06, 1)), opacity=0.9 * hot)
    s.path(taper(arc, R * 0.085), "#ffffff", filter=s.blur(round(R * 0.012, 1)))
    s.path(taper([polar(c, R * 0.985, rim + math.pi + math.radians(a)) for a in range(-70, 71, 5)], R * 0.045), pal[5], opacity=0.8)


# ---------------------------------------------------------------- dark orb

def dark_1():
    s = Paint(3)
    s.ground(VBG, (300, 230), 430)
    c, a = (312, 214), math.radians(142)
    fire(s, c, 116, a, 330, ["#05020c", "#160832", "#31127a", "#5a25b8", "#8f48ec", "#b880ff", "#dcb8ff", "#ffffff"], 5, ball=False, n=280, conv=0.5, w=0.16, inner=0.9, outer=1.3, stretch=0.62)
    orb(s, c, 106, 7, rim=a + math.pi)
    s.sparks(60, lambda r: add(c, add(mul((math.cos(a), math.sin(a)), r.uniform(0, 330)), (r.gauss(0, 60), r.gauss(0, 60)))), VOID, 0.6, 1)
    s.vignette()
    return s.out()


def dark_2():
    s = Paint(5)
    s.ground(VBG, (256, 256), 420)
    c = (256, 256)
    s.glow(c, 280, "#7a34e0", 0.6)
    swirl(s, c, 116, 232, 190, VOID, 1.5, 4, w=(2, 9))
    orb(s, c, 122, 11, rim=math.radians(-50))
    swirl(s, c, 110, 150, 34, VOID, 1.2, 9, w=(1.5, 5), lo=0.7, hi=1)
    s.sparks(70, lambda r: polar(c, r.uniform(130, 250), r.uniform(0, 6.28)), VOID, 0.6, 1)
    s.vignette()
    return s.out()


def dark_3():
    s = Paint(7)
    s.ground(VBG, (256, 250), 420)
    c = (262, 238)
    s.glow(c, 270, "#7a34e0", 0.55)
    for i, (a0, r, t, w) in enumerate(((0.4, 236, 2.4, 34), (1.7, 250, 2.2, 26), (2.9, 240, 2.5, 36), (4.1, 252, 2.2, 28), (5.3, 238, 2.4, 32))):
        pts = [polar(c, r - (r - 92) * (j / 30) ** 0.9, a0 + t * j / 30) for j in range(31)]
        ribbon(s, pts, w, VOID, 20 + i, prof=lambda t: math.sin(math.pi * clamp(t * 0.8 + 0.02)) ** 0.8)
    orb(s, c, 104, 17, rim=math.radians(-120))
    s.sparks(60, lambda r: polar(c, r.uniform(120, 240), r.uniform(0, 6.28)), VOID, 0.6, 1)
    s.vignette()
    return s.out()


def dark_4():
    s = Paint(9)
    s.ground(VBG, (270, 220), 430)
    c = (290, 216)
    s.glow((280, 400), 260, "#7a34e0", 0.6)
    top = [(x, 388 + 8 * math.sin(x * 0.05) - 10 * math.exp(-((x - 290) / 60) ** 2)) for x in range(-18, 540, 14)]
    terrain(s, top, ["#05030a", "#140e22", "#271c3c", "#3e2e5c", "#5c477f", "#8a72b0", "#c9b6e6"], (290, 388), 31, 230, ["#05020c", "#160832", "#31127a", "#5a25b8", "#8f48ec", "#b880ff", "#dcb8ff", "#ffffff"], rim="#b880ff")
    s.path(circle((0, 0), 1, 30), s.rad((0, 0), 1, [(0, "#e2c4ff", 0.9), (0.4, "#8f48ec", 0.6), (1, "#8f48ec", 0)]), transform="translate(288 392) scale(180 30)")
    wake(s, (-60, 300), (410, 208), 150, VOID, 5, 80)
    orb(s, c, 138, 23, rim=math.radians(12))
    for i, (p, r) in enumerate((((120, 350), 12), ((70, 296), 9), ((170, 372), 8), ((430, 356), 10), ((96, 380), 7))):
        chip(s, p, r, 40 + i, ["#05030a", "#140e22", "#271c3c", "#3e2e5c", "#5c477f", "#8a72b0", "#c9b6e6"], "#b880ff")
    s.sparks(60, lambda r: (r.uniform(30, 480), r.uniform(120, 400)), VOID, 0.6, 1)
    s.vignette()
    return s.out()


def dark_5():
    s = Paint(11)
    s.ground(VBG, (300, 290), 430)
    c = (300, 302)
    swirl(s, c, 206, 330, 120, VOID, 1.1, 14, w=(3, 12), lo=0.25, hi=0.75)
    orb(s, c, 204, 37, rim=math.radians(-134), stars=170)
    s.clipto(circle(c, 200, 60))
    swirl(s, (c[0] + 20, c[1] + 16), 16, 150, 130, ["#4f1fa0", "#8f48ec", "#ff9ae8", "#ffffff"], 2.2, 19, sy=0.48, rot_=-0.5, w=(1.5, 6), lo=0, hi=0.95, op=(0.25, 0.7))
    s.glow((c[0] + 20, c[1] + 16), 60, "#ffd8ff", 0.95, 0.5)
    s.close()
    s.sparks(50, lambda r: (r.uniform(20, 490), r.uniform(20, 490)), VOID, 0.6, 1)
    s.vignette()
    return s.out()


# ---------------------------------------------------------------- void gaze

def almond(c, w, h, rot_=0.0, n=60, tilt=0.12):
    pts = []
    for k in range(n):
        t = k / n * 2
        x = 1 - 2 * t if t <= 1 else -1 + 2 * (t - 1)
        y = (-1 if t <= 1 else 1) * (1 - abs(x) ** 1.9) ** 0.92
        y += tilt * x
        px, py = x * w, y * h
        pts.append((c[0] + px * math.cos(rot_) - py * math.sin(rot_), c[1] + px * math.sin(rot_) + py * math.cos(rot_)))
    return pts


IRIS = ["#12021e", "#4a0a6a", "#9a1fae", "#e84fd0", "#ff9ae0", "#fff0fa"]


def eye(s, c, w, h, seed, iris=0.86, rot_=0.0, slit=0.17, lids=True, look=(0, 0), tilt=0.1):
    o = almond(c, w, h, rot_, tilt=tilt)
    d = pd(o)
    s.path(almond(c, w * 1.12, h * 1.22, rot_, tilt=tilt), "#8f48ec", filter=s.blur(round(h * 0.22, 1)), opacity=0.9)
    if lids:
        s.path(almond(c, w * 1.16, h * 1.22, rot_, tilt=tilt), "#08030f", filter=s.warp(h * 0.16, 2.4 / h, None, seed, 0.8))
    s.path(d, s.rad(c, w, [(0, "#7a4a9c"), (0.5, "#4a2470"), (1, "#14062a")]))
    s.open(clip_path=s.clip(d))
    s.path(d, "#e84fd0", filter=s.veins(1.6 / h, 0.05, seed + 3, 2, 14), opacity=0.7)
    p = add(c, look)
    R = h * iris
    s.path(circle(p, R * 1.12, 60), "#12021e", filter=s.blur(round(R * 0.08, 1)))
    s.path(circle(p, R, 70), s.rad(p, R, [(0, "#fff0fa"), (0.28, "#ff9ae0"), (0.55, "#d838c8"), (0.85, "#6a128a"), (1, "#22053c")]))
    s.clipto(circle(p, R, 70))
    rnd = random.Random(seed)
    for i in range(150):
        a = rnd.uniform(0, 6.283)
        r0, r1 = R * rnd.uniform(0.2, 0.6), R * rnd.uniform(0.7, 1.02)
        pts = [polar(p, r0 + (r1 - r0) * t / 6, a + 0.10 * math.sin(t + i)) for t in range(7)]
        s.path(taper(pts, R * rnd.uniform(0.015, 0.055)), ramp(IRIS, rnd.choice((rnd.uniform(0.6, 1), rnd.uniform(0.05, 0.35)))), opacity=f"{rnd.uniform(0.4, 0.9):.2f}")
    s.path(circle(p, R, 60), "none", stroke="#14021f", stroke_width=R * 0.16, filter=s.blur(round(R * 0.06, 1)))
    s.close()
    ca, sa = math.cos(rot_), math.sin(rot_)
    def sl(k, ww): return smooth([(p[0] + x * ca - y * sa, p[1] + x * sa + y * ca) + ((1,) if x == 0 else ()) for x, y in ((0, -R * k), (R * ww, -R * 0.25), (R * ww, R * 0.25), (0, R * k), (-R * ww, R * 0.25), (-R * ww, -R * 0.25))], True, 2)
    s.path(sl(0.96, slit * 1.5), "#ffd8f6", filter=s.blur(round(R * 0.07, 1)))
    s.path(sl(0.90, slit), "#030008")
    s.path(o, s.lin((c[0], c[1] - h), (c[0], c[1] + h), [(0, "#05010c", 0.92), (0.42, "#05010c", 0.1), (0.8, "#05010c", 0), (1, "#05010c", 0.5)]))
    s.path(ellipse_(add(p, (-R * 0.34, -R * 0.40)), R * 0.16, R * 0.11), "#ffffff", filter=s.blur(round(R * 0.03, 1)), opacity=0.9)
    s.close()
    n = len(o)
    s.path(pd(o[: n // 2 + 1], False), "none", stroke="#d3a8ff", stroke_width=h * 0.05, stroke_linecap="round", filter=s.blur(0.8))
    s.path(pd(o[n // 2:] + [o[0]], False), "none", stroke="#8f48ec", stroke_width=h * 0.03, stroke_linecap="round", opacity=0.9)


def gaze_1():
    s = Paint(3)
    s.ground(VBG, (256, 256), 420)
    c = (256, 256)
    s.glow(c, 280, "#9a3fe8", 0.6)
    rnd = random.Random(8)
    arms = []
    for i in range(14):
        a = 2 * math.pi * (i + rnd.uniform(-0.2, 0.2)) / 14 + 0.2
        x, y = 256 + math.cos(a) * 180, 256 + math.sin(a) * 92
        h = math.atan2(math.sin(a) * 1.3, math.cos(a) * 0.8)
        sg = 1 if i % 3 else -1
        ln = rnd.uniform(150, 230) * (0.62 + 0.38 * abs(math.sin(a)))
        pts = []
        for k in range(25):
            u = k / 24
            pts.append((x, y))
            h += sg * (-0.035 + 0.34 * u ** 2.6)
            x, y = x + math.cos(h) * ln / 24, y + math.sin(h) * ln / 24
        arms.append((pts, rnd.uniform(30, 44)))
    for i, (pts, w) in enumerate(arms):
        ribbon(s, pts, w, VOID, 100 + i, prof=lambda t: (1 - t) ** 0.75)
    eye(s, c, 206, 112, 5)
    s.sparks(60, lambda r: (256 + r.gauss(0, 130), 256 + r.gauss(0, 120)), VOID, 0.65, 1)
    s.vignette()
    return s.out()


def gaze_2():
    s = Paint(5)
    s.ground(VBG, (256, 256), 420)
    c = (256, 250)
    tl = -0.32
    s.glow(c, 290, "#8f48ec", 0.6)
    pal = ["#160530", "#4f1fa0", "#b03fe0", "#ff8ad8", "#ffd8c8", "#ffffff"]
    swirl(s, c, 116, 250, 230, pal, 1.1, 7, sy=0.34, rot_=tl, w=(2, 9), front=False, lo=0.15, hi=0.95)
    s.path(circle(c, 116, 70), "#ff9ae0", filter=s.blur(16), opacity=0.95)
    s.path(circle(c, 108, 70), "#030008")
    s.path(circle(c, 109, 70), "none", stroke="#ffe8fa", stroke_width=5, filter=s.blur(1.4))
    s.clipto(circle(c, 106, 60))
    sl = lambda k, w: smooth([(c[0], c[1] - 92 * k, 1), (c[0] + w, c[1] - 24), (c[0] + w, c[1] + 24), (c[0], c[1] + 92 * k, 1), (c[0] - w, c[1] + 24), (c[0] - w, c[1] - 24)], True, 2)
    s.path(sl(1.05, 30), "#c23ce0", filter=s.blur(12))
    s.path(sl(1, 19), s.rad(c, 92, [(0, "#ffffff"), (0.5, "#ff9ae0"), (1, "#9a1fae")]))
    s.path(sl(0.86, 6), "#030008")
    s.close()
    swirl(s, c, 116, 250, 230, pal, 1.1, 8, sy=0.34, rot_=tl, w=(2, 10), front=True, lo=0.15, hi=1)
    s.sparks(70, lambda r: (256 + r.gauss(0, 140), 250 + r.gauss(0, 110)), VOID, 0.65, 1)
    s.vignette()
    return s.out()


def gaze_3():
    s = Paint(7)
    s.bg("#05010c")
    eye(s, (262, 262), 372, 236, 15, iris=0.88, slit=0.15, lids=True, rot_=-0.06)
    s.sparks(40, lambda r: (r.uniform(20, 490), r.uniform(20, 490)), VOID, 0.65, 1)
    s.vignette(0.7)
    return s.out()


def gaze_4():
    s = Paint(9)
    s.ground(VBG, (256, 256), 420)
    c = (256, 256)
    rnd = random.Random(5)
    tear = almond(c, 226, 104, math.radians(-74), tilt=0.0)
    s.path(tear, "#9a3fe8", filter=s.blur(26), opacity=0.95)
    for i in range(16):
        a = 2 * math.pi * i / 16 + rnd.uniform(-0.12, 0.12)
        st = min(tear, key=lambda p: abs(((math.atan2(p[1] - c[1], p[0] - c[0]) - a + math.pi) % (2 * math.pi)) - math.pi))
        pts = bolt_path(st, polar(st, rnd.uniform(50, 120), a + rnd.uniform(-0.25, 0.25)), rnd, 0.2, 3)
        s.path(taper(pts, 11, lambda t: 1 - t), "#8f48ec", filter=s.blur(3))
        s.path(taper(pts, 5, lambda t: 1 - t), "#f0d8ff")
    s.path(tear, "#020006", stroke="#e2c4ff", stroke_width=5, stroke_linejoin="round", filter=s.warp(9, 0.03, None, 5))
    s.open(clip_path=s.clip(pd(tear)))
    swirl(s, c, 60, 220, 90, VOID, 1.2, 12, w=(2, 7), lo=0.2, hi=0.7, op=(0.3, 0.7))
    s.close()
    eye(s, c, 168, 78, 25, rot_=math.radians(-74), lids=False, tilt=0.0, slit=0.2, iris=0.84)
    s.sparks(60, lambda r: (256 + r.gauss(0, 130), 256 + r.gauss(0, 130)), VOID, 0.65, 1)
    s.vignette()
    return s.out()


def gaze_5():
    s = Paint(11)
    s.ground(VBG, (256, 220), 430)
    c, g = (256, 176), (256, 396)
    pal = ["#160530", "#4f1fa0", "#9a3fe8", "#e28cff", "#ffe0ff"]
    s.glow(g, 260, "#8f48ec", 0.6)
    swirl(s, g, 20, 250, 260, pal, 1.5, 17, sy=0.30, w=(2, 10), lo=0.15, hi=0.95)
    s.path(circle((0, 0), 1, 30), s.rad((0, 0), 1, [(0, "#030008", 1), (0.6, "#030008", 0.9), (1, "#030008", 0)]), transform=f"translate({g[0]} {g[1]}) scale(64 22)")
    s.path([(206, 396), (238, 250), (274, 250), (306, 396)], s.lin(g, c, [(0, "#c070ff", 0.75), (1, "#c070ff", 0)]), filter=s.blur(12))
    VS = ["#05030a", "#140e22", "#271c3c", "#3e2e5c", "#5c477f", "#8a72b0", "#c9b6e6"]
    for i in range(13):
        a = 0.5 + i * 0.95
        r = 60 + i * 15
        chip(s, (256 + math.cos(a) * r, 388 - 90 + i * 4 + math.sin(a) * r * 0.4), 9 + (i * 5) % 11, 130 + i, VS, "#e28cff")
    eye(s, c, 190, 96, 35, look=(0, 8))
    s.sparks(60, lambda r: (256 + r.gauss(0, 130), r.uniform(60, 470)), VOID, 0.65, 1)
    s.vignette()
    return s.out()


# ---------------------------------------------------------------- eclipse

SUN = ["#2a0c02", "#7a2c04", "#d8700c", "#ffab28", "#ffd970", "#fff6d0", "#ffffff"]
MOON = ["#10042a", "#341072", "#6a2ad0", "#9a5cf8", "#c8a0ff", "#ecdcff", "#ffffff"]
EBG = ("#33184e", "#150a22", "#06030c")


def arcflame(s, c, R, a0, a1, w, pal, n, seed, sy=1.0, head=True, rot_=0.0, fray=1.0, lo=0.3):
    """Plasma arc: bright where it leads, fraying behind."""
    rnd = random.Random(seed)
    cr, sr = math.cos(rot_), math.sin(rot_)
    def at(r, a):
        x, y = r * math.cos(a), r * math.sin(a) * sy
        return (c[0] + x * cr - y * sr, c[1] + x * sr + y * cr)
    prof = lambda t: (0.12 + 0.88 * t ** 0.8) * (1 if t < 0.94 else 1 - ((t - 0.94) / 0.06) ** 2 * 0.6)
    base = [at(R, a0 + (a1 - a0) * t / 50) for t in range(51)]
    s.path(taper(base, w * 1.7, prof), pal[2], filter=s.blur(round(w * 0.5, 1)), opacity=0.85)
    s.path(taper(base, w * 0.9, prof), s.lin(base[0], base[-1], [(0, pal[2], 0.4), (0.6, pal[3]), (1, pal[4])]), filter=s.blur(round(w * 0.10, 1)))
    s.open(style="mix-blend-mode:screen", filter=s.warp(w * 0.3, 0.03, None, seed, 0.3))
    for _ in range(n):
        t0 = rnd.uniform(-0.1, 0.78)
        t1 = min(1.0, t0 + rnd.uniform(0.15, 0.45))
        o = rnd.gauss(0, 0.42)
        pts = []
        for j in range(17):
            t = t0 + (t1 - t0) * j / 16
            spread = o * w * (0.35 + 0.65 * max(0, t)) + fray * o * w * 1.3 * (1 - t) ** 2
            pts.append(at(R + spread, a0 + (a1 - a0) * t))
        s.path(taper(pts, w * rnd.uniform(0.04, 0.16)), ramp(pal, lo + (0.97 - lo) * clamp(0.2 + 0.7 * t1 - abs(o) * 0.45 + rnd.uniform(-0.1, 0.15))), opacity=f"{rnd.uniform(0.5, 1):.2f}")
    s.close()
    s.path(taper(base[14:], w * 0.22, lambda t: t ** 0.8), "#ffffff", filter=s.blur(round(w * 0.06, 1)), opacity=0.95)
    if head:
        s.glow(at(R, a1), w * 2.1, pal[3], 0.9, 0.36)


def disc(s, c, R, sy=1.0):
    s.path([(c[0] + R * math.cos(2 * math.pi * k / 80), c[1] + R * sy * math.sin(2 * math.pi * k / 80)) for k in range(80)], s.rad(c, R, [(0, "#020104"), (0.85, "#030106"), (1, "#0c0616")]))


def ecl_1():
    s = Paint(3)
    s.ground(EBG, (256, 256), 420)
    c = (256, 256)
    s.glow((190, 256), 260, "#ff9a20", 0.4)
    s.glow((322, 256), 260, "#8a44f0", 0.5)
    arcflame(s, c, 150, math.radians(60), math.radians(282), 62, SUN, 120, 5)
    arcflame(s, c, 150, math.radians(240), math.radians(462), 62, MOON, 120, 6)
    disc(s, c, 118)
    s.path(circle(c, 118, 70), "none", stroke="#fff6e0", stroke_width=4, filter=s.blur(1.6), opacity=0.9)
    s.sparks(50, lambda r: polar(c, r.uniform(150, 240), math.radians(r.uniform(90, 270))), SUN, 0.5, 1)
    s.sparks(50, lambda r: polar(c, r.uniform(150, 240), math.radians(r.uniform(-90, 90))), MOON, 0.5, 1)
    s.vignette()
    return s.out()


def halfrays(s, c, n, r0, r1, w, seed, sy=1.0, blur=0):
    rays(s, c, n, r0, r1, w, SUN, seed, math.radians(100), math.radians(262), 0.45, 0.95, blur, sy)
    rays(s, c, n, r0, r1, w, MOON, seed + 1, math.radians(-82), math.radians(82), 0.45, 0.95, blur, sy)
    for a in (-90, 90):
        rays(s, c, n // 5, r0, r1, w, ["#d070a0", "#ffc0d0", "#ffffff"], seed + a, math.radians(a - 12), math.radians(a + 12), 0.1, 0.9, blur, sy)


def ecl_2():
    s = Paint(5)
    s.ground(EBG, (256, 256), 420)
    c = (256, 256)
    s.glow((170, 256), 270, "#ff9a20", 0.5)
    s.glow((342, 256), 270, "#8a44f0", 0.6)
    halfrays(s, c, 46, 160, 262, 24, 3, blur=5)
    halfrays(s, c, 60, 130, 232, 11, 5)
    swirl(s, c, 110, 150, 60, SUN, 0.9, 5, a0=math.radians(80), a1=math.radians(230), w=(2, 8), lo=0.5, hi=1)
    swirl(s, c, 110, 150, 60, MOON, 0.9, 6, a0=math.radians(-100), a1=math.radians(50), w=(2, 8), lo=0.5, hi=1)
    s.path(circle(c, 112, 70), "#fff0d8", filter=s.blur(12))
    disc(s, c, 108)
    s.path(circle(c, 108, 70), "none", stroke="#ffffff", stroke_width=4, filter=s.blur(1.5))
    s.vignette()
    return s.out()


def ecl_3():
    s = Paint(7)
    s.ground(("#2a1450", "#120824", "#05020c"), (256, 256), 430)
    c = (268, 268)
    s.path("M0 0H512V512H0Z", s.lin((0, 0), (512, 512), [(0, "#ff8a20", 0.5), (0.45, "#b03f90", 0.25), (1, "#7a34e0", 0.6)]), filter=s.mottle(0.006, 0.009, 8, 5, 0.5), opacity=0.8)
    s.path(circle(c, 160, 70), "#8a44f0", filter=s.blur(26), opacity=0.9)
    s.path(circle(c, 156, 70), "#c8a0ff", filter=s.blur(8))
    disc(s, c, 150)
    s.clipto(circle(c, 150, 70))
    s.path(circle(c, 150, 60), "#6a2ad0", filter=s.mottle(0.012, 0.02, 9, 5, 0.55), opacity=0.30)
    s.close()
    d = math.radians(-135)
    arc = [polar(c, 152, d + math.radians(a)) for a in range(-118, 119, 4)]
    s.path(taper(arc, 46), "#ff9a20", filter=s.blur(13))
    s.path(taper(arc, 24), "#ffd970", filter=s.blur(4))
    s.path(taper(arc, 12), "#ffffff")
    f = polar(c, 152, d)
    rays(s, f, 26, 50, 190, 12, SUN, 4, lo=0.6, hi=1, blur=1, op=0.7)
    s.glow(f, 170, "#ffe8a6", 1.0, 0.45)
    s.star(f, 110, "#ffffff", 4, 0.06, math.pi / 4)
    s.sparks(70, lambda r: (r.uniform(10, 500), r.uniform(10, 500)), MOON, 0.6, 1)
    s.vignette()
    return s.out()


def ecl_4():
    s = Paint(9)
    s.ground(EBG, (256, 320), 430)
    c = (256, 344)
    s.glow((160, 330), 260, "#ff9a20", 0.5)
    s.glow((352, 330), 260, "#8a44f0", 0.6)
    rnd = random.Random(3)
    s.open(style="mix-blend-mode:screen")
    for i in range(90):
        a = rnd.uniform(0, 6.283)
        b = (c[0] + 150 * math.cos(a), c[1] + 62 * math.sin(a))
        h = rnd.uniform(90, 290) * (0.7 + 0.3 * abs(math.cos(a)))
        tip = (c[0] + (150 + h * 0.30) * math.cos(a), b[1] - h)
        s.path(taper([lerp(b, tip, t / 8) for t in range(9)], rnd.uniform(5, 18), lambda t: (1 - t) ** 0.8), ramp(SUN if math.cos(a) < 0 else MOON, rnd.uniform(0.35, 0.85)), opacity=f"{rnd.uniform(0.4, 0.85):.2f}")
    s.close()
    s.path([(206, 344), (236, 20), (276, 20), (306, 344)], s.lin((256, 350), (256, 10), [(0, "#ffffff", 0.95), (0.4, "#ffe0c0", 0.6), (1, "#e0b0ff", 0)]), filter=s.blur(12))
    s.path([(242, 344), (253, 40), (259, 40), (270, 344)], s.lin((256, 350), (256, 30), [(0, "#ffffff"), (1, "#ffffff", 0)]), filter=s.blur(3))
    arcflame(s, c, 168, math.radians(70), math.radians(285), 44, SUN, 100, 5, sy=0.42)
    arcflame(s, c, 168, math.radians(250), math.radians(465), 44, MOON, 100, 6, sy=0.42)
    disc(s, c, 132, 0.42)
    s.path(ellipse_(c, 132, 56, 60), "none", stroke="#fff6e0", stroke_width=4, filter=s.blur(1.6))
    for i in range(10):
        a = 0.3 + i * 0.63
        chip(s, (256 + math.cos(a) * 200, 330 + math.sin(a) * 70 - 70 - (i * 37) % 60), 8 + (i * 3) % 8, 160 + i, STONE, "#ffc04a" if math.cos(a) < 0 else "#c8a0ff")
    s.vignette()
    return s.out()


def ecl_5():
    s = Paint(11)
    s.ground(EBG, (256, 256), 430)
    c = (256, 250)
    s.glow((120, 300), 260, "#ff9a20", 0.45)
    s.glow((392, 200), 260, "#8a44f0", 0.55)
    arcflame(s, (226, 262), 196, math.radians(112), math.radians(262), 84, SUN, 170, 15, fray=1.4)
    arcflame(s, (286, 238), 196, math.radians(-68), math.radians(82), 84, MOON, 170, 16, fray=1.4)
    s.path(circle(c, 74, 60), "#ffc8a0", filter=s.blur(18), opacity=0.8)
    disc(s, c, 66)
    s.path(circle(c, 66, 60), "none", stroke="#ffffff", stroke_width=4, filter=s.blur(1.6))
    swirl(s, c, 72, 116, 40, SUN, 1.0, 7, a0=1.6, a1=4.4, w=(1.5, 5), lo=0.5, hi=0.95)
    swirl(s, c, 72, 116, 40, MOON, 1.0, 8, a0=-1.5, a1=1.3, w=(1.5, 5), lo=0.5, hi=0.95)
    s.sparks(80, lambda r: (256 + r.gauss(0, 130), 250 + r.gauss(0, 130)), ["#ffab28", "#ffffff", "#c8a0ff"], 0, 1)
    s.vignette()
    return s.out()


# ---------------------------------------------------------------- obsidian blades

def knife(s, base, tip, w, seed=1, glow=0.6, grip=True, edge=1.0):
    """Knapped volcanic glass: near-black planes, scalloped lit edge, violet veins."""
    rnd = random.Random(seed)
    d = norm(sub(tip, base))
    n = perp(d)
    H = length(sub(tip, base))
    P = lambda u, v: add(base, add(mul(d, u * H), mul(n, v * w)))
    side = 1 if n[0] < -0.05 or (abs(n[0]) <= 0.05 and n[1] < 0) else -1
    g = 0.22 if grip else 0.0
    U = lambda u: g + (1 - g) * u
    E = [(0, 0.30), (0.10, 0.52), (0.24, 0.46), (0.28, 0.52), (0.46, 0.44), (0.50, 0.49), (0.70, 0.33), (0.73, 0.36), (0.88, 0.17), (1, 0)]
    B = [(0, -0.30), (0.06, -0.42), (0.40, -0.34), (0.78, -0.18), (1, 0)]
    cut, spine = [P(U(u), side * v) for u, v in E], [P(U(u), side * v) for u, v in B]
    bev = [P(U(u), side * v * 0.46) for u, v in E]
    mid = [P(U(u), side * v) for u, v in ((0, -0.04), (0.5, -0.03), (1, 0))]
    o = cut + spine[::-1][1:]
    if grip:
        hilt = [P(0.0, -0.16), P(g + 0.02, -0.20), P(g + 0.02, 0.20), P(0.0, 0.16)]
        s.path(hilt, s.lin(P(0.1, -0.2 * side), P(0.1, 0.2 * side), [(0, "#1c1230"), (0.5, "#3c2a60"), (1, "#0a0614")]), stroke="#05030a", stroke_width=2)
        for k in range(4):
            u = 0.02 + (g - 0.02) * (k + 0.5) / 4
            s.path(taper([P(u - 0.01, -0.2), P(u, 0), P(u + 0.01, 0.2)], w * 0.09, lambda t: 1), "#8a6cd0", opacity=0.8)
    s.path(o, "#8f48ec", filter=s.blur(round(max(3, w * 0.22), 1)), opacity=glow)
    s.path(o, "#05030a")
    s.path(mid + spine[::-1], s.lin(P(U(0), 0), tip, [(0, "#0a0713"), (0.5, "#1c1330"), (1, "#4a3580")]))
    s.path(bev + mid[::-1], s.lin(P(U(0), 0), tip, [(0, "#140d22"), (0.45, "#33234f"), (0.6, "#181028"), (1, "#6a50ac")]))
    for i in range(len(cut) - 1):
        v = 0.42 + 0.30 * (i % 2) + rnd.uniform(-0.08, 0.08) + 0.15 * i / len(cut)
        s.path([cut[i], cut[i + 1], bev[i + 1], bev[i]], s.lin(cut[i], bev[i + 1], [(0, ramp(OBS, v + 0.12)), (1, ramp(OBS, v - 0.25))]), stroke=ramp(OBS, 0.3), stroke_width=0.6)
    s.open(clip_path=s.clip(pd(o)))
    for k in range(3):
        u = rnd.uniform(0.1, 0.62)
        s.path([P(U(u), side * -0.28), P(U(u + 0.22), side * -0.20), P(U(u + 0.14), side * -0.02)], rnd.choice(("#b59cff", "#e8dcff")), opacity=f"{rnd.uniform(0.14, 0.34):.2f}")
    v = bolt_path(P(U(0.02), side * 0.02), P(U(0.84), side * 0.02), rnd, 0.10, 4)
    s.path(taper(v, w * 0.16, lambda t: (1 - t) ** 0.5), "#9a52f8", filter=s.blur(round(w * 0.05, 1)), opacity=0.9)
    s.path(taper(v, w * 0.045, lambda t: (1 - t) ** 0.4), "#e8ccff")
    s.close()
    s.path(pd(cut, False), "none", stroke=s.lin(P(U(0), 0), tip, [(0, "#8f6cf0", 0.6), (0.6, "#d8c4ff"), (1, "#ffffff")]), stroke_width=f"{max(1.3, w * 0.05) * edge:.1f}", stroke_linejoin="round")
    s.path(pd(spine, False), "none", stroke="#6a48b8", stroke_width=f"{max(1.0, w * 0.03):.1f}", opacity=0.9)


def blades_1():
    s = Paint(3)
    s.ground(VBG, (290, 230), 430)
    o = (20, 492)
    s.glow((250, 270), 280, "#7a34e0", 0.5)
    order = [(-3, 410), (3, 410), (-2, 452), (2, 452), (-1, 490), (1, 490), (0, 520)]
    for k, r in order:
        a = math.radians(-45 + k * 11.5 + (1.5 * k if abs(k) > 1 else 0))
        wake(s, polar(o, r * 0.2, a), polar(o, r * 1.05, a), 22, OBS, 40 + k, 9, width=(1, 3))
    for k, r in order:
        a = math.radians(-45 + k * 11.5 + (1.5 * k if abs(k) > 1 else 0))
        knife(s, polar(o, r * 0.50, a), polar(o, r * 1.12, a), 56, 10 + k)
    s.sparks(60, lambda r: (r.uniform(30, 490), r.uniform(30, 490)), VOID, 0.6, 1)
    s.vignette()
    return s.out()


def blades_2():
    s = Paint(5)
    s.ground(VBG, (256, 220), 430)
    o = (256, 560)
    s.glow((256, 260), 290, "#7a34e0", 0.55)
    for k in (-3, 3, -2, 2, -1, 1, 0):
        a = math.radians(-90 + k * 15)
        knife(s, polar(o, 190, a), polar(o, 530 - 18 * abs(k) ** 1.4, a), 74 - 5 * abs(k), 20 + k)
    s.path(circle((0, 0), 1, 30), s.rad((0, 0), 1, [(0, "#d8b0ff", 0.9), (0.5, "#8f48ec", 0.5), (1, "#8f48ec", 0)]), transform="translate(256 500) scale(190 60)")
    s.sparks(60, lambda r: (r.uniform(30, 490), r.uniform(30, 490)), VOID, 0.6, 1)
    s.vignette()
    return s.out()


def blades_3():
    s = Paint(7)
    s.ground(VBG, (300, 220), 430)
    s.glow((290, 230), 290, "#7a34e0", 0.5)
    for b, t, w, sd in (((90, 250), (330, 62), 66, 31), ((214, 470), (460, 286), 66, 32), ((58, 440), (440, 132), 96, 33)):
        d = norm(sub(b, t))
        wake(s, add(b, mul(d, 130)), add(t, mul(d, 20)), w * 0.9, VOID, sd, 34, width=(1.5, 5))
        knife(s, b, t, w, sd, glow=0.7)
    s.sparks(60, lambda r: (r.uniform(30, 490), r.uniform(30, 490)), VOID, 0.6, 1)
    s.vignette()
    return s.out()


def blades_4():
    s = Paint(9)
    s.ground(VBG, (270, 230), 420)
    s.glow((270, 240), 290, "#7a34e0", 0.6)
    for b, t, w, sd in (((60, 300), (214, 40), 46, 41), ((300, 480), (480, 250), 46, 42)):
        knife(s, b, t, w, sd, glow=0.4)
    knife(s, (58, 466), (462, 42), 138, 45, glow=0.8)
    s.star((450, 56), 40, "#f0e4ff")
    s.sparks(50, lambda r: (r.uniform(30, 490), r.uniform(30, 490)), VOID, 0.6, 1)
    s.vignette()
    return s.out()


def blades_5():
    s = Paint(11)
    s.ground(VBG, (256, 256), 420)
    c = (256, 256)
    s.glow(c, 290, "#7a34e0", 0.65)
    rays(s, c, 60, 120, 300, 10, VOID, 5, lo=0.35, hi=0.8, blur=2, op=0.5)
    rnd = random.Random(8)
    for i in range(7):
        a = 2 * math.pi * i / 7 - math.pi / 2 + rnd.uniform(-0.10, 0.10)
        r = rnd.uniform(226, 256)
        knife(s, polar(c, 34, a), polar(c, r, a), 74, 50 + i, grip=False)
    s.glow(c, 110, "#e2c4ff", 1.0, 0.5)
    s.path(ball_outline(c, 24, 3, 0.2), "#ffffff", filter=s.blur(5))
    for i in range(10):
        chip(s, polar(c, rnd.uniform(120, 245), rnd.uniform(0, 6.28)), rnd.uniform(4, 9), 170 + i, OBS, "#c8a0ff")
    s.vignette()
    return s.out()


SETS = {"dark_orb": [dark_1, dark_2, dark_3, dark_4, dark_5], "void_gaze": [gaze_1, gaze_2, gaze_3, gaze_4, gaze_5],
        "eclipse": [ecl_1, ecl_2, ecl_3, ecl_4, ecl_5], "obsidian_blades": [blades_1, blades_2, blades_3, blades_4, blades_5]}
