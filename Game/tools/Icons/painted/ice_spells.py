from kit import *

IBG = ("#0f3f66", "#071a30", "#020812")
TBG = ("#0b4a4c", "#05201f", "#020a0c")
DIAMOND = ["#0a1230", "#23407c", "#4a7fc0", "#86bdea", "#bfe4fb", "#e9f8ff", "#ffffff"]
DEEP = ["#01050c", "#051b38", "#0b3a6c", "#1a68ac", "#4aa6e4", "#a0dcff", "#ffffff"]


def mist(s, c, rx, ry, col, seed, a=0.7, f=0.012):
    g = lambda k: s.rad((0, 0), 1, [(0, col, a * k), (0.5, col, a * 0.55 * k), (1, col, 0)])
    s.path(circle((0, 0), 1, 40), g(0.45), transform=f"translate({c[0]} {c[1]}) scale({rx} {ry})")
    s.open(filter=s.mottle(f, f * 1.8, seed, 4.0, 0.44, 5, 1.5))
    s.path(circle((0, 0), 1, 40), g(1.0), transform=f"translate({c[0]} {c[1]}) scale({rx * 1.05} {ry * 1.25})")
    s.close()


def frost(s, n, box, seed=0, sizes=(1, 1.5, 2, 3)):
    s.sparks(n, lambda r: (r.uniform(box[0], box[2]), r.uniform(box[1], box[3])), ICE, 0.65, 1, sizes)


def cluster(s, spikes, pal=ICE, seed=1, glow=0.3, back=0.0, fade=0.30, shoulder=None):
    s.open(filter=painted(s, seed % 90 + 2))
    for i, (b, t, w) in enumerate(sorted(spikes, key=lambda e: e[0][1])):
        spike(s, b, t, w * 1.25, pal, seed + i, back=back, glow=glow, fade=fade)
    s.close()


# ---------------------------------------------------------------- frost rift

def rift_rows(s, path, heights, widths, lean, count, seed, w=0.30, pal=ICE, persp=0.45, across=(1, 0)):
    rnd = random.Random(seed)
    out = []
    m = len(path)
    for i, p in enumerate(path):
        n = count[i]
        for j in range(n):
            o = (j - (n - 1) / 2) / max(1, (n - 1) / 2) if n > 1 else 0
            h = heights[i] * (1 - 0.35 * abs(o)) * rnd.uniform(0.75, 1.15)
            b = add(p, (across[0] * o * widths[i] + rnd.uniform(-6, 6), across[1] * o * widths[i] + rnd.uniform(-5, 5)))
            l = (lean[0] + o * 0.38 + rnd.uniform(-0.10, 0.10), lean[1])
            out.append((b, add(b, mul(norm(l), h)), h * w * rnd.uniform(0.85, 1.2)))
    cluster(s, out, pal, seed, glow=0.28)


def rift_1():
    s = Paint(3)
    s.ground(IBG, (340, 230), 430)
    P = [lerp((66, 452), (392, 330), (i / 6) ** 0.9) for i in range(7)]
    mist(s, (300, 380), 260, 90, "#7fd0ff", 4, 0.8)
    rift_rows(s, P, [52, 78, 108, 144, 186, 236, 290], [10, 22, 34, 46, 58, 70, 80], (0.42, -1), [1, 2, 2, 3, 3, 4, 4], 11, 0.27, across=(0.62, 0.55))
    mist(s, (250, 440), 280, 60, "#a8e2ff", 9, 0.75, 0.016)
    s.streaks(9, lambda r: (r.uniform(40, 330), r.uniform(180, 400)), norm((1, -0.5)), (30, 80), ICE, (2, 4), 0.5, 0.9)
    frost(s, 60, (60, 60, 490, 460))
    s.vignette()
    return s.out()


def rift_2():
    s = Paint(5)
    s.ground(IBG, (256, 190), 420)
    s.glow((256, 110), 190, "#8ad8ff", 0.5)
    P = [(256, 150 + 300 * (i / 5) ** 1.5) for i in range(6)]
    rift_rows(s, P, [46, 74, 112, 162, 226, 300], [12, 40, 78, 122, 172, 214], (0.0, -1), [2, 3, 4, 4, 5, 5], 24, 0.28)
    mist(s, (256, 470), 300, 70, "#a8e2ff", 9, 0.8, 0.014)
    frost(s, 70, (20, 60, 490, 480))
    s.vignette()
    return s.out()


def rift_3():
    s = Paint(7)
    s.ground(IBG, (370, 250), 430)
    s.glow((400, 250), 260, "#49b4f4", 0.4)
    rnd = random.Random(6)
    back, front = [], []
    for i in range(11):
        t = i / 10
        b = (34 + 400 * t ** 0.85, 430 - 10 * math.sin(t * 3))
        h = 60 + 420 * t ** 1.5
        ln = norm((0.16 + 0.62 * t, -1))
        (front if i % 2 else back).append((b, add(b, mul(ln, h * rnd.uniform(0.88, 1.05))), 26 + 72 * t))
    cluster(s, back, DEEP, 30, glow=0.3, back=-0.06)
    cluster(s, front, ICE, 40, glow=0.4)
    cluster(s, [((x, 448), (x + dx, 448 - h), w) for x, dx, h, w in ((80, 16, 62, 26), (166, 36, 96, 36), (262, 60, 138, 48), (362, 96, 180, 60), (446, 110, 160, 58))], ICE, 50, glow=0.2)
    mist(s, (270, 455), 300, 52, "#b8e8ff", 9, 0.85, 0.016)
    s.streaks(10, lambda r: (r.uniform(40, 300), r.uniform(120, 360)), norm((1, -0.25)), (40, 100), ICE, (2, 4.5), 0.5, 0.9)
    frost(s, 60, (100, 40, 500, 440))
    s.vignette()
    return s.out()


