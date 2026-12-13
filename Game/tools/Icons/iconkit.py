import math
import random


def add(a, b): return (a[0] + b[0], a[1] + b[1])
def sub(a, b): return (a[0] - b[0], a[1] - b[1])
def mul(a, s): return (a[0] * s, a[1] * s)
def dot(a, b): return a[0] * b[0] + a[1] * b[1]
def length(a): return math.hypot(a[0], a[1])
def norm(a):
    l = length(a) or 1.0
    return (a[0] / l, a[1] / l)
def perp(a): return (-a[1], a[0])
def lerp(a, b, t): return (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)
def polar(c, r, ang): return (c[0] + r * math.cos(ang), c[1] + r * math.sin(ang))
def rot(p, ang, c=(0.0, 0.0)):
    s, co = math.sin(ang), math.cos(ang)
    x, y = p[0] - c[0], p[1] - c[1]
    return (c[0] + x * co - y * s, c[1] + x * s + y * co)
def centroid(poly):
    a = cx = cy = 0.0
    for i in range(len(poly)):
        x0, y0 = poly[i]
        x1, y1 = poly[(i + 1) % len(poly)]
        c = x0 * y1 - x1 * y0
        a += c
        cx += (x0 + x1) * c
        cy += (y0 + y1) * c
    if abs(a) < 1e-9:
        return mul((sum(p[0] for p in poly), sum(p[1] for p in poly)), 1.0 / len(poly))
    return (cx / (3 * a), cy / (3 * a))
def area(poly):
    return 0.5 * sum(poly[i][0] * poly[(i + 1) % len(poly)][1] - poly[(i + 1) % len(poly)][0] * poly[i][1] for i in range(len(poly)))


LIGHT = norm((-0.55, -0.85))


def smooth(pts, closed=True, step=1.0, tension=0.5):
    P = [(p[0], p[1]) for p in pts]
    S = [len(p) > 2 and bool(p[2]) for p in pts]
    n = len(P)
    out = []
    count = n if closed else n - 1
    for i in range(count):
        i0, i1, i2, i3 = (i - 1) % n, i, (i + 1) % n, (i + 2) % n
        if not closed:
            i0 = max(i - 1, 0)
            i3 = min(i + 2, n - 1)
        p0, p1, p2, p3 = P[i0], P[i1], P[i2], P[i3]
        t1 = (0.0, 0.0) if S[i1] else mul(sub(p2, p0), tension)
        t2 = (0.0, 0.0) if S[i2] else mul(sub(p3, p1), tension)
        k = max(2, int(length(sub(p2, p1)) / step))
        for j in range(k):
            t = j / k
            t2_, t3_ = t * t, t * t * t
            h00 = 2 * t3_ - 3 * t2_ + 1
            h10 = t3_ - 2 * t2_ + t
            h01 = -2 * t3_ + 3 * t2_
            h11 = t3_ - t2_
            out.append((h00 * p1[0] + h10 * t1[0] + h01 * p2[0] + h11 * t2[0],
                        h00 * p1[1] + h10 * t1[1] + h01 * p2[1] + h11 * t2[1]))
    if not closed:
        out.append(P[-1])
    return out


def circle(c, r, n=None):
    n = n or max(16, int(r * 2.2))
    return [polar(c, r, 2 * math.pi * i / n) for i in range(n)]


def ellipse(c, rx, ry, ang=0.0, n=40):
    return [add(c, rot((rx * math.cos(2 * math.pi * i / n), ry * math.sin(2 * math.pi * i / n)), ang)) for i in range(n)]


def rrect(x0, y0, x1, y1, r):
    r = min(r, (x1 - x0) / 2, (y1 - y0) / 2)
    out = []
    for cx, cy, a0 in ((x1 - r, y0 + r, -math.pi / 2), (x1 - r, y1 - r, 0.0), (x0 + r, y1 - r, math.pi / 2), (x0 + r, y0 + r, math.pi)):
        for k in range(7):
            out.append(polar((cx, cy), r, a0 + (math.pi / 2) * k / 6))
    return out


