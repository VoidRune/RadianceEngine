import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from svgkit import *

ICE = ["#020a18", "#082347", "#114a86", "#2482c8", "#5dbdf0", "#b5e7ff", "#ffffff"]
TEAL = ["#01100f", "#043238", "#086168", "#12a19b", "#48dcc6", "#b2fbe9", "#ffffff"]
VIOLET = ["#06020e", "#1a0938", "#3a1576", "#6a30c6", "#a267f4", "#d9bcff", "#ffffff"]
GOLD = ["#140601", "#4a1a03", "#a04a08", "#e98a18", "#ffc04a", "#ffe8a6", "#ffffff"]
PYRE = ["#0a0208", "#380a3c", "#7c1470", "#c62f8c", "#ff6a5a", "#ffb850", "#fff0c4"]
VFIRE = ["#06020f", "#1e0a58", "#4416b0", "#7a22e0", "#b83cff", "#ee84ff", "#ffd4fb", "#ffffff"]
STONE = ["#070506", "#1b1412", "#37291f", "#5c4634", "#8a6d51", "#bfa07a", "#efdcb8"]
BASALT = ["#040304", "#100c0e", "#221a1b", "#3b2d2a", "#5d4a40", "#8d7562", "#c9b193"]


class Paint(Svg):
    def __init__(self, seed=1):
        super().__init__()
        self.rnd = random.Random(seed)
        self.seed = seed

    def filt(self, inner, box=(-60, -60, 632, 632)):
        i = self.uid()
        self.defs.append(f'<filter id="{i}" filterUnits="userSpaceOnUse" x="{box[0]}" y="{box[1]}" width="{box[2]}" height="{box[3]}" color-interpolation-filters="sRGB">{inner}</filter>')
        return f"url(#{i})"

    def warp(self, scale, fx, fy=None, seed=None, blur=0, octaves=3, box=(-700, -700, 1500, 1500)):
        b = f'<feGaussianBlur stdDeviation="{blur}"/>' if blur else ""
        return self.filt(f'<feTurbulence type="fractalNoise" baseFrequency="{fx:.4f} {fy or fx:.4f}" numOctaves="{octaves}" seed="{seed or self.seed}" result="n"/>'
                         f'<feDisplacementMap in="SourceGraphic" in2="n" scale="{scale:.1f}" xChannelSelector="R" yChannelSelector="G"/>{b}', box)

    def relief(self, freq=0.02, scale=16, az=-60, el=42, seed=None, gain=1.5, base=0.0, octaves=5):
        return self.filt(f'<feTurbulence type="fractalNoise" baseFrequency="{freq:.4f}" numOctaves="{octaves}" seed="{seed or self.seed}" result="n"/>'
                         f'<feDiffuseLighting in="n" surfaceScale="{scale:.1f}" diffuseConstant="1.15" lighting-color="#fff" result="l"><feDistantLight azimuth="{az}" elevation="{el}"/></feDiffuseLighting>'
                         f'<feComposite in="SourceGraphic" in2="l" operator="arithmetic" k1="{gain}" k2="{base}" result="m"/><feComposite in="m" in2="SourceGraphic" operator="in"/>')

    def noise(self, kind, fx, fy, octaves, seed, k, b0, blur, box):
        b = f'<feGaussianBlur stdDeviation="{blur:.2f}"/>' if blur else ""
        return self.filt(f'<feTurbulence type="{kind}" baseFrequency="{fx:.4f} {fy:.4f}" numOctaves="{octaves}" seed="{seed or self.seed}"/>'
                         f'<feColorMatrix type="matrix" values="0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 0 0 0 {k:.3f} {b0:.3f}" result="v"/>'
                         f'<feComposite in="SourceGraphic" in2="v" operator="in"/>{b}', box)

    def veins(self, freq=0.016, width=0.10, seed=None, octaves=2, soft=10, blur=0):
        return self.noise("turbulence", freq, freq, octaves, seed, -soft, 1 + width * soft, blur, (-60, -60, 632, 632))

    def mottle(self, fx, fy=None, seed=None, k=5, t=0.5, octaves=4, blur=0):
        return self.noise("fractalNoise", fx, fy or fx, octaves, seed, k, -k * t, blur, (-700, -700, 1500, 1500))

    def ground(self, pal, focus=(256, 256), r=420, cloud=None, seed=None):
        self.bg(self.rad(focus, r, [(0, pal[0]), (0.5, pal[1]), (1, pal[2])]))
        col = cloud or pal[0]
        self.path("M0 0H512V512H0Z", self.rad(focus, r * 0.95, [(0, mix(col, "#ffffff", 0.12), 0.75), (0.7, col, 0.45), (1, col, 0.1)]), filter=self.mottle(0.007, 0.010, seed, 4.2, 0.47))

    def vignette(self, a=0.42):
        self.path("M0 0H512V512H0Z", self.rad((256, 256), 372, [(0.62, "#000000", 0), (1, "#000000", a)]))

    def soft(self, d, fill, blur, **kw): self.path(d, fill, filter=self.blur(blur), **kw)

    def clipto(self, d): self.open(clip_path=self.clip(d if isinstance(d, str) else pd(d)))

    def star(self, c, r, col="#ffffff", n=4, w=0.1, ang=0.0):
        self.glow(c, r * 1.1, col, 0.55)
        self.path([polar(c, r * (1 if k % 4 == 0 else 0.62) if k % 2 == 0 else r * w, ang + math.pi / n * k) for k in range(2 * n)], col)

    def sparks(self, n, pos, pal, lo=0.5, hi=0.95, sizes=(1, 1.5, 2, 3)):
        it = []
        for _ in range(n):
            p = pos(self.rnd)
            it.append((p[0], p[1], self.rnd.choice(sizes), ramp(pal, round(self.rnd.uniform(lo, hi) * 8) / 8), self.rnd.choice([0.6, 0.8, 1])))
        dots(self, it)

    def streaks(self, n, pos, d, ln, pal, w=(2, 5), lo=0.55, hi=0.95):
        for _ in range(n):
            p = pos(self.rnd)
            l = self.rnd.uniform(*ln)
            dd = d(p) if callable(d) else d
            self.path(taper([add(p, mul(dd, l * t / 6)) for t in range(7)], self.rnd.uniform(*w), lambda t: math.sin(math.pi * (t * 0.94 + 0.03)) ** 0.8), ramp(pal, self.rnd.uniform(lo, hi)), opacity=f"{self.rnd.uniform(0.6, 1):.2f}")


