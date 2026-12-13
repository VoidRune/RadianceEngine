from svgkit import *
from variations_ember import puffy, glass, lead_bg, mosaic, strokes, facet_flame, filaments, stardust, rot2

U = math.radians(-47)
ROCK = ["#0a0506", "#1c0f0d", "#341d17", "#553326", "#7f5239", "#b27e52", "#e8c08a"]
WIDE = [(0, 1.0), (-0.72, 0.74), (-1.02, 0), (-0.72, -0.74), (0, -1.0), (1.2, -1.1), (2.6, -1.5, 1), (2.1, -0.82), (3.4, -0.95), (4.9, -1.15, 1), (3.8, -0.42), (5.0, -0.3), (6.8, -0.1, 1),
        (4.9, 0.28), (3.9, 0.42), (5.4, 1.0, 1), (3.3, 0.84), (2.3, 0.82), (3.1, 1.55, 1), (1.2, 1.12)]


def c01():
    s = Svg()
    s.bg("#1f1547")
    s.path([(512, 0), (512, 512), (330, 512), (512, 330)], "#2a1c5c")
    c = (176, 336)
    sp = Spine(c, U, 420)
    n = [(0, 1.0), (-0.72, 0.74), (-1.02, 0), (-0.72, -0.74), (0, -1.0, 1), (3.1, -0.86, 1), (1.9, -0.36, 1), (4.6, 0, 1), (1.9, 0.36, 1), (3.1, 0.86, 1), (0, 1.0, 1)][:-1]
    n[0] = (0, 1.0, 1)
    s.path(flame(sp, 112, 0.92, n), "#ff5a36")
    s.path(flame(sp, 88, 0.80, n), "#ffa63c")
    s.path(circle(c, 64), "#ffe9c2")
    s.path(circle(c, 64), "none")
    s.open(clip_path=s.clip(pd(circle(c, 64))))
    s.path(circle(add(c, (26, -26)), 66), "#fff8ea")
    s.close()
    for p, r in (((98, 120), 13), ((408, 384), 10), ((196, 66), 7)):
        s.path([polar(p, r * (1.5 if k % 2 == 0 else 0.5), math.pi / 4 * k) for k in range(8)], "#ffe9c2")
    return s.out()


def rock_flat(s, c, R, seed, base, light, dark, crack, ink, w):
    cells, o = plates(c, R, seed, 9, 0.0, 0.10)
    s.path(o, base, stroke=ink, stroke_width=w, stroke_linejoin="round")
    s.open(clip_path=s.clip(pd(o)))
    s.path([add(p, (R * 0.34, R * 0.36)) for p in o] , dark)
    s.path([add(c, mul(add(sub(p, c), (-R * 0.72, -R * 0.70)), 0.86)) for p in o], light)
    s.close()
    return cells, o


def c02():
    s = Svg()
    s.bg(s.rad((190, 330), 420, [(0, "#4c1d1c"), (0.6, "#24101a"), (1, "#0e0712")]))
    ink = "#0a0305"
    c = (178, 338)
    sp = Spine(c, U, 420, 0.07)
    o = flame(sp, 124, 0.60, WIDE)
    s.path(o, "#d8380e", stroke=ink, stroke_width=30, stroke_linejoin="round")
    s.path(o, "#d8380e")
    s.open(clip_path=s.clip(pd(o)))
    s.path(flame(Spine(add(c, (-10, 0)), U, 420, 0.07), 112, 0.58, WIDE), "#ff7416")
    s.path(flame(Spine(c, U, 330, 0.07), 98, 0.48, WIDE, flip=True), "#ffb42c")
    s.path(flame(Spine(c, U, 260, 0.07), 88, 0.36, WIDE), "#fff0b0")
    s.close()
    cells, r = plates(c, 82, 14, 10, 0.0, 0.15)
    s.path(r, "#5b3340", stroke=ink, stroke_width=12, stroke_linejoin="round")
    s.open(clip_path=s.clip(pd(r)))
    s.path(circle(add(c, (34, -36)), 78), "#8d5348")
    s.path(circle(add(c, (54, -56)), 62), "#c9825a")
    s.close()
    lava = [[(-74, 20), (-38, 10), (-26, -14), (4, -20), (14, -48), (40, -62)], [(-26, -14), (-44, -44)], [(-38, 10), (-18, 42), (-30, 74)], [(4, -20), (36, 2), (30, 34), (52, 54)], [(36, 2), (72, -8)]]
    s.open(clip_path=s.clip(pd(r)))
    for w, col in ((17, ink), (8, "#ffb42c"), (3, "#fff0b0")):
        for l in lava:
            s.path(pd([add(c, p) for p in l], False), "none", stroke=col, stroke_width=w, stroke_linejoin="miter", stroke_linecap="round")
    s.close()
    for p, q, w in (((88, 178), (176, 84), 12), ((62, 148), (112, 94), 8), ((330, 424), (420, 330), 12)):
        l = taper([lerp(p, q, t / 12) for t in range(13)], w)
        s.path(l, "#ff7416", stroke=ink, stroke_width=12, stroke_linejoin="round")
        s.path(l, "#ff7416")
    return s.out()


