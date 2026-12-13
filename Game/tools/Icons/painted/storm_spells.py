from kit import *
from fire_spells import embers, FBG
from ice_spells import ellipse_

ARC = ["#02040f", "#0a1448", "#1c33a0", "#4068f4", "#86b4ff", "#d6e8ff", "#ffffff"]
STORM = ["#05030f", "#180c48", "#3a1e9c", "#6a42f0", "#a48cff", "#e0d8ff", "#ffffff"]
ABG = ("#142a6e", "#080f30", "#02040f")
SBG = ("#2c1f6e", "#100b30", "#04030f")
PBG = ("#3a1264", "#170828", "#06030e")


# ---------------------------------------------------------------- purple fireball

def purple_1():
    s = Paint(3)
    s.ground(PBG, (320, 200), 430)
    a = math.radians(138)
    c = (322, 190)
    fire(s, c, 112, a, 340, VFIRE, 5, n=320, conv=0.6, w=0.2, stretch=0.66, sc=0.1)
    embers(s, c, a, 370, 100, 50, VFIRE)
    s.vignette()
    return s.out()


def purple_2():
    s = Paint(5)
    s.ground(("#4a1640", "#1a0a24", "#06030c"), (320, 200), 430)
    a = math.radians(146)
    c = (330, 196)
    ember = ["#2a0428", "#6a0f4a", "#b8283c", "#f0601a", "#ff9a2a", "#ffc860", "#ffe9b0", "#ffffff"]
    fire(s, c, 108, a, 370, ember, 12, ball=False, n=260, conv=0.4, w=0.2, stretch=0.82, inner=0.7, outer=1.45)
    fire(s, c, 92, a, 250, VFIRE, 15, n=240, conv=0.6, w=0.22, stretch=0.62)
    embers(s, c, a, 380, 110, 50, ember)
    s.vignette()
    return s.out()


def purple_3():
    s = Paint(7)
    s.ground(PBG, (256, 256), 420)
    c = (256, 262)
    s.glow(c, 320, "#b050ff", 0.7)
    rnd = random.Random(4)
    for i in range(11):
        a = 2 * math.pi * i / 11 + rnd.uniform(-0.16, 0.16)
        p = polar(c, rnd.uniform(96, 130), a)
        r = rnd.uniform(44, 66)
        fire(s, p, r, a, r * 2.5, VFIRE, 200 + i, ball=False, n=70, conv=0.75, w=0.26, stretch=0.6, glow=0.5, wob=0.2)
    s.path(ball_outline(c, 136, 8, 0.10), "#8a36dc", filter=s.blur(16))
    s.path(ball_outline(c, 120, 9, 0.12), s.rad(c, 130, [(0, "#ffffff"), (0.35, "#f6dcff"), (0.65, "#d08aff"), (1, "#8a36dc")]), filter=s.warp(60, 0.018, None, 6, 3, 4))
    s.open(filter=s.warp(34, 0.02, None, 9, 0.5, 4))
    rays(s, c, 80, 70, 190, 22, VFIRE, 6, lo=0.55, hi=0.98, op=0.7)
    s.close()
    s.glow(c, 130, "#ffffff", 1.0, 0.6)
    for i in range(14):
        chip(s, polar(c, rnd.uniform(170, 245), rnd.uniform(0, 6.28)), rnd.uniform(5, 13), 210 + i, BASALT, "#e0a0ff")
    s.sparks(80, lambda r: polar(c, r.uniform(110, 250), r.uniform(0, 6.28)), VFIRE, 0.6, 1)
    s.vignette()
    return s.out()


def purple_4():
    s = Paint(9)
    s.ground(PBG, (256, 290), 420)
    a = math.radians(-90)
    c = (256, 312)
    fire(s, c, 128, a, 320, VFIRE, 24, n=340, conv=0.85, w=0.18, stretch=0.52, wob=0.14)
    rnd = random.Random(6)
    s.open(style="mix-blend-mode:screen")
    for i in range(34):
        an = rnd.uniform(0, 6.283)
        r0, r1 = rnd.uniform(200, 260), rnd.uniform(140, 165)
        pts = [polar(c, r0 + (r1 - r0) * t / 12, an + 0.5 * t / 12) for t in range(13)]
        s.path(taper(pts, rnd.uniform(2, 6), lambda t: t ** 0.8 * (1 - t) ** 0.2), ramp(VFIRE, rnd.uniform(0.5, 0.95)), opacity=0.85)
    s.close()
    s.sparks(60, lambda r: polar(c, r.uniform(140, 260), r.uniform(0, 6.28)), VFIRE, 0.6, 1)
    s.vignette()
    return s.out()


def purple_5():
    s = Paint(11)
    s.ground(PBG, (230, 290), 430)
    a = math.radians(-42)
    c = (214, 304)
    fire(s, c, 154, a, 330, VFIRE, 34, n=380, conv=0.6, w=0.16, stretch=0.50, wob=0.08)
    s.clipto(circle(c, 150, 60))
    for i, (p, q) in enumerate((((104, 250), (280, 222)), ((130, 380), (300, 372)), ((190, 190), (330, 310)))):
        bolt(s, p, q, 7, VFIRE[:6] + ["#ffffff"], 40 + i, 0.25, 4, 5, glow=0.7)
    s.close()
    embers(s, c, a, 360, 150, 60, VFIRE)
    s.vignette()
    return s.out()