def flow(R, L, k, q, wob, ph, conv):
    r = R * abs(k)
    sg = 1 if k > 0 else -1
    arc = math.pi / 2 * r
    if q < arc:
        a = q / r
        return (-r * math.cos(a), sg * r * math.sin(a))
    u = q - arc
    t = u / L
    v = r * (1 + 0.20 * math.sin(min(t, 1) * 3.0)) * (1 - conv * t) + wob * R * math.sin(u / R * 1.9 + ph) * sstep(0, 0.5, t)
    return (u, sg * v)


def fire(s, c, R, ang, L, pal=FIRE, seed=1, bend=0.0, sc=0.0, n=260, conv=0.55, wob=0.10, ball=True, heat=1.0, w=0.24, body=True, core=None, inner=0.35, outer=1.28, stretch=None, glow=0.9):
    """A round ball of fire with strokes that wrap around it and stream off into the tail."""
    rnd = random.Random(seed)
    sp = Spine((0, 0), 0.0, L, bend, sc)
    st = stretch or L / (R * 4.6)
    s.open(transform=f"translate({c[0]:.1f} {c[1]:.1f}) rotate({math.degrees(ang):.1f})")
    if body:
        s.path(flame(sp, R * 1.5, st * 0.72, jit=0.3, seed=seed), ramp(pal, 0.30), filter=s.blur(round(R * 0.34, 1)), opacity=0.85 * glow)
        fade = lambda a, b, l: s.lin((-R, 0), (l, 0), [(0, ramp(pal, a)), (0.45, ramp(pal, (a + b) / 2), 0.9), (0.8, ramp(pal, b), 0.5), (1, ramp(pal, b), 0)])
        for mul_, hue, shape, fl, bl, am in ((1.36, 0.30, FLAME, False, 0.07, 0.9), (1.22, 0.40, FLAME, True, 0.045, 1.1), (1.05, 0.50, FLAME2, False, 0.04, 0.9), (0.90, 0.60, FLAME2, True, 0.05, 0.8)):
            s.open(filter=s.warp(R * am, 0.40 / R, 1.3 / R, seed + int(mul_ * 50), round(R * bl, 1), 4))
            for q in range(2):
                s.path(flame(sp, R * mul_ * (1 - 0.06 * q), st * (0.84 - 0.1 * q), shape, 0.5, seed + q + int(mul_ * 10), flip=fl != (q == 1)), fade(hue, hue - 0.16, L * 1.05), opacity=0.62)
            s.close()

    def strokes_(count, kr, hr, width, op, span):
        items = []
        for _ in range(count):
            k = rnd.choice((-1, 1)) * rnd.uniform(*kr)
            arc = math.pi / 2 * R * abs(k)
            end = arc + L * (1 - 0.42 * abs(k)) * rnd.uniform(0.75, 1.0)
            q0 = rnd.random() ** 1.5 * (end - arc * 0.5) * 0.8
            ln = min(end - q0, (arc + L * 0.5) * rnd.uniform(*span))
            ph = rnd.uniform(0, 6.28)
            pts = []
            for j in range(13):
                u, v = flow(R, L, k, q0 + ln * j / 12, wob, ph, conv)
                pts.append(sp.at(u, v) if u > 0 else (u, v))
            mid = pts[4]
            h = 1 - 0.62 * max(0, mid[0]) / L - 0.36 * abs(k) ** 1.5 + rnd.uniform(-0.10, 0.08)
            items.append((h, taper(pts, width * R * rnd.uniform(0.4, 1.2) * (1 - 0.35 * max(0, pts[0][0]) / L), lambda t: (1 - t) ** 0.75 * min(1, t * 4 + 0.12))))
        for h, p in sorted(items, key=lambda i: i[0]):
            s.path(p, ramp(pal, hr[0] + (hr[1] - hr[0]) * clamp(h * heat)), opacity=f"{rnd.uniform(*op):.2f}")

    if ball:
        s.open(filter=s.warp(R * 0.26, 0.64 / R, 1.6 / R, seed + 6, 0.4))
        strokes_(int(n * 0.34), (0.02, inner + 0.06), (0.26, 0.92), w * 0.9, (0.5, 0.95), (0.4, 0.8))
        s.close()
    s.open(filter=s.warp(R * 0.22, 0.64 / R, 1.6 / R, seed + 5, 0.4))
    strokes_(n, (inner, outer), (0.16, 0.84), w, (0.5, 0.95), (0.3, 0.75))
    s.close()
    if ball:
        o = circle((0, 0), R * 1.0, 60)
        m = s.uid()
        s.defs.append(f'<mask id="{m}" maskUnits="userSpaceOnUse" x="{-R * 2:.0f}" y="{-R * 2:.0f}" width="{R * 4:.0f}" height="{R * 4:.0f}"><path d="{pd(circle((0, 0), R * 1.9, 40))}" fill="{s.rad((-R * 0.5, 0), R * 1.5, [(0, "#ffffff"), (0.55, "#ffffff"), (0.92, "#000000"), (1, "#000000")])}"/></mask>')
        s.open(mask=f"url(#{m})")
        s.path(circle((0, 0), R * 1.04, 60), ramp(pal, 0.66), filter=s.blur(round(R * 0.10, 1)))
        s.path(o, s.rad((0, 0), R, [(0, ramp(pal, 0.99)), (0.34, ramp(pal, 0.90)), (0.62, ramp(pal, 0.74)), (0.86, ramp(pal, 0.66)), (1, ramp(pal, 0.56))], (-R * 0.26, -R * 0.10)), filter=s.blur(round(R * 0.03, 1)))
        s.clipto(o)
        s.path(o, s.rad((-R * 0.2, 0), R * 1.2, [(0.3, ramp(pal, 0.6), 0), (0.75, ramp(pal, 0.52), 0.9), (1, ramp(pal, 0.44), 1)]), filter=s.mottle(0.9 / R, 2.2 / R, seed + 9, 6, 0.54, 3, R * 0.02), opacity=0.7)
        s.path(o, s.rad((0, 0), R, [(0, ramp(pal, 0.95)), (0.6, ramp(pal, 0.92)), (0.95, ramp(pal, 0.8), 0)]), filter=s.mottle(1.1 / R, 2.2 / R, seed + 19, 7, 0.55, 3, R * 0.015), opacity=0.7)
        s.close()
        s.open(filter=s.warp(R * 0.14, 2.0 / R, None, seed + 7, 0.3))
        strokes_(int(n * 0.28), (0.30, 1.06), (0.44, 0.98), w * 0.55, (0.45, 0.9), (0.2, 0.5))
        s.close()
        s.close()
        s.path(circle((-R * 0.16, 0), R * 0.40, 40), core or ramp(pal, 1), filter=s.blur(round(R * 0.17, 1)), opacity=0.92)
        s.path(taper([polar((0, 0), R * 0.97, math.radians(a)) for a in range(118, 243, 6)], R * 0.13), ramp(pal, 0.90), filter=s.blur(round(R * 0.035, 1)), opacity=0.9)
    s.close()
    s.glow(c, R * 2.5, ramp(pal, 0.58), 0.42 * glow)


