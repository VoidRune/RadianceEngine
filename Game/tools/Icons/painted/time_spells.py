import json

from kit import *
from shadow_spells import frame, hero

SILVER = ["#05070c", "#141a26", "#2c3646", "#54647c", "#8fa2bb", "#cfdbe9", "#ffffff"]
GILT = ["#0c0602", "#2e1806", "#6a3c0c", "#b4741c", "#eeb247", "#ffe49a", "#fffdf2"]
GLASS = ["#0a1826", "#1c3a54", "#3f7396", "#86bfd8", "#c8ecf6", "#f2fcff", "#ffffff"]
TBG = ("#2a2438", "#0e0c18", "#040308")
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "hourglass_shapes.json")) as fh:
    HOUR = json.load(fh)


def scene(s, draw):
    """Paints something once and returns an id, so every shard can show its own piece of it."""
    keep, s.body = s.body, []
    draw()
    i = s.uid()
    s.defs.append(f'<g id="{i}">{"".join(s.body)}</g>')
    s.body = keep
    return i


def void(s, c, r=300, hot=1.0):
    s.bg("#050409")
    s.path("M0 0H512V512H0Z", s.rad(c, r * 1.25, [(0, "#8a5a1c", 0.9), (0.3, "#4a2c30", 0.7), (0.7, "#1a1430", 0.6), (1, "#07060f", 0)]))
    s.path("M0 0H512V512H0Z", "#5a3f86", filter=s.mottle(0.008, 0.012, 7, 5, 0.52), opacity=0.45)
    s.sparks(120, lambda q: (q.uniform(0, 512), q.uniform(0, 512)), GILT, 0.8, 1, (0.8, 1, 1.4, 2))
    s.glow(c, r * 0.75, "#ffb54a", 0.95 * hot, 0.4)
    s.glow(c, r * 0.28, "#fff6d8", 1.0 * hot, 0.6)


def land(s, pal=SILVER, sun=(256, 170), warm=False):
    s.path("M-200-200H712V712H-200Z", s.lin((0, -40), (0, 420), [(0, ramp(pal, 0.28)), (0.6, ramp(pal, 0.58)), (1, ramp(pal, 0.84))]))
    s.path("M-200-200H712V712H-200Z", ramp(pal, 0.9), filter=s.mottle(0.005, 0.016, 6, 5, 0.54), opacity=0.5)
    s.path(circle(sun, 60, 60), ramp(pal, 0.98))
    s.glow(sun, 190, ramp(pal, 0.92), 0.8, 0.4)
    for y, amp, tone, sd in ((318, 74, 0.52, 3), (368, 60, 0.34, 5), (430, 44, 0.16, 8)):
        rnd = random.Random(sd)
        top, x, up = [], -200, True
        while x < 712:
            top.append((x, y - (rnd.uniform(0.35, 1.0) * amp if up else -rnd.uniform(0, 0.3) * amp)))
            x += rnd.uniform(24, 58)
            up = not up
        s.path(top + [(712, 712), (-200, 712)], s.lin((0, y - amp), (0, y + 120), [(0, ramp(pal, tone + 0.14)), (1, ramp(pal, tone - 0.1))]))


