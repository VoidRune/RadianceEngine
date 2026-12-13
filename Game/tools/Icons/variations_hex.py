from svgkit import *
from variations_ember import puffy, glass, lead_bg, flame

S3 = math.sqrt(3)
NIGHT = [(0, "#0f4463"), (0.55, "#082338"), (1, "#040e1b")]


def ring7(size):
    return [(0, 0)] + [polar((0, 0), size * S3, math.pi / 3 * k) for k in range(6)]


def h01():
    s = Svg()
    s.bg("#0b5a80")
    s.path([(0, 0), (512, 0), (0, 512)], "#0d668f")
    r, g = 50, 4.5
    rows = [(-1.5, 4), (-0.5, 5), (0.5, 4), (1.5, 3), (2.5, 2)]
    for row, n in ((0, 3), (1, 4), (2, 3), (3, 2), (4, 1)):
        for i in range(n):
            x = 256 + (i - (n - 1) / 2) * r * S3 * 1.12
            y = 112 + row * r * 1.5 * 1.0 * 0.98
            c = (x, y)
            col = "#f1fdff" if (row, i) in ((1, 1),) else "#8eeaff" if x < 255 else "#3cc4ee" if x > 257 else "#63d9f8"
            s.path(rounded(hexagon(c, r), 7), col)
    return s.out()


def h02():
    s = Svg()
    s.bg(s.rad((256, 230), 380, [(0, "#17455c"), (0.7, "#0b1f30"), (1, "#060f1a")]))
    ink = "#02060c"
    size = 80
    cells = [add((256, 258), q) for q in ring7(size)]
    s.path(multi([hexagon(c, size + 2) for c in cells]), ink, stroke=ink, stroke_width=34, stroke_linejoin="round")
    for i, c in enumerate(cells):
        h = hexagon(c, size - 8)
        tone = [("#8beeff", "#35c3ec"), ("#1f9fce", "#12709d"), ("#1a8fbe", "#0f638e"), ("#2fb5e2", "#1886b4"), ("#56d3f5", "#259fcc"), ("#7be4fb", "#2fafda"), ("#3fc0ea", "#1a8dbb")][i]
        s.path(h, tone[1], stroke=ink, stroke_width=5)
        s.path([h[2], h[3], h[4], lerp(h[4], h[5], 0.25), lerp(c, h[0], 0.1), lerp(h[1], h[2], 0.55)], tone[0])
        e = hexagon(c, size - 19)
        s.path(taper([lerp(e[2], e[3], t / 10) for t in range(2, 11)] + [lerp(e[3], e[4], t / 10) for t in range(1, 6)], 9), "#f4feff", opacity=1 if i in (0, 4, 5, 6) else 0.55)
    c = cells[2]
    k = [add(c, p) for p in ((-64, -34), (-30, -20), (-18, 6), (8, 2), (20, 34), (46, 40))]
    s.path(pd(k, False), "none", stroke=ink, stroke_width=9, stroke_linejoin="miter")
    s.path(pd([k[2], add(c, (-30, 30)), add(c, (-24, 54))], False), "none", stroke=ink, stroke_width=7)
    s.path(pd([k[3], add(c, (26, -22))], False), "none", stroke=ink, stroke_width=6)
    for p, r, a in (((454, 432), 15, 0.3), ((404, 474), 10, 0.9), ((482, 378), 8, 0)):
        tri = [polar(p, r * m, a + q) for m, q in ((1.5, 0), (1, 2.2), (1.1, 4))]
        s.path(tri, "#56d3f5", stroke=ink, stroke_width=11, stroke_linejoin="round")
        s.path(tri, "#56d3f5")
    return s.out()