def ball_outline(c, R, seed, rough=0.08, lobes=(2, 3, 5, 9, 14)):
    rnd = random.Random(seed)
    w = [(f, rnd.uniform(0, 6.28), rnd.uniform(0.6, 1.0) / (1 + f * 0.28)) for f in lobes]
    return [polar(c, R * (1 + rough * sum(g * math.sin(f * 2 * math.pi * k / 140 + p) for f, p, g in w)), 2 * math.pi * k / 140) for k in range(140)]


def rock(s, c, R, seed, pal=BASALT, light=-50, hot=None, rough=0.09, vein=True, lava=FIRE, facets=26, rim=None, amb=0.0, vfreq=None, vwidth=0.07, outline=None, hotamt=1.0, relief=1.0):
    """A lit boulder: coarse facets, noise relief, molten veins and a hot rim."""
    o = outline or ball_outline(c, R, seed, rough)
    d = pd(o)
    la = math.radians(light)
    L = (math.cos(la) * 0.75, math.sin(la) * 0.75, 0.62)
    rnd = random.Random(seed)
    s.open(clip_path=s.clip(d))
    s.open(filter=s.relief(1.5 / R, R * 0.36 * relief, light, 48, seed + 3, 1.55, 0.06))
    s.path(circle(c, R * 1.5, 24), ramp(pal, 0.2))
    s.open(filter=s.blur(round(R * 0.03, 1)))
    pts = [(p[0], p[1], 0) for p in [polar(c, R * 1.22, 2 * math.pi * k / 11) for k in range(11)]]
    guard = 0
    while len(pts) < 11 + facets and guard < 4000:
        guard += 1
        r, a = math.sqrt(rnd.random()) * 0.98, rnd.uniform(0, 6.283)
        p = polar(c, r * R, a)
        if min(length(sub(p, q)) for q in pts) > R * 0.24:
            pts.append((p[0], p[1], math.sqrt(1 - r * r * 0.96) * R * rnd.uniform(0.8, 1.18)))
    for t in delaunay([(p[0], p[1]) for p in pts]):
        a, b, e = [pts[i] for i in t]
        u, v = [b[i] - a[i] for i in range(3)], [e[i] - a[i] for i in range(3)]
        m = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
        l = math.sqrt(sum(x * x for x in m)) or 1
        m = tuple(x / l * (1 if m[2] > 0 else -1) for x in m)
        col = ramp(pal, 0.10 + amb + 0.62 * clamp(m[0] * L[0] + m[1] * L[1] + m[2] * L[2]) ** 1.3)
        s.path([pts[i][:2] for i in t], col, stroke=col, stroke_width=1.5, stroke_linejoin="round")
    s.close()
    s.close()
    off = (c[0] + math.cos(la) * R * 0.45, c[1] + math.sin(la) * R * 0.45)
    s.path(circle(c, R * 1.4, 24), s.rad(off, R * 1.55, [(0.25, "#000000", 0), (0.7, "#050203", 0.45), (1, "#020102", 0.92)]))
    if vein:
        hd = hot or (-math.cos(la), -math.sin(la))
        hc = (c[0] + hd[0] * R * 0.55, c[1] + hd[1] * R * 0.55)
        f = vfreq or 1.25 / R
        big = circle(c, R * 1.4, 24)
        s.path(big, s.rad(hc, R * 1.7, [(0, lava[3]), (0.5, lava[2]), (1, lava[1], 0.3)]), filter=s.veins(f, vwidth * 2.6, seed + 11, 2, 9, R * 0.045), opacity=0.95, style="mix-blend-mode:screen")
        s.path(big, s.rad(hc, R * 1.6, [(0, lava[6]), (0.35, lava[5]), (0.7, lava[4]), (1, lava[3], 0.2)]), filter=s.veins(f, vwidth, seed + 11, 2, 16))
        s.path(big, s.rad(hc, R * 1.15, [(0, lava[7], 0.95), (0.5, lava[6], 0.7), (1, lava[5], 0)]), filter=s.veins(f, vwidth * 0.28, seed + 11, 2, 26))
        s.path(big, s.rad((c[0] + hd[0] * R * 1.15, c[1] + hd[1] * R * 1.15), R * 1.15, [(0, lava[4], 0.85 * hotamt), (0.5, lava[3], 0.4 * hotamt), (1, lava[2], 0)]), style="mix-blend-mode:screen")
    rc = rim or (lava[5] if vein else pal[6])
    s.path(d, "none", stroke=rc, stroke_width=R * 0.10, filter=s.blur(round(R * 0.035, 1)), opacity=0.75)
    s.path(d, "none", stroke=mix(rc, "#ffffff", 0.4), stroke_width=R * 0.025, opacity=0.6)
    s.close()
    return o


