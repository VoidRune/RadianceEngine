from svgkit import *
A = math.radians(135)


def rot2(p, a): return (p[0] * math.cos(a) - p[1] * math.sin(a), p[0] * math.sin(a) + p[1] * math.cos(a))


def e01():
    s = Svg()
    s.bg("#8f1d0c")
    s.path([(0, 512), (0, 330), (330, 0), (512, 0), (512, 60), (60, 512)], "#a3260f")
    sp = Spine((346, 166), A, 330, 0.06)
    s.path(flame(sp, 92, 0.78), "#ff6a1f")
    s.path(flame(Spine((348, 164), A, 250, 0.06), 64, 0.72, FLAME2, flip=True), "#ffb43a")
    s.path(flame(Spine((351, 161), A, 160, 0.04), 37, 0.68, CORE), "#fff3cf")
    for c, r in (((136, 238), 13), ((296, 404), 10)):
        s.path([polar(c, r, math.pi / 2 * k) for k in range(4)], "#ffb43a")
    return s.out()


def e02():
    s = Svg()
    s.bg(s.rad((300, 210), 360, [(0, "#4a1a16"), (0.6, "#260c10"), (1, "#12060a")]))
    ink = "#0a0305"
    sp = Spine((330, 180), A, 330, -0.10)
    o = flame(sp, 94, 0.76)
    s.path(o, "#c9300c", stroke=ink, stroke_width=30, stroke_linejoin="round")
    s.path(o, "#d8380e")
    c = s.clip(pd(o))
    s.open(clip_path=c)
    s.path(flame(Spine((316, 160), A, 330, -0.10), 88, 0.76), "#ff7416")
    s.path(flame(Spine((334, 172), A, 250, -0.08), 68, 0.74, FLAME2), "#ffb42c")
    s.path(flame(Spine((340, 168), A, 160, -0.04), 45, 0.7, CORE), "#fff0b0")
    s.close()
    s.path(taper([polar((330, 180), 80, math.radians(a)) for a in range(-100, 12, 6)], 11), "#fffbe6")
    for p, q, w in (((92, 226), (186, 132), 12), ((56, 196), (112, 140), 8), ((300, 444), (392, 352), 12)):
        l = taper([lerp(p, q, t / 12) for t in range(13)], w)
        s.path(l, "#ff7416", stroke=ink, stroke_width=12, stroke_linejoin="round")
        s.path(l, "#ff7416")
    for c, r in (((206, 110), 13), ((418, 292), 11)):
        e = [polar(c, r * (1 if k % 2 else 1.5), math.pi / 2 * k + 0.3) for k in range(4)]
        s.path(e, "#ffc64a", stroke=ink, stroke_width=14, stroke_linejoin="round")
        s.path(e, "#ffc64a")
    return s.out()


def facet_flame(s, sp, R, stretch, seed, L, shape=FLAME, inner=34, pal=FIRE, head=None):
    out = flame(sp, R, stretch, shape, step=24)
    rnd = random.Random(seed)
    xs, ys = [p[0] for p in out], [p[1] for p in out]
    pts = [(p[0] + rnd.uniform(-.3, .3), p[1] + rnd.uniform(-.3, .3)) for p in out]
    k = 0
    while k < inner:
        q = (rnd.uniform(min(xs), max(xs)), rnd.uniform(min(ys), max(ys)))
        if inside(q, out) and min(length(sub(q, p)) for p in pts) > R * 0.23:
            pts.append(q)
            k += 1
        elif rnd.random() < 0.002:
            break
    head = head or sp.h
    hts = [0 if i < len(out) else rnd.uniform(0.3, 1) * R * 0.6 for i in range(len(pts))]
    for t in delaunay(pts):
        g = mul(add(add(pts[t[0]], pts[t[1]]), pts[t[2]]), 1 / 3)
        if not inside(g, out):
            continue
        a, b, c = [(pts[i][0], pts[i][1], hts[i]) for i in t]
        u, v = [b[i] - a[i] for i in range(3)], [c[i] - a[i] for i in range(3)]
        n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
        m = math.sqrt(sum(x * x for x in n)) or 1
        n = tuple(x / m * (1 if n[2] > 0 else -1) for x in n)
        heat = 1 - length(sub(g, head)) / L
        col = ramp(pal, 0.2 + 0.6 * heat + 0.42 * (lit(n) - 0.5))
        s.path([pts[i] for i in t], col, stroke=col, stroke_width=1.2, stroke_linejoin="round")