def rift_4():
    s = Paint(9)
    s.ground(IBG, (256, 230), 430)
    s.glow((262, 300), 280, "#49b4f4", 0.55)
    cluster(s, [((160, 470), (44, 120), 78), ((362, 470), (474, 140), 78), ((216, 450), (166, 56), 84), ((336, 450), (396, 90), 70)], DEEP, 61, glow=0.35)
    cluster(s, [((262, 520), (292, 10), 138)], ICE, 63, glow=0.6, fade=0.2)
    cluster(s, [((184, 516), (106, 214), 80), ((372, 516), (430, 238), 78), ((98, 516), (18, 300), 54), ((450, 516), (506, 330), 52), ((238, 524), (204, 330), 58), ((318, 524), (354, 350), 54), ((146, 524), (92, 380), 40), ((414, 524), (452, 392), 40)], ICE, 70, glow=0.35, fade=0.2)
    mist(s, (256, 500), 300, 70, "#b8e8ff", 9, 0.85, 0.016)
    frost(s, 60, (30, 30, 480, 440))
    s.vignette()
    return s.out()


def rift_5():
    s = Paint(11)
    s.ground(IBG, (300, 230), 430)
    s.glow((60, 470), 260, "#8ad8ff", 0.5)
    o = (6, 500)
    mist(s, (230, 400), 300, 170, "#7fd0ff", 9, 0.6, 0.012)
    rnd = random.Random(15)
    sp = []
    for r, n, h, w in ((110, 2, 62, 24), (190, 4, 96, 32), (280, 5, 140, 42), (380, 6, 196, 54), (476, 6, 236, 62)):
        for i in range(n):
            a = math.radians(-56 + 52 * (i + 0.5 + rnd.uniform(-0.2, 0.2)) / n)
            b = add(o, (math.cos(a) * r, math.sin(a) * r * 0.80))
            k = rnd.uniform(0.8, 1.12)
            sp.append((b, add(b, (math.cos(a) * h * k * 0.62, -h * k)), w))
    cluster(s, sp, ICE, 80, glow=0.3)
    s.streaks(12, lambda r: (r.uniform(40, 260), r.uniform(230, 470)), norm((1, -0.6)), (30, 90), ICE, (2, 4), 0.6, 0.95)
    frost(s, 70, (40, 30, 480, 480))
    s.vignette()
    return s.out()


# ---------------------------------------------------------------- frost nova

def ring(s, c, rx, ry, n, h, w, out, seed, up=1.0, pal=ICE, jit=0.2, front=None, **kw):
    rnd = random.Random(seed)
    sp = []
    for i in range(n):
        a = 2 * math.pi * (i + rnd.uniform(-0.22, 0.22)) / n + 0.13
        if front is not None and (math.sin(a) > 0) != front:
            continue
        b = add(c, (math.cos(a) * rx, math.sin(a) * ry))
        k = (0.78 + 0.28 * math.sin(a)) * rnd.uniform(1 - jit, 1 + jit)
        sp.append((b, add(b, (math.cos(a) * out * h * k, (-up + math.sin(a) * out * 0.5) * h * k)), w * k))
    cluster(s, sp, pal, seed, **kw)


def nova_1():
    s = Paint(13)
    s.ground(IBG, (256, 280), 420)
    c = (256, 316)
    s.path(circle((0, 0), 1, 40), s.rad((0, 0), 1, [(0, "#eafaff", 0.95), (0.35, "#7fd4ff", 0.7), (1, "#1d6fb0", 0)]), transform=f"translate({c[0]} {c[1]}) scale(230 110)")
    ring(s, c, 168, 72, 18, 150, 44, 0.75, 5, front=False, glow=0.3)
    mist(s, (256, 316), 190, 80, "#c8f0ff", 5, 0.9)
    rays(s, (256, 310), 30, 60, 150, 12, ICE, 4, math.radians(-170), math.radians(-10), 0.6, 0.9, 2, op=0.5)
    ring(s, c, 168, 72, 18, 150, 46, 0.85, 5, front=True, glow=0.35)
    frost(s, 80, (30, 40, 480, 470))
    s.vignette()
    return s.out()


def nova_2():
    s = Paint(15)
    s.ground(IBG, (256, 256), 400)
    c = (256, 256)
    s.glow(c, 270, "#49b4f4", 0.6)
    rnd = random.Random(8)
    s.open(filter=painted(s, 7))
    for layer, (n, r0, r1, w, pal) in enumerate(((13, 60, 240, 50, DEEP), (11, 46, 196, 46, ICE), (9, 30, 120, 36, ICE))):
        for i in range(n):
            a = 2 * math.pi * (i + 0.5 * layer + rnd.uniform(-0.18, 0.18)) / n
            spike(s, polar(c, r0 * 0.5, a), polar(c, r1 * rnd.uniform(0.82, 1.08), a + rnd.uniform(-0.08, 0.08)), w * rnd.uniform(1.05, 1.4), pal, 100 + layer * 20 + i, glow=0.28)
    s.close()
    s.glow(c, 120, "#eafaff", 1.0, 0.5)
    s.path(ball_outline(c, 30, 4, 0.2), "#ffffff", filter=s.blur(6))
    frost(s, 70, (20, 20, 490, 490))
    s.vignette()
    return s.out()


def nova_3():
    s = Paint(17)
    s.ground(IBG, (256, 330), 430)
    c = (256, 470)
    s.glow((256, 440), 330, "#6cc8ff", 0.7)
    rnd = random.Random(12)
    s.open(filter=painted(s, 9))
    for layer, (n, r0, r1, w, pal, b) in enumerate(((11, 90, 420, 74, DEEP, -0.05), (9, 70, 330, 70, ICE, 0), (7, 40, 215, 56, ICE, 0.03))):
        order = sorted(range(n), key=lambda i: -abs(i - (n - 1) / 2))
        for i in order:
            a = math.radians(-166 + 152 * i / (n - 1)) + rnd.uniform(-0.05, 0.05)
            spike(s, polar(c, r0 * 0.4, a), polar(c, r1 * rnd.uniform(0.84, 1.08), a), w * rnd.uniform(1.1, 1.5), pal, 130 + layer * 20 + i, glow=0.3, back=b)
    s.close()
    s.glow((256, 480), 190, "#ffffff", 0.9, 0.5)
    mist(s, (256, 490), 300, 60, "#c8f0ff", 5, 0.9)
    frost(s, 70, (20, 20, 490, 440))
    s.vignette()
    return s.out()