def terrain(s, top, pal, hot, seed, hotr=260, lava=FIRE, light=-100, freq=0.012, vein=0.06, dark=0.75, vfreq=0.012, scale=26, rim=None):
    """Ground band below a ridge line, lit and cracked around a hot point."""
    o = list(top) + [(530, 530), (-18, 530)]
    d = pd(o)
    y0 = min(p[1] for p in top)
    s.open(clip_path=s.clip(d))
    s.path(d, s.lin((0, y0), (0, 512), [(0, ramp(pal, 0.62)), (0.35, ramp(pal, 0.42)), (1, ramp(pal, 0.18))]), filter=s.relief(freq, scale, light, 40, seed, 1.5, 0.08))
    s.path(d, s.rad(hot, hotr * 1.5, [(0, "#000000", 0), (0.4, "#030204", 0.35), (1, "#030204", dark)]))
    if vein:
        s.path(d, s.rad(hot, hotr, [(0, lava[4]), (0.5, lava[3], 0.8), (1, lava[2], 0)]), filter=s.veins(vfreq, vein * 2.8, seed + 3, 2, 8, 3.5), style="mix-blend-mode:screen")
        s.path(d, s.rad(hot, hotr, [(0, lava[7]), (0.3, lava[5]), (0.7, lava[4], 0.9), (1, lava[3], 0)]), filter=s.veins(vfreq, vein, seed + 3, 2, 16))
    s.path(d, s.rad(hot, hotr * 0.8, [(0, lava[5], 0.9), (0.4, lava[4], 0.4), (1, lava[3], 0)]), style="mix-blend-mode:screen")
    s.close()
    rc = rim or lava[5]
    s.path(pd(top, False), "none", stroke=s.rad(hot, hotr, [(0, mix(rc, "#ffffff", 0.5)), (0.5, rc, 0.8), (1, rc, 0.15)]), stroke_width=3, stroke_linejoin="round")