def cells(c, seed, rays_=13, radii=(0, 40, 92, 160, 250, 400), jag=0.3, split=0.35):
    """Impact break: jagged rays crossed by bent arcs, so neighbours share every edge."""
    rnd = random.Random(seed)
    ang = []
    for i in range(rays_):
        ang.append(2 * math.pi * (i + rnd.uniform(-0.3, 0.3)) / rays_)
    grid = []
    for i in range(rays_):
        col = []
        for j, r in enumerate(radii):
            w = 2 * math.pi / rays_
            col.append(polar(c, r * rnd.uniform(0.84, 1.16) if 0 < j < len(radii) - 1 else r, ang[i] + rnd.uniform(-jag, jag) * w * 0.5 * (j > 0)))
        grid.append(col)
    mids = {}
    def mid(i, j):
        if (i, j) not in mids:
            p, q = grid[i][j], grid[(i + 1) % rays_][j]
            mids[i, j] = add(lerp(p, q, rnd.uniform(0.35, 0.65)), mul(norm(sub(lerp(p, q, 0.5), c)), rnd.uniform(-0.12, 0.2) * length(sub(p, q))))
        return mids[i, j]
    out = []
    for i in range(rays_):
        n = (i + 1) % rays_
        j = 0
        while j < len(radii) - 1:
            k = j + 1
            if 0 < j < len(radii) - 2 and rnd.random() < split:
                k += 1
            a = [grid[i][q] for q in range(j, k + 1)]
            b = [grid[n][q] for q in range(j, k + 1)]
            poly = a + [mid(i, k)] + b[::-1] + ([mid(i, j)] if j else [])
            if j == 0:
                poly = a + [mid(i, k)] + b[::-1][:-1]
            if j and rnd.random() < 0.45:
                out += [a + [mid(i, k), mid(i, j)], [mid(i, j), mid(i, k)] + b[::-1]]
            else:
                out.append(poly)
            j = k
    return out


def pane(s, poly, use, rnd, shift=(0, 0), turn=0.0, size=1.0, thick=8.0, c=(256, 256), tint=0.5, slide=(0, 0), gold=0.0, deep=None):
    """One slab of glass: thick refracting side, a piece of the scene on its face, bright chipped rim."""
    m = centroid(poly)
    cs, sn = math.cos(turn), math.sin(turn)
    def mv(p, k=1.0):
        x, y = (p[0] - m[0]) * size * k, (p[1] - m[1]) * size * k
        return (m[0] + x * cs - y * sn + shift[0], m[1] + x * sn + y * cs + shift[1])
    face = [mv(p) for p in poly]
    mm = add(m, shift)
    d = norm(sub(c, mm)) if length(sub(c, mm)) > 1 else (0, 1)
    off = deep or mul(d, thick)
    back = [add(p, off) for p in face]
    s.path(back, "#000000", filter=s.blur(6), opacity=0.5)
    n = len(face)
    for i in range(n):
        p, q = face[i], face[(i + 1) % n]
        e = norm(sub(q, p))
        lit = abs(e[0] * 0.6 + e[1] * 0.8)
        s.path([p, q, back[(i + 1) % n], back[i]], s.lin(p, add(p, off), [(0, ramp(GLASS, 0.55 + 0.4 * lit)), (0.5, mix(ramp(GLASS, 0.25 + 0.3 * lit), "#c98a2c", 0.35 + gold * 0.4)), (1, mix(ramp(GLASS, 0.6), "#ffd070", 0.5 + gold * 0.4))]))
    fd = pd(face)
    s.open(clip_path=s.clip(fd))
    s.raw(f'<use href="#{use}" transform="translate({shift[0] + slide[0]:.1f} {shift[1] + slide[1]:.1f}) rotate({math.degrees(turn):.1f} {m[0]:.1f} {m[1]:.1f})"/>')
    a = rnd.uniform(0, 6.28)
    g0, g1 = polar(mm, 90, a), polar(mm, 90, a + math.pi)
    s.path(fd, s.lin(g0, g1, [(0, "#ffffff", round(0.50 * tint, 2)), (0.45, "#ffffff", 0.03), (0.55, "#0a1020", 0.05), (1, "#060a16", round(0.60 * tint, 2))]))
    if rnd.random() < 0.5:
        u = rnd.uniform(-0.3, 0.3) * 80
        ax = norm(sub(g1, g0))
        pp = perp(ax)
        w = rnd.uniform(5, 16)
        s.path([add(add(mm, mul(ax, u + sx * w)), mul(pp, 300 * sy)) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))], "#ffffff", opacity=0.20)
    s.path(fd, "none", stroke="#ffffff", stroke_width=7, filter=s.blur(3), opacity=0.35)
    s.close()
    for i in range(n):
        p, q = face[i], face[(i + 1) % n]
        inner = dot(norm(sub(lerp(p, q, 0.5), mm)), d)
        s.path(pd([p, q], False), "none", stroke=mix("#ffffff", "#ffd27a", clamp(0.5 + 0.5 * inner)), stroke_width=f"{1.2 + 1.5 * max(0, inner):.1f}", stroke_linecap="round", opacity=f"{0.5 + 0.45 * clamp(0.4 + inner):.2f}")