# ---------------------------------------------------------------- ashlings

def ashling(s, c, R, lean=0.0, seed=1, pal=FIRE, mood="cute", look=(0, 0), L=2.5):
    a = math.radians(-90) + lean
    fire(s, c, R, a, R * L, pal, seed, n=190, conv=0.98, w=0.22, stretch=0.50 * L / 2.5, wob=0.12)
    s.path(ellipse_(add(c, (look[0] * R * 0.5, R * 0.16)), R * 0.72, R * 0.56, 40), ramp(pal, 0.92), filter=s.blur(round(R * 0.16, 1)), opacity=0.75)
    for sg in (-1, 1):
        e = add(c, ((sg * 0.34 + look[0]) * R, (0.10 + look[1]) * R))
        if mood == "cute":
            s.path(ellipse_(e, R * 0.185, R * 0.27, 30), "#ff8a1a", filter=s.blur(round(R * 0.05, 1)))
            s.path(ellipse_(e, R * 0.155, R * 0.235, 30), s.rad(add(e, (0, R * 0.1)), R * 0.3, [(0, "#6a1e08"), (0.6, "#2a0804"), (1, "#160302")]))
            s.path(circle(add(e, (-R * 0.045, -R * 0.095)), R * 0.062, 16), "#ffffff")
            s.path(circle(add(e, (R * 0.05, R * 0.09)), R * 0.03, 12), "#ffc880", opacity=0.9)
        else:
            eye = smooth([add(e, (-sg * 0.20 * R, 0.10 * R)) + (1,), add(e, (0, -0.10 * R)), add(e, (sg * 0.24 * R, -0.20 * R)) + (1,), add(e, (sg * 0.08 * R, 0.13 * R))], True, 2)
            s.path(eye, "#2a0604", filter=s.blur(round(R * 0.06, 1)))
            s.path(eye, "#1a0302")
            s.path(circle(add(e, (sg * R * 0.04, -R * 0.02)), R * 0.06, 14), "#fff0b0")
    m = add(c, ((look[0]) * R, (0.42 + look[1]) * R))
    if mood == "cute":
        s.path(taper(curve([add(m, (-0.10 * R, -0.02 * R)), add(m, (0, 0.05 * R)), add(m, (0.10 * R, -0.02 * R))], 2), R * 0.06), "#3a0c04")
    else:
        s.path(smooth([add(m, (-0.20 * R, -0.02 * R)) + (1,), add(m, (0, -0.05 * R)), add(m, (0.20 * R, -0.02 * R)) + (1,), add(m, (0, 0.15 * R))], True, 2), "#1a0302")


def pool(s, c, rx, ry, col="#ff8a2a", a=0.8):
    s.path(circle((0, 0), 1, 30), s.rad((0, 0), 1, [(0, "#ffd890", a), (0.35, col, a * 0.7), (1, col, 0)]), transform=f"translate({c[0]} {c[1]}) scale({rx} {ry})")


def ash_1():
    s = Paint(3)
    s.ground(FBG, (256, 280), 430)
    pool(s, (256, 436), 250, 50)
    ashling(s, (116, 330), 58, -0.16, 5, look=(0.10, 0))
    ashling(s, (400, 318), 60, 0.18, 9, look=(-0.10, 0))
    ashling(s, (256, 326), 92, 0.02, 14)
    s.sparks(60, lambda r: (r.uniform(30, 480), r.uniform(40, 440)), FIRE, 0.55, 1)
    s.vignette()
    return s.out()


def ash_2():
    s = Paint(5)
    s.ground(FBG, (256, 290), 430)
    pool(s, (256, 478), 220, 40)
    ashling(s, (256, 322), 144, 0.10, 24, look=(0.06, -0.02), L=2.3)
    s.sparks(60, lambda r: (r.uniform(30, 480), r.uniform(40, 440)), FIRE, 0.55, 1)
    s.vignette()
    return s.out()


def ash_3():
    s = Paint(7)
    s.ground(FBG, (320, 250), 430)
    for p, r, l, sd in (((118, 116), 46, math.radians(-32), 31), ((150, 396), 56, math.radians(-40), 33)):
        ashling(s, p, r, l, sd, mood="fierce", look=(0.14, 0.05), L=3.6)
    ashling(s, (334, 272), 100, math.radians(-44), 35, mood="fierce", look=(0.16, 0.08), L=3.4)
    s.streaks(10, lambda r: (r.uniform(20, 260), r.uniform(120, 480)), norm((1, 0.45)), (40, 110), FIRE, (2, 4), 0.4, 0.7)
    s.sparks(60, lambda r: (r.uniform(30, 480), r.uniform(40, 480)), FIRE, 0.55, 1)
    s.vignette()
    return s.out()