def star4(c, r, waist=0.16, ang=0.0, rx=None):
    rx = rx if rx is not None else r
    pts = []
    for k in range(4):
        a = ang + k * math.pi / 2
        rr = r if k % 2 == 1 else rx
        pts.append(polar(c, rr, a - math.pi / 2))
        pts.append(polar(c, min(r, rx) * waist, a - math.pi / 4))
    out = []
    for i in range(0, 8, 2):
        p, q, nxt = pts[i], pts[i + 1], pts[(i + 2) % 8]
        for k in range(6):
            t = k / 6
            out.append(lerp(lerp(p, q, t), lerp(q, nxt, t), t))
    return out


def clip_half(poly, p, n):
    out = []
    for i in range(len(poly)):
        a, b = poly[i], poly[(i + 1) % len(poly)]
        da, db = dot(sub(a, p), n), dot(sub(b, p), n)
        if da >= 0:
            out.append(a)
        if (da >= 0) != (db >= 0):
            t = da / (da - db)
            out.append(lerp(a, b, t))
    return out


def scale_about(poly, c, s):
    return [add(c, mul(sub(p, c), s)) for p in poly]


def fracture(poly, impact, rays, seed, ring=None, jitter=0.35):
    rnd = random.Random(seed)
    base = rnd.uniform(0, 2 * math.pi)
    angles = sorted((base + 2 * math.pi * (i + rnd.uniform(-jitter, jitter)) / rays) % (2 * math.pi) for i in range(rays))
    pieces = []
    for i in range(rays):
        a0 = angles[i]
        a1 = angles[(i + 1) % rays] + (2 * math.pi if i + 1 == rays else 0.0)
        d0 = (math.cos(a0), math.sin(a0))
        d1 = (math.cos(a1), math.sin(a1))
        wedge = clip_half(poly, impact, perp(d0))
        wedge = clip_half(wedge, impact, mul(perp(d1), -1.0))
        if len(wedge) < 3:
            continue
        mid = (a0 + a1) * 0.5
        if ring:
            r = ring * rnd.uniform(0.75, 1.25)
            md = (math.cos(mid + rnd.uniform(-0.3, 0.3)), math.sin(mid + rnd.uniform(-0.3, 0.3)))
            cut = polar(impact, r, mid)
            inner = clip_half(wedge, cut, mul(md, -1.0))
            outer = clip_half(wedge, cut, md)
            for part, band in ((inner, 0), (outer, 1)):
                if len(part) >= 3 and abs(area(part)) > 4:
                    pieces.append((part, mid, band))
        elif abs(area(wedge)) > 4:
            pieces.append((wedge, mid, 0))
    return pieces


def tapered(path, w0, w1, profile=None, cap=True):
    n = len(path)
    left, right = [], []
    for i in range(n):
        a = path[max(i - 1, 0)]
        b = path[min(i + 1, n - 1)]
        d = norm(sub(b, a))
        t = i / (n - 1)
        w = profile(t) if profile else w0 + (w1 - w0) * t
        left.append(add(path[i], mul(perp(d), w)))
        right.append(sub(path[i], mul(perp(d), w)))
    return left + right[::-1]