def shatter(s, use, c, polys, seed, burst=34, spin=0.16, shrink=0.93, skip=None, thick=10, slide=16, reach=240):
    rnd = random.Random(seed)
    order = sorted(polys, key=lambda p: -length(sub(centroid(p), c)))
    for p in order:
        m = centroid(p)
        r = length(sub(m, c))
        if skip and skip(m, r):
            continue
        k = math.exp(-r / reach)
        d = norm(sub(m, c)) if r > 1 else (0, -1)
        mv = mul(d, burst * (0.35 + 0.9 * k) * rnd.uniform(0.7, 1.3))
        pane(s, p, use, rnd, mv, rnd.uniform(-spin, spin) * (0.25 + k), shrink - 0.05 * k, thick * rnd.uniform(0.7, 1.3), c, rnd.uniform(0.5, 1.0), (rnd.uniform(-slide, slide), rnd.uniform(-slide, slide)), k)


def flakes(s, n, pos, seed, sizes=(5, 16), pal=GLASS):
    rnd = random.Random(seed)
    for _ in range(n):
        p, r = pos(rnd), rnd.uniform(*sizes)
        a = rnd.uniform(0, 6.28)
        t = [polar(p, r * rnd.uniform(0.9, 1.5), a), polar(p, r * rnd.uniform(0.35, 0.7), a + rnd.uniform(1.5, 2.3)), polar(p, r * rnd.uniform(0.5, 1.0), a + rnd.uniform(3.1, 4.2))]
        s.path(t, s.lin(t[0], t[2], [(0, "#ffffff", 0.95), (0.5, ramp(pal, 0.6), 0.75), (1, "#d99a3c", 0.8)]))
        s.path(pd(t), "none", stroke="#fff3d0", stroke_width=1.1, opacity=0.85)


def traced(s, part, pal, fit, tones=(0.10, 0.98), op=1.0, base=None):
    d = multi(part["shape"])
    s.path(d, base or pal[0], fill_rule="evenodd", opacity=op)
    s.open(clip_path=s.clip(d))
    n = len(part["bands"]) - 1
    for i, band in enumerate(part["bands"]):
        s.path(multi(band), ramp(pal, tones[0] + (tones[1] - tones[0]) * (i / n) ** 1.1), fill_rule="evenodd", opacity=0.95 * op)
    s.path(d, "none", stroke=pal[5], stroke_width=f"{1.6 / fit:.1f}", opacity=0.7 * op)
    s.close()


def time_1():
    s = Paint(3)
    c = (262, 250)
    void(s, c, 330)
    use = scene(s, lambda: land(s))
    rays(s, c, 34, 90, 260, 16, GILT, 8, lo=0.5, hi=0.95, blur=2, op=0.6)
    shatter(s, use, c, cells(c, 11, 12, (0, 46, 104, 176, 262, 430)), 5, 40, 0.2, skip=lambda m, r: r < 40)
    s.glow(c, 130, "#ffd98a", 0.95, 0.4)
    flakes(s, 26, lambda r: polar(c, r.uniform(20, 150), r.uniform(0, 6.28)), 9)
    s.star(c, 66, "#fffaf0", 4, 0.08, 0.3)
    s.vignette(0.36)
    return s.out()