def ash_4():
    s = Paint(9)
    s.ground(("#541408", "#1c0708", "#060203"), (256, 290), 430)
    c, R = (256, 320), 128
    dark = ["#080203", "#200605", "#521008", "#a32609", "#e85a12", "#ffa030", "#ffd980", "#fff8e0"]
    fire(s, c, R, math.radians(-88), 320, dark, 44, n=330, conv=0.95, w=0.18, stretch=0.52, wob=0.14, ball=False, inner=0.2, outer=1.3)
    s.path(ball_outline(c, R * 0.84, 5, 0.06), s.rad(add(c, (0, 20)), R, [(0, "#1a0504"), (0.6, "#3a0c06"), (0.9, "#9a260a"), (1, "#e85a12")]), filter=s.blur(6))
    s.clipto(circle(c, R * 0.9, 50))
    s.path(circle(c, R, 40), s.rad(add(c, (0, 60)), R * 1.4, [(0, "#ffb040"), (1, "#c8380a", 0.2)]), filter=s.veins(0.013, 0.05, 12, 2, 14))
    s.close()
    for sg in (-1, 1):
        eye = smooth([(256 + sg * 18, 330, 1), (256 + sg * 44, 292), (256 + sg * 80, 280, 1), (256 + sg * 56, 336)], True, 2)
        s.path(eye, "#ff9a20", filter=s.blur(12))
        s.path(eye, "#fff2b8")
        s.glow((256 + sg * 48, 310), 74, "#ffb040", 0.9)
    pool(s, (256, 470), 230, 40)
    s.sparks(70, lambda r: (256 + r.gauss(0, 120), r.uniform(40, 470)), FIRE, 0.55, 1)
    s.vignette()
    return s.out()


def ash_5():
    s = Paint(11)
    s.ground(FBG, (256, 270), 430)
    for p, rx in (((150, 452), 120), ((364, 452), 110)):
        pool(s, p, rx, 26)
    for x0, y0, x1, y1, h in ((20, 440, 150, 400, 120), (214, 440, 356, 250, 110)):
        s.sparks(26, lambda r: (lambda t: (x0 + (x1 - x0) * t + r.gauss(0, 7), y0 + (y1 - y0) * t - h * math.sin(math.pi * t) * 0.8 + r.gauss(0, 7)))(r.random()), FIRE, 0.45, 0.9, (1.5, 2, 3))
    ashling(s, (156, 338), 92, 0.12, 54, look=(0.14, -0.04))
    ashling(s, (364, 226), 86, 0.26, 57, look=(-0.14, 0.08))
    s.sparks(50, lambda r: (r.uniform(30, 480), r.uniform(40, 480)), FIRE, 0.55, 1)
    s.vignette()
    return s.out()


# ---------------------------------------------------------------- arc lightning

def flare(s, c, r, pal, seed, n=9):
    s.glow(c, r * 2.2, pal[3], 0.9, 0.45)
    rnd = random.Random(seed)
    for i in range(n):
        a = 2 * math.pi * i / n + rnd.uniform(-0.25, 0.25)
        bolt(s, polar(c, r * 0.1, a), polar(c, r * rnd.uniform(0.8, 1.35), a), r * 0.10, pal, seed + i, 0.22, 1, 3, end=0.0, glow=0.6)
    s.path([polar(c, r * (0.62 if k % 2 == 0 else 0.15) * rnd.uniform(0.8, 1.15), math.pi / 7 * k + 0.2) for k in range(14)], "#ffffff", filter=s.blur(1.2))
    s.glow(c, r * 0.9, "#ffffff", 1.0, 0.5)


def arc_1():
    s = Paint(3)
    s.ground(ABG, (270, 220), 430)
    s.vignette()
    A, B, C = (54, 428), (262, 104), (456, 380)
    for p, q, w, sd in ((A, B, 15, 5), (B, C, 13, 8)):
        bolt(s, p, q, w * 0.75, ARC, sd, 0.17, 6, 6, reach=0.3, end=0.9)
        bolt(s, p, q, w * 0.35, ARC, sd + 30, 0.25, 2, 6, reach=0.2, end=0.9, glow=0.5)
    flare(s, B, 74, ARC, 11)
    flare(s, C, 60, ARC, 31)
    flare(s, A, 40, ARC, 51)
    s.sparks(70, lambda r: (r.uniform(20, 490), r.uniform(20, 490)), ARC, 0.6, 1)
    return s.out()


def arc_2():
    s = Paint(5)
    s.ground(ABG, (290, 220), 430)
    s.vignette()
    bolt(s, (-10, 500), (300, 214), 17, ARC, 14, 0.14, 7, 6, reach=0.45, end=0.8)
    bolt(s, (300, 214), (500, 60), 13, ARC, 18, 0.16, 5, 6, reach=0.4, end=0.2)
    bolt(s, (300, 214), (500, 330), 9, ARC, 22, 0.18, 4, 6, reach=0.4, end=0.1)
    flare(s, (300, 214), 66, ARC, 61)
    s.sparks(70, lambda r: (r.uniform(20, 490), r.uniform(20, 490)), ARC, 0.6, 1)
    return s.out()