def poly_rock(s, c, R, seed, pal=ROCK, hot=None, n=34):
    rnd = random.Random(seed)
    rim = [polar(c, R * rnd.uniform(0.93, 1.07), 2 * math.pi * k / 13) for k in range(13)]
    pts = [(p[0], p[1], 0) for p in rim]
    while len(pts) < n:
        r, a = math.sqrt(rnd.random()) * 0.88, rnd.uniform(0, 6.283)
        p = polar(c, r * R, a)
        if min(length(sub(p, q)) for q in pts) > R * 0.25:
            pts.append((p[0], p[1], math.sqrt(1 - r * r) * R * rnd.uniform(0.85, 1.12)))
        elif rnd.random() < 0.004:
            break
    for t in delaunay([(p[0], p[1]) for p in pts]):
        a, b, d = [pts[i] for i in t]
        u, v = [b[i] - a[i] for i in range(3)], [d[i] - a[i] for i in range(3)]
        m = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
        l = math.sqrt(sum(x * x for x in m)) or 1
        m = tuple(x / l * (1 if m[2] > 0 else -1) for x in m)
        col = ramp(pal, 0.08 + 0.85 * lit(m, (0.55, -0.6, 0.58)) ** 1.2)
        if hot:
            col = mix(col, hot, 0.75 * clamp(m[0] * -0.7 + m[1] * 0.62 - 0.1))
        s.path([pts[i][:2] for i in t], col, stroke=col, stroke_width=1.2, stroke_linejoin="round")


def c03():
    s = Svg()
    s.bg(s.rad((190, 320), 430, [(0, "#3d1a2c"), (1, "#0d0916")]))
    c = (172, 340)
    s.glow(c, 260, "#ff5a10", 0.55)
    facet_flame(s, Spine(c, U, 400, 0.04), 124, 0.55, 7, 500, WIDE, 46)
    s.path(circle(c, 92), "#5c1206", opacity=0.75)
    poly_rock(s, c, 86, 22, ["#140a12", "#2c1620", "#553038", "#8a5348", "#c78660", "#f0c08a", "#ffe9c0"], "#ff7a1a")
    for p, r, a in (((92, 150), 19, .4), ((346, 424), 17, 1.0), ((52, 214), 10, .2), ((404, 316), 11, .7), ((260, 62), 12, 1.3)):
        q = [polar(p, r * (1.4 if k % 2 == 0 else 0.9), a + math.pi / 2 * k) for k in range(4)]
        s.path([q[0], q[1], q[2]], "#ffc344")
        s.path([q[0], q[3], q[2]], "#a83a14")
    return s.out()


def lava_rock(s, c, R, seed, n=24, gap=0.055, pal=ROCK, light=(0.5, -0.62, 0.6), hotd=(-0.7, 0.65), rough=0.13, core=("#fff3c0", "#ffb22e", "#e2440a")):
    cells, o = plates(c, R, seed, n, gap, rough)
    s.path(o, s.rad(add(c, (hotd[0] * R * 0.5, hotd[1] * R * 0.5)), R * 1.5, [(0, core[0]), (0.4, core[1]), (1, core[2])]))
    rnd = random.Random(seed)
    for poly, nr, g in cells:
        k = lit(nr, light)
        h = clamp(nr[0] * hotd[0] + nr[1] * hotd[1])
        col = mix(ramp(pal, 0.10 + 0.72 * k ** 1.3 + rnd.uniform(-0.05, 0.05)), "#a8300a", 0.55 * h ** 1.5)
        r = max(length(sub(p, g)) for p in poly)
        s.path(poly, s.lin(add(g, (r * 0.6, -r * 0.8)), add(g, (-r * 0.6, r * 0.8)), [(0, mix(col, "#ffe2b8", 0.28)), (0.5, col), (1, mix(col, "#080304", 0.55))]), stroke="#12060a", stroke_width=1.6, stroke_linejoin="round")
        s.path([add(g, mul(sub(p, g), 0.66)) for p in poly], mix(col, "#ffdcae", 0.10), opacity=0.55, transform="translate(1.5 -2)")
    return o