def time_2():
    s = Paint(5)
    s.ground(TBG, (256, 240), 430)
    s.glow((256, 250), 290, "#c8862a", 0.7, 0.4)
    k, ang = 0.80, -13
    at = (222, 252)
    s.open(transform=frame(at, k, ang, False, (256, 256)))
    traced(s, HOUR["back"], GILT, k, (0.05, 0.80))
    s.path(multi(HOUR["foot"]["shape"]), "#000000", filter=s.blur(12), opacity=0.6, transform="translate(4 12)")
    traced(s, HOUR["foot"], GILT, k)
    gd = multi(HOUR["glass"]["shape"])
    cut = s.uid()
    hole = [(262, 60), (278, 112), (268, 150), (292, 166), (284, 196), (306, 208), (420, 190), (420, 40)]
    s.defs.append(f'<mask id="{cut}" maskUnits="userSpaceOnUse" x="0" y="0" width="512" height="512"><path d="M0 0H512V512H0Z" fill="#fff"/><path d="{pd(hole)}" fill="#000"/></mask>')
    s.open(mask=f"url(#{cut})")
    s.path(gd, s.rad((256, 170), 260, [(0, "#3d6f92", 0.55), (1, "#142a42", 0.8)]))
    s.close()
    for part, g in (("sand", 1.0),):
        s.path(multi(HOUR[part]["shape"]), "#ffab2e", filter=s.blur(12), opacity=0.9)
        s.open(filter=s.relief(0.30, 1.6, -110, 55, 4, 0.55, 0.50, 2))
        traced(s, HOUR[part], GILT, k, (0.26, 0.80), base=GILT[3])
        s.close()
    s.path(taper([(256, 250), (257, 300), (255, 340)], 7, lambda t: 1 - 0.4 * t), "#ffe49a")
    s.open(mask=f"url(#{cut})")
    s.open(clip_path=s.clip(gd))
    s.path(gd, "none", stroke="#8fd0ea", stroke_width=22, filter=s.blur(7), opacity=0.75)
    for pts, w in (([(206, 110), (200, 150), (214, 194), (238, 226)], 10), ([(222, 104), (218, 140), (228, 176)], 4), ([(214, 340), (204, 372), (208, 404)], 10), ([(304, 346), (312, 374), (306, 400)], 6)):
        s.path(taper(curve(pts), w), "#ffffff", filter=s.blur(1.2), opacity=0.85)
    s.close()
    s.path(gd, "none", stroke="#dff6ff", stroke_width=2.4, opacity=0.9)
    s.close()
    s.path(pd(hole[:6], False), "none", stroke="#ffffff", stroke_width=2.6, stroke_linejoin="round")
    for crack in ([(278, 112), (250, 124), (236, 146), (218, 150)], [(292, 166), (266, 178), (252, 200)], [(284, 196), (270, 212)]):
        s.path(pd(crack, False), "none", stroke="#ffffff", stroke_width=1.8, opacity=0.85)
    traced(s, HOUR["frame"], GILT, k)
    s.close()
    rnd = random.Random(6)
    origin = (266, 184)
    for i, (dist, deg, r) in enumerate(((78, -30, 24), (126, -54, 30), (150, -14, 36), (196, -38, 26), (214, -66, 15), (112, 8, 17), (206, 6, 22), (172, 28, 13), (236, -20, 14), (92, -62, 12), (228, 28, 10))):
        a = math.radians(deg)
        p = polar(origin, dist, a)
        q = [polar(p, r * rnd.uniform(0.7, 1.3), a + 2 * math.pi * (j + rnd.uniform(-0.25, 0.25)) / 4) for j in range(4)]
        s.path(q, "#8fd0ea", filter=s.blur(6), opacity=0.5)
        s.path(q, s.lin(q[0], q[2], [(0, "#ffffff", 0.95), (0.4, "#8fd0ea", 0.55), (0.7, "#2c5674", 0.6), (1, "#dff6ff", 0.9)]))
        s.path([q[0], q[1], lerp(q[1], q[3], 0.45)], "#ffffff", opacity=0.4)
        s.path(pd(q), "none", stroke="#f2fcff", stroke_width=1.8, stroke_linejoin="round")
    s.sparks(150, lambda r: (lambda t: polar(origin, 20 + 230 * t, math.radians(r.uniform(-70, 25) * (0.5 + 0.5 * t) - 10)))(r.random()), GILT, 0.62, 0.95, (1, 1.5, 2, 3))
    s.vignette()
    return s.out()