def arc_3():
    s = Paint(7)
    s.ground(ABG, (256, 256), 430)
    s.vignette()
    L, R = (72, 300), (440, 212)
    s.glow((256, 256), 260, "#4068f4", 0.5)
    for i, (h, w) in enumerate(((-150, 9), (-70, 15), (30, 8), (120, 10), (-210, 5))):
        a = [add(lerp(L, R, t), (0, h * 4 * t * (1 - t))) for t in (0, 0.22 + 0.02 * i, (0.44, 0.55, 0.40, 0.58, 0.52)[i], 0.74 + 0.02 * i, 1)]
        for k in range(4):
            bolt(s, a[k], a[k + 1], w * 0.72, ARC, 70 + i * 5 + k, 0.16, 2, 5, reach=0.4, end=1.0, glow=0.8)
    for c, r in ((L, 46), (R, 46)):
        s.path(circle(c, r, 40), "#4068f4", filter=s.blur(14))
        s.path(circle(c, r * 0.8, 40), s.rad(add(c, (-8, -10)), r, [(0, "#ffffff"), (0.4, "#d6e8ff"), (0.8, "#86b4ff"), (1, "#4068f4")]))
        flare(s, c, 50, ARC, int(c[0]))
    s.sparks(70, lambda r: (r.uniform(20, 490), r.uniform(20, 490)), ARC, 0.6, 1)
    return s.out()


def arc_4():
    s = Paint(9)
    s.ground(ABG, (256, 256), 420)
    s.vignette()
    c = (256, 256)
    s.glow(c, 280, "#4068f4", 0.7)
    rnd = random.Random(7)
    for i in range(9):
        a = 2 * math.pi * i / 9 + rnd.uniform(-0.2, 0.2)
        bolt(s, polar(c, 60, a), polar(c, rnd.uniform(190, 250), a + rnd.uniform(-0.3, 0.3)), rnd.uniform(6, 10), ARC, 90 + i, 0.2, 4, 5, reach=0.4, end=0.1)
    s.path(circle(c, 92, 60), "#4068f4", filter=s.blur(18))
    s.path(circle(c, 80, 60), s.rad((240, 238), 92, [(0, "#ffffff"), (0.3, "#d6e8ff"), (0.62, "#6a98ff"), (0.9, "#2444c8"), (1, "#86b4ff")]))
    s.clipto(circle(c, 80, 60))
    for i in range(6):
        a = rnd.uniform(0, 6.28)
        bolt(s, polar(c, 84, a), polar(c, 84, a + rnd.uniform(1.8, 3.2)), 5, ARC, 110 + i, 0.2, 3, 5, reach=0.4, end=0.9, glow=0.6)
    s.close()
    s.sparks(70, lambda r: polar(c, r.uniform(90, 250), r.uniform(0, 6.28)), ARC, 0.6, 1)
    return s.out()


def arc_5():
    s = Paint(11)
    s.ground(ABG, (256, 300), 430)
    s.vignette()
    pts = [(40, 452), (214, 400), (354, 316), (452, 220)]
    for (x, y), r in zip(pts, (90, 110, 90, 66)):
        pool(s, (x, y + 14), r, r * 0.26, "#4068f4", 0.9)
    for i in range(3):
        p, q = pts[i], pts[i + 1]
        top = add(lerp(p, q, 0.5), (0, -150 + 26 * i))
        arch = [lerp(lerp(p, top, t / 5), lerp(top, q, t / 5), t / 5) for t in range(6)]
        for k in range(5):
            bolt(s, arch[k], arch[k + 1], 12 - 2.4 * i, ARC, 130 + i * 10 + k, 0.17, 2, 4, reach=0.9, end=1.0)
    for i, (p, r) in enumerate(zip(pts, (46, 62, 50, 36))):
        flare(s, p, r, ARC, 170 + i * 12)
    s.sparks(70, lambda r: (r.uniform(20, 490), r.uniform(60, 490)), ARC, 0.6, 1)
    return s.out()


# ---------------------------------------------------------------- storm strike

def clouds(s, y, h, seed, lit_=(256, 100), pal=STORM, n=34, spread=300):
    rnd = random.Random(seed)
    puffs = []
    for _ in range(n):
        x = 256 + rnd.uniform(-spread, spread)
        puffs.append((x, y + rnd.uniform(-h, h) * (1 - 0.5 * abs(x - 256) / spread), rnd.uniform(44, 92)))
    puffs.sort(key=lambda p: p[1])
    s.open(filter=s.warp(46, 0.014, None, seed, 1.2, 5))
    for x, yy, r in puffs:
        k = clamp(1 - length(sub((x, yy + r * 0.4), lit_)) / 250)
        s.path(circle((x, yy), r, 28), s.rad((x + (lit_[0] - x) * 0.15, yy + r * 0.45), r * 1.3, [(0, ramp(pal, 0.20 + 0.60 * k)), (0.5, ramp(pal, 0.14 + 0.30 * k)), (1, ramp(pal, 0.07 + 0.05 * k))]), opacity=0.92)
    s.close()
    s.glow(lit_, 190, pal[4], 0.75, 0.4)