def nova_4():
    s = Paint(19)
    s.ground(IBG, (256, 270), 420)
    c = (256, 300)
    rays(s, c, 70, 120, 290, 18, ICE, 3, lo=0.4, hi=0.85, blur=1.5, sy=0.72, op=0.6)
    ring(s, c, 118, 52, 13, 205, 56, 1.15, 9, front=False, glow=0.4)
    s.path(circle((0, 0), 1, 40), s.rad((0, 0), 1, [(0, "#ffffff", 1), (0.4, "#b8ecff", 0.8), (1, "#3a9ad8", 0)]), transform=f"translate({c[0]} {c[1]}) scale(170 90)")
    ring(s, c, 118, 52, 13, 205, 58, 1.2, 9, front=True, glow=0.4)
    rnd = random.Random(21)
    for i in range(15):
        a = rnd.uniform(0, 6.283)
        p = add(c, (math.cos(a) * rnd.uniform(190, 250), math.sin(a) * rnd.uniform(170, 240) - 20))
        l = rnd.uniform(14, 34)
        crystal(s, p, add(p, (math.cos(a) * l * 1.6, math.sin(a) * l * 1.6)), l * 0.6, ICE, 200 + i, point=True, shoulder=0.35, glow=0.3, streak=0)
    frost(s, 90, (10, 20, 500, 490))
    s.vignette()
    return s.out()


def nova_5():
    s = Paint(21)
    s.ground(IBG, (256, 256), 400)
    c = (256, 256)
    s.glow(c, 280, "#49b4f4", 0.55)
    rnd = random.Random(4)
    for i in range(6):
        a = math.pi / 3 * i - math.pi / 2 + 0.10
        for sg in (-1, 1):
            for r, l, w in ((104, 92, 28), (150, 66, 22)):
                b = polar(c, r, a)
                crystal(s, b, polar(b, l * rnd.uniform(0.9, 1.1), a + sg * 0.88), w, DEEP, 300 + i * 10 + int(r) + sg, glow=0.25, streak=2)
        a2 = a + math.pi / 6
        crystal(s, polar(c, 34, a2), polar(c, 122 * rnd.uniform(0.9, 1.1), a2), 34, DEEP, 350 + i, glow=0.25, foot=0.5, streak=2)
    for i in range(6):
        a = math.pi / 3 * i - math.pi / 2 + 0.10
        crystal(s, polar(c, 22, a), polar(c, 234 * rnd.uniform(0.95, 1.03), a), 50, ICE, 320 + i, glow=0.4, foot=0.4, shoulder=0.76)
    s.glow(c, 100, "#eafaff", 1.0, 0.5)
    s.star(c, 60)
    frost(s, 80, (20, 20, 490, 490))
    s.vignette()
    return s.out()


# ---------------------------------------------------------------- ice spear

def spear(s, tail, tip, w, seed=1, pal=ICE, head=0.5, barbs=True):
    d = norm(sub(tip, tail))
    n = perp(d)
    L = length(sub(tip, tail))
    P = lambda u, v: add(tail, add(mul(d, u * L), mul(n, v * w)))
    h = 1 - head
    s.open(filter=painted(s, seed % 90 + 2, 4, 4))
    spike(s, P(h + 0.16, 0), P(0, 0), w * 0.62, pal, seed, glow=0.4, fade=0.1, back=-0.05)
    if barbs:
        for i, (u, l, v, k) in enumerate(((h - 0.16, 0.16, 0.42, 0.22), (h - 0.02, 0.22, 0.66, 0.30), (h + 0.12, 0.28, 0.98, 0.40))):
            for sg in (-1, 1):
                spike(s, P(u + 0.10, sg * 0.10), P(u - l * (1.0 if sg > 0 else 0.85), sg * v), w * k, pal, seed + 5 + i * 2 + sg, glow=0.25, fade=0.22, back=-0.02)
    s.close()
    crystal(s, P(h - 0.04, 0), P(1.0, 0), w * 0.92, pal, seed + 20, point=True, shoulder=0.30, glow=0.6, ridge=0.07, streak=9)
    s.open(filter=painted(s, seed % 80 + 5))
    for i, v in enumerate((-0.34, 0.34, 0.0)):
        spike(s, P(h + 0.24, v * 0.5), P(h - 0.20 + 0.06 * (v != 0), v * 1.25), w * 0.42, pal, seed + 40 + i, glow=0.2, fade=0.35)
    s.close()
    for sg in (-1, 1):
        s.path([P(h + 0.13, sg * 0.40), P(h + 0.30, sg * 0.24), P(h + 0.22, sg * 0.10)], pal[6] if sg < 0 else pal[2], opacity=0.35)


def lance_dirs(tail, tip):
    d = norm(sub(tip, tail))
    return d, perp(d), length(sub(tip, tail))


def spear_1():
    s = Paint(23)
    s.ground(IBG, (330, 190), 430)
    s.glow((340, 180), 250, "#49b4f4", 0.5)
    wake(s, (40, 472), (474, 38), 130, ICE, 5, 90)
    spear(s, (44, 468), (470, 42), 112, 400)
    frost(s, 60, (40, 60, 470, 470))
    s.vignette()
    return s.out()


def spear_2():
    s = Paint(25)
    s.ground(IBG, (270, 250), 420)
    s.glow((290, 220), 290, "#49b4f4", 0.55)
    wake(s, (-40, 590), (480, 34), 210, ICE, 7, 70, width=(3, 9))
    spear(s, (-150, 690), (486, 26), 196, 420, head=0.56)
    frost(s, 70, (20, 20, 490, 490))
    s.vignette()
    return s.out()


def spear_3():
    s = Paint(27)
    s.ground(IBG, (300, 340), 430)
    hit = (322, 372)
    s.glow(hit, 280, "#6cc8ff", 0.8)
    rays(s, hit, 50, 80, 220, 16, ICE, 3, lo=0.5, hi=0.9, blur=1, sy=0.8, op=0.6)
    rnd = random.Random(5)
    burst = []
    for i in range(9):
        a = math.radians(-196 + 212 * i / 8)
        b = add(hit, (math.cos(a) * 62, 34 + math.sin(a) * 18))
        burst.append((b, add(b, (math.cos(a) * 150 * rnd.uniform(0.8, 1.1), math.sin(a) * 130 * rnd.uniform(0.7, 1.1) - 34)), 46))
    cluster(s, burst, DEEP, 450, glow=0.35)
    wake(s, (30, 10), (330, 372), 90, ICE, 6, 50)
    spear(s, (14, -10), (352, 410), 112, 440)
    cluster(s, [((214, 452), (120, 350), 48), ((286, 474), (232, 350), 46), ((372, 474), (410, 346), 50), ((430, 448), (498, 360), 44), ((326, 486), (334, 398), 44)], ICE, 470, glow=0.35)
    mist(s, (310, 478), 270, 56, "#c8f0ff", 5, 0.9)
    frost(s, 80, (60, 120, 500, 480))
    s.vignette()
    return s.out()