def time_3():
    s = Paint(7)
    c = (256, 236)
    void(s, c, 340, 1.1)
    use = scene(s, lambda: land(s, sun=(120, 120)))
    rays(s, c, 40, 120, 300, 20, GILT, 12, lo=0.5, hi=0.95, blur=2.5, op=0.6)
    shatter(s, use, c, cells(c, 23, 11, (0, 96, 168, 250, 430)), 8, 52, 0.22, skip=lambda m, r: r < 84, reach=300)
    s.glow(c, 210, "#ffc45e", 0.85, 0.45)
    hero(s, "walk", (256, 268), 1.04, 0, False, (256, 256), GILT, rim="#ffc964", gain=0.92, aura=1.0)
    flakes(s, 24, lambda r: polar(c, r.uniform(110, 235), r.uniform(0, 6.28)), 15, (5, 18))
    s.vignette(0.36)
    return s.out()


def time_4():
    s = Paint(9)
    s.ground(TBG, (270, 230), 430)
    c, a = (312, 208), math.radians(140)
    s.glow(c, 280, "#b8862a", 0.4)
    ASH = ["#06080d", "#161d29", "#2f3a4b", "#586a82", "#8fa3ba", "#c5d3e1", "#eef5fb", "#ffffff"]
    cold = scene(s, lambda: fire(s, c, 98, a, 340, ASH, 5, n=300, conv=0.6, w=0.22, stretch=0.72, sc=0.1, glow=0.5))
    hot = scene(s, lambda: fire(s, c, 98, a, 340, FIRE, 5, n=300, conv=0.6, w=0.22, stretch=0.72, sc=0.1))
    s.raw(f'<use href="#{cold}"/>')
    seam = [(446, 60), (421, 84), (428, 106), (392, 122), (374, 158), (383, 171), (340, 188), (331, 226), (300, 236), (296, 262), (262, 280), (268, 296), (229, 322), (214, 356), (190, 366), (166, 400)]
    fade = s.uid()
    s.defs.append(f'<mask id="{fade}" maskUnits="userSpaceOnUse" x="0" y="0" width="512" height="512"><path d="M0 0H512V512H0Z" fill="{s.rad((304, 226), 250, [(0, "#ffffff"), (0.62, "#ffffff"), (0.92, "#000000")])}"/></mask>')
    s.open(mask=f"url(#{fade})")
    s.path(pd(seam, False), "none", stroke="#ffb04a", stroke_width=26, filter=s.blur(11), opacity=0.9)
    s.close()
    side = [(520, -40)] + seam + [(60, 560), (620, 620), (620, -40)]
    warm = s.uid()
    s.defs.append(f'<mask id="{warm}" maskUnits="userSpaceOnUse" x="0" y="0" width="512" height="512"><path d="M0 0H512V512H0Z" fill="{s.rad((360, 200), 320, [(0, "#ffffff"), (0.62, "#ffffff"), (0.95, "#000000")])}"/></mask>')
    s.open(mask=f"url(#{warm})")
    s.clipto(side)
    s.raw(f'<use href="#{hot}"/>')
    s.close()
    s.close()
    s.open(mask=f"url(#{fade})")
    rnd = random.Random(4)
    for i in range(len(seam) - 1):
        p, q = seam[i], seam[i + 1]
        n = norm(perp(sub(q, p)))
        n = n if n[0] + n[1] < 0 else mul(n, -1)
        tip = add(lerp(p, q, rnd.uniform(0.1, 0.9)), mul(n, rnd.uniform(26, 84)))
        pane(s, [p, q, tip], cold, rnd, mul(n, rnd.uniform(5, 13)), rnd.uniform(-0.12, 0.12), 0.92, 6, add(lerp(p, q, 0.5), mul(n, -40)), 0.9, (rnd.uniform(-9, 9), rnd.uniform(-9, 9)), 0.6)
    s.path(pd(seam, False), "none", stroke="#fff6da", stroke_width=4, stroke_linejoin="round", filter=s.blur(0.8))
    s.close()
    flakes(s, 26, lambda r: add(seam[r.randrange(len(seam))], (r.gauss(-26, 30), r.gauss(-26, 30))), 12, (4, 14))
    s.sparks(90, lambda r: (r.uniform(10, 500), r.uniform(10, 500)), SILVER, 0.7, 1, (1, 1.5, 2))
    s.vignette()
    return s.out()