def e03():
    s = Svg()
    s.bg(s.rad((320, 190), 400, [(0, "#40151f"), (1, "#100812")]))
    s.glow((330, 180), 240, "#ff5a10", 0.5)
    facet_flame(s, Spine((300, 212), A, 320, 0.04), 84, 0.74, 5, 400)
    tip, l, r, b = (462, 50), (286, 112), (400, 226), (226, 286)
    ml, mr, c = (330, 166), (346, 182), (346, 150)
    tris = [((tip, l, c), "#fffdf0"), ((tip, c, r), "#ffd569"), ((l, c, (268, 226)), "#ffe9a6"), ((c, (268, 226), (312, 252)), "#ffb02e"), ((c, (312, 252), r), "#f77a12"),
            ((l, (268, 226), (214, 222)), "#ffc347"), ((r, (312, 252), (296, 300)), "#c73a08"), (((268, 226), (214, 222), b), "#ff9d22"), (((268, 226), b, (312, 252)), "#ee6a0e"), (((312, 252), b, (296, 300)), "#b52c06")]
    for p, col in tris:
        s.path(p, col, stroke=col, stroke_width=1.5, stroke_linejoin="round")
    for p, r, a in (((136, 190), 17, .4), ((350, 372), 15, 1.0), ((196, 92), 12, .2), ((442, 280), 10, .7)):
        q = [polar(p, r * (1.5 if k % 2 == 0 else 0.8), a + math.pi / 2 * k) for k in range(4)]
        s.path([q[0], q[1], q[2]], "#ffc344")
        s.path([q[0], q[3], q[2]], "#e2500c")
    return s.out()


def strokes(s, sp, R, L, n, seed, pal=FIRE, spread=1.25, curl=1.0, lo=0.12, hi=1.0, w0=20):
    rnd = random.Random(seed)
    items = []
    for _ in range(n):
        v0 = rnd.gauss(0, 0.5)
        v0 = max(-1.05, min(1.05, v0))
        u0 = -R * 0.9 * math.sqrt(max(0, 1 - min(1, v0 * v0))) + rnd.random() ** 1.5 * L * 0.6
        ln = L * rnd.uniform(0.22, 0.5) * (1.15 - 0.4 * abs(v0))
        if u0 + ln > L * 1.05:
            ln = L * 1.05 - u0
        ph, am = rnd.uniform(0, 6.28), rnd.uniform(0.02, 0.1) * R * curl
        pts = []
        for k in range(17):
            u = u0 + ln * k / 16
            if u < 0:
                env = math.sqrt(max(0, 1 - (u / R) ** 2)) * 0.35 + 0.65
            else:
                env = (1 + 0.18 * math.sin(u / L * 5)) * (1 - u / L * 0.72)
            pts.append(sp.at(u, v0 * R * spread * env + am * math.sin(ph + u / R * 2.1) * (1 + u / R * 0.5)))
        heat = 1.02 - abs(v0) * 0.75 - max(0, u0) / L * 0.95 + rnd.uniform(-0.12, 0.1)
        items.append((heat, taper(pts, w0 * rnd.uniform(0.35, 1.2) * (1.1 - 0.45 * clamp(heat)), lambda t: (1 - t) ** 0.8 * min(1, t * 7 + 0.1)), rnd.uniform(0.55, 0.95)))
    items.sort(key=lambda i: i[0])
    for h, p, a in items:
        s.path(p, ramp(pal, lo + (hi - lo) * clamp(h)), opacity=f"{a:.2f}")