def spear_4():
    s = Paint(29)
    s.ground(IBG, (300, 250), 430)
    s.glow((330, 240), 280, "#49b4f4", 0.5)
    wake(s, (-60, 318), (500, 204), 190, ICE, 9, 130, width=(2, 9))
    spear(s, (-50, 316), (496, 206), 148, 480, head=0.52)
    rnd = random.Random(3)
    s.open(filter=painted(s, 12))
    for i in range(12):
        p = (rnd.uniform(40, 400), 260 + rnd.choice((-1, 1)) * rnd.uniform(96, 190))
        l = rnd.uniform(26, 60)
        spike(s, p, add(p, (-l, l * 0.2)), l * 0.4, ICE, 500 + i, fade=0.05)
    s.close()
    frost(s, 70, (20, 60, 490, 450))
    s.vignette()
    return s.out()


def spear_5():
    s = Paint(31)
    s.ground(IBG, (220, 300), 430)
    s.glow((200, 320), 300, "#49b4f4", 0.55)
    wake(s, (474, -20), (84, 452), 240, ICE, 15, 110, width=(3, 10))
    spear(s, (470, -10), (80, 458), 176, 520, head=0.60)
    rnd = random.Random(8)
    s.open(filter=painted(s, 14))
    for i in range(10):
        p = (rnd.uniform(40, 480), rnd.uniform(60, 470))
        if abs((p[0] - 80) * 0.77 + (p[1] - 458) * 0.64) < 110:
            continue
        l = rnd.uniform(30, 60)
        spike(s, p, add(p, (l * 0.64, -l * 0.77)), l * 0.4, ICE, 560 + i, fade=0.05)
    s.close()
    frost(s, 80, (20, 20, 490, 490))
    s.vignette()
    return s.out()


# ---------------------------------------------------------------- crystal sword

def sword(s, pommel, tip, w, seed=1, pal=TEAL, glow=0.6, grip=0.20):
    d = norm(sub(tip, pommel))
    n = perp(d)
    L = length(sub(tip, pommel))
    P = lambda u, v: add(pommel, add(mul(d, u * L), mul(n, v * w)))
    g = grip
    hilt = [P(0.04, -0.13), P(g, -0.17), P(g, 0.17), P(0.04, 0.13)]
    s.path(hilt, pal[4], filter=s.blur(round(w * 0.2, 1)), opacity=0.4)
    s.path(hilt, s.lin(P(0.1, -0.2), P(0.1, 0.2), [(0, ramp(pal, 0.55)), (0.35, ramp(pal, 0.30)), (1, ramp(pal, 0.08))]), stroke=pal[0], stroke_width=2)
    for k in range(4):
        u = 0.05 + (g - 0.05) * (k + 0.5) / 4
        s.path(taper([P(u - 0.008, -0.17), P(u, 0.0), P(u + 0.008, 0.17)], w * 0.09, lambda t: 1), ramp(pal, 0.72), opacity=0.9)
    crystal(s, P(g * 0.95, 0), P(1.0, 0), w, pal, seed, shoulder=0.84, foot=0.80, glow=glow, streak=9, ridge=0.08)
    s.path(taper([P(g + 0.03 + 0.6 * t / 12, -0.02) for t in range(13)], w * 0.10, lambda t: (1 - t) ** 0.5), pal[6], opacity=0.5, filter=s.blur(1.2))
    for sg in (-1, 1):
        crystal(s, P(g, sg * 0.1), P(g + 0.085, sg * 1.28), w * 0.50, pal, seed + 5 + sg, glow=0.35, shoulder=0.5, streak=2)
        crystal(s, P(g - 0.015, sg * 0.1), P(g - 0.05, sg * 0.72), w * 0.30, pal, seed + 8 + sg, glow=0.2, shoulder=0.5, streak=1, back=-0.06)
    gem = [P(g - 0.055, 0), P(g, -0.30), P(g + 0.075, 0), P(g, 0.30)]
    s.path(gem, ramp(pal, 0.5), stroke=pal[6], stroke_width=2, stroke_linejoin="round")
    s.path([gem[0], gem[1], gem[2]], ramp(pal, 0.86))
    s.path([gem[1], gem[2], P(g, 0)], "#ffffff")
    crystal(s, P(0.055, 0), P(-0.05, 0), w * 0.46, pal, seed + 12, point=True, shoulder=0.45, glow=0.3, streak=1)
    return P


def shardlets(s, items, pal=TEAL, seed=700):
    for i, (x, y, l, w, a) in enumerate(items):
        crystal(s, (x, y), polar((x, y), l, math.radians(a)), w, pal, seed + i, point=True, shoulder=0.42, glow=0.35, streak=1)


def sword_1():
    s = Paint(33)
    s.ground(TBG, (290, 220), 430)
    s.glow((290, 220), 290, "#1fc0a8", 0.45)
    wake(s, (90, 420), (474, 38), 100, TEAL, 8, 80)
    sword(s, (62, 450), (466, 46), 74, 600)
    shardlets(s, ((118, 170, 44, 18, -60), (206, 96, 32, 14, -50), (352, 372, 42, 18, -40), (428, 270, 30, 13, -50), (270, 454, 26, 12, -30)))
    s.sparks(50, lambda r: (r.uniform(40, 480), r.uniform(40, 480)), TEAL, 0.6, 1)
    s.vignette()
    return s.out()