def chip(s, p, r, seed, pal=BASALT, hot="#ff9a2a", light=-50):
    rnd = random.Random(seed)
    n = rnd.choice((5, 6, 7))
    o = [polar(p, r * rnd.uniform(0.72, 1.2), 2 * math.pi * (k + rnd.uniform(-0.25, 0.25)) / n) for k in range(n)]
    m = add(p, (rnd.uniform(-0.25, 0.25) * r, rnd.uniform(-0.25, 0.25) * r))
    la = math.radians(light)
    for k in range(n):
        g = norm(sub(lerp(o[k], o[(k + 1) % n], 0.5), p))
        l = clamp(0.5 + 0.5 * (g[0] * math.cos(la) + g[1] * math.sin(la)))
        col = ramp(pal, 0.12 + 0.62 * l)
        s.path([o[k], o[(k + 1) % n], m], col, stroke=col, stroke_width=0.8)
        if hot and l < 0.38:
            s.path(pd([o[k], o[(k + 1) % n]], False), "none", stroke=hot, stroke_width=max(1.5, r * 0.14), stroke_linecap="round")


def crystal(s, base, tip, w, pal=ICE, seed=1, ridge=0.12, shoulder=0.70, foot=0.72, point=False, glow=0.5, light=-1, alpha=1.0, streak=5, lo=0.10, hi=0.95, edge=1.0, back=0.0):
    """Translucent prism: lit and shaded facets, inner streaks, bright edges."""
    rnd = random.Random(seed)
    d = norm(sub(tip, base))
    n = perp(d)
    H = length(sub(tip, base))
    P = lambda u, v: add(base, add(mul(d, u * H), mul(n, v * w)))
    side = -1 if (n[0] * light < 0 or (abs(n[0]) < 0.2 and n[1] > 0)) else 1
    sl, sr = shoulder + rnd.uniform(-0.05, 0.05), shoulder + rnd.uniform(-0.09, 0.02)
    ls, rs = P(sl, -0.5), P(sr, 0.5)
    q0 = P(0.16, -0.40) if point else P(0.0, -foot * 0.5)
    q1 = P(0.16, 0.40) if point else P(0.0, foot * 0.5)
    r0, r1 = P(0, 0) if point else P(-0.01, ridge * side * 0.6), P((sl + sr) / 2 - 0.05, ridge * side)
    outline = [r0, q0, ls, tip, rs, q1] if point else [q0, ls, tip, rs, q1]
    if glow:
        s.path(outline, pal[4], filter=s.blur(round(max(3, w * 0.28), 1)), opacity=glow)
    left, right, tl, tr = [r0, q0, ls, r1], [r0, q1, rs, r1], [ls, tip, r1], [rs, tip, r1]
    lit, shade, tlit, tsh = (left, right, tl, tr) if side > 0 else (right, left, tr, tl)
    t = lambda a: lo + (hi - lo) * a + back
    op = f"{alpha:.2f}"
    s.path(outline, ramp(pal, t(0.2)), opacity=op)
    s.path(shade, s.lin(base, r1, [(0, ramp(pal, t(0.06))), (0.55, ramp(pal, t(0.24))), (1, ramp(pal, t(0.46)))]), opacity=op)
    s.path(lit, s.lin(base, r1, [(0, ramp(pal, t(0.18))), (0.5, ramp(pal, t(0.48))), (1, ramp(pal, t(0.74)))]), opacity=op)
    s.path(tsh, s.lin(r1, tip, [(0, ramp(pal, t(0.36))), (1, ramp(pal, t(0.62)))]), opacity=op)
    s.path(tlit, s.lin(r1, tip, [(0, ramp(pal, t(0.80))), (1, ramp(pal, t(0.98)))]), opacity=op)
    s.open(clip_path=s.clip(pd(outline)))
    for _ in range(streak):
        u, v = rnd.uniform(0.05, 0.6), rnd.uniform(-0.45, 0.45)
        l = rnd.uniform(0.15, 0.5)
        s.path([P(u, v), P(u + l, v + rnd.uniform(-0.08, 0.08)), P(u + l * 0.8, v + 0.09)], "#ffffff" if rnd.random() < 0.6 else pal[1], opacity=f"{rnd.uniform(0.10, 0.34):.2f}")
    s.path(outline, pal[5], filter=s.mottle(0.02, 0.05, seed + 4, 5, 0.56, 4), opacity=0.35)
    s.close()
    ew = max(1.0, w * 0.035) * edge
    s.path(pd([r0, r1, tip], False), "none", stroke="#ffffff", stroke_width=f"{ew * 0.7:.1f}", opacity=0.5, stroke_linejoin="round")
    s.path(pd([ls, r1, rs], False), "none", stroke=pal[5], stroke_width=f"{ew * 0.7:.1f}", opacity=0.55)
    s.path(pd([lit[1], lit[2], tip], False), "none", stroke=s.lin(base, tip, [(0.1, pal[5], 0.1), (0.7, "#ffffff", 0.8), (1, "#ffffff")]), stroke_width=f"{ew * 1.1:.1f}", stroke_linejoin="round")
    s.path(pd([shade[1], shade[2], tip], False), "none", stroke=pal[4], stroke_width=f"{ew * 0.8:.1f}", opacity=0.4, stroke_linejoin="round")
    return outline