class Icon:
    def __init__(self, name, outline=3.2):
        self.name = name
        self.items = []
        self.defs = []
        self.stack = [lambda p: p]
        self.scales = [1.0]
        self.outline = outline

    def push(self, translate=(0.0, 0.0), angle=0.0, scale=1.0, pivot=(0.0, 0.0)):
        parent = self.stack[-1]
        def t(p, parent=parent):
            q = rot(mul(sub(p, pivot), scale), angle)
            return parent(add(add(q, pivot), translate))
        self.stack.append(t)
        self.scales.append(self.scales[-1] * scale)

    def pop(self):
        self.stack.pop()
        self.scales.pop()

    def T(self, p):
        return self.stack[-1](p)

    def lin(self, p1, p2, stops):
        gid = f"g{len(self.defs)}"
        a, b = self.T(p1), self.T(p2)
        s = "".join(f'<stop offset="{o:.3f}" stop-color="{grey(v)}"' + (f' stop-opacity="{al:.3f}"' if al < 1 else "") + "/>" for o, v, al in norm_stops(stops))
        self.defs.append(f'<linearGradient id="{gid}" gradientUnits="userSpaceOnUse" x1="{a[0]:.2f}" y1="{a[1]:.2f}" x2="{b[0]:.2f}" y2="{b[1]:.2f}">{s}</linearGradient>')
        return f"url(#{gid})"

    def rad(self, c, r, stops):
        gid = f"g{len(self.defs)}"
        cc = self.T(c)
        rr = r * self.scales[-1]
        s = "".join(f'<stop offset="{o:.3f}" stop-color="{grey(v)}"' + (f' stop-opacity="{al:.3f}"' if al < 1 else "") + "/>" for o, v, al in norm_stops(stops))
        self.defs.append(f'<radialGradient id="{gid}" gradientUnits="userSpaceOnUse" cx="{cc[0]:.2f}" cy="{cc[1]:.2f}" r="{rr:.2f}">{s}</radialGradient>')
        return f"url(#{gid})"

    def add(self, contours, fill, outline=True, opacity=1.0, evenodd=False):
        if contours and isinstance(contours[0][0], (int, float)):
            contours = [contours]
        cs = [[self.T(p) for p in c] for c in contours if len(c) >= 3]
        if cs:
            self.items.append(dict(c=cs, fill=fill, outline=outline, opacity=opacity, evenodd=evenodd))

    def stroke(self, path, width, value, opacity=1.0, outline=False):
        sc = self.scales[-1]
        pts = [self.T(p) for p in path]
        self.items.append(dict(c=[pts], stroke=grey(value) if isinstance(value, float) else value, width=width * sc, opacity=opacity, outline=outline, open=True))

    def svg(self):
        out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 128 128" width="128" height="128">']
        if self.defs:
            out.append("<defs>" + "".join(self.defs) + "</defs>")
        if self.outline > 0:
            for it in self.items:
                if not it["outline"]:
                    continue
                if it.get("open"):
                    out.append(f'<path d="{pathd(it["c"], False)}" fill="none" stroke="#000" stroke-width="{it["width"] + self.outline * 2:.2f}" stroke-linecap="round" stroke-linejoin="round"/>')
                else:
                    out.append(f'<path d="{pathd(it["c"])}" fill="#000" stroke="#000" stroke-width="{self.outline * 2:.2f}" stroke-linejoin="round"/>')
        for it in self.items:
            op = f' opacity="{it["opacity"]:.3f}"' if it["opacity"] < 1 else ""
            if it.get("open"):
                out.append(f'<path d="{pathd(it["c"], False)}" fill="none" stroke="{it["stroke"]}" stroke-width="{it["width"]:.2f}" stroke-linecap="round" stroke-linejoin="round"{op}/>')
            else:
                fill = grey(it["fill"]) if isinstance(it["fill"], float) else it["fill"]
                rule = ' fill-rule="evenodd"' if it["evenodd"] else ""
                out.append(f'<path d="{pathd(it["c"])}" fill="{fill}"{rule}{op}/>')
        out.append("</svg>")
        return "\n".join(out)


def norm_stops(stops):
    out = []
    for s in stops:
        if len(s) == 2:
            out.append((s[0], s[1], 1.0))
        else:
            out.append(s)
    return out


def grey(v):
    g = max(0, min(255, int(round(v * 255))))
    return f"#{g:02x}{g:02x}{g:02x}"


def pathd(contours, closed=True):
    parts = []
    for c in contours:
        parts.append("M" + " L".join(f"{p[0]:.1f} {p[1]:.1f}" for p in c) + ("Z" if closed else ""))
    return "".join(parts)


# ---------- reusable motifs ----------

def shard(icon, tip, tail, w, side=0.58, lit=0.82, shade=0.3, outline=True, opacity=1.0):
    d = norm(sub(tip, tail))
    n = perp(d)
    m = lerp(tail, tip, side)
    a = add(m, mul(n, w / 2))
    b = sub(m, mul(n, w / 2))
    lit_a = dot(n, LIGHT) > 0
    icon.add([tip, a, tail], lit if lit_a else shade, outline, opacity)
    icon.add([tip, tail, b], shade if lit_a else lit, outline, opacity)