def swoosh(s, c, R, a0, a1, w, pal, n=40, seed=1, sy=1.0, rot_=0.0, lo=0.3, hi=0.95):
    rnd = random.Random(seed)
    cr, sr = math.cos(rot_), math.sin(rot_)
    def at(r, a):
        x, y = r * math.cos(a), r * math.sin(a) * sy
        return (c[0] + x * cr - y * sr, c[1] + x * sr + y * cr)
    prof = lambda t: t ** 1.2 * min(1, (1 - t) * 5 + 0.1)
    base = taper([at(R, a0 + (a1 - a0) * t / 40) for t in range(41)], w, prof)
    s.path(base, pal[3], filter=s.blur(round(w * 0.25, 1)), opacity=0.7)
    s.path(base, s.lin(at(R, a0), at(R, a1), [(0, pal[2], 0), (0.5, pal[3], 0.6), (1, pal[4], 0.9)]))
    for _ in range(n):
        o = rnd.uniform(-0.46, 0.46)
        t0 = rnd.uniform(0, 0.6)
        t1 = min(1, t0 + rnd.uniform(0.25, 0.6))
        pts = [at(R + o * w * prof(t0 + (t1 - t0) * t / 24), a0 + (a1 - a0) * (t0 + (t1 - t0) * t / 24)) for t in range(25)]
        s.path(taper(pts, w * rnd.uniform(0.02, 0.09), lambda t: math.sin(math.pi * clamp(t)) ** 0.6), ramp(pal, lo + (hi - lo) * clamp(0.5 + o + rnd.uniform(-0.1, 0.1) + 0.2 * t1)), opacity=f"{rnd.uniform(0.5, 1):.2f}")
    s.path(pd([at(R + w * 0.5 * prof(t / 40), a0 + (a1 - a0) * t / 40) for t in range(8, 39)], False), "none", stroke=s.lin(at(R, a0), at(R, a1), [(0, "#ffffff", 0), (1, "#ffffff", 1)]), stroke_width=3)


def sword_2():
    s = Paint(35)
    s.ground(TBG, (270, 230), 430)
    c = (206, 372)
    swoosh(s, (176, 392), 262, math.radians(-206), math.radians(-29), 150, TEAL, 90, 4)
    sword(s, (170, 396), polar(c, 318, math.radians(-30)), 64, 620)
    shardlets(s, ((60, 160, 30, 13, -120), (250, 60, 32, 14, -60), (388, 110, 30, 13, -20), (420, 330, 28, 12, 30)), seed=720)
    s.sparks(60, lambda r: polar(c, 236 + r.gauss(0, 50), math.radians(r.uniform(-190, -20))), TEAL, 0.6, 1)
    s.vignette()
    return s.out()


def sword_3():
    s = Paint(37)
    s.ground(TBG, (256, 360), 430)
    hit = (256, 420)
    s.glow(hit, 300, "#3fe0c4", 0.8)
    rays(s, hit, 60, 90, 280, 18, TEAL, 5, math.radians(-185), math.radians(5), 0.45, 0.9, 1.2, op=0.6)
    rnd = random.Random(9)
    b = []
    for i in range(10):
        a = math.radians(-178 + 176 * i / 9)
        p = add(hit, (math.cos(a) * 80, 26 + math.sin(a) * 22))
        b.append((p, add(p, (math.cos(a) * 150 * rnd.uniform(0.8, 1.15), -40 - abs(math.sin(a)) * 90 * rnd.uniform(0.6, 1.1))), 44))
    cluster(s, b, TEAL, 640, glow=0.35, back=-0.06)
    sword(s, (256, 14), (256, 440), 78, 650)
    cluster(s, [((170, 474), (112, 362), 46), ((222, 490), (196, 384), 42), ((296, 490), (322, 380), 44), ((346, 474), (412, 366), 46)], TEAL, 670, glow=0.35)
    s.path(circle((0, 0), 1, 30), s.rad((0, 0), 1, [(0, "#ffffff", 0.95), (0.4, "#b2fbe9", 0.6), (1, "#48dcc6", 0)]), transform="translate(256 448) scale(130 34)")
    s.sparks(90, lambda r: (256 + r.gauss(0, 120), 400 - abs(r.gauss(0, 120))), TEAL, 0.6, 1)
    s.vignette()
    return s.out()


def sword_4():
    s = Paint(39)
    s.ground(TBG, (256, 230), 420)
    s.glow((256, 220), 280, "#1fc0a8", 0.55)
    rays(s, (250, 250), 30, 200, 320, 18, TEAL, 3, lo=0.35, hi=0.7, blur=6, op=0.35)
    orbit = []
    for i in range(10):
        a = 2 * math.pi * i / 10 + 0.3
        orbit.append((256 + 176 * math.cos(a), 290 + 62 * math.sin(a), math.sin(a)))
    put = lambda f: shardlets(s, [(x, y + 22, 44 + 16 * z, 19 + 7 * z, -90 + (x - 256) * 0.12) for x, y, z in orbit if (z > 0) == f], seed=740 + f * 20)
    put(False)
    sword(s, (262, 484), (248, 24), 84, 680)
    put(True)
    s.sparks(60, lambda r: (256 + r.gauss(0, 110), r.uniform(40, 480)), TEAL, 0.6, 1)
    s.vignette()
    return s.out()


def sword_5():
    s = Paint(41)
    s.ground(TBG, (230, 280), 420)
    s.glow((236, 280), 300, "#1fc0a8", 0.5)
    sword(s, (-30, 508), (640, -190), 150, 690, grip=0.28)
    shardlets(s, ((76, 130, 56, 24, -60), (160, 60, 36, 16, -40), (404, 390, 54, 24, -50), (330, 462, 34, 15, -30), (462, 300, 30, 14, -60)), seed=760)
    s.sparks(50, lambda r: (r.uniform(30, 490), r.uniform(30, 490)), TEAL, 0.6, 1)
    s.vignette()
    return s.out()


# ---------------------------------------------------------------- diamond ward