def c04():
    s = Svg()
    s.bg(s.rad((210, 320), 440, [(0, "#4a150a"), (0.5, "#1c0809"), (1, "#070309")]))
    a = math.radians(-58)
    c = (192, 334)
    sp = Spine(c, a, 460, 0.04, 0.22)
    s.path(flame(sp, 138, 0.56, WIDE), "#a32a0a", filter=s.blur(24), opacity=0.8)
    for R, st, col, seed, flip in ((134, 0.56, "#6b1206", 2, False), (124, 0.52, "#a82607", 5, True), (112, 0.46, "#dc480b", 3, False)):
        s.path(flame(sp, R, st, WIDE, 0.3, seed, flip=flip), col, filter=s.blur(6), opacity=0.8)
    strokes(s, sp, 124, 450, 320, 17, spread=1.06, curl=1.5, lo=0.2, hi=0.9, w0=27)
    s.path(circle(c, 100), "#ffce62", filter=s.blur(13), opacity=0.9)
    o = lava_rock(s, c, 100, 11, 22, 0.05)
    s.open(clip_path=s.clip(pd(o)))
    s.path(pd(o), "none", stroke="#ffb43a", stroke_width=16, filter=s.blur(6), opacity=0.9)
    s.close()
    s.glow(add(c, (-46, 46)), 120, "#ff9a2a", 0.7, 0.4)
    rnd = random.Random(5)
    it = []
    for _ in range(60):
        p = sp.at(rnd.uniform(-60, 430), rnd.gauss(0, 120))
        it.append((p[0], p[1], rnd.choice([1.5, 2, 2.5, 3.5]), ramp(FIRE, rnd.uniform(.5, .9)), 0.9))
    dots(s, it)
    return s.out()


def c05():
    s = Svg()
    ink, cream, red = "#131019", "#ffe6bf", "#ff6a2c"
    s.bg(ink)
    c = (168, 250)
    sp = Spine(c, math.radians(-38), 420, 0.0, 0.16)
    for i in range(19):
        k = i / 18 * 2 - 1
        u0 = 66 * math.sqrt(max(0, 1 - k * k)) + 10
        end = 420 * (1 - 0.5 * abs(k) ** 1.3) * (1.0 if i % 2 == 0 else 0.72)
        pts = [sp.at(u0 + (end - u0) * t / 40, k * 68 * (1 + 0.55 * t / 40) + 9 * math.sin(t / 40 * 9 + k * 2) * t / 40) for t in range(41)]
        s.path(taper(pts, 10.5 if i % 2 == 0 else 7, lambda t: (1 - t) ** 0.7 * min(1, 0.5 + t * 3)), red if i % 2 == 0 else cream)
    o = plates(c, 72, 3, 8, 0, 0.12)[1]
    s.path(o, cream)
    s.open(clip_path=s.clip(pd(o)))
    for i in range(17):
        y = -68 + i * 8.5
        h = math.sqrt(max(0, 1 - (y / 72) ** 2)) * 74
        s.path(taper([add(c, rot2((-h + (2 * h) * t / 24, y + 6 * math.cos((t / 24 - 0.5) * 3)), math.radians(-38) + math.pi / 2)) for t in range(25)], 9.4, lambda t, i=i: clamp(0.12 + 0.98 * clamp(i / 16 * 0.75 + (t - 0.4) * 0.75 + 0.1), 0.1, 0.94)), ink)
    s.close()
    s.path(pd(o), "none", stroke=ink, stroke_width=14)
    s.path(pd(o), "none", stroke=cream, stroke_width=5)
    far = [(-10, 420), (50, 372), (96, 408), (150, 346), (206, 404), (252, 376), (322, 418), (392, 352), (450, 402), (522, 366), (522, 520), (-10, 520)]
    s.path(far, ink, stroke=ink, stroke_width=14)
    s.path(far, ink, stroke=cream, stroke_width=5, stroke_linejoin="miter")
    for p, b in (((50, 372), 46), ((150, 346), 66), ((252, 376), 36), ((392, 352), 62)):
        for j in range(7):
            q = lerp(p, (p[0] + b * 0.9, p[1] + b * 1.05), (j + 0.6) / 7)
            s.path(taper([add(q, (-t * 1.0 * (0.4 + j * 0.14), t * 3.4 * (0.5 + j * 0.16))) for t in range(9)], 4.6, lambda t: (1 - t) ** 0.6), cream)
    near = [(-10, 474), (70, 440), (140, 470), (220, 436), (310, 478), (400, 446), (522, 476), (522, 520), (-10, 520)]
    s.path(near, cream)
    for p, r in (((62, 92), 16), ((200, 64), 9), ((438, 264), 13), ((52, 196), 7), ((352, 322), 8)):
        s.path([polar(p, r * (1.5 if k % 2 == 0 else 0.34), math.pi / 4 * k) for k in range(8)], cream)
    return s.out()


