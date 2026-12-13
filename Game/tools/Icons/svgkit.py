import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from iconkit import smooth, clip_half, add, sub, mul, norm, perp, lerp, polar, length, dot, centroid, circle

FIRE = ["#1c0403", "#5c0d05", "#b32607", "#f0560c", "#ff8f1f", "#ffc344", "#ffe99a", "#fffbe6"]
AZURE = ["#020b14", "#05293f", "#08527a", "#0c86b5", "#1fb9e6", "#6fe0fb", "#bdf3ff", "#f4feff"]


def rgb(h): return tuple(int(h[i:i + 2], 16) for i in (1, 3, 5))
def hexc(c): return "#%02x%02x%02x" % tuple(max(0, min(255, int(round(v)))) for v in c)
def mix(a, b, t): return hexc(tuple(x + (y - x) * t for x, y in zip(rgb(a), rgb(b))))
def ramp(pal, t):
    t = max(0.0, min(0.9999, t)) * (len(pal) - 1)
    return mix(pal[int(t)], pal[int(t) + 1], t - int(t))
def clamp(v, a=0.0, b=1.0): return max(a, min(b, v))
def sstep(a, b, v):
    t = clamp((v - a) / (b - a))
    return t * t * (3 - 2 * t)


class Svg:
    def __init__(self):
        self.defs, self.body, self.n = [], [], 0

    def uid(self):
        self.n += 1
        return f"i{self.n}"

    def _stops(self, stops):
        out = ""
        for s in stops:
            op = f' stop-opacity="{s[2]}"' if len(s) > 2 else ""
            out += f'<stop offset="{s[0]}" stop-color="{s[1]}"{op}/>'
        return out

    def lin(self, a, b, stops):
        i = self.uid()
        self.defs.append(f'<linearGradient id="{i}" gradientUnits="userSpaceOnUse" x1="{a[0]:.1f}" y1="{a[1]:.1f}" x2="{b[0]:.1f}" y2="{b[1]:.1f}">{self._stops(stops)}</linearGradient>')
        return f"url(#{i})"

    def rad(self, c, r, stops, f=None):
        i = self.uid()
        fx = f' fx="{f[0]:.1f}" fy="{f[1]:.1f}"' if f else ""
        self.defs.append(f'<radialGradient id="{i}" gradientUnits="userSpaceOnUse" cx="{c[0]:.1f}" cy="{c[1]:.1f}" r="{r:.1f}"{fx}>{self._stops(stops)}</radialGradient>')
        return f"url(#{i})"

    def blur(self, s):
        i = self.uid()
        self.defs.append(f'<filter id="{i}" x="-60%" y="-60%" width="220%" height="220%" color-interpolation-filters="sRGB"><feGaussianBlur stdDeviation="{s}"/></filter>')
        return f"url(#{i})"

    def clip(self, d):
        i = self.uid()
        self.defs.append(f'<clipPath id="{i}"><path d="{d}"/></clipPath>')
        return f"url(#{i})"

    def raw(self, s): self.body.append(s)

    def path(self, d, fill="none", **kw):
        if not isinstance(d, str):
            d = pd(d)
        at = "".join(f' {k.replace("_", "-")}="{v}"' for k, v in kw.items())
        self.body.append(f'<path d="{d}" fill="{fill}"{at}/>')

    def open(self, **kw):
        self.body.append("<g" + "".join(f' {k.replace("_", "-")}="{v}"' for k, v in kw.items()) + ">")

    def close(self): self.body.append("</g>")

    def bg(self, fill): self.body.append(f'<path d="M0 0H512V512H0Z" fill="{fill}"/>')

    def glow(self, c, r, color, a=1.0, mid=0.35):
        self.path(circle(c, r, 48), self.rad(c, r, [(0, color, a), (0.4, color, round(a * mid, 3)), (1, color, 0)]), style="mix-blend-mode:screen")

    def out(self):
        return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 512"><defs>' + "".join(self.defs) + "</defs>" + "".join(self.body) + "</svg>")