def gem(s, c, W, H, pal=DIAMOND, seed=1, alpha=1.0, up=0.22, ang=0.0, brilliant=False, glow=0.7, lo=0.12):
    rnd = random.Random(seed)
    ca, sa = math.cos(ang), math.sin(ang)
    P = lambda x, y: (c[0] + (x * W) * ca - (y * H) * sa, c[1] + (x * W) * sa + (y * H) * ca)
    if brilliant:
        T = [P(-0.56, -0.62), P(-0.2, -0.62), P(0.2, -0.62), P(0.56, -0.62)]
        G = [P(-1, -0.2), P(-0.5, -0.17), P(0, -0.15), P(0.5, -0.17), P(1, -0.2)]
        B = P(0, 1)
        M = [P(-0.36, -0.40), P(0, -0.42), P(0.36, -0.40)]
        outline = [T[0], T[3], G[4], B, G[0]]
        tris = [(T[0], T[1], M[0]), (T[1], T[2], M[1]), (T[2], T[3], M[2]), (T[0], G[0], M[0]), (T[3], G[4], M[2]), (G[0], G[1], M[0]), (G[1], G[2], M[0]), (T[1], M[0], M[1]), (T[2], M[1], M[2]),
                (M[0], M[1], G[2]), (M[1], M[2], G[2]), (G[2], G[3], M[2]), (G[3], G[4], M[2])]
        q = [P(-0.62, 0.22), P(-0.25, 0.34), P(0.25, 0.34), P(0.62, 0.22)]
        tris += [(G[0], G[1], q[0]), (G[1], G[2], q[1]), (G[1], q[0], q[1]), (G[2], q[1], q[2]), (G[2], G[3], q[2]), (G[3], G[4], q[3]), (G[3], q[2], q[3]), (q[0], q[1], B), (q[1], q[2], B), (q[2], q[3], B)]
    else:
        top, B = P(0, -1), P(0, 1)
        G = [P(-1, -up), P(-0.40, -up + 0.12), P(0.44, -up + 0.11), P(1, -up - 0.01)]
        outline = [top, G[3], B, G[0]]
        tris = []
        for i in range(3):
            for tipp, k in ((top, 0.46), (B, 0.42)):
                a, b = G[i], G[i + 1]
                m = lerp(lerp(a, b, 0.5), tipp, k * rnd.uniform(0.85, 1.15))
                tris += [(a, b, m), (a, m, tipp), (b, m, tipp)]
    if glow:
        s.path(outline, pal[4], filter=s.blur(round(W * 0.16, 1)), opacity=glow)
    for t in tris:
        g = centroid(t)
        x, y = (g[0] - c[0]) / W, (g[1] - c[1]) / H
        v = clamp(0.56 - 0.30 * x - 0.26 * y + rnd.uniform(-0.24, 0.24))
        col, col2 = ramp(pal, lo + (0.98 - lo) * v), ramp(pal, lo + (0.98 - lo) * clamp(v + rnd.choice((-0.22, 0.2))))
        s.path(t, s.lin(t[0], t[2], [(0, col), (1, col2)]), opacity=f"{alpha:.2f}", stroke=ramp(pal, 0.85), stroke_width=1.2, stroke_opacity=0.65, stroke_linejoin="round")
    s.open(clip_path=s.clip(pd(outline)))
    s.path(outline, "#ffffff", filter=s.mottle(0.008, 0.02, seed, 5, 0.55, 3), opacity=0.25 * alpha)
    for hue, dx in (("#ff9ad8", -0.1), ("#9af5d8", 0.05), ("#fff0a0", 0.2)):
        a, b = P(dx - 0.55, -0.1), P(dx + 0.1, 0.7)
        s.path([a, add(a, (W * 0.10, 0)), add(b, (W * 0.10, 0)), b], hue, filter=s.blur(round(W * 0.05, 1)), opacity=0.35, style="mix-blend-mode:screen")
    s.close()
    s.path(pd(outline), "none", stroke="#ffffff", stroke_width=max(2, W * 0.022), stroke_linejoin="round", opacity=0.95)
    return outline, P


DBG = ("#2a3f80", "#101a40", "#040714")


def ward_1():
    s = Paint(43)
    s.ground(DBG, (256, 250), 420)
    s.glow((256, 250), 290, "#8fc4ff", 0.5)
    rays(s, (256, 240), 40, 170, 290, 12, DIAMOND, 4, lo=0.5, hi=0.9, blur=3, op=0.35)
    gem(s, (256, 256), 138, 216, seed=3)
    s.star((196, 128), 56)
    s.star((330, 330), 30)
    for i, (x, y, l, w, a) in enumerate(((74, 300, 40, 18, -80), (104, 130, 30, 14, -100), (420, 170, 42, 18, -70), (438, 352, 34, 15, -95))):
        crystal(s, (x, y), polar((x, y), l, math.radians(a)), w, DIAMOND, 800 + i, point=True, shoulder=0.45, glow=0.4, streak=0)
    s.sparks(60, lambda r: (r.uniform(40, 480), r.uniform(40, 480)), DIAMOND, 0.6, 1)
    s.vignette()
    return s.out()


def hooded(s, c, h, pal, eyes="#ffffff", dark="#060912", rim=None):
    P = lambda x, y: (c[0] + x * h, c[1] + y * h)
    body = [P(0, -0.50), P(0.13, -0.46), P(0.20, -0.32), P(0.19, -0.18), P(0.34, -0.06), P(0.42, 0.16), P(0.46, 0.52), P(0, 0.56), P(-0.46, 0.52), P(-0.42, 0.16), P(-0.34, -0.06), P(-0.19, -0.18), P(-0.20, -0.32), P(-0.13, -0.46)]
    o = smooth(body, True, 3)
    s.path(o, s.lin(P(0, -0.5), P(0, 0.5), [(0, mix(dark, pal[2], 0.35)), (1, dark)]))
    s.open(clip_path=s.clip(pd(o)))
    s.path(pd(o), "none", stroke=rim or pal[4], stroke_width=h * 0.05, filter=s.blur(round(h * 0.02, 1)), opacity=0.9)
    for k in (-0.26, -0.1, 0.09, 0.25):
        s.path(taper([P(k * (0.6 + t / 12), -0.1 + 0.6 * t / 12) for t in range(13)], h * 0.03), pal[2], opacity=0.6)
    s.close()
    s.path(smooth([P(0, -0.42), P(0.11, -0.34), P(0.11, -0.2), P(0, -0.12), P(-0.11, -0.2), P(-0.11, -0.34)], True, 2), "#020308")
    for sg in (-1, 1):
        s.path(ellipse_(P(sg * 0.045, -0.27), h * 0.020, h * 0.013), eyes, filter=s.blur(0.8))
        s.glow(P(sg * 0.045, -0.27), h * 0.07, eyes, 0.7)


def ellipse_(c, rx, ry, n=24): return [(c[0] + rx * math.cos(2 * math.pi * k / n), c[1] + ry * math.sin(2 * math.pi * k / n)) for k in range(n)]


def ward_2():
    s = Paint(45)
    s.ground(DBG, (256, 260), 420)
    s.glow((256, 256), 290, "#8fc4ff", 0.55)
    gem(s, (256, 256), 156, 234, seed=7, lo=0.05, glow=0.8)
    s.path(ellipse_((256, 270), 92, 130), "#0a1236", filter=s.blur(22), opacity=0.75)
    hooded(s, (256, 282), 168, DIAMOND)
    gem(s, (256, 256), 156, 234, seed=11, alpha=0.24, glow=0)
    s.star((184, 116), 54)
    s.sparks(60, lambda r: (r.uniform(40, 480), r.uniform(40, 480)), DIAMOND, 0.6, 1)
    s.vignette()
    return s.out()