SROCK = ["#05040c", "#12101f", "#232038", "#3a3556", "#5b5580", "#8c86b4", "#c9c4ea"]
SLAVA = ["#05030f", "#180c48", "#3a1e9c", "#6a42f0", "#8a6cff", "#b8a8ff", "#e8e2ff", "#ffffff"]


def ridge(seed, y, hit, amp=7, bowl=20):
    rnd = random.Random(seed)
    return [(x, y + rnd.uniform(-amp, amp) + bowl * math.exp(-((x - hit) / 46) ** 2) - bowl * 0.8 * math.exp(-((abs(x - hit) - 84) / 26) ** 2)) for x in range(-18, 540, 14)]


def storm_1():
    s = Paint(3)
    s.ground(SBG, (256, 300), 430)
    hit = (262, 428)
    clouds(s, 56, 50, 5, (250, 96))
    terrain(s, ridge(4, 428, 262), SROCK, hit, 21, 230, SLAVA, rim="#b8a8ff")
    s.vignette()
    bolt(s, (240, 20), hit, 20, STORM, 8, 0.12, 8, 6, reach=0.34, end=0.8)
    clouds(s, 18, 22, 25, (240, 66), n=24)
    for i, (dx, dy) in enumerate(((-150, 26), (150, 30), (-90, 62), (96, 66), (-210, 6), (214, 12))):
        bolt(s, hit, add(hit, (dx, dy)), 7, STORM, 200 + i, 0.2, 2, 5, end=0.1, glow=0.7)
    flare(s, hit, 62, STORM, 210)
    for i in range(8):
        chip(s, (262 + (-1) ** i * (50 + i * 18), 380 - (i * 41) % 90), 6 + (i * 3) % 9, 220 + i, SROCK, "#b8a8ff")
    s.sparks(60, lambda r: (262 + r.gauss(0, 100), 420 - abs(r.gauss(0, 100))), STORM, 0.6, 1)
    return s.out()


def storm_2():
    s = Paint(5)
    s.ground(SBG, (256, 256), 430)
    s.vignette()
    s.glow((256, 260), 290, "#6a42f0", 0.6)
    bolt(s, (150, -20), (212, 530), 13, STORM, 33, 0.12, 5, 6, reach=0.3, end=0.8)
    bolt(s, (392, -20), (320, 530), 12, STORM, 37, 0.12, 5, 6, reach=0.3, end=0.8)
    bolt(s, (262, -30), (262, 540), 34, STORM, 35, 0.11, 9, 6, reach=0.36, end=0.95)
    s.sparks(90, lambda r: (256 + r.gauss(0, 120), r.uniform(10, 500)), STORM, 0.6, 1)
    return s.out()


def storm_3():
    s = Paint(7)
    s.ground(SBG, (256, 256), 430)
    c = (256, 262)
    rk = [(-20, -20), (532, -20), (532, 532), (-20, 532)]
    s.open(filter=s.relief(0.013, 24, -110, 44, 9, 1.4, 0.08))
    s.path(rk, s.rad(c, 330, [(0, SROCK[4]), (0.4, SROCK[3]), (1, SROCK[1])]))
    s.close()
    s.path(rk, s.rad(c, 330, [(0, "#000000", 0), (0.5, "#04030c", 0.5), (1, "#04030c", 0.92)]))
    s.path(rk, s.rad(c, 230, [(0, SLAVA[7]), (0.4, SLAVA[5]), (0.8, SLAVA[3], 0.7), (1, SLAVA[2], 0)]), filter=s.veins(0.013, 0.05, 14, 2, 14))
    s.glow(c, 250, "#6a42f0", 0.9, 0.5)
    s.vignette()
    rnd = random.Random(3)
    for i in range(10):
        a = 2 * math.pi * i / 10 + rnd.uniform(-0.2, 0.2)
        bolt(s, c, polar(c, rnd.uniform(160, 250), a), rnd.uniform(9, 17), STORM, 240 + i, 0.2, 4, 5, reach=0.42, end=0.05)
    flare(s, c, 92, STORM, 260, 11)
    return s.out()