def e04():
    s = Svg()
    s.bg(s.rad((330, 180), 420, [(0, "#3d1109"), (0.5, "#1a0708"), (1, "#080308")]))
    sp = Spine((352, 160), A, 400, 0.06, 0.28)
    s.path(flame(sp, 104, 0.72), "#a32a0a", filter=s.blur(22), opacity=0.75)
    for shape, R, st, col, seed, flip in ((FLAME, 90, 0.8, "#7a1606", 2, False), (FLAME, 78, 0.78, "#b32a08", 5, True), (FLAME2, 66, 0.82, "#e2500c", 3, False)):
        s.path(flame(sp, R, st, shape, 0.35, seed, flip=flip), col, filter=s.blur(5), opacity=0.8)
    strokes(s, sp, 74, 370, 260, 21, spread=1.2, curl=2.6, lo=0.2, hi=0.86, w0=24)
    strokes(s, Spine((354, 158), A, 250, 0.06, 0.2), 44, 210, 90, 8, spread=1.0, curl=2.0, lo=0.5, hi=1.0, w0=17)
    s.glow((362, 150), 88, "#ffe09a", 0.75)
    rnd = random.Random(3)
    it = []
    for _ in range(34):
        u, v = rnd.uniform(60, 370), rnd.gauss(0, 80)
        p = sp.at(u, v)
        it.append((p[0], p[1], rnd.choice([1.5, 2, 2.5, 3.5]), ramp(FIRE, rnd.uniform(.5, .85)), 0.9))
    dots(s, it)
    return s.out()


def hatch_flame(s, sp, R, L, col, n=15, seed=2, w=8.0, env=None):
    rnd = random.Random(seed)
    for i in range(n):
        k = (i / (n - 1)) * 2 - 1
        a = math.acos(clamp(-abs(k) * 0.0 + (1 - abs(k)), -1, 1))
        pts = []
        u0 = -R * math.sqrt(1 - k * k) * 0.98
        u1 = L * (1 - 0.55 * abs(k)) * rnd.uniform(0.72, 1.0)
        for j in range(40):
            u = u0 + (u1 - u0) * j / 39
            e = 1.0 if u < 0 else (1 + 0.5 * sstep(0, 1, u / L * 2) * abs(k) - 0.75 * sstep(0.1, 1, u / L))
            pts.append(sp.at(u, k * R * e + 5 * math.sin(u / R * 2.2 + i * 0.5) * sstep(0, 1, u / R)))
        s.path(taper(pts, w, lambda t: min(1, t * 5 + 0.25) * (1 - t) ** 0.75 * (0.55 + 0.45 * abs(math.sin(t * 5 + i)))), col)


def e05():
    s = Svg()
    ink, cream, red = "#17100e", "#ffe3b8", "#ff5c22"
    s.bg(ink)
    sp = Spine((318, 194), A, 360, 0.05)
    dart = [(-2.05, 0, 1), (-1.1, -0.52), (-0.1, -0.98), (1.0, -1.1), (2.6, -1.5, 1), (1.9, -0.8), (3.9, -0.95, 1), (2.9, -0.28), (4.5, 0.05, 1), (2.9, 0.34), (3.7, 1.0, 1), (1.9, 0.82), (2.4, 1.55, 1), (1.0, 1.1), (-0.1, 0.98), (-1.1, 0.52)]
    heart = [(-1.75, 0, 1), (-0.8, -0.42), (0.1, -0.6), (1.5, -0.5, 1), (1.2, -0.12), (2.7, 0.02, 1), (1.2, 0.16), (1.6, 0.56, 1), (0.1, 0.6), (-0.8, 0.42)]
    o, h = flame(sp, 82, 0.95, dart), flame(sp, 70, 0.95, heart)
    s.path(o, ink, stroke=red, stroke_width=10, stroke_linejoin="miter")
    s.open(clip_path=s.clip(pd(o)))
    for i in range(34):
        a = i / 33 * 2 - 1
        sg = 1 if a > 0 else -1
        pts = [sp.at(-150 + 12 * t + 130 * abs(a), sg * (abs(a) * 26 + t * 4.4 * (0.35 + abs(a))) ) for t in range(30)]
        s.path(taper(pts, 9, lambda t: (1 - t) ** 0.6 * min(1, 0.4 + t * 3)), red)
    s.close()
    s.path(h, cream, stroke=ink, stroke_width=13, stroke_linejoin="round")
    s.path(h, cream)
    s.open(clip_path=s.clip(pd(h)))
    for i in range(16):
        u = -70 + i * 14
        s.path(taper([sp.at(u + t * 5, 1 + t * 4.6) for t in range(11)], 5.5, lambda t: t ** 0.5), ink)
    s.close()
    for p, q, w in (((88, 250), (190, 148), 9), ((262, 424), (364, 322), 9), ((60, 190), (110, 140), 6), ((322, 452), (372, 402), 6)):
        s.path(taper([lerp(p, q, t / 10) for t in range(11)], w), cream)
    return s.out()