def ward_3():
    s = Paint(47)
    s.ground(DBG, (256, 250), 420)
    s.glow((256, 250), 290, "#8fc4ff", 0.5)
    rays(s, (256, 220), 40, 180, 300, 14, DIAMOND, 8, lo=0.5, hi=0.9, blur=3, op=0.4)
    gem(s, (256, 250), 204, 206, seed=14, brilliant=True, ang=-0.10)
    s.star((164, 150), 60)
    s.star((352, 188), 34)
    s.sparks(70, lambda r: (r.uniform(40, 480), r.uniform(40, 480)), DIAMOND, 0.6, 1)
    s.vignette()
    return s.out()


def ward_4():
    s = Paint(49)
    s.ground(("#33356e", "#131638", "#050612"), (256, 250), 430)
    hit = (300, 196)
    a = math.radians(-38)
    fire(s, (392, 112), 40, math.radians(140) + math.pi, 190, seed=33, n=130, w=0.3)
    fire(s, (404, 312), 44, math.radians(212), 150, VFIRE, 37, n=120, w=0.3, ball=False, glow=0.5)
    gem(s, (186, 270), 134, 212, seed=18)
    s.glow(hit, 160, "#ffe0a0", 0.9)
    rays(s, hit, 40, 40, 150, 12, GOLD, 3, math.radians(-110), math.radians(70), 0.6, 0.98, 0.6)
    s.star(hit, 64, "#fffbe6", 6, 0.16, 0.2)
    s.star((134, 144), 40)
    s.sparks(60, lambda r: add(hit, (abs(r.gauss(0, 90)), r.gauss(0, 80))), GOLD, 0.6, 1)
    s.vignette()
    return s.out()


def ward_5():
    s = Paint(51)
    s.ground(DBG, (256, 256), 420)
    s.glow((262, 250), 290, "#8fc4ff", 0.6)
    o, P = gem(s, (250, 258), 146, 222, seed=23)
    hit = P(0.34, -0.16)
    rnd = random.Random(6)
    s.open(clip_path=s.clip(pd(o)))
    for i in range(8):
        an = 2 * math.pi * i / 8 + rnd.uniform(-0.2, 0.2)
        p = bolt_path(hit, polar(hit, rnd.uniform(110, 230), an), rnd, 0.16, 3)
        s.path(taper(p, 13, lambda t: 1 - t), "#ffffff", filter=s.blur(3), opacity=0.8)
        s.path(taper(p, 7, lambda t: 1 - t * 0.8), "#0c1a48")
        s.path(taper([add(q, (1.6, 1.6)) for q in p], 2.4, lambda t: 1 - t * 0.6), "#ffffff")
    s.close()
    s.glow(hit, 110, "#ffffff", 0.9)
    for i in range(13):
        an = rnd.uniform(-1.3, 0.9)
        p = polar(hit, rnd.uniform(96, 210), an)
        l = rnd.uniform(20, 46)
        crystal(s, p, polar(p, l, an + rnd.uniform(-0.5, 0.5)), l * 0.5, DIAMOND, 830 + i, point=True, shoulder=0.45, glow=0.4, streak=0)
    s.star((190, 130), 46)
    s.sparks(70, lambda r: add(hit, (r.gauss(30, 90), r.gauss(0, 90))), DIAMOND, 0.6, 1)
    s.vignette()
    return s.out()


# ---------------------------------------------------------------- hex shield