def spike(s, base, tip, w, pal=ICE, seed=1, back=0.0, fade=0.30, lo=0.10, hi=0.97, light=-1, glow=0.3):
    """Tapering ice thorn: stepped edges, three facets, a foot that melts away, light only on the lit edge."""
    rnd = random.Random(seed)
    d = norm(sub(tip, base))
    n = perp(d)
    H = length(sub(tip, base))
    P = lambda u, v: add(base, add(mul(d, u * H), mul(n, v * w)))
    side = 1 if n[0] * light > 0 or (abs(n[0]) < 0.2 and n[1] < 0) else -1
    J = lambda a: rnd.uniform(-a, a)
    u1, u2, u3, u4 = 0.30 + J(0.08), 0.62 + J(0.08), 0.42 + J(0.09), 0.72 + J(0.07)
    L = [(0, -0.42), (u1 * 0.7, -0.50), (u1 + 0.10, -0.42 + J(0.03)), (u2, -0.28 + J(0.03)), (u2 + 0.05, -0.20), (1, 0)]
    R = [(0, 0.42), (u3 * 0.7, 0.48), (u3 + 0.06, 0.38 + J(0.03)), (u4, 0.21), (u4 + 0.04, 0.14), (1, 0)]
    a, b = -0.10 + J(0.05), 0.20 + J(0.05)
    r1, r2 = [(0, a), (0.5, a * 0.7), (1, 0)], [(0, b), (0.45, b * 0.8), (1, 0)]
    Q = lambda pts: [P(u, v) for u, v in pts]
    outline = Q(L) + Q(R)[::-1][1:]
    if glow:
        s.path(outline, s.lin(base, tip, [(0, pal[4], 0), (0.5, pal[4], 0.8), (1, pal[5])]), filter=s.blur(round(max(3, w * 0.22), 1)), opacity=glow)
    tone = lambda v: ramp(pal, lo + (hi - lo) * clamp(v + back))
    def band(p, q, v0, v1):
        s.path(Q(p) + Q(q)[::-1], s.lin(base, tip, [(0, tone(v0), 0), (fade, tone(v0 + 0.06), 0.96), (0.65, tone((v0 + v1) / 2 + 0.03)), (1, tone(v1))]))
    lit = ((L, r1, 0.46, 1.0), (r1, r2, 0.34, 0.90), (r2, R, 0.10, 0.60))
    if side < 0:
        lit = ((L, r1, 0.10, 0.60), (r1, r2, 0.34, 0.90), (r2, R, 0.46, 1.0))
    for p, q, v0, v1 in lit:
        band(p, q, v0, v1)
    for _ in range(4):
        u = rnd.uniform(0.2, 0.7)
        k = 1 - u
        v = rnd.uniform(-0.34, 0.3) * k
        l = rnd.uniform(0.08, 0.2)
        s.path([P(u, v), P(u + l, v * 0.8 + 0.02), P(u + l * 0.5, v + rnd.uniform(0.06, 0.14) * k)], tone(rnd.choice((0.92, 0.75, 0.08))), opacity=f"{rnd.uniform(0.25, 0.55):.2f}")
    s.open(clip_path=s.clip(pd(outline)))
    s.path([P(0.10, a - 0.05), P(0.45, a * 0.4 - 0.12), P(0.85, 0), P(0.45, b * 0.5 + 0.04)], s.lin(base, tip, [(0.1, pal[5], 0), (0.45, pal[5], 0.75), (0.9, "#ffffff", 0.5)]), filter=s.blur(round(max(1.5, w * 0.09), 1)), opacity=0.7)
    s.close()
    e = Q(L if side > 0 else R)
    s.path(pd(e, False), "none", stroke=s.lin(base, tip, [(0.15, "#ffffff", 0), (0.6, pal[5], 0.6), (1, "#ffffff", 1)]), stroke_width=f"{max(1.2, w * 0.045):.1f}", stroke_linejoin="round")
    s.path(pd(Q(r1 if side > 0 else r2), False), "none", stroke=s.lin(base, tip, [(0.2, "#ffffff", 0), (1, "#ffffff", 0.8)]), stroke_width=f"{max(0.9, w * 0.025):.1f}")