def c06():
    s = Svg()
    c = (172, 338)
    lead_bg(s, 41, 22, ["#0a1030", "#142055", "#23377f", "#3a5aa8"], (230, 280), w=8)
    sp = Spine(c, U, 430, 0.05)
    heat = lambda a, b: lambda g, r: ramp(FIRE, a + (b - a) * clamp(1 - length(sub(g, c)) / 400) + r.uniform(-0.05, 0.05))
    mosaic(s, flame(sp, 122, 0.56, WIDE), 18, 3, heat(0.22, 0.56))
    mosaic(s, flame(Spine(c, U, 330, 0.05), 102, 0.44, WIDE, flip=True), 18, 8, heat(0.46, 0.84))
    cells, o = plates(c, 84, 9, 9, 0.0, 0.14)
    s.path(o, "#0a0608", stroke="#0a0608", stroke_width=16)
    for poly, n, g in cells:
        glass(s, poly, ramp(["#2c1230", "#5a2348", "#93405a", "#cf6f62"], 0.1 + 0.8 * lit(n, (0.5, -0.62, 0.6))), w=8)
    s.glow(c, 260, "#ffa040", 0.32)
    return s.out()


def c07():
    s = Svg()
    s.bg(s.rad((180, 330), 450, [(0, "#2b0d14"), (0.55, "#0e0611"), (1, "#05030a")]))
    c = (150, 360)
    tg = [(-0.85, -1.9, 0.5), (-0.5, -1.05, 0.78), (-0.12, -0.2, 1.0), (0.3, 0.7, 0.86), (0.75, 1.7, 0.6)]
    filaments(s, Spine(c, U, 470, 0.0, 0.14), 112, 490, 30, 9, ["#2a0820", "#7a1030", "#d0301c", "#ff7a1a", "#ffb838", "#ffe9a0"], tg, w=3.2, inner=0.5)
    o = plates(c, 52, 5, 8, 0, 0.08)[1]
    s.path(o, "#0a0408", stroke="#ffd070", stroke_width=12, filter=s.blur(5))
    s.path(o, "#12060c", stroke="#fff0c0", stroke_width=4)
    cells = plates(c, 52, 5, 8, 0.0, 0.08)[0]
    s.open(clip_path=s.clip(pd(o)))
    for poly, n, g in cells:
        s.path(pd(poly), "none", stroke="#ff8f1f", stroke_width=2.6)
    s.close()
    return s.out()