def shell(s, d, size, rx, ry, span, centre, hotpt, seed=4, off=(0, 0), cracked=(), thick=(16, 18), hotr=200, pal=AZURE, gone=0.0, base=0.26):
    cells = []
    rnd = random.Random(seed)
    for r in range(-9, 10):
        for q in range(-9, 10):
            g = (size * math.sqrt(3) * (q + (r & 1) * 0.5) + off[0], size * 1.5 * r + off[1])
            e = length((g[0] / rx, g[1] / ry))
            if e < 1.0 and length(g) < 1.5 and d.n3(g)[2] > 0.03:
                cells.append((e, [d.at(p) for p in hexagon(g, size * 0.9, 0, 5)], d.at(g)))
    xs, ys = [p[0] for c in cells for p in c[1]], [p[1] for c in cells for p in c[1]]
    k = span / max(max(xs) - min(xs), max(ys) - min(ys))
    o = ((min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2)
    fit = lambda p: (centre[0] + (p[0] - o[0]) * k, centre[1] + (p[1] - o[1]) * k)
    cells = [(e, [fit(p) for p in poly], fit(g)) for e, poly, g in cells]
    hot = min(cells, key=lambda c: length(sub(c[2], hotpt)))[2]
    loose = [c for c in cells if c[0] > 0.72 and rnd.random() < gone]
    cells = [c for c in cells if c not in loose]
    s.glow(centre, span * 0.64, "#12a0d8", 0.6)
    s.open(opacity=0.5, transform=f"translate({thick[0]} {thick[1]})")
    for e, poly, g in cells:
        s.path(poly, "#063a58", stroke="#0a5c88", stroke_width=5)
    s.close()
    s.open(filter=s.blur(8), style="mix-blend-mode:screen", opacity=0.9)
    for e, poly, g in cells:
        s.path(pd(poly), "none", stroke="#22b8ee", stroke_width=9)
    s.close()

    def paint(e, poly, g, dim=0.0):
        h = clamp(1 - length(sub(g, hot)) / hotr)
        col = ramp(pal, base - dim + 0.2 * e * e + 0.56 * h ** 1.3 + rnd.uniform(-0.06, 0.06))
        a, b = min(poly, key=lambda p: p[0] + p[1]), max(poly, key=lambda p: p[0] + p[1])
        s.path(poly, s.lin(a, b, [(0, mix(col, "#eafcff", 0.5)), (0.45, col), (1, mix(col, "#02101c", 0.55))]), stroke=mix(col, "#d8f8ff", 0.6), stroke_width=3, opacity=f"{0.97 - 0.25 * max(0, e - 0.6):.2f}", stroke_linejoin="round")
        c = centroid(poly)
        s.path([add(c, mul(sub(p, c), 0.8)) for p in poly], "none", stroke=mix(col, "#ffffff", 0.4), stroke_width=1.4, opacity=0.55)

    for e, poly, g in sorted(cells, key=lambda c: -c[0]):
        paint(e, poly, g)
    for cp in cracked:
        e, poly, g = min(cells, key=lambda c: length(sub(c[2], cp)))
        s.open(clip_path=s.clip(pd(poly)))
        s.path(poly, "#02101c", opacity=0.45)
        r = max(length(sub(p, g)) for p in poly)
        hub = add(g, (rnd.uniform(-0.2, 0.2) * r, rnd.uniform(-0.2, 0.2) * r))
        for i in range(6):
            p = bolt_path(hub, polar(hub, r * 1.3, 2 * math.pi * i / 6 + rnd.uniform(-0.3, 0.3)), rnd, 0.2, 3)
            s.path(taper(p, r * 0.12, lambda t: 1 - t * 0.5), "#d8f8ff", filter=s.blur(2), opacity=0.8)
            s.path(taper(p, r * 0.05, lambda t: 1 - t * 0.5), "#ffffff")
        s.close()
    for e, poly, g in loose:
        away = norm(sub(g, centre))
        sh = add(mul(away, rnd.uniform(16, 60)), (0, rnd.uniform(-12, 12)))
        an, sc = rnd.uniform(-0.5, 0.5), rnd.uniform(0.6, 0.95)
        paint(e, [add(add(g, sh), rot2_(mul(sub(p, g), sc), an)) for p in poly], g, 0.02)
    s.glow(hot, hotr * 0.85, "#c8f6ff", 0.85, 0.4)
    return cells, hot


def rot2_(p, a): return (p[0] * math.cos(a) - p[1] * math.sin(a), p[0] * math.sin(a) + p[1] * math.cos(a))


HBG = ("#0f4160", "#061a2a", "#030a14")


def motes(s, n, cells, seed):
    rnd = random.Random(seed)
    edge = [c for c in cells if c[0] > 0.7] or cells
    dots(s, [(*add(rnd.choice(edge)[2], (rnd.gauss(0, 30), rnd.gauss(0, 30))), rnd.choice([1, 1.5, 2.5]), "#bdf3ff", 0.8) for _ in range(n)])


def hex_1():
    s = Paint(4)
    s.bg(s.rad((250, 220), 420, [(0, HBG[0]), (0.6, HBG[1]), (1, HBG[2])]))
    cells, hot = shell(s, Dome((330, 330), 330, -0.62, -0.42), 0.2, 0.98, 0.86, 440, (256, 256), (205, 215))
    motes(s, 44, cells, 4)
    return s.out()


def hex_2():
    s = Paint(6)
    s.bg(s.rad((250, 240), 430, [(0, "#123a58"), (0.6, "#0a1526"), (1, "#05070f")]))
    s.glow((430, 130), 260, "#ff5a14", 0.5)
    fire(s, (382, 170), 54, math.radians(-30), 220, seed=12, n=170, w=0.28, conv=0.4)
    cells, hot = shell(s, Dome((200, 330), 330, 0.70, -0.30), 0.2, 0.95, 0.86, 420, (206, 272), (322, 206), seed=7, thick=(-16, 16), hotr=170)
    imp = (336, 198)
    rays(s, imp, 36, 40, 130, 12, FIRE, 4, lo=0.7, hi=0.99, op=0.85)
    s.glow(imp, 120, "#fff0c0", 0.95)
    s.star(imp, 66, "#fffbe6", 6, 0.18, 0.3)
    s.sparks(60, lambda r: add(imp, (r.gauss(20, 70), r.gauss(0, 70))), FIRE, 0.6, 1)
    motes(s, 24, cells, 4)
    s.vignette(0.4)
    return s.out()


def hex_3():
    s = Paint(8)
    s.bg(s.rad((256, 240), 420, [(0, HBG[0]), (0.6, HBG[1]), (1, HBG[2])]))
    cells, hot = shell(s, Dome((256, 256), 330, 0.0, 0.10), 0.235, 0.92, 0.95, 440, (256, 256), (220, 200), seed=11, off=(0, 0), cracked=((330, 300), (300, 380)), thick=(0, 16), hotr=190)
    motes(s, 40, cells, 5)
    return s.out()


def hex_4():
    s = Paint(10)
    s.bg(s.rad((230, 220), 430, [(0, HBG[0]), (0.6, HBG[1]), (1, HBG[2])]))
    cells, hot = shell(s, Dome((330, 330), 330, -0.50, -0.34), 0.30, 1.22, 1.10, 640, (292, 290), (196, 200), seed=13, hotr=260, thick=(22, 24))
    motes(s, 30, cells, 6)
    s.vignette(0.5)
    return s.out()


def hex_5():
    s = Paint(12)
    s.bg(s.lin((0, 0), (0, 512), [(0, "#04101c"), (0.6, "#0d3a56"), (0.8, "#0a2a40"), (1, "#040c16")]))
    s.path(circle((0, 0), 1, 30), s.rad((0, 0), 1, [(0, "#7fe4ff", 0.8), (1, "#1a90c8", 0)]), transform="translate(256 448) scale(260 44)")
    cells, hot = shell(s, Dome((256, 300), 330, -0.22, 0.34), 0.185, 1.12, 0.72, 420, (256, 248), (300, 190), seed=17, thick=(10, 14), gone=0.42, cracked=((170, 250),))
    s.path(circle((0, 0), 1, 30), s.rad((0, 0), 1, [(0, "#c8f6ff", 0.7), (1, "#1a90c8", 0)]), transform="translate(256 452) scale(200 16)")
    motes(s, 60, cells, 7)
    s.vignette(0.4)
    return s.out()


SETS = {"frost_rift": [rift_1, rift_2, rift_3, rift_4, rift_5], "frost_nova": [nova_1, nova_2, nova_3, nova_4, nova_5], "ice_spear": [spear_1, spear_2, spear_3, spear_4, spear_5],
        "crystal_sword": [sword_1, sword_2, sword_3, sword_4, sword_5], "diamond_ward": [ward_1, ward_2, ward_3, ward_4, ward_5], "hex_shield": [hex_1, hex_2, hex_3, hex_4, hex_5]}