def wake(s, tail, tip, w, pal, seed, n=70, spread=1.0, hi=0.95, width=(2, 7)):
    """Slipstream: strokes peel off the tip and trail back along the flight line."""
    rnd = random.Random(seed)
    d = norm(sub(tail, tip))
    p = perp(d)
    L = length(sub(tail, tip))
    s.open(style="mix-blend-mode:screen")
    for _ in range(n):
        sg = rnd.choice((-1, 1))
        k = rnd.uniform(0.25, 1.0)
        t0 = rnd.uniform(0.04, 0.6)
        t1 = min(1.12, t0 + rnd.uniform(0.2, 0.55))
        ph = rnd.uniform(0, 6.28)
        pts = []
        for j in range(15):
            t = t0 + (t1 - t0) * j / 14
            v = sg * k * w * spread * (t ** 0.55) * (1 - 0.25 * t) + w * 0.06 * math.sin(t * 9 + ph)
            pts.append(add(tip, add(mul(d, t * L), mul(p, v))))
        s.path(taper(pts, rnd.uniform(*width), lambda t: math.sin(math.pi * clamp(t * 0.95 + 0.03)) ** 0.8), ramp(pal, rnd.uniform(0.35, hi) * (1 - 0.3 * t0)), opacity=f"{rnd.uniform(0.35, 0.9):.2f}")
    s.close()


def painted(s, seed=3, rough=2.2, scale=1.7, f=0.016):
    """Group filter that breaks up clean vector shapes with paint relief and a slight edge wobble."""
    return s.filt(f'<feTurbulence type="fractalNoise" baseFrequency="{f} {f * 1.7:.3f}" numOctaves="5" seed="{seed}" result="n"/>'
                  f'<feDisplacementMap in="SourceGraphic" in2="n" scale="{rough}" xChannelSelector="R" yChannelSelector="G" result="g"/>'
                  f'<feDiffuseLighting in="n" surfaceScale="{scale}" diffuseConstant="1.25" lighting-color="#fff" result="l"><feDistantLight azimuth="-120" elevation="52"/></feDiffuseLighting>'
                  f'<feComposite in="g" in2="l" operator="arithmetic" k1="0.86" k2="0.30" result="m"/><feComposite in="m" in2="g" operator="in"/>')


def bolt_path(a, b, rnd, jag=0.22, depth=6):
    pts = [a, b]
    for _ in range(depth):
        out = [pts[0]]
        for i in range(len(pts) - 1):
            p, q = pts[i], pts[i + 1]
            l = length(sub(q, p))
            out += [add(lerp(p, q, rnd.uniform(0.38, 0.62)), mul(perp(norm(sub(q, p))), rnd.uniform(-1, 1) * jag * l)), q]
        pts = out
        jag *= 0.92
    return pts