def pd(pts, closed=True):
    s, last = "", None
    for p in pts:
        q = (round(p[0], 1), round(p[1], 1))
        if q == last:
            continue
        s += ("M" if last is None else "L") + f"{q[0]:g} {q[1]:g}"
        last = q
    return s + ("Z" if closed else "")


def multi(list_of_pts, closed=True): return "".join(pd(p, closed) for p in list_of_pts)


class Spine:
    def __init__(self, head, ang, L, bend=0.0, scurve=0.0):
        self.h, self.L, self.bend, self.sc = head, L, bend, scurve
        self.d = (math.cos(ang), math.sin(ang))
        self.p = perp(self.d)

    def off(self, u):
        t = max(u, 0.0) / self.L
        return self.L * (self.bend * t * t + self.sc * math.sin(t * math.pi * 2) * 0.16)

    def at(self, u, v=0.0):
        o = self.off(u)
        s = (self.off(u + 1.0) - self.off(u - 1.0)) / 2.0 if u > 1 else 0.0
        t = norm(add(self.d, mul(self.p, s)))
        n = perp(t)
        return add(add(self.h, add(mul(self.d, u), mul(self.p, o))), mul(n, v))


FLAME = [(0, 1.0), (-0.72, 0.74), (-1.02, 0), (-0.72, -0.74), (0, -1.0), (1.2, -1.12), (2.7, -1.62, 1), (1.95, -0.78), (3.0, -0.78), (4.3, -1.0, 1), (3.2, -0.3), (4.3, -0.16), (5.6, 0.12, 1),
         (4.1, 0.34), (3.1, 0.42), (4.4, 1.12, 1), (2.8, 0.86), (2.0, 0.84), (2.5, 1.6, 1), (1.1, 1.16)]
FLAME2 = [(0, 1.0), (-0.72, 0.74), (-1.02, 0), (-0.72, -0.74), (0, -1.0), (1.3, -0.98), (2.4, -0.86), (3.9, -1.2, 1), (2.9, -0.36), (3.8, -0.2), (5.5, -0.1, 1), (3.9, 0.24), (2.7, 0.36), (3.7, 1.06, 1), (2.0, 0.9), (1.2, 1.0)]
CORE = [(0, 0.95), (-0.68, 0.7), (-0.95, 0), (-0.68, -0.7), (0, -0.95), (1.3, -0.7), (2.6, -0.62, 1), (2.3, -0.1), (4.2, 0.06, 1), (2.2, 0.3), (2.7, 0.8, 1), (1.2, 0.72)]


def flame(sp, R, stretch=1.0, shape=FLAME, jit=0.0, seed=1, front=1.0, offu=0.0, flip=False, step=3.0):
    rnd = random.Random(seed)
    pts = []
    for q in smooth([(p[0] * 40, p[1] * 40, p[2] if len(p) > 2 else 0) for p in jitter(shape, jit, rnd)], True, step * 40 / R):
        u, v = q[0] / 40, q[1] / 40
        u = u * stretch if u > 0 else u * front
        pts.append(sp.at(u * R + offu, (-v if flip else v) * R))
    return pts


def jitter(shape, j, rnd):
    out = []
    for p in shape:
        if p[0] > 1.0:
            out.append((p[0] + rnd.uniform(-j, j), p[1] + rnd.uniform(-j, j) * 0.4, p[2] if len(p) > 2 else 0))
        else:
            out.append(p)
    return out


def taper(pts, w, prof=None):
    prof = prof or (lambda t: math.sin(math.pi * clamp(t, 0.0, 1.0)) ** 0.7)
    a, b, n = [], [], len(pts)
    for i, p in enumerate(pts):
        t = i / (n - 1)
        nrm = perp(norm(sub(pts[min(i + 1, n - 1)], pts[max(i - 1, 0)])))
        h = w * 0.5 * prof(t)
        a.append(add(p, mul(nrm, h)))
        b.append(sub(p, mul(nrm, h)))
    return a + b[::-1]


