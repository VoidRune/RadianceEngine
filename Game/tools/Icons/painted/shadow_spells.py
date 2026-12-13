import json

from kit import *

NIGHT = ["#02020a", "#080a24", "#141546", "#2c2688", "#5a3fd6", "#9a7cff", "#d8ccff", "#ffffff"]
NBG = ("#231a5c", "#0c0a28", "#03030c")
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "hero_shapes.json")) as fh:
    HERO = json.load(fh)


def sheet(s, top, bottom, seed, n=46, folds=3.2, pal=NIGHT, lo=0.04, hi=0.74, head=1.0, tail=0.0, fray=0.16, glow=0.8, sway=0.06, edge=True):
    """Folded silk between two guide curves that run from the hero back to the loose end."""
    rnd = random.Random(seed)
    a, b = curve(top, 8), curve(bottom, 8)
    m = 48
    pick = lambda c, t: lerp(c[min(int(t * (len(c) - 1)), len(c) - 2)], c[min(int(t * (len(c) - 1)), len(c) - 2) + 1], t * (len(c) - 1) - min(int(t * (len(c) - 1)), len(c) - 2))
    A, B = [pick(a, i / m) for i in range(m + 1)], [pick(b, i / m) for i in range(m + 1)]
    ph = [rnd.uniform(0, 6.28) for _ in range(4)]
    def at(v, i):
        t = i / m
        v = v + sway * math.sin(v * math.pi) * math.sin(5.5 * t + ph[0] + 2.2 * v) * min(1, t * 3)
        return lerp(A[i], B[i], v)
    def height(v): return 0.5 + 0.32 * math.sin(v * folds * 6.283 + ph[1]) + 0.22 * math.sin(v * folds * 2.7 * 6.283 + ph[2]) + 0.10 * math.sin(v * folds * 6.1 * 6.283 + ph[3])
    s0, s1 = A[0], lerp(A[m], B[m], 0.5)
    if glow:
        s.path(A + B[::-1], s.lin(lerp(A[0], B[0], 0.5), s1, [(0, pal[4], 0.75), (0.6, pal[3], 0.5), (1, pal[3], 0)]), filter=s.blur(18), opacity=glow)
    ends = [1 - fray * rnd.random() - 0.5 * fray * (0.5 + 0.5 * math.sin(j * 0.9 + ph[0])) for j in range(n)]
    for j in range(n):
        v0, v1 = j / n, (j + 1.35) / n
        h = height((j + 0.5) / n)
        slope = (height((j + 1) / n) - height(j / n)) * n / folds * 0.11
        tone = clamp(0.30 * h + 0.55 * max(0, slope) ** 1.3 + 0.02)
        col = ramp(pal, lo + (hi - lo) * tone)
        last = int(m * ends[j])
        up = [at(v0, i) for i in range(last + 1)]
        dn = [at(v0 + (v1 - v0) * (1 - (i / last) ** 5 if fray else 1), i) for i in range(last + 1)]
        s.path(up + dn[::-1], s.lin(lerp(A[0], B[0], 0.5), s1, [(0, col, head), (0.62, col, 0.97), (0.86, mix(col, pal[2], 0.4), 0.7), (1, col, tail)]) if fray else col)
    s.open(style="mix-blend-mode:screen")
    for j in range(int(n * 0.8)):
        v = rnd.random()
        sl = (height(v + 0.01) - height(v - 0.01)) * 50 / folds * 0.11
        if sl < 0.18 and rnd.random() < 0.75:
            continue
        i0 = rnd.randrange(0, m // 2)
        i1 = min(m - 2, i0 + rnd.randrange(m // 4, m // 2 + 8))
        s.path(taper([at(v, i) for i in range(i0, i1)], rnd.uniform(1.4, 4.6)), ramp(pal, rnd.uniform(0.5, 0.76)), opacity=f"{rnd.uniform(0.3, 0.75):.2f}")
    s.close()
    if edge:
        for c, w in ((A, 3.4), (B, 2.8)) if fray else ():
            s.path(taper(c[: int(m * 0.94)], w, lambda t: (1 - t) ** 0.6 * min(1, t * 10 + 0.3)), pal[5], opacity=0.95)
            s.path(taper(c[: int(m * 0.94)], w * 4, lambda t: (1 - t) ** 0.6), pal[4], filter=s.blur(5), opacity=0.7)


def rail(s, pts, pal=NIGHT):
    s.path(pd(pts, False), "none", stroke=pal[4], stroke_width=7, filter=s.blur(4), opacity=0.7)
    s.path(pd(pts, False), "none", stroke=pal[5], stroke_width=1.8)


def frame(at, k, ang, flip, pivot):
    return f"translate({at[0]} {at[1]}) rotate({ang}) scale({-k if flip else k} {k}) translate({-pivot[0]} {-pivot[1]})"


def hero(s, name, at, k=1.0, ang=0.0, flip=False, pivot=(256, 256), pal=NIGHT, rim="#8f7bff", gain=1.0, aura=1.0, fade=None):
    """The game's own hero, traced from the model into painted tone layers."""
    h = HERO[name]
    d = multi(h["shape"])
    if fade:
        m = s.uid()
        s.defs.append(f'<mask id="{m}" maskUnits="userSpaceOnUse" x="-100" y="-100" width="712" height="712"><g filter="{s.warp(70, 0.02, None, 5, 1.5)}"><path d="M-100-100H612V612H-100Z" fill="{s.lin(*fade, [(0, "#ffffff"), (0.45, "#ffffff"), (0.62, "#000000"), (1, "#000000")])}"/></g></mask>')
        s.open(mask=f"url(#{m})")
    s.open(transform=frame(at, k, ang, flip, pivot))
    if aura:
        s.path(d, pal[4], filter=s.blur(24), opacity=0.75 * aura)
        s.path(d, pal[5], filter=s.blur(7), opacity=0.65 * aura)
    s.path(d, pal[0], fill_rule="evenodd")
    s.open(clip_path=s.clip(d))
    for i, band in enumerate(h["bands"]):
        s.path(multi(band), ramp(pal, clamp((0.07, 0.13, 0.21, 0.32, 0.48, 0.68, 0.90)[i] * gain)), fill_rule="evenodd", opacity=0.94)
    s.path(d, "none", stroke=rim, stroke_width=f"{9 / k:.1f}", filter=s.blur(round(3.2 / k, 1)), opacity=0.8)
    s.path(d, "none", stroke=pal[6], stroke_width=f"{2.2 / k:.1f}", opacity=0.75)
    s.close()
    s.close()
    if fade:
        s.close()


def moon(s, c, r, seed=3):
    s.glow(c, r * 2.6, "#7a6cff", 0.75, 0.4)
    s.path(circle(c, r, 70), s.rad((c[0] - r * 0.3, c[1] - r * 0.3), r * 1.6, [(0, "#f4f1ff"), (0.5, "#c9c0ff"), (1, "#7a6ae0")]))
    s.path(circle(c, r, 70), "#6a5cd0", filter=s.mottle(1.6 / r, None, seed, 6, 0.52), opacity=0.45)


def backlight(s, c, r):
    s.path(circle(c, r, 50), s.rad(c, r, [(0, "#9a8cff", 0.95), (0.35, "#6a55ea", 0.75), (0.7, "#3a2ca0", 0.35), (1, "#2c2688", 0)]), filter=s.warp(60, 0.008, None, 4, 8))


def step_1():
    s = Paint(3)
    s.ground(NBG, (310, 230), 430)
    backlight(s, (340, 222), 290)
    sheet(s, [(330, 150), (240, 76), (120, 118), (10, 40), (-70, 70)], [(330, 270), (230, 226), (130, 282), (20, 206), (-70, 250)], 5, n=40, folds=2.6)
    sheet(s, [(318, 262), (220, 270), (120, 340), (10, 310), (-70, 350)], [(290, 380), (210, 420), (120, 436), (20, 490), (-70, 470)], 9, n=34, folds=2.2)
    hero(s, "run", (332, 262), 1.06, 12, True, (240, 250))
    s.streaks(8, lambda r: (r.uniform(10, 190), r.uniform(40, 480)), (1, -0.05), (50, 130), NIGHT, (1.5, 3.5), 0.6, 0.8)
    s.sparks(36, lambda r: (r.uniform(20, 480), r.uniform(30, 480)), NIGHT, 0.65, 1)
    s.vignette()
    return s.out()


def step_2():
    s = Paint(5)
    s.ground(NBG, (236, 200), 430)
    moon(s, (226, 206), 158)
    s.path("M0 0H512V512H0Z", "#0c0a30", filter=s.mottle(0.005, 0.016, 8, 5, 0.56), opacity=0.55)
    sheet(s, [(176, 150), (270, 214), (380, 150), (470, 196), (580, 150)], [(236, 330), (320, 330), (400, 300), (480, 342), (580, 310)], 21, n=40, folds=2.6)
    sheet(s, [(236, 270), (330, 326), (420, 320), (500, 372), (590, 350)], [(250, 380), (340, 430), (420, 440), (500, 490), (590, 500)], 25, n=34, folds=2.2)
    hero(s, "lunge", (214, 246), 0.94, -6, False, (250, 250), aura=0.5)
    s.sparks(40, lambda r: (r.uniform(20, 490), r.uniform(150, 490)), NIGHT, 0.65, 1)
    s.vignette()
    return s.out()


def step_3():
    s = Paint(7)
    s.ground(NBG, (230, 210), 430)
    backlight(s, (220, 210), 270)
    sheet(s, [(200, 130), (300, 110), (390, 46), (470, 92), (570, 40)], [(220, 250), (320, 236), (400, 220), (480, 262), (570, 226)], 31, n=34, folds=2.2)
    sheet(s, [(230, 230), (330, 250), (420, 226), (490, 276), (580, 240)], [(250, 440), (340, 440), (420, 450), (490, 480), (580, 460)], 35, n=44, folds=2.8)
    hero(s, "bust", (228, 262), 1.22, -6, False, (256, 250), aura=0.7)
    sheet(s, [(-70, 404), (60, 420), (200, 462), (340, 420), (570, 470)], [(-70, 560), (80, 560), (210, 580), (340, 560), (570, 580)], 38, n=36, folds=2.2, glow=0.4, tail=1.0, fray=0.0)
    s.sparks(40, lambda r: (r.uniform(20, 490), r.uniform(30, 420)), NIGHT, 0.65, 1)
    s.vignette()
    return s.out()


def coil(s, c, turns, r0, r1, y0, y1, sy, w, seed, front, ph=0.0, n=22):
    """One helix of silk round the hero; only the near or far half is drawn per call."""
    N = 260
    seg, out = [], []
    for i in range(N + 1):
        t = i / N
        a = ph + turns * 2 * math.pi * t
        r = r0 + (r1 - r0) * t
        p = (c[0] + math.cos(a) * r, y0 + (y1 - y0) * t + math.sin(a) * r * sy)
        if (math.sin(a) > -0.05) if front else (math.sin(a) < 0.05):
            seg.append((p, t, a))
        elif seg:
            out.append(seg)
            seg = []
    if seg:
        out.append(seg)
    for i, sg in enumerate(out):
        if len(sg) < 8:
            continue
        idx = sg[:-1:6] + [sg[-1]]
        ww = lambda t, a: w * math.sin(math.pi * clamp(t * 0.96 + 0.02)) ** 0.8 * (0.06 + 0.94 * abs(math.sin(a)) ** 0.55)
        up = [(p[0], p[1] - ww(t, a) * 0.5) for p, t, a in idx]
        dn = [(p[0], p[1] + ww(t, a) * 0.5) for p, t, a in idx]
        sheet(s, up, dn, seed + i, n=n, folds=1.6, tail=1.0, fray=0.0, glow=0.5 if front else 0.35, hi=0.78 if front else 0.6, sway=0.0)
        rail(s, curve(up))
        rail(s, curve(dn))


def step_4():
    s = Paint(9)
    s.ground(NBG, (256, 230), 430)
    backlight(s, (256, 226), 250)
    c = (256, 256)
    for ph, sd in ((0.4, 50), (0.4 + math.pi, 60)):
        coil(s, c, 1.6, 190, 92, 452, 120, 0.26, 74, sd, False, ph)
    hero(s, "still", (256, 250), 0.98, 0, False, (256, 256))
    for ph, sd in ((0.4, 70), (0.4 + math.pi, 80)):
        coil(s, c, 1.6, 190, 92, 452, 120, 0.26, 74, sd, True, ph)
    s.sparks(60, lambda r: (256 + r.gauss(0, 130), r.uniform(40, 480)), NIGHT, 0.65, 1)
    s.vignette()
    return s.out()


def step_5():
    s = Paint(11)
    s.ground(NBG, (330, 190), 430)
    backlight(s, (330, 200), 260)
    c = (128, 112)
    s.glow(c, 150, "#7a6cff", 0.7, 0.4)
    crescent = [polar(c, 66, math.radians(a)) for a in range(42, 287, 5)] + [polar((c[0] + 28, c[1] - 8), 56, math.radians(a)) for a in range(247, 81, -5)]
    s.path(crescent, s.lin((70, 60), (170, 170), [(0, "#ffffff"), (1, "#a99cff")]))
    sheet(s, [(478, 70), (400, 56), (300, 130), (214, 250), (80, 272), (-70, 220)], [(478, 74), (430, 190), (330, 240), (262, 340), (120, 400), (-70, 372)], 91, n=56, folds=3.0)
    sheet(s, [(480, 72), (440, 230), (340, 284), (276, 396), (140, 452), (-70, 430)], [(482, 76), (492, 280), (424, 366), (360, 470), (240, 540), (60, 600)], 95, n=46, folds=2.6)
    s.glow((479, 72), 60, "#cfc4ff", 0.95, 0.45)
    s.sparks(50, lambda r: (r.uniform(20, 490), r.uniform(30, 490)), NIGHT, 0.65, 1)
    s.vignette()
    return s.out()


SETS = {"shadow_step": [step_1, step_2, step_3, step_4, step_5]}