def storm_4():
    s = Paint(9)
    s.ground(SBG, (256, 160), 430)
    s.vignette()
    eye = (270, 130)
    rnd = random.Random(12)
    s.open(filter=s.warp(40, 0.014, None, 8, 1.5, 5))
    for i in range(150):
        r = 250 * (1 - i / 170) + rnd.uniform(-12, 12)
        a = rnd.uniform(0, 6.283)
        pts = [(eye[0] + math.cos(a + t * 0.07) * r * 1.3, eye[1] + math.sin(a + t * 0.07) * r * 0.62) for t in range(16)]
        k = clamp(1 - r / 250)
        s.path(taper(pts, rnd.uniform(18, 46)), ramp(STORM, 0.08 + 0.55 * k ** 1.2 + rnd.uniform(-0.04, 0.05)), opacity=0.75)
    s.close()
    s.glow(eye, 170, "#d0c4ff", 1.0, 0.45)
    s.path("M0 250H512V512H0Z", s.lin((0, 250), (0, 420), [(0, "#04030f", 0), (1, "#04030f", 0.9)]))
    bolt(s, eye, (196, 520), 22, STORM, 41, 0.13, 8, 6, reach=0.34, end=0.8, start=0.15)
    bolt(s, eye, (420, 420), 9, STORM, 47, 0.18, 3, 6, reach=0.3, end=0.1, start=0.2)
    s.glow(eye, 84, "#ffffff", 1.0, 0.4)
    s.sparks(50, lambda r: (r.uniform(40, 470), r.uniform(200, 500)), STORM, 0.6, 1)
    return s.out()


def storm_5():
    s = Paint(11)
    s.ground(SBG, (256, 300), 430)
    A, B = (168, 400), (404, 356)
    clouds(s, 24, 36, 15, (190, 50), n=26)
    terrain(s, ridge(8, 404, 168), SROCK, A, 24, 260, SLAVA, rim="#b8a8ff")
    s.vignette()
    bolt(s, (190, -10), A, 20, STORM, 53, 0.11, 6, 6, reach=0.3, end=0.85)
    clouds(s, -4, 18, 27, (190, 40), n=24)
    top = (296, 226)
    arch = [lerp(lerp(A, top, t / 4), lerp(top, B, t / 4), t / 4) for t in range(5)]
    for k in range(4):
        bolt(s, arch[k], arch[k + 1], 13, STORM, 60 + k, 0.17, 2, 5, reach=0.7, end=1.0)
    flare(s, A, 70, STORM, 270)
    flare(s, B, 54, STORM, 290)
    s.sparks(60, lambda r: (r.uniform(60, 480), r.uniform(150, 420)), STORM, 0.6, 1)
    return s.out()


# ---------------------------------------------------------------- earth spike

EBGR = ("#4a3018", "#1c1109", "#070403")
AMBER = ["#120602", "#4a1c06", "#a0480c", "#e07a18", "#f2a038", "#ffc468", "#ffe6b0", "#ffffff"]


def stone(s, base, tip, w, seed=1, pal=STONE, light=-1, glow=0.5, veins=0.6, hot=None):
    """Rock thorn: broken edges, two lit planes, chipped facets, amber light from the crack below."""
    rnd = random.Random(seed)
    d = norm(sub(tip, base))
    n = perp(d)
    H = length(sub(tip, base))
    P = lambda u, v: add(base, add(mul(d, u * H), mul(n, v * w)))
    side = 1 if n[0] * light > 0 or (abs(n[0]) < 0.2 and n[1] < 0) else -1
    def edge(sg):
        us = [0, 0.14, 0.30, 0.46, 0.60, 0.74, 0.87, 1.0]
        out = []
        for i, u in enumerate(us):
            v = 0.5 * (1 - u ** 1.25) * (1 if i in (0, 7) else rnd.uniform(0.86, 1.14))
            out.append(P(u, sg * v))
            if 0 < i < 7:
                out.append(P(u + 0.025, sg * v * rnd.uniform(0.80, 0.94)))
        return out
    L, R = edge(-1), edge(1)
    rid = [P(u, side * (-0.10 + rnd.uniform(-0.05, 0.05)) * (1 - u)) for u in (0, 0.2, 0.42, 0.62, 0.82)] + [tip]
    lit, shade = (L, R) if side > 0 else (R, L)
    o = L + R[::-1][1:]
    dd = pd(o)
    s.path(o, "#000000", filter=s.blur(round(w * 0.12, 1)), opacity=0.6, transform=f"translate({w * 0.06:.1f} {w * 0.06:.1f})")
    s.open(clip_path=s.clip(dd))
    az = math.degrees(math.atan2(-0.8, 0.6 * light))
    s.open(filter=s.relief(0.016 * (150 / max(w, 60)) ** 0.5, 15 * (w / 110) ** 0.5, round(az), 48, seed, 1.5, 0.06))
    s.path(o, ramp(pal, 0.4))
    s.path(lit + rid[::-1], s.lin(base, tip, [(0, ramp(pal, 0.46)), (0.6, ramp(pal, 0.68)), (1, ramp(pal, 0.92))]))
    s.path(shade + rid[::-1], s.lin(base, tip, [(0, ramp(pal, 0.14)), (0.6, ramp(pal, 0.28)), (1, ramp(pal, 0.48))]))
    for i in range(1, 5):
        a, b = rid[i], rid[i + 1]
        m = lit[min(i * 2 + rnd.choice((0, 1)), len(lit) - 2)]
        s.path([a, b, lerp(a, m, 0.9)], ramp(pal, 0.82 if i % 2 else 0.50), opacity=0.55)
        m = shade[min(i * 2 + rnd.choice((0, 1)), len(shade) - 2)]
        s.path([a, b, lerp(a, m, 0.9)], ramp(pal, 0.36 if i % 2 else 0.12), opacity=0.6)
    s.close()
    for i in range(3):
        u = rnd.uniform(0.12, 0.6)
        p = bolt_path(P(u, rnd.uniform(-0.3, 0.3)), P(u + rnd.uniform(0.12, 0.28), rnd.uniform(-0.25, 0.25)), rnd, 0.2, 3)
        s.path(taper(p, w * 0.045), "#060302", opacity=0.9)
        s.path(taper([add(q, (1.4, 1.4)) for q in p], w * 0.016), ramp(pal, 0.9), opacity=0.5)
    h = hot or base
    if veins:
        s.path(o, s.rad(h, H * 0.75, [(0, AMBER[6]), (0.4, AMBER[4], 0.9), (1, AMBER[3], 0)]), filter=s.veins(0.013, 0.045, seed + 5, 2, 14), opacity=veins)
    s.path(o, s.rad(h, H * 0.7, [(0, AMBER[4], glow), (0.5, AMBER[3], glow * 0.45), (1, AMBER[2], 0)]), style="mix-blend-mode:screen")
    s.path(pd(lit, False), "none", stroke=s.lin(base, tip, [(0, "#ffd9a0", 0.2), (1, "#fff2dc")]), stroke_width=f"{max(3, w * 0.07):.1f}", filter=s.blur(round(max(0.8, w * 0.018), 1)), opacity=0.8)
    s.close()