def plates(c, R, seed, n=26, gap=0.05, rough=0.05, view=(0, 0)):
    rnd = random.Random(seed)
    pts = []
    while len(pts) < n:
        best, bd = None, -1
        for _ in range(4):
            r, a = math.sqrt(rnd.random()) * 1.5, rnd.uniform(0, 2 * math.pi)
            q = (r * math.cos(a), r * math.sin(a))
            d = min([length(sub(q, o)) for o in pts] or [9])
            if d > bd:
                best, bd = q, d
        pts.append(best)
    ph = [rnd.uniform(0, 6.28) for _ in range(5)]
    def rim(a): return 1 + rough * (math.sin(3 * a + ph[0]) * 0.5 + math.sin(5 * a + ph[1]) * 0.5 + math.sin(8 * a + ph[2]) * 0.55 + abs(math.sin(2 * a + ph[3])) * 0.6 - 0.4)
    def project(q):
        e = 1 - sstep(1.0, 1.45, length(q))
        q = (q[0] + e * (0.075 * math.sin(q[1] * 7 + ph[0]) + 0.045 * math.sin(q[1] * 17 + q[0] * 9 + ph[1])), q[1] + e * (0.075 * math.sin(q[0] * 7.5 + ph[2]) + 0.045 * math.sin(q[0] * 16 - q[1] * 10 + ph[4])))
        r = length(q)
        if r < 1e-6:
            return c
        a = math.atan2(q[1], q[0])
        k = math.sin(min(r, math.pi / 2)) * R * (1 + (rim(a) - 1) * min(1, r / 1.5))
        return (c[0] + k * math.cos(a), c[1] + k * math.sin(a))
    cells = []
    for i, p in enumerate(pts):
        poly = circle((0, 0), math.pi / 2 - gap * 0.4, 72)
        for j, q in enumerate(pts):
            if i != j and poly:
                m = norm(sub(p, q))
                poly = clip_half(poly, add(lerp(p, q, 0.5), mul(m, gap)), m)
        if len(poly) < 3:
            continue
        dense = []
        for k in range(len(poly)):
            a, b = poly[k], poly[(k + 1) % len(poly)]
            s = max(1, int(length(sub(b, a)) / 0.07))
            dense += [lerp(a, b, t / s) for t in range(s)]
        g = centroid(poly)
        r = min(length(g), 1.5)
        a = math.atan2(g[1], g[0])
        nrm = (math.sin(r) * math.cos(a), math.sin(r) * math.sin(a), math.cos(r))
        cells.append(([project(q) for q in dense], nrm, project(g)))
    outline = [(c[0] + R * rim(2 * math.pi * k / 90) * math.cos(2 * math.pi * k / 90), c[1] + R * rim(2 * math.pi * k / 90) * math.sin(2 * math.pi * k / 90)) for k in range(90)]
    return cells, outline


def lit(n, l=(-0.5, -0.65, 0.57)): return clamp(n[0] * l[0] + n[1] * l[1] + n[2] * l[2])


def hexagon(c, r, ang=0.0, sub_=1):
    v = [polar(c, r, ang + math.pi / 2 + math.pi / 3 * k) for k in range(6)]
    return [lerp(v[k], v[(k + 1) % 6], t / sub_) for k in range(6) for t in range(sub_)]


def rounded(poly, r):
    s = ""
    n = len(poly)
    for i in range(n):
        p, q, w = poly[i], poly[(i - 1) % n], poly[(i + 1) % n]
        a, b = add(p, mul(norm(sub(q, p)), r)), add(p, mul(norm(sub(w, p)), r))
        s += ("M" if i == 0 else "L") + f"{a[0]:.1f} {a[1]:.1f}Q{p[0]:.1f} {p[1]:.1f} {b[0]:.1f} {b[1]:.1f}"
    return s + "Z"


def grid(size, rows=range(-6, 7), cols=range(-6, 7)):
    for r in rows:
        for q in cols:
            yield (size * math.sqrt(3) * (q + (r & 1) * 0.5), size * 1.5 * r)