def h03():
    s = Svg()
    s.bg(s.rad((256, 240), 380, [(0, "#123f5c"), (1, "#050f1c")]))
    s.glow((256, 256), 260, "#1fb9e6", 0.45)
    c = (256, 256)
    v, m, i = hexagon(c, 206), hexagon(c, 150, math.pi / 6), hexagon(c, 98)
    L = (-0.5, -0.86)
    def tone(p, d, z):
        n = norm(sub(p, c))
        return ramp(AZURE, clamp(0.46 + d * (n[0] * L[0] + n[1] * L[1]) + z))
    s.path(v, "#02080f", stroke="#02080f", stroke_width=20, stroke_linejoin="round")
    rnd = random.Random(5)
    def tri(*p, d=0.3, z=0.0):
        g = centroid(p)
        col = tone(g, d, z + rnd.uniform(-0.05, 0.05))
        s.path(p, col, stroke=col, stroke_width=1.2, stroke_linejoin="round")
    for k in range(6):
        n = (k + 1) % 6
        e = lerp(v[k], v[n], 0.5)
        tri(v[k], e, m[k], d=0.42, z=-0.04)
        tri(e, v[n], m[k], d=0.36, z=-0.14)
        tri(v[n], m[k], m[n], d=0.3, z=0.08)
        tri(m[k], i[n], i[k], d=0.34, z=0.02)
        tri(m[k], m[n], i[n], d=0.24, z=0.16)
    core = [lerp(c, i[k], 0.48) for k in range(6)]
    for k in range(6):
        n = (k + 1) % 6
        tri(i[k], i[n], core[k], d=-0.2, z=0.24)
        tri(i[n], core[k], core[n], d=-0.28, z=0.18)
    s.path(core, s.lin(core[2], core[5], [(0, "#f4feff"), (1, "#6fe0fb")]))
    s.path(pd(v), "none", stroke="#bdf3ff", stroke_width=3, stroke_linejoin="round", opacity=0.8)
    for p, r in ((lerp(v[2], v[3], 0.5), 34), (m[4], 18)):
        s.path([polar(p, r if q % 2 == 0 else r * 0.14, math.pi / 4 * q) for q in range(8)], "#ffffff")
    return s.out()


def dome_cells(d, size, gap, shrink_fn=None, sub_=5, rows=range(-9, 10), cols=range(-9, 10), keep=0.12):
    out = []
    for q in grid(size, rows, cols):
        if length(q) > 1.75:
            continue
        n = d.n3(q)
        if n[2] < keep:
            continue
        k = gap * (shrink_fn(q) if shrink_fn else 1)
        out.append((q, n, [d.at(p) for p in hexagon(q, size * k, 0, sub_)]))
    return out