def dust(s, c, rx, ry, seed, col="#b98a58", a=0.7):
    g = lambda k: s.rad((0, 0), 1, [(0, col, a * k), (0.55, col, a * 0.5 * k), (1, col, 0)])
    s.path(circle((0, 0), 1, 40), g(0.5), transform=f"translate({c[0]} {c[1]}) scale({rx} {ry})")
    s.open(filter=s.mottle(0.012, 0.018, seed, 4.5, 0.45, 5, 2))
    s.path(circle((0, 0), 1, 40), g(1.1), transform=f"translate({c[0]} {c[1]}) scale({rx * 1.1} {ry * 1.3})")
    s.close()


def rubble(s, items, seed, light=-40):
    for i, (x, y, r) in enumerate(items):
        chip(s, (x, y), r, seed + i, STONE, "#ffb050", light)


def heap(s, items, seed):
    for i, (x, y, r) in enumerate(items):
        rock(s, (x, y), r, seed + i, STONE, -60, (0.0, 1.0), 0.16, False, facets=12, rim="#ffc468")


def earth_1():
    s = Paint(3)
    s.ground(EBGR, (270, 260), 430)
    hit = (170, 430)
    s.glow(hit, 300, "#e07a18", 0.6)
    dust(s, (180, 380), 200, 110, 5)
    stone(s, (128, 470), (58, 270), 60, 31)
    stone(s, (264, 480), (368, 324), 64, 32)
    stone(s, (160, 490), (440, 46), 150, 33)
    terrain(s, ridge(5, 424, 190, 8, 14), STONE, (196, 430), 23, 260, AMBER, rim="#ffc468")
    heap(s, ((96, 430, 22), (136, 440, 16), (268, 424, 26), (306, 436, 17), (340, 428, 13)), 400)
    dust(s, (200, 440), 190, 34, 8, a=0.4)
    rubble(s, ((92, 190, 16), (212, 120, 13), (300, 66, 9), (420, 220, 18), (462, 300, 11), (360, 400, 13), (52, 330, 10), (150, 250, 9), (474, 130, 8)), 300)
    s.sparks(60, lambda r: (200 + r.gauss(0, 120), 420 - abs(r.gauss(0, 140))), AMBER, 0.5, 0.95)
    s.vignette()
    return s.out()


def earth_2():
    s = Paint(5)
    s.ground(EBGR, (256, 300), 430)
    s.glow((256, 420), 300, "#e07a18", 0.65)
    for b, t, w, sd in (((130, 470), (46, 170), 84, 41), ((386, 470), (470, 190), 84, 42), ((190, 476), (150, 92), 92, 43), ((334, 476), (386, 110), 88, 44)):
        stone(s, b, t, w, sd, ["#050303", "#15100d", "#2a2019", "#45352a", "#68523f", "#93775a", "#c4a780"])
    stone(s, (256, 500), (272, 20), 140, 45)
    for b, t, w, sd in (((150, 506), (96, 320), 70, 46), ((372, 506), (420, 330), 66, 47), ((222, 510), (200, 384), 52, 48), ((306, 510), (330, 392), 50, 49)):
        stone(s, b, t, w, sd)
    terrain(s, ridge(15, 452, 256, 8, 6), STONE, (256, 460), 27, 280, AMBER, rim="#ffc468")
    heap(s, ((72, 454, 18), (182, 456, 20), (212, 462, 13), (330, 456, 21), (364, 462, 14), (440, 452, 17)), 420)
    dust(s, (256, 462), 250, 30, 8, a=0.4)
    rubble(s, ((76, 110, 12), (110, 60, 8), (430, 70, 13), (462, 130, 8), (224, 60, 7), (336, 52, 9)), 320)
    s.sparks(60, lambda r: (256 + r.gauss(0, 140), 440 - abs(r.gauss(0, 160))), AMBER, 0.5, 0.95)
    s.vignette()
    return s.out()