def time_5():
    s = Paint(11)
    c = (256, 256)
    void(s, c, 360, 0.9)
    rays(s, c, 36, 90, 300, 18, GILT, 5, lo=0.5, hi=0.95, blur=2, op=0.55, sy=1.3)
    use = scene(s, lambda: land(s, sun=(900, 900)))
    warm = scene(s, lambda: land(s, GILT, sun=(412, 132)))
    L = [(288, -30), (214, 44), (236, 96), (168, 158), (206, 214), (146, 262), (190, 318), (150, 372), (196, 430), (158, 540)]
    R = [(372, -30), (300, 40), (330, 104), (286, 170), (340, 222), (300, 284), (352, 330), (314, 392), (362, 452), (330, 540)]
    rnd = random.Random(2)
    for side, line, sc_, deep in ((0, L, use, (17, 5)), (1, R, warm, (-17, 5))):
        poly = line + ([(-40, 540), (-40, -30)] if side == 0 else [(560, 540), (560, -30)])
        pane(s, poly, sc_, rnd, thick=1, tint=0.35, deep=deep, gold=0.7, c=c)
        s.path(pd(line, False), "none", stroke="#fff3cf", stroke_width=3.2, stroke_linejoin="round")
        s.path(pd(line, False), "none", stroke="#ffb54a", stroke_width=14, filter=s.blur(7), opacity=0.6)
        for i in range(1 + side, len(line) - 1, 3):
            g = -1 if side == 0 else 1
            q = [line[i], add(line[i], (g * rnd.uniform(22, 40), rnd.uniform(-20, 20)))]
            q.append(add(q[1], (g * rnd.uniform(12, 34), rnd.uniform(-30, 30))))
            s.path(taper(q, 4.5, lambda t: 1 - t), "#ffffff", opacity=0.85)
            s.path(taper([add(p, (1.5, 2)) for p in q], 4, lambda t: 1 - t), "#0a0810", opacity=0.6)
    s.glow(c, 170, "#ffe0a0", 0.8, 0.4)
    for i in range(9):
        y = 40 + i * 52 + rnd.uniform(-14, 14)
        p = (252 + rnd.uniform(-34, 40), y)
        r = rnd.uniform(16, 34)
        a = rnd.uniform(0, 6.28)
        q = [polar(p, r * rnd.uniform(0.7, 1.25), a + 2 * math.pi * (j + rnd.uniform(-0.28, 0.28)) / 4) for j in range(4)]
        pane(s, q, use if rnd.random() < 0.5 else warm, rnd, thick=7, c=c, tint=1.0, gold=0.6)
    flakes(s, 26, lambda r: (256 + r.gauss(0, 40), r.uniform(10, 500)), 22, (4, 13))
    s.vignette(0.36)
    return s.out()


SETS = {"chronobreak": [time_1, time_2, time_3, time_4, time_5]}