class Dome:
    def __init__(self, c, R, yaw=0.0, pitch=0.0, sy=1.0):
        self.c, self.R, self.y, self.p, self.sy = c, R, yaw, pitch, sy

    def n3(self, q):
        r = length(q)
        s = math.sin(r) / r if r > 1e-6 else 1.0
        x, y, z = q[0] * s, q[1] * s, math.cos(r)
        x, z = x * math.cos(self.y) + z * math.sin(self.y), -x * math.sin(self.y) + z * math.cos(self.y)
        y, z = y * math.cos(self.p) + z * math.sin(self.p), -y * math.sin(self.p) + z * math.cos(self.p)
        return (x, y, z)

    def at(self, q, lift=1.0):
        n = self.n3(q)
        return (self.c[0] + n[0] * self.R * lift, self.c[1] + n[1] * self.R * lift * self.sy)


def delaunay(pts):
    big = [(-4000, -4000), (4000, -4000), (0, 6000)]
    P = list(pts) + big
    n = len(pts)
    def circ(t):
        (ax, ay), (bx, by), (cx, cy) = P[t[0]], P[t[1]], P[t[2]]
        d = 2 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by)) or 1e-9
        ux = ((ax * ax + ay * ay) * (by - cy) + (bx * bx + by * by) * (cy - ay) + (cx * cx + cy * cy) * (ay - by)) / d
        uy = ((ax * ax + ay * ay) * (cx - bx) + (bx * bx + by * by) * (ax - cx) + (cx * cx + cy * cy) * (bx - ax)) / d
        return ux, uy, (ux - ax) ** 2 + (uy - ay) ** 2
    tris = {(n, n + 1, n + 2): circ((n, n + 1, n + 2))}
    for i in range(n):
        x, y = P[i]
        bad = [t for t, (cx, cy, r) in tris.items() if (x - cx) ** 2 + (y - cy) ** 2 < r]
        edges = {}
        for t in bad:
            for e in ((t[0], t[1]), (t[1], t[2]), (t[2], t[0])):
                k = tuple(sorted(e))
                edges[k] = edges.get(k, 0) + 1
            del tris[t]
        for e, c in edges.items():
            if c == 1:
                tris[(e[0], e[1], i)] = circ((e[0], e[1], i))
    return [t for t in tris if max(t) < n]


def inside(p, poly):
    c, n = False, len(poly)
    for i in range(n):
        a, b = poly[i], poly[i - 1]
        if (a[1] > p[1]) != (b[1] > p[1]) and p[0] < (b[0] - a[0]) * (p[1] - a[1]) / (b[1] - a[1]) + a[0]:
            c = not c
    return c


def voronoi(pts, box, gap=0.0):
    out = []
    for i, p in enumerate(pts):
        poly = list(box)
        for j, q in enumerate(pts):
            if i != j and len(poly) > 2:
                m = norm(sub(p, q))
                poly = clip_half(poly, add(lerp(p, q, 0.5), mul(m, gap)), m)
        if len(poly) > 2:
            out.append(poly)
    return out


def scatter(n, seed, w=512, tries=12):
    rnd = random.Random(seed)
    pts = []
    while len(pts) < n:
        best, bd = None, -1
        for _ in range(tries):
            q = (rnd.uniform(0, w), rnd.uniform(0, w))
            d = min([length(sub(q, o)) for o in pts] or [9])
            if d > bd:
                best, bd = q, d
        pts.append(best)
    return pts


def dots(svg, items, blend=True):
    bins = {}
    for x, y, r, col, a in items:
        bins.setdefault((col, round(r * 2) / 2 or 0.5, round(a * 5) / 5 or 0.2), []).append((x, y))
    svg.open(fill="none", stroke_linecap="round", **({"style": "mix-blend-mode:screen"} if blend else {}))
    for (col, r, a), ps in sorted(bins.items(), key=lambda e: e[0][1] * 0 + sum(rgb(e[0][0]))):
        d = "".join(f"M{x:.1f} {y:.1f}h0" for x, y in ps)
        svg.path(d, "none", stroke=col, stroke_width=r * 2, stroke_opacity=f"{a:.1f}")
    svg.close()