def earth_3():
    s = Paint(7)
    s.ground(EBGR, (256, 260), 430)
    top = ridge(9, 400, 256, 8, 26)
    s.glow((256, 400), 330, "#e07a18", 0.8)
    rays(s, (256, 410), 36, 120, 320, 22, AMBER, 5, math.radians(-165), math.radians(-15), 0.35, 0.75, 4, op=0.4)
    stone(s, (256, 440), (256, 14), 168, 51, glow=0.8, veins=0.9)
    terrain(s, top, STONE, (256, 404), 33, 270, AMBER, rim="#ffc468", vein=0.08)
    for i, (x, l, r) in enumerate(((150, -34, 36), (196, -20, 30), (318, 22, 32), (366, 36, 38))):
        rock(s, (x, 396), r, 60 + i, STONE, -60, (0.0, 1.0), 0.16, False, facets=12, rim="#ffc468")
    dust(s, (256, 420), 250, 44, 8, a=0.6)
    rubble(s, ((110, 250, 18), (74, 320, 11), (150, 170, 10), (398, 240, 17), (436, 320, 12), (364, 150, 11), (330, 90, 7), (180, 80, 7)), 340)
    s.sparks(70, lambda r: (256 + r.gauss(0, 120), 400 - abs(r.gauss(0, 150))), AMBER, 0.5, 0.95)
    s.vignette()
    return s.out()


def earth_4():
    s = Paint(9)
    s.ground(EBGR, (200, 250), 430)
    s.glow((410, 430), 300, "#e07a18", 0.6)
    stone(s, (620, 560), (48, 70), 250, 63, light=-1, glow=0.6, veins=0.7, hot=(500, 480))
    stone(s, (470, 560), (250, 360), 90, 64)
    stone(s, (590, 330), (420, 112), 84, 65)
    dust(s, (430, 490), 190, 60, 8, a=0.4)
    rubble(s, ((64, 190, 17), (140, 60, 11), (40, 300, 10), (122, 330, 20), (200, 420, 14), (260, 90, 13), (90, 420, 8), (330, 50, 8)), 360)
    s.streaks(9, lambda r: (r.uniform(60, 260), r.uniform(60, 420)), norm((-1, -0.85)), (30, 80), AMBER, (2, 4), 0.5, 0.9)
    s.sparks(50, lambda r: (r.uniform(30, 480), r.uniform(30, 480)), AMBER, 0.5, 0.95)
    s.vignette()
    return s.out()


def earth_5():
    s = Paint(11)
    s.ground(EBGR, (300, 260), 430)
    crack = [(-10, 492), (80, 452), (150, 470), (226, 436), (300, 428)]
    s.glow((330, 390), 290, "#e07a18", 0.7)
    dust(s, (340, 330), 200, 130, 5, a=0.6)
    stone(s, (300, 440), (476, 34), 132, 71, glow=0.75, veins=0.8)
    stone(s, (250, 438), (236, 270), 56, 72)
    stone(s, (376, 446), (474, 300), 60, 73)
    terrain(s, ridge(19, 412, 320, 7, 12), STONE, (330, 420), 43, 250, AMBER, rim="#ffc468", vein=0.05)
    rnd = random.Random(4)
    p = []
    for i in range(len(crack) - 1):
        p += bolt_path(crack[i], crack[i + 1], rnd, 0.16, 3)[:-1]
    s.path(taper(p, 44, lambda t: 0.15 + 0.85 * t), "#e07a18", filter=s.blur(9), opacity=0.9)
    s.path(taper(p, 30, lambda t: 0.12 + 0.88 * t), "#1a0802")
    s.path(taper(p, 15, lambda t: 0.10 + 0.9 * t), "#ffc468")
    s.path(taper(p, 5, lambda t: 0.10 + 0.9 * t), "#ffffff")
    heap(s, ((226, 436, 17), (276, 424, 15), (340, 428, 20), (398, 428, 17), (432, 422, 12)), 440)
    dust(s, (330, 426), 160, 28, 8, a=0.35)
    rubble(s, ((250, 190, 15), (320, 110, 11), (190, 260, 10), (470, 210, 13), (160, 350, 12), (400, 60, 8), (80, 390, 8)), 380)
    s.sparks(60, lambda r: (330 + r.gauss(0, 110), 400 - abs(r.gauss(0, 150))), AMBER, 0.5, 0.95)
    s.vignette()
    return s.out()


SETS = {"purple_fireball": [purple_1, purple_2, purple_3, purple_4, purple_5], "ashlings": [ash_1, ash_2, ash_3, ash_4, ash_5], "arc_lightning": [arc_1, arc_2, arc_3, arc_4, arc_5],
        "storm_strike": [storm_1, storm_2, storm_3, storm_4, storm_5], "earth_spike": [earth_1, earth_2, earth_3, earth_4, earth_5]}