def c08():
    s = Svg()
    s.bg(s.lin((0, 512), (512, 0), [(0, "#1a0d24"), (0.5, "#3a1730"), (1, "#6b2a30")]))
    c = (180, 332)
    s.glow(c, 290, "#ff5a18", 0.5)
    sp = Spine(c, U, 420, 0.10)
    s.path(flame(sp, 132, 0.54, WIDE), "#000", filter=s.blur(14), opacity=0.5, transform="translate(8 20)")
    puffy(s, flame(sp, 130, 0.54, WIDE), [(0, "#ff8a22"), (0.5, "#ee4d0e"), (1, "#a01a08")], (110, 400), (440, 80), "#5a0a02", "#ffc070", 20, 0.55, 0.75)
    puffy(s, flame(Spine(c, U, 330, 0.10), 108, 0.42, WIDE, flip=True), [(0, "#ffe27a"), (0.5, "#ffab24"), (1, "#f0640e")], (110, 400), (360, 150), "#c03c04", "#fff3c0", 16, 0.6, 0.7)
    s.path(circle(c, 94), "#b83204", filter=s.blur(7), opacity=0.9)
    cells, o = plates(c, 90, 37, 12, 0.05, 0.13)
    s.path(o, s.rad(add(c, (-30, 30)), 130, [(0, "#fff0a8"), (0.5, "#ff9a1c"), (1, "#e2440a")]))
    for poly, n, g in cells:
        k = lit(n, (-0.35, -0.75, 0.56))
        base = ramp(["#2a1726", "#4d2c3a", "#805048", "#b87f5e", "#e6b98a"], 0.08 + 0.8 * k)
        d = rounded([poly[i] for i in range(0, len(poly))], 0.5) if False else pd(poly)
        s.path(d, base, stroke=mix(base, "#140810", 0.6), stroke_width=2, stroke_linejoin="round")
        s.open(clip_path=s.clip(d))
        s.path(d, "none", stroke="#120610", stroke_width=13, filter=s.blur(4), opacity=0.7, transform="translate(-3 -5)")
        s.path(d, "none", stroke="#ffe0b8", stroke_width=6, filter=s.blur(1.8), opacity=0.6, transform="translate(2 3.5)")
        s.close()
    s.path(taper([polar(c, 80, math.radians(q)) for q in range(215, 285, 6)], 8), "#fff0dc", opacity=0.65, filter=s.blur(1))
    for p, r in (((84, 148), 15), ((392, 382), 14), ((318, 446), 9)):
        o2 = plates(p, r, int(p[0]), 6, 0, 0.12)[1]
        puffy(s, o2, [(0, "#b87f5e"), (1, "#3a1f2a")], add(p, (-r, -r)), add(p, (r, r)), "#120610", "#ffe0b8", 5)
    return s.out()


def c09():
    s = Svg()
    s.bg(s.rad((170, 340), 470, [(0, "#1d0c1c"), (0.6, "#0a0714"), (1, "#04030a")]))
    rnd = random.Random(2)
    it = [(rnd.uniform(0, 512), rnd.uniform(0, 512), rnd.choice([0.5, 0.5, 1]), "#8fa0d8", rnd.choice([0.4, 0.8])) for _ in range(130)]
    dots(s, it)
    c = (146, 366)
    tg = [(-0.9, -1.5, 0.62), (-0.35, -0.5, 1.0), (0.25, 0.55, 0.9), (0.85, 1.6, 0.66)]
    s.glow(c, 230, "#ff6a1a", 0.5)
    stardust(s, Spine(c, math.radians(-30), 480, -0.34), 92, 500, 9000, 8, ["#3a1030", "#8a1c34", "#e0441c", "#ff8f2a", "#ffc75a", "#fff0b8"], tg, 0.0)
    cells, o = plates(c, 70, 12, 11, 0.07, 0.06)
    s.path(o, "#07040a")
    pts = []
    for poly, n, g in cells:
        for _ in range(250):
            w = [rnd.random() ** 2 for _ in poly]
            m = sum(w)
            p = add(g, mul(sub((sum(w[i] * poly[i][0] for i in range(len(poly))) / m, sum(w[i] * poly[i][1] for i in range(len(poly))) / m), g), 5))
            if inside(p, poly):
                k = lit(n, (0.6, -0.55, 0.58))
                if rnd.random() < 0.25 + k:
                    pts.append((p[0], p[1], rnd.choice([0.5, 1, 1.5]), ramp(["#4a2436", "#a05a48", "#ffc890", "#fff3dc"], round(k * 8) / 8), 1))
        for i in range(len(poly)):
            for _ in range(2):
                p = lerp(poly[i], poly[(i + 1) % len(poly)], rnd.random())
                pts.append((p[0], p[1], rnd.choice([1, 1.5]), "#ffa03a", 1))
    for _ in range(900):
        a = rnd.uniform(0, 6.283)
        p = polar(c, 74 + abs(rnd.gauss(0, 7)), a)
        pts.append((p[0], p[1], rnd.choice([0.5, 1, 1.5]), rnd.choice(["#ffc75a", "#ff8f2a", "#fff0b8"]), 1))
    dots(s, pts)
    return s.out()