def lead_bg(s, seed, n, pal, focus, skip=None, lead="#0a0608", w=7):
    rnd = random.Random(seed)
    for poly in voronoi(scatter(n, seed), [(-8, -8), (520, -8), (520, 520), (-8, 520)]):
        g = centroid(poly)
        k = clamp(1 - length(sub(g, focus)) / 420)
        col = ramp(pal, 0.12 + 0.6 * k + rnd.uniform(-0.12, 0.12))
        s.path(poly, s.lin(poly[0], poly[len(poly) // 2], [(0, mix(col, "#ffffff", 0.10)), (1, mix(col, "#000000", 0.25))]), stroke=lead, stroke_width=w, stroke_linejoin="round")


def glass(s, poly, col, lead="#0a0608", w=8, hi=0.28):
    g = centroid(poly)
    r = max(length(sub(p, g)) for p in poly)
    s.path(poly, s.rad(add(g, (-r * 0.3, -r * 0.35)), r * 1.5, [(0, mix(col, "#ffffff", hi)), (0.55, col), (1, mix(col, "#000000", 0.35))]), stroke=lead, stroke_width=w, stroke_linejoin="round")


def ribbons(s, sp, R, L, bands, pal, w=8, seed=1, tip=0.2, cuts=3, u0=0.0, lead="#0a0608"):
    rnd = random.Random(seed)
    def edge(i, u):
        k = i / bands * 2 - 1
        t = u / L
        return k * R * (1 + 0.22 * math.sin(t * 3.0) - (1 - tip) * t ** 1.3) + 9 * math.sin(t * 6 + 0.6) * t
    for i in range(bands):
        k = abs((i + 0.5) / bands * 2 - 1)
        end = L * (1 - 0.42 * k) * rnd.uniform(0.86, 1.0)
        cs = [u0] + [u0 + (end - u0) * ((j + 1) / (cuts + 1)) * rnd.uniform(0.9, 1.1) for j in range(cuts)] + [end]
        for j in range(cuts + 1):
            a, b = cs[j], cs[j + 1]
            us = [a + (b - a) * q / 14 for q in range(15)]
            last = j == cuts
            def vv(ii, u):
                e = edge(ii, u)
                if last:
                    m = (edge(i, u) + edge(i + 1, u)) / 2 + (k * 12 if i * 2 > bands else -k * 12)
                    e = e + (m - e) * ((u - a) / (b - a)) ** 1.5
                return e
            poly = [sp.at(u, vv(i, u)) for u in us] + [sp.at(u, vv(i + 1, u)) for u in us[::-1]]
            heat = 1 - 0.62 * a / L - 0.42 * k + rnd.uniform(-0.05, 0.05)
            glass(s, poly, ramp(pal, 0.22 + 0.62 * clamp(heat)), lead, w)


def mosaic(s, out, n, seed, colour, w=7, lead="#0a0608", bg=None):
    xs, ys = [p[0] for p in out], [p[1] for p in out]
    rnd = random.Random(seed)
    pts = [(x, y) for x, y in scatter(n * 4, seed) if min(xs) - 10 < x < max(xs) + 10 and min(ys) - 10 < y < max(ys) + 10]
    s.path(out, lead, stroke=lead, stroke_width=w * 2.4, stroke_linejoin="round")
    s.open(clip_path=s.clip(pd(out)))
    for poly in voronoi(pts, [(-8, -8), (520, -8), (520, 520), (-8, 520)]):
        glass(s, poly, colour(centroid(poly), rnd), lead, w)
    s.close()


def e06():
    s = Svg()
    lead_bg(s, 11, 22, ["#170a1e", "#2a0f33", "#5a1538", "#8c2030"], (330, 180), w=8)
    c = (340, 172)
    sp = Spine(c, A, 330, 0.08)
    heat = lambda a, b: lambda g, r: ramp(FIRE, a + (b - a) * clamp(1 - length(sub(g, c)) / 330) + r.uniform(-0.05, 0.05))
    mosaic(s, flame(sp, 102, 0.68), 19, 3, heat(0.22, 0.52))
    mosaic(s, flame(Spine(add(c, (2, -2)), A, 260, 0.08), 72, 0.66, FLAME2, flip=True), 20, 8, heat(0.46, 0.78))
    s.path(flame(Spine(add(c, (6, -6)), A, 160), 40, 0.66, CORE), s.rad(add(c, (12, -14)), 130, [(0, "#ffffff"), (0.5, "#fff0b0"), (1, "#ffc95a")]), stroke="#0a0608", stroke_width=9, stroke_linejoin="round")
    s.glow(c, 240, "#ffb040", 0.32)
    return s.out()


def bundle(k, t, tongues, R, tip=0.06, flare=0.2):
    best = min(tongues, key=lambda q: abs(q[0] - k))
    tt = clamp(t / best[2])
    v = k * (1 + flare * math.sin(min(t, 1) * 3.1))
    m = sstep(0.18, 0.95, tt)
    return (v + (best[1] + (k - best[0]) * tip - v) * m) * R, best[2]


TONGUES = [(-0.82, -1.25, 0.62), (-0.42, -0.62, 0.86), (0.0, 0.05, 1.0), (0.42, 0.72, 0.8), (0.82, 1.3, 0.56)]


def filaments(s, sp, R, L, n, seed, pal, tongues=TONGUES, w=2.2, lo=0.3, glow=7, inner=0.12):
    rnd = random.Random(seed)
    paths = []
    for i in range(n):
        k = (i + 0.5) / n * 2 - 1
        r = R * (inner + (1 - inner) * abs(k))
        sg = 1 if k > 0 else -1
        pts = [sp.at(-r * math.cos(a), sg * r * math.sin(a)) for a in [math.pi / 2 * t / 14 for t in range(14)]]
        end = bundle(k, 0, tongues, R)[1]
        for j in range(44):
            t = end * j / 43
            v = bundle(k, t, tongues, R)[0]
            v = sg * r + (v - sg * r) * sstep(0, 0.2, t)
            pts.append(sp.at(t * L, v))
        paths.append((abs(k), pts))
    for blur, mw, op in ((glow, 4, 0.5), (0, 1, 1)):
        at = {"fill": "none", "stroke_linecap": "round", "stroke_linejoin": "round", "style": "mix-blend-mode:screen", "opacity": op}
        if blur:
            at["filter"] = s.blur(blur)
        s.open(**at)
        for k, pts in sorted(paths, key=lambda e: -e[0]):
            c = ramp(pal, lo + (1 - lo) * (1 - k) ** 1.1)
            s.path(taper(pts, w * mw * (1.9 - k * 0.7), lambda t: min(1, 0.75 + t) * (1 - t) ** 0.45), s.rad(sp.h, L * 1.05, [(0, mix(c, "#ffffff", 0.25)), (0.4, c), (1, mix(c, pal[2], 0.7))]))
        s.close()


def e07():
    s = Svg()
    s.bg(s.rad((350, 160), 430, [(0, "#2a0b0a"), (0.6, "#0f0508"), (1, "#060306")]))
    filaments(s, Spine((352, 160), A, 380, 0.05, 0.22), 98, 400, 24, 4, FIRE, w=3.2)
    s.glow((352, 160), 100, "#ffc860", 0.8, 0.5)
    s.path(circle((352, 160), 17), "#fffbe6")
    return s.out()


def puffy(s, outline, stops, a, b, dark="#3a0600", light="#fff0c0", depth=16, rim=0.75, shade=0.75):
    d = pd(outline)
    s.path(d, s.lin(a, b, stops))
    s.open(clip_path=s.clip(d))
    s.path(d, "none", stroke=dark, stroke_width=depth * 2, filter=s.blur(depth * 0.6), opacity=shade, transform=f"translate({-depth * .5:.1f} {-depth * .8:.1f})")
    s.path(d, "none", stroke=light, stroke_width=depth * 0.7, filter=s.blur(depth * 0.3), opacity=rim, transform=f"translate({depth * .35:.1f} {depth * .55:.1f})")
    s.close()


def e08():
    s = Svg()
    s.bg(s.lin((0, 0), (512, 512), [(0, "#57201c"), (0.5, "#2f1119"), (1, "#170912")]))
    c = (338, 176)
    s.glow(c, 270, "#ff5a18", 0.5)
    ang = math.radians(146)
    plump = [(0, 1.0), (-0.72, 0.74), (-1.02, 0), (-0.72, -0.74), (0, -1.0), (1.1, -1.06), (2.3, -1.5, 1), (1.8, -0.74), (2.7, -0.74), (3.7, -0.86, 1), (2.9, -0.2), (4.6, 0.1, 1), (2.7, 0.36), (3.5, 1.15, 1), (2.0, 0.72), (2.2, 1.5, 1), (1.0, 1.08)]
    sp = Spine(c, ang, 330, -0.24)
    s.path(flame(sp, 98, 0.82, plump), "#000", filter=s.blur(14), opacity=0.5, transform="translate(8 20)")
    puffy(s, flame(sp, 96, 0.82, plump), [(0, "#ff8a22"), (0.55, "#e8450c"), (1, "#9a1806")], (340, 90), (180, 440), "#4a0802", "#ffc070", 20, 0.6, 0.8)
    puffy(s, flame(Spine((343, 171), ang, 270, -0.24), 69, 0.78, plump), [(0, "#ffd050"), (0.6, "#ff9a1c"), (1, "#ea5a0c")], (350, 110), (190, 360), "#b83604", "#fff0b0", 18, 0.6, 0.7)
    puffy(s, flame(Spine((348, 166), ang, 200, -0.2), 42, 0.72, CORE), [(0, "#ffffff"), (0.5, "#fff0a8"), (1, "#ffc040")], (370, 130), (270, 240), "#f08a14", "#ffffff", 12, 0.8, 0.6)
    s.path(taper([polar(c, 80, math.radians(q)) for q in range(268, 345, 6)], 12), "#fff2c8", opacity=0.85)
    for p, r in (((112, 128), 13), ((424, 318), 11), ((196, 78), 8)):
        s.path(circle(p, r), s.rad(add(p, (-r * .3, -r * .3)), r * 1.2, [(0, "#fff0b0"), (0.5, "#ff9a22"), (1, "#c8380a")]))
    return s.out()


def e09():
    s = Svg()
    s.bg(s.rad((350, 160), 440, [(0, "#1e0a12"), (1, "#05040a")]))
    stardust(s, Spine((352, 160), A, 400, 0.05, 0.12), 88, 400, 7000, 12, FIRE, [(-0.8, -1.0, 0.5), (-0.4, -0.5, 0.8), (0.05, 0.0, 1.0), (0.45, 0.55, 0.74), (0.8, 1.0, 0.46)])
    s.glow((352, 160), 190, "#ff7a1a", 0.45)
    s.glow((352, 160), 66, "#fff0c0", 0.9, 0.5)
    return s.out()


def stardust(s, sp, R, L, n, seed, pal, tongues=TONGUES, head=0.34, lo=0.2):
    rnd = random.Random(seed)
    it = []
    for _ in range(n):
        if rnd.random() < head:
            a, r = rnd.uniform(0, 6.283), R * rnd.random() ** 0.6
            p = add(sp.h, polar((0, 0), r, a))
            h = 1 - r / R * 0.5
            sz = rnd.choice([0.5, 1, 1, 1.5, 2])
        else:
            k = clamp(rnd.gauss(0, 0.5), -1, 1)
            end = bundle(k, 0, tongues, R)[1]
            t = rnd.random() ** 1.1 * end
            p = sp.at(t * L, bundle(k, t, tongues, R, 0.10)[0] + rnd.gauss(0, R * 0.045))
            h = 0.92 - 0.6 * t - abs(k) * 0.28
            sz = rnd.choice([0.5, 1, 1.5, 1.5, 2, 2.5]) * (1.1 - 0.4 * t / end)
            if rnd.random() < 0.03:
                p = add(p, (rnd.gauss(0, 26), rnd.gauss(0, 26)))
        it.append((p[0], p[1], sz, ramp(pal, round(clamp(h + rnd.uniform(-.08, .08), lo, 1) * 14) / 14), rnd.choice([0.6, 0.8, 1])))
    dots(s, it)


def e10():
    s = Svg()
    s.bg(s.lin((0, 512), (512, 0), [(0, "#0d0a14"), (0.5, "#2b0e14"), (1, "#4a130c")]))
    tip = (214, 300)
    s.glow((270, 240), 330, "#ff5a14", 0.6)
    def tw(p, q, w0, w1):
        n = perp(norm(sub(q, p)))
        return [add(p, mul(n, w0)), add(q, mul(n, w1)), sub(q, mul(n, w1)), sub(p, mul(n, w0))]
    butt = (-20, 530)
    shaft = tw(butt, (176, 338), 24, 13)
    s.path(shaft, "#0a0406", stroke="#0a0406", stroke_width=12, stroke_linejoin="round")
    s.path(shaft, s.lin((60, 420), (104, 462), [(0, "#c98a4a"), (0.3, "#7a4524"), (1, "#24100e")]))
    for k in range(3):
        p = lerp((28, 484), (140, 372), k / 2.4)
        s.path(tw(add(p, (-5, 5)), add(p, (5, -5)), 25 - k * 3, 25 - k * 3), s.lin(add(p, (-18, -18)), add(p, (18, 18)), [(0, "#ffd98a"), (0.5, "#b8742a"), (1, "#4a2410")]), stroke="#0a0406", stroke_width=6, stroke_linejoin="round")
    for sg in (1, -1):
        q = [(0, 10), (34, 24), (66, 22), (92, 8), (70, 10), (40, 6), (10, -2)]
        d = norm((1, -1))
        n = perp(d)
        pr = [add((160, 354), add(mul(d, u), mul(n, sg * v))) for u, v in q]
        prong = smooth([(a, b, 1 if i in (0, 3, 6) else 0) for i, (a, b) in enumerate(pr)], True, 3)
        s.path(prong, s.lin((170, 300), (230, 360), [(0, "#ffdf9a"), (0.5, "#c27a2c"), (1, "#5a2a12")]), stroke="#0a0406", stroke_width=7, stroke_linejoin="round")
    for i, a in enumerate((-150, -120, 30, 60)):
        ln = (96, 120, 120, 96)[i]
        s.path(taper([polar(tip, 14 + ln * t / 10, math.radians(a) + 0.02 * t) for t in range(11)], 20, lambda t: (1 - t) ** 0.8 * min(1, 0.3 + t * 5)), "#ff8f1f", opacity=0.9)
    sp = Spine((366, 148), A, 220, 0.04)
    s.path(flame(sp, 84, 0.44), "#ff5a10", filter=s.blur(12), opacity=0.8)
    s.path(flame(sp, 80, 0.46), s.lin((430, 80), (220, 290), [(0, "#ff8a1e"), (1, "#d83a0a")]))
    s.path(flame(Spine((370, 144), A, 200), 60, 0.5, FLAME2, flip=True), "#ffb530")
    s.path(flame(Spine((374, 140), A, 160), 37, 0.6, CORE), "#fff4cc")
    s.path([polar(tip, (44 if k % 4 == 0 else 26 if k % 2 == 0 else 10), math.pi / 8 * k + math.pi / 4) for k in range(16)], "#fff4cc")
    s.glow(tip, 80, "#ffd070", 0.8)
    return s.out()


ICONS = [e01, e02, e03, e04, e05, e06, e07, e08, e09, e10]