def h04():
    s = Svg()
    s.bg(s.rad((250, 220), 420, [(0, "#0f4160"), (0.6, "#061a2a"), (1, "#030a14")]))
    d = Dome((330, 330), 330, -0.62, -0.42)
    cells = []
    for q, n, poly in dome_cells(d, 0.2, 0.9, keep=0.0):
        e = length((q[0] / 0.98, q[1] / 0.86))
        if e < 1.0:
            cells.append((e, n, poly, d.at(q)))
    xs, ys = [p[0] for c in cells for p in c[2]], [p[1] for c in cells for p in c[2]]
    k = 440 / max(max(xs) - min(xs), max(ys) - min(ys))
    o = ((min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2)
    fit = lambda p: (256 + (p[0] - o[0]) * k, 256 + (p[1] - o[1]) * k)
    cells = [(e, n, [fit(p) for p in poly], fit(g)) for e, n, poly, g in cells]
    hot = min(cells, key=lambda c: length(sub(c[3], (205, 215))))[3]
    s.glow((250, 256), 280, "#12a0d8", 0.6)
    s.open(opacity=0.5, transform="translate(16 18)")
    for e, n, poly, g in cells:
        s.path(poly, "#063a58", stroke="#0a5c88", stroke_width=5)
    s.close()
    s.open(filter=s.blur(8), style="mix-blend-mode:screen", opacity=0.9)
    for e, n, poly, g in cells:
        s.path(pd(poly), "none", stroke="#22b8ee", stroke_width=9)
    s.close()
    rnd = random.Random(4)
    for e, n, poly, g in sorted(cells, key=lambda c: c[0], reverse=True):
        h = clamp(1 - length(sub(g, hot)) / 200)
        col = ramp(AZURE, 0.26 + 0.2 * e * e + 0.56 * h ** 1.3 + rnd.uniform(-0.06, 0.06))
        a, b = min(poly, key=lambda p: p[0] + p[1]), max(poly, key=lambda p: p[0] + p[1])
        s.path(poly, s.lin(a, b, [(0, mix(col, "#eafcff", 0.5)), (0.45, col), (1, mix(col, "#02101c", 0.55))]), stroke=mix(col, "#d8f8ff", 0.6), stroke_width=3, opacity=f"{0.97 - 0.25 * max(0, e - 0.6):.2f}")
        c = centroid(poly)
        s.path([add(c, mul(sub(p, c), 0.8)) for p in poly], "none", stroke=mix(col, "#ffffff", 0.4), stroke_width=1.4, opacity=0.55)
    s.glow(hot, 170, "#c8f6ff", 0.85, 0.4)
    it = []
    for _ in range(44):
        c = rnd.choice([c for c in cells if c[0] > 0.8])
        p = add(c[3], (rnd.gauss(0, 30), rnd.gauss(0, 30)))
        it.append((p[0], p[1], rnd.choice([1, 1.5, 2.5]), "#bdf3ff", 0.8))
    dots(s, it)
    return s.out()


def heater(c, w, h, n=40):
    x, y = c
    top = [(x - w, y - h * 0.84, 1), (x - w * 0.5, y - h * 0.86), (x, y - h, 1), (x + w * 0.5, y - h * 0.86), (x + w, y - h * 0.84, 1),
           (x + w * 1.0, y - h * 0.2), (x + w * 0.72, y + h * 0.48), (x, y + h, 1), (x - w * 0.72, y + h * 0.48), (x - w * 1.0, y - h * 0.2)]
    return smooth(top, True, 4)


def h05():
    s = Svg()
    ink, pale, blue = "#0a1218", "#e6f6f4", "#43c6ea"
    s.bg(ink)
    o, i = heater((256, 258), 176, 212), heater((256, 256), 148, 180)
    s.path(o, "none", stroke=blue, stroke_width=10, stroke_linejoin="miter")
    s.path(i, pale)
    s.open(clip_path=s.clip(pd(i)))
    size = 47
    for q in grid(size, range(-4, 5), range(-4, 5)):
        c = add((256, 244), q)
        h = hexagon(c, size - 4)
        s.path(hexagon(c, size), ink)
        s.path(h, pale if q != (0, 0) else blue)
        k = clamp((c[0] - 130) / 260 * 0.75 + (c[1] - 120) / 400 * 0.5)
        cp = s.clip(pd(h))
        s.open(clip_path=cp)
        n = int(2 + k * 7)
        for j in range(n):
            t = j / 8.0
            x = c[0] + size * 0.86 - t * size * 1.7
            s.path(taper([(x + 22 - u * 4.4, c[1] - 50 + u * 10) for u in range(11)], 4.2 + 3.2 * k * (1 - t), lambda t: 0.55 + 0.45 * t), ink)
        s.close()
    s.close()
    return s.out()


def h06():
    s = Svg()
    lead_bg(s, 21, 24, ["#140b22", "#1d1238", "#2c1d55", "#4a2f78"], (256, 220), w=7)
    o = heater((256, 262), 182, 216)
    s.path(o, "#05080c", stroke="#05080c", stroke_width=26, stroke_linejoin="round")
    s.open(clip_path=s.clip(pd(o)))
    rnd = random.Random(8)
    size = 60
    pal = ["#0a4a78", "#0d74a8", "#1496c8", "#2cbce6", "#6edcf6", "#b8f2ff"]
    gold = {(-1, 0)}
    for r in range(-4, 5):
        for q in range(-4, 5):
            c = (256 + size * S3 * (q + (r & 1) * 0.5), 246 + size * 1.5 * r)
            k = clamp(1 - length(sub(c, (206, 180))) / 330)
            col = ramp(pal, 0.05 + 0.85 * k + rnd.uniform(-0.12, 0.12))
            glass(s, hexagon(c, size), col, "#05080c", 10, 0.35)
    s.close()
    s.path(pd(heater((256, 262), 182, 216)), "none", stroke="#c98f3a", stroke_width=9, stroke_linejoin="miter")
    s.path(pd(heater((255, 260), 183, 217)), "none", stroke="#ffdf9a", stroke_width=2.5, stroke_linejoin="miter", opacity=0.9)
    s.glow((206, 180), 230, "#7fe6ff", 0.4)
    return s.out()


def h07():
    s = Svg()
    s.bg(s.rad((206, 214), 420, [(0, "#0a3450"), (0.6, "#041424"), (1, "#02070f")]))
    hit = (198, 214)
    def warp(p):
        d = sub(p, hit)
        r = length(d)
        n = norm(d)
        return add(p, mul(n, -34 * math.sin(r / 25.0) * math.exp(-r / 130.0) * min(1, r / 24) * 0.9 + 7 * math.exp(-r / 60.0) * min(1, r / 30)))
    segs = {}
    for q in grid(43, range(-7, 8), range(-7, 8)):
        h = hexagon(add((256, 256), q), 43)
        for k in range(6):
            a, b = h[k], h[(k + 1) % 6]
            key = tuple(sorted(((round(a[0]), round(a[1])), (round(b[0]), round(b[1])))))
            key = (round((a[0] + b[0]) / 4), round((a[1] + b[1]) / 4))
            segs[key] = (a, b)
    for blur, w, op in ((7, 4.2, 0.75), (0, 1, 1)):
        at = {"fill": "none", "stroke_linecap": "round", "opacity": op, "style": "mix-blend-mode:screen"}
        if blur:
            at["filter"] = s.blur(blur)
        s.open(**at)
        for a, b in segs.values():
            m = lerp(a, b, 0.5)
            e = length(sub(m, (256, 256))) / 228
            if e > 1.0:
                continue
            r = length(sub(m, hit))
            wave = 0.5 + 0.5 * math.cos(r / 25.0)
            h = clamp(math.exp(-r / 120) * 0.95 + 0.35 * wave * math.exp(-r / 190) + 0.28)
            pts = [warp(lerp(a, b, t / 8)) for t in range(9)]
            s.path(pd(pts, False), "none", stroke=ramp(AZURE, 0.22 + 0.74 * h), stroke_width=f"{(1.6 + 5.4 * h) * w:.1f}", opacity=f"{1 - sstep(0.78, 1.02, e) * 0.75:.2f}")
        s.close()
    s.glow(hit, 130, "#c8f6ff", 0.75, 0.35)
    return s.out()


def slab(s, c, r, pal, k=1.0, depth=22):
    o, i = hexagon(c, r), hexagon(c, r * 0.74)
    s.path(rounded([add(p, (7, 16)) for p in o], 16), "#01060c", filter=s.blur(9), opacity=0.6)
    s.path(rounded([add(p, (0, 10)) for p in o], 14), pal[0])
    s.path(rounded(o, 14), pal[1])
    lights = [0.16, 0.42, 0.86, 1.0, 0.62, 0.28]
    for j in range(6):
        n = (j + 1) % 6
        col = ramp(pal, 0.18 + 0.68 * lights[j])
        s.open(clip_path=s.clip(rounded(o, 14)))
        s.path([o[j], o[n], i[n], i[j]], s.lin(lerp(o[j], o[n], 0.5), lerp(i[j], i[n], 0.5), [(0, mix(col, "#ffffff", 0.18)), (1, mix(col, "#02101c", 0.22))]), stroke=mix(col, "#ffffff", 0.15), stroke_width=1.5)
        s.close()
    s.path(rounded(i, 9), s.lin(i[3], i[0], [(0, pal[2]), (0.5, pal[3]), (1, pal[4])]))
    s.open(clip_path=s.clip(rounded(i, 9)))
    s.path(rounded(i, 9), "none", stroke="#01131f", stroke_width=18, filter=s.blur(7), opacity=0.75, transform="translate(5 9)")
    s.path([add(c, p) for p in ((-r, -r * 0.25), (r * 0.5, -r), (r * 0.1, -r), (-r, -r * 0.62))], "#ffffff", opacity=0.28)
    s.path([add(c, p) for p in ((-r, r * 0.08), (r, -r * 0.92), (r * 0.78, -r), (-r, -r * 0.1))], "#ffffff", opacity=0.14)
    s.close()
    s.path(taper([lerp(o[2], o[3], t / 10) for t in range(1, 10)], 7), "#ffffff", opacity=0.9, transform="translate(6 5)")
    s.path(taper([lerp(o[3], o[4], t / 10) for t in range(1, 7)], 5), "#ffffff", opacity=0.7, transform="translate(-1 8)")


def h08():
    s = Svg()
    s.bg(s.lin((60, 0), (420, 512), [(0, "#1a5775"), (0.5, "#0c2c45"), (1, "#061322")]))
    dim = ["#03131f", "#06324b", "#0a5577", "#0f7aa4", "#2aa7cf", "#8ad8ee"]
    full = ["#04283d", "#0a6a94", "#1093c4", "#22bdea", "#8cecff", "#f0fdff"]
    s.glow((256, 270), 270, "#1fb9e6", 0.4)
    slab(s, (146, 158), 104, dim)
    slab(s, (376, 152), 92, dim)
    slab(s, (134, 366), 84, dim)
    slab(s, (268, 282), 168, full)
    s.path([polar((190, 176), 46 if q % 2 == 0 else 6, math.pi / 4 * q) for q in range(8)], "#ffffff")
    return s.out()


def h09():
    s = Svg()
    s.bg(s.rad((210, 250), 430, [(0, "#0a2c46"), (0.6, "#051321"), (1, "#02060e")]))
    rnd = random.Random(31)
    it = []
    d = Dome((236, 256), 218, -0.25, 0.14)
    for q, n, poly in dome_cells(d, 0.30, 0.94, sub_=1, keep=0.05):
        g = centroid(poly)
        lose = sstep(0.1, 1.0, (g[0] - 210 + (256 - g[1]) * 0.35) / 210)
        bright = clamp(0.42 + 0.5 * (1 - n[2]) + 0.3 * clamp(1 - length(sub(g, (160, 170))) / 180))
        for k in range(6):
            a, b = poly[k], poly[(k + 1) % 6]
            for _ in range(int(length(sub(b, a)) * 1.25)):
                t = rnd.random()
                p = lerp(a, b, t)
                dr = lose * lose * rnd.random() ** 2
                p = (p[0] + rnd.gauss(0, 1.4) + dr * 130, p[1] + rnd.gauss(0, 1.4) - dr * 70 + rnd.gauss(0, 34) * dr)
                it.append((p[0], p[1], rnd.choice([1, 1, 1.5, 2]), ramp(AZURE, round(clamp(bright + rnd.uniform(-.12, .12) - dr * 0.3, 0.3, 1) * 12) / 12), rnd.choice([0.8, 1])))
        for _ in range(int(26 * (1 - lose))):
            w = [rnd.random() for _ in range(6)]
            m = sum(w)
            p = (sum(w[i] * poly[i][0] for i in range(6)) / m, sum(w[i] * poly[i][1] for i in range(6)) / m)
            p = add(g, mul(sub(p, g), 2.4))
            it.append((p[0], p[1], rnd.choice([0.5, 1]), "#0c86b5", 0.8))
    s.glow((170, 190), 230, "#1fa8dc", 0.5)
    dots(s, it)
    s.glow((160, 170), 90, "#c8f6ff", 0.5, 0.3)
    return s.out()


def h10():
    s = Svg()
    s.bg(s.lin((0, 300), (512, 200), [(0, "#072237"), (0.5, "#0c1626"), (1, "#3a120c")]))
    hit = (322, 236)
    A = math.radians(-32)
    s.glow((420, 170), 250, "#ff5a14", 0.6)
    sp = Spine((368, 208), A, 260, 0.0)
    s.path(flame(sp, 70, 0.72), "#ff4a0a", filter=s.blur(12), opacity=0.8)
    s.path(flame(sp, 66, 0.72), "#ee4d0e")
    s.path(flame(Spine((362, 212), A, 200), 50, 0.7, flip=True), "#ff9a22")
    s.path(flame(Spine((354, 217), A, 160), 33, 0.7), "#ffe79a")
    d = Dome((92, 286), 236, 0.95, 0.06, 1.0)
    cells = dome_cells(d, 0.25, 0.9, keep=-0.02)
    s.glow((190, 280), 240, "#1fa8dc", 0.55)
    s.path(circle(d.c, 236), s.rad(d.c, 236, [(0, "#0a4668", 0.15), (0.8, "#0f86b8", 0.4), (1, "#9beeff", 0.9)]))
    s.open(filter=s.blur(4), style="mix-blend-mode:screen", opacity=0.8)
    for q, n, poly in cells:
        s.path(pd(poly), "none", stroke="#22b8ee", stroke_width=6)
    s.close()
    for q, n, poly in cells:
        g = centroid(poly)
        h = clamp(1 - length(sub(g, hit)) / 150)
        col = ramp(AZURE, 0.34 + 0.3 * (1 - clamp(n[2])) + 0.6 * h)
        s.path(poly, col, stroke=mix(col, "#e8fcff", 0.6), stroke_width=2.6, opacity=f"{0.72 + 0.28 * h:.2f}")
    s.path(taper([polar(d.c, 236, math.radians(a)) for a in range(-78, 60, 4)], 11), "#eafcff")
    rnd = random.Random(6)
    for i in range(15):
        a = math.radians(-120 + i * 13 + rnd.uniform(-5, 5))
        ln = rnd.uniform(52, 118)
        s.path(taper([add(polar(hit, 16 + ln * t / 10, a), (0, 0.22 * t * t)) for t in range(11)], rnd.uniform(6, 12), lambda t: (1 - t) ** 0.8 * min(1, 0.3 + 5 * t)), rnd.choice(["#ffb530", "#ffe79a", "#ff7a1a", "#bdf3ff"]))
    s.path([polar(hit, (58 if k % 4 == 0 else 34) if k % 2 == 0 else 13, math.pi / 8 * k + 0.2) for k in range(16)], "#fffbe6")
    s.glow(hit, 100, "#fff0c0", 0.8)
    return s.out()


ICONS = [h01, h02, h03, h04, h05, h06, h07, h08, h09, h10]