def crystal(icon, base, h, w, ang=0.0, lit=(0.98, 0.62), shade=(0.46, 0.2), ridge=0.12, shoulder=0.68, top=None):
    icon.push(translate=base, angle=ang)
    bl, br = (-w / 2, 0.0), (w / 2, 0.0)
    sl, sr = (-w / 2, -h * shoulder), (w / 2, -h * (shoulder + 0.05))
    tip = (w * 0.06, -h)
    r0 = (w * ridge, 0.0)
    if top is not None:
        sl, sr, tip = top
    left = [bl, sl, tip, r0]
    right = [r0, tip, sr, br]
    icon.add(left, icon.lin((0, -h), (0, 0), [(0, lit[0]), (1, lit[1])]))
    icon.add(right, icon.lin((0, -h), (0, 0), [(0, shade[0]), (1, shade[1])]))
    icon.add([tip, r0, add(r0, (-w * 0.12, 0)), add(lerp(r0, tip, 0.85), (-w * 0.06, 0))], 1.0, False, 0.85)
    icon.pop()


def sparkle(icon, c, r, value=1.0, ang=0.0, glow=0.0):
    if glow > 0:
        icon.add(circle(c, r * glow), icon.rad(c, r * glow, [(0, 1.0, 0.55), (1, 1.0, 0.0)]), False)
    icon.add(star4(c, r, 0.14, ang), value, False)


def glow(icon, c, r, strength=0.5, value=1.0):
    icon.add(circle(c, r, 64), icon.rad(c, r, [(0, value, strength), (0.45, value, strength * 0.4), (1, value, 0.0)]), False)


def hourglass(icon, broken=None, sand_top=0.5, stream=True, drop=False):
    # local frame: height 100 centred on 0
    def bulb(sign):
        pts = [(-3, -2 * sign, 1), (-8, -10 * sign), (-19, -22 * sign), (-21.5, -33 * sign), (-20, -41 * sign, 1),
               (20, -41 * sign, 1), (21.5, -33 * sign), (19, -22 * sign), (8, -10 * sign), (3, -2 * sign, 1)]
        return smooth(pts if sign > 0 else pts[::-1], True, 0.8)
    top, bot = bulb(1), bulb(-1)
    glass = lambda: icon.lin((-22, 0), (22, 0), [(0, 0.5), (0.5, 0.26), (1, 0.16)])
    if broken is None:
        icon.add(top, glass())
    icon.add(bot, glass())
    # bottom mound
    mound = smooth([(-20.5, 40, 1), (-14, 30), (0, 24), (14, 30), (20.5, 40, 1)], False, 0.8)
    icon.add(mound, icon.lin((0, 24), (0, 40), [(0, 1.0), (1, 0.6)]), False)
    if broken is None:
        pile = smooth([(-18.5, -24, 1), (0, -21), (18.5, -24, 1), (9, -11), (3, -4, 1), (-3, -4, 1), (-9, -11)], True, 0.8)
        icon.add(pile, icon.lin((0, -24), (0, -4), [(0, 0.95), (1, 0.62)]), False)
    if stream:
        for y, r in ((3, 1.7), (9, 1.5), (14.5, 1.3), (19.5, 1.1)):
            icon.add(circle((0, y), r, 12), 1.0, False)
    if drop:
        icon.add(smooth([(0, -3, 1), (2.6, 3), (2.4, 6.5), (0, 8.5), (-2.4, 6.5), (-2.6, 3)], True, 0.5), 1.0, False)
    # glass highlights
    for sign in (1, -1):
        if broken is not None and sign == 1:
            continue
        hl = smooth([(-17, -36 * sign), (-17.8, -30 * sign), (-15, -22 * sign), (-9, -13 * sign)], False, 0.8)
        icon.stroke(hl, 2.2, 1.0, 0.7)
    # posts
    for x in (-26.5, 26.5):
        icon.add(rrect(x - 3, -42, x + 3, 42, 2.2), icon.lin((x - 3, 0), (x + 3, 0), [(0, 0.95), (0.45, 0.7), (1, 0.35)]))
    # caps with finials
    for y0, y1 in ((-50, -41), (41, 50)):
        icon.add(rrect(-33, y0, 33, y1, 3.5), icon.lin((0, y0), (0, y1), [(0, 1.0), (0.5, 0.75), (1, 0.42)]))
        icon.add(rrect(-24, y0 + 3.2, 24, y0 + 4.4, 0.6), 1.0, False, 0.75)