def c10():
    s = Svg()
    s.bg(s.lin((0, 0), (0, 512), [(0, "#180c22"), (0.55, "#5a1c22"), (0.78, "#b8431a"), (1, "#2a0c10")]))
    hit = (226, 372)
    s.glow(hit, 360, "#ff7a1a", 0.85, 0.45)
    for pts, col in (([(-10, 330), (50, 276), (92, 306), (140, 262), (196, 330), (320, 338), (380, 268), (430, 310), (470, 280), (522, 322), (522, 420), (-10, 420)], "#471520"),):
        s.path(pts, col)
    sp = Spine((226, 322), math.radians(-57), 460, 0.0)
    s.path(flame(sp, 92, 0.78, WIDE), "#ff5a10", filter=s.blur(16), opacity=0.75)
    s.path(flame(sp, 88, 0.78, WIDE), s.lin(hit, (470, 0), [(0, "#ff7a1a"), (1, "#c8300a")]))
    s.path(flame(sp, 70, 0.72, WIDE, flip=True), "#ffae2e")
    s.path(flame(sp, 54, 0.6, WIDE), "#fff0b4")
    rnd = random.Random(4)
    spikes = []
    for i in range(17):
        a = math.radians(-176 + i * 10.75)
        ln = (190 if i % 2 == 0 else 118) * (0.62 + 0.38 * abs(math.cos(a))) * rnd.uniform(0.85, 1.12)
        spikes.append((a, ln))
    for k, col in ((1.0, "#e2480c"), (0.74, "#ff9a22"), (0.48, "#ffe68e")):
        pts = []
        for i, (a, ln) in enumerate(spikes):
            pts.append(add(hit, (math.cos(a) * ln * k, math.sin(a) * ln * k * 0.62)) + (1,))
            if i + 1 < len(spikes):
                m = (a + spikes[i + 1][0]) / 2
                pts.append(add(hit, (math.cos(m) * 72 * k, math.sin(m) * 50 * k)))
        s.path(smooth(pts + [(hit[0] + 60, hit[1] + 14, 1), (hit[0] - 60, hit[1] + 14, 1)], True, 4), col)
    c = (222, 330)
    s.path(circle(c, 62), "#ffce62", filter=s.blur(8))
    lava_rock(s, c, 62, 8, 11, 0.07, ["#1a0d14", "#3a2028", "#6a4038", "#a87250", "#e0b080"])
    ground = [(-10, 392), (60, 384), (110, 398), (150, 380), (186, 394), (228, 386), (268, 396), (306, 378), (350, 396), (410, 384), (522, 394), (522, 520), (-10, 520)]
    s.path(ground, s.lin((0, 380), (0, 512), [(0, "#3d1418"), (1, "#0c0509")]))
    s.path(pd(ground[:11], False), "none", stroke="#ffb43a", stroke_width=5, stroke_linejoin="round")
    for l, w in (([(226, 392), (214, 424), (240, 446), (222, 512)], 10), ([(170, 392), (138, 428), (146, 452), (96, 500)], 8), ([(288, 390), (318, 426), (308, 450), (364, 500)], 8), ([(350, 398), (410, 424), (470, 440)], 5), ([(112, 400), (58, 424), (10, 436)], 5)):
        n = [lerp(l[i], l[i + 1], t / 6) for i in range(len(l) - 1) for t in range(6)] + [l[-1]]
        s.path(taper(n, w * 2, lambda t: (1 - t) ** 0.7), "#ff7a1a")
        s.path(taper(n, w, lambda t: (1 - t) ** 0.8), "#ffe9a0")
    for p, r, sd in (((76, 252), 19, 1), ((132, 178), 12, 2), ((398, 262), 20, 3), ((446, 330), 13, 4), ((44, 336), 12, 5), ((352, 210), 9, 6)):
        poly_rock(s, p, r, sd, ["#1a0a10", "#3a1a20", "#7a3c2c", "#d08048", "#ffd890"], "#ffa030", 16)
    return s.out()


ICONS = [c01, c02, c03, c04, c05, c06, c07, c08, c09, c10]