def bolt(s, a, b, w, pal, seed, jag=0.2, branches=5, depth=5, reach=0.4, end=0.35, core="#ffffff", glow=1.0, start=1.0):
    """Branching lightning: wide halo, coloured body, white core."""
    rnd = random.Random(seed)
    main = bolt_path(a, b, rnd, jag, depth)
    strands = [(main, w, end, start)]
    L = length(sub(b, a))
    for _ in range(branches):
        i = rnd.randrange(int(len(main) * 0.12), int(len(main) * 0.85))
        d = norm(sub(main[min(i + 4, len(main) - 1)], main[i]))
        an = math.atan2(d[1], d[0]) + rnd.choice((-1, 1)) * rnd.uniform(0.45, 1.1)
        l = L * reach * rnd.uniform(0.4, 1)
        side = bolt_path(main[i], polar(main[i], l, an), rnd, jag, max(3, depth - 1))
        strands.append((side, w * rnd.uniform(0.3, 0.5), 0.0, 1.0))
        if rnd.random() < 0.6:
            j = rnd.randrange(3, len(side) - 2)
            strands.append((bolt_path(side[j], polar(side[j], l * 0.5, an + rnd.uniform(-0.9, 0.9)), rnd, jag, 3), w * 0.2, 0.0, 1.0))

    def draw(k, col, f=None, op=1.0):
        at = {"opacity": op, "style": "mix-blend-mode:screen"}
        if f:
            at["filter"] = f
        s.open(**at)
        for pts, ww, e, b in strands:
            s.path(taper(pts, ww * k, lambda t, e=e, b=b: (1 - (1 - e) * t) * min(1, b + (1 - b) * t * 5)), col, stroke=col, stroke_width=f"{ww * k * 0.12:.1f}", stroke_linejoin="round")
        s.close()

    draw(4.5, pal[3], s.blur(round(w * 1.6, 1)), 0.55 * glow)
    draw(2.3, pal[4], s.blur(round(w * 0.5, 1)), 0.8)
    draw(1.25, pal[5])
    draw(0.62, core)
    return main


def rays(s, c, n, r0, r1, w, pal, seed, a0=0.0, a1=6.2832, lo=0.5, hi=0.95, blur=0, sy=1.0, op=0.9):
    rnd = random.Random(seed)
    at = {"style": "mix-blend-mode:screen"}
    if blur:
        at["filter"] = s.blur(blur)
    s.open(**at)
    for i in range(n):
        a = a0 + (a1 - a0) * (i + rnd.uniform(-0.35, 0.35)) / n
        ln = r0 + (r1 - r0) * rnd.random() ** 1.4
        s.path(taper([add(c, (math.cos(a) * (6 + ln * t / 7), math.sin(a) * (6 + ln * t / 7) * sy)) for t in range(8)], w * rnd.uniform(0.4, 1.2), lambda t: (1 - t) ** 0.9 * min(1, t * 6 + 0.2)), ramp(pal, rnd.uniform(lo, hi)), opacity=op)
    s.close()


def ribbon(s, pts, w, pal, seed=1, edge=None, prof=None, dark=None, glow=0.8, streaks=4):
    """Shadow silk: near-black body with a bright rim."""
    prof = prof or (lambda t: math.sin(math.pi * clamp(t * 0.92 + 0.06)) ** 0.7)
    body = taper(pts, w, prof)
    rnd = random.Random(seed)
    n = len(pts)
    ed = edge or pal[4]
    if glow:
        s.path(body, pal[3], filter=s.blur(round(w * 0.28, 1)), opacity=glow * 0.7)
    s.path(body, s.lin(pts[0], pts[-1], [(0, dark or pal[0]), (0.6, pal[1]), (1, pal[2])]))
    s.open(clip_path=s.clip(pd(body)))
    for _ in range(streaks):
        o = rnd.uniform(-0.4, 0.4)
        line = [add(pts[i], mul(perp(norm(sub(pts[min(i + 1, n - 1)], pts[max(i - 1, 0)]))), o * w * prof(i / (n - 1)))) for i in range(n)]
        s.path(taper(line, w * rnd.uniform(0.04, 0.14)), ramp(pal, rnd.uniform(0.3, 0.6)), opacity=0.7)
    s.path(pd(body), "none", stroke=pal[3], stroke_width=f"{w * 0.22:.1f}", filter=s.blur(round(w * 0.07, 1)), opacity=0.9)
    s.close()
    s.path(pd(body[:n], False), "none", stroke=s.lin(pts[0], pts[-1], [(0, ed, 0.1), (0.3, mix(ed, "#ffffff", 0.45)), (1, ed, 0.6)]), stroke_width=f"{max(1.6, w * 0.05):.1f}", stroke_linecap="round")
    s.path(pd(body[n:], False), "none", stroke=s.lin(pts[0], pts[-1], [(0, ed, 0.1), (0.5, ed), (1, ed, 0.4)]), stroke_width=f"{max(1.2, w * 0.035):.1f}", stroke_linecap="round")


def curve(pts, step=6): return smooth(pts, False, step)
