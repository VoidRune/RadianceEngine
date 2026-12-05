import math
import os
import shutil
import subprocess
import sys
import tempfile
import time

import bpy
import numpy as np

Here = os.path.dirname(os.path.abspath(__file__))
Root = os.path.normpath(os.path.join(Here, "..", "..", ".."))
Font = os.path.join(Root, "bin", "windows-x86_64", "Game", "res", "Fonts", "CormorantSC-SemiBold.ttf")
Branding = os.path.join(Root, "Game", "assets", "Branding")
Texture = os.path.join(Root, "bin", "windows-x86_64", "Game", "res", "Textures", "Splash", "SupervoidStudios.png")
Edge = r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe"
Preview = "--preview" in sys.argv

HoleRadius = 112.0
Cyan = "#52E4FF"
Azure = "#3D9BFF"
Violet = "#8A5CFF"
Orchid = "#C76BFF"
Lilac = "#EEE9FF"


def fmt(v):
    return f"{v:.1f}".rstrip("0").rstrip(".")


def polygon(points):
    return "M" + " L".join(f"{fmt(x)},{fmt(y)}" for x, y in points) + " Z"


def rotate(points, angle):
    c, s = math.cos(angle), math.sin(angle)
    return np.stack([points[:, 0] * c - points[:, 1] * s, points[:, 0] * s + points[:, 1] * c], axis=1)


def sweep(a, b, tilt, start, end, width, grow=0.0, head=0.35, power=0.8, samples=260):
    u = np.linspace(0.0, 1.0, samples)
    theta = start + (end - start) * u
    scale = 1.0 + grow * u
    centre = rotate(np.stack([a * scale * np.cos(theta), b * scale * np.sin(theta)], axis=1), tilt)
    tangent = np.gradient(centre, axis=0)
    tangent /= np.linalg.norm(tangent, axis=1, keepdims=True)
    normal = np.stack([-tangent[:, 1], tangent[:, 0]], axis=1)
    outward = np.sign(np.sum(normal * centre, axis=1, keepdims=True))
    normal *= outward
    rise = np.clip(u / head, 0.0, 1.0)
    fall = np.clip((1.0 - u) / (1.0 - head), 0.0, 1.0)
    profile = np.sin(0.5 * math.pi * np.minimum(rise, fall)) ** power
    half = 0.5 * width * profile[:, None]
    outer = centre + normal * half
    inner = centre - normal * half
    return centre, normal, tangent, outer, inner, u


def band(a, b, tilt, start, end, width, **kw):
    _, _, _, outer, inner, _ = sweep(a, b, tilt, start, end, width, **kw)
    return polygon(np.concatenate([outer, inner[::-1]]))


def thorns(a, b, tilt, start, end, width, spots, grow=0.0, head=0.35, power=0.8, side=1.0):
    centre, normal, tangent, outer, inner, u = sweep(a, b, tilt, start, end, width, grow=grow, head=head, power=power)
    edge = outer if side > 0 else inner
    paths = []
    for at, length, base, rake in spots:
        i = int(np.clip(round(at * (len(u) - 1)), 1, len(u) - 2))
        p = edge[i]
        n = normal[i] * side
        t = tangent[i]
        b0 = p - t * base * 0.5 + n * -1.5
        b1 = p + t * base * 0.5 + n * -1.5
        tip = p + n * length - t * length * rake
        c0 = p - t * base * 0.1 + n * length * 0.45 - t * length * rake * 0.2
        c1 = p + t * base * 0.35 + n * length * 0.55 - t * length * rake * 0.55
        paths.append(f"M{fmt(b0[0])},{fmt(b0[1])} Q{fmt(c0[0])},{fmt(c0[1])} {fmt(tip[0])},{fmt(tip[1])} Q{fmt(c1[0])},{fmt(c1[1])} {fmt(b1[0])},{fmt(b1[1])} Z")
    return " ".join(paths)


def arc(radius, start, end, width, head=0.5, power=1.0, samples=120):
    return band(radius, radius, 0.0, start, end, width, head=head, power=power, samples=samples)


def sparkle(x, y, up, down, side, waist, diagonal=0.0):
    rays = [(0.0, -up), (side, 0.0), (0.0, down), (-side, 0.0)]
    d = f"M{fmt(x)},{fmt(y - up)}"
    for i in range(4):
        rx, ry = rays[i]
        nx, ny = rays[(i + 1) % 4]
        cx = x + (rx + nx) * waist
        cy = y + (ry + ny) * waist
        d += f" Q{fmt(cx)},{fmt(cy)} {fmt(x + nx)},{fmt(y + ny)}"
    d += " Z"
    if diagonal > 0.0:
        k = diagonal / math.sqrt(2.0)
        d += f" M{fmt(x - k)},{fmt(y - k)} Q{fmt(x)},{fmt(y)} {fmt(x + k)},{fmt(y + k)} Q{fmt(x)},{fmt(y)} {fmt(x - k)},{fmt(y - k)} Z"
        d += f" M{fmt(x + k)},{fmt(y - k)} Q{fmt(x)},{fmt(y)} {fmt(x - k)},{fmt(y + k)} Q{fmt(x)},{fmt(y)} {fmt(x + k)},{fmt(y - k)} Z"
    return d


def half_plane(tilt, front):
    direction = 1.0 if front else -1.0
    pts = np.array([[-2000.0, 0.0], [2000.0, 0.0], [2000.0, 2000.0 * direction], [-2000.0, 2000.0 * direction]])
    return polygon(rotate(pts, tilt))


MainRing = dict(a=292.0, b=78.0, tilt=math.radians(-15.0), start=math.radians(-205.0), end=math.radians(140.0), width=46.0, grow=0.16, head=0.42, power=0.7)
OuterStrand = dict(a=318.0, b=92.0, tilt=math.radians(-15.0), start=math.radians(-178.0), end=math.radians(118.0), width=7.0, grow=0.12, head=0.5, power=1.0)
InnerStrand = dict(a=268.0, b=64.0, tilt=math.radians(-15.0), start=math.radians(-150.0), end=math.radians(170.0), width=6.0, grow=0.2, head=0.45, power=1.0)
CrossRing = dict(a=246.0, b=54.0, tilt=math.radians(21.0), start=math.radians(-30.0), end=math.radians(260.0), width=20.0, grow=-0.1, head=0.55, power=0.9)
MainThorns = [(0.16, 34.0, 16.0, 0.9), (0.27, 54.0, 20.0, 1.0), (0.38, 38.0, 17.0, 0.9), (0.58, 60.0, 22.0, 1.1), (0.7, 44.0, 18.0, 1.0), (0.83, 30.0, 14.0, 0.9)]
InnerThorns = [(0.47, 28.0, 14.0, 0.8), (0.64, 24.0, 12.0, 0.8)]
CrossThorns = [(0.3, 26.0, 10.0, 1.0), (0.66, 34.0, 12.0, 1.1)]
Specks = [(-338.0, -118.0, 2.6), (372.0, 54.0, 2.1), (-214.0, 176.0, 1.7), (262.0, -196.0, 2.0), (-70.0, -300.0, 1.5), (430.0, -52.0, 1.3), (-430.0, 40.0, 1.4), (150.0, 236.0, 1.5)]


def mark_defs(prefix):
    return f"""
    <linearGradient id="{prefix}main" gradientUnits="userSpaceOnUse" x1="-330" y1="60" x2="330" y2="-60">
      <stop offset="0" stop-color="{Cyan}"/><stop offset="0.48" stop-color="{Violet}"/><stop offset="1" stop-color="{Orchid}"/>
    </linearGradient>
    <linearGradient id="{prefix}cross" gradientUnits="userSpaceOnUse" x1="-260" y1="-80" x2="260" y2="80">
      <stop offset="0" stop-color="{Orchid}"/><stop offset="0.55" stop-color="{Azure}"/><stop offset="1" stop-color="{Cyan}"/>
    </linearGradient>
    <linearGradient id="{prefix}hot" gradientUnits="userSpaceOnUse" x1="-300" y1="40" x2="300" y2="-40">
      <stop offset="0" stop-color="#E4FBFF" stop-opacity="0.95"/><stop offset="0.5" stop-color="#F1EBFF" stop-opacity="0.55"/><stop offset="1" stop-color="#FFFFFF" stop-opacity="0.1"/>
    </linearGradient>
    <linearGradient id="{prefix}rim" gradientUnits="userSpaceOnUse" x1="-110" y1="-110" x2="110" y2="110">
      <stop offset="0" stop-color="{Cyan}"/><stop offset="0.5" stop-color="{Lilac}"/><stop offset="1" stop-color="{Orchid}"/>
    </linearGradient>
    <radialGradient id="{prefix}hole" cx="0" cy="0" r="{fmt(HoleRadius)}" gradientUnits="userSpaceOnUse">
      <stop offset="0" stop-color="#000000"/><stop offset="0.82" stop-color="#020108"/><stop offset="1" stop-color="#140A2E"/>
    </radialGradient>
    <radialGradient id="{prefix}spark" cx="0.5" cy="0.5" r="0.5">
      <stop offset="0" stop-color="#FFFFFF" stop-opacity="0.9"/><stop offset="0.35" stop-color="{Cyan}" stop-opacity="0.35"/><stop offset="1" stop-color="{Violet}" stop-opacity="0"/>
    </radialGradient>
    <filter id="{prefix}glow" x="-60%" y="-60%" width="220%" height="220%">
      <feGaussianBlur stdDeviation="7" result="near"/>
      <feGaussianBlur in="SourceGraphic" stdDeviation="22" result="far"/>
      <feMerge><feMergeNode in="far"/><feMergeNode in="near"/><feMergeNode in="SourceGraphic"/></feMerge>
    </filter>
    <linearGradient id="{prefix}flare" gradientUnits="userSpaceOnUse" x1="-500" y1="0" x2="500" y2="0">
      <stop offset="0" stop-color="{Cyan}" stop-opacity="0"/><stop offset="0.5" stop-color="{Lilac}" stop-opacity="0.7"/><stop offset="1" stop-color="{Orchid}" stop-opacity="0"/>
    </linearGradient>
    <filter id="{prefix}soft" x="-60%" y="-60%" width="220%" height="220%">
      <feGaussianBlur stdDeviation="3"/>
    </filter>
    <clipPath id="{prefix}mainFront"><path d="{half_plane(MainRing['tilt'], True)}"/></clipPath>
    <clipPath id="{prefix}crossFront"><path d="{half_plane(CrossRing['tilt'], True)}"/></clipPath>"""


def rings(prefix):
    main = band(**MainRing)
    hot = band(**{**MainRing, "width": MainRing["width"] * 0.3})
    strands = band(**OuterStrand) + " " + band(**InnerStrand)
    cross = band(**CrossRing)
    spikes = thorns(**MainRing, spots=MainThorns) + " " + thorns(**MainRing, spots=InnerThorns, side=-1.0)
    cross_spikes = thorns(**CrossRing, spots=CrossThorns)
    return main, hot, strands, cross, spikes, cross_spikes


def mark(prefix):
    main, hot, strands, cross, spikes, cross_spikes = rings(prefix)
    rim_left = arc(HoleRadius + 1.5, math.radians(105.0), math.radians(255.0), 6.0, power=0.8)
    rim_right = arc(HoleRadius + 1.5, math.radians(-75.0), math.radians(75.0), 4.0, power=0.8)
    halo = arc(HoleRadius + 13.0, math.radians(200.0), math.radians(340.0), 6.0, power=1.2)
    spark_y = -HoleRadius - 30.0
    spark = sparkle(0.0, spark_y, 178.0, 46.0, 24.0, 0.06, diagonal=18.0)
    flare = f"M-500,0 L-150,-1.4 L150,-1.4 L500,0 L150,1.4 L-150,1.4 Z"
    dots = "".join(f'<circle cx="{fmt(x)}" cy="{fmt(y)}" r="{fmt(r)}"/>' for x, y, r in Specks)
    ring_layer = f"""
      <path d="{cross}" fill="url(#{prefix}cross)" opacity="0.92"/><path d="{cross_spikes}" fill="url(#{prefix}cross)"/>
      <path d="{strands}" fill="url(#{prefix}main)" opacity="0.75"/>
      <path d="{main}" fill="url(#{prefix}main)"/>
      <path d="{spikes}" fill="url(#{prefix}main)"/>
      <path d="{hot}" fill="url(#{prefix}hot)"/>"""
    front_layer = f"""
      <g clip-path="url(#{prefix}crossFront)"><path d="{cross}" fill="url(#{prefix}cross)" opacity="0.92"/><path d="{cross_spikes}" fill="url(#{prefix}cross)"/></g>
      <g clip-path="url(#{prefix}mainFront)"><path d="{strands}" fill="url(#{prefix}main)" opacity="0.75"/><path d="{main}" fill="url(#{prefix}main)"/><path d="{spikes}" fill="url(#{prefix}main)"/><path d="{hot}" fill="url(#{prefix}hot)"/></g>"""
    return f"""
    <path d="{flare}" fill="url(#{prefix}flare)"/>
    <g filter="url(#{prefix}glow)">{ring_layer}
    </g>
    <circle r="{fmt(HoleRadius + 26.0)}" fill="#05020F" opacity="0.55" filter="url(#{prefix}soft)"/>
    <circle r="{fmt(HoleRadius)}" fill="url(#{prefix}hole)"/>
    <g filter="url(#{prefix}glow)">
      <path d="{rim_left}" fill="{Cyan}"/>
      <path d="{rim_right}" fill="{Orchid}"/>
      <path d="{halo}" fill="{Lilac}" opacity="0.6"/>
    </g>
    <g filter="url(#{prefix}glow)">{front_layer}
    </g>
    <g fill="#F4F8FF" opacity="0.85">{dots}</g>
    <circle cx="0" cy="{fmt(spark_y)}" r="46" fill="url(#{prefix}spark)"/>
    <path d="{spark}" fill="#FFFFFF" filter="url(#{prefix}glow)"/>"""


def text_outline(text, spacing):
    font = bpy.data.fonts.load(Font, check_existing=True)
    curve = bpy.data.curves.new("Text", "FONT")
    curve.body = text
    curve.font = font
    curve.size = 1.0
    curve.space_character = spacing
    obj = bpy.data.objects.new("Text", curve)
    bpy.context.scene.collection.objects.link(obj)
    depsgraph = bpy.context.evaluated_depsgraph_get()
    shape = obj.evaluated_get(depsgraph).to_curve(depsgraph)
    contours = []
    for spline in shape.splines:
        points = [(tuple(p.co.xy), tuple(p.handle_left.xy), tuple(p.handle_right.xy)) for p in spline.bezier_points]
        if points:
            contours.append(points)
    obj.evaluated_get(depsgraph).to_curve_clear()
    bpy.data.objects.remove(obj)
    bpy.data.curves.remove(curve)
    xs = [c[0][0] for contour in contours for c in contour]
    ys = [c[0][1] for contour in contours for c in contour]
    return contours, (min(xs), min(ys), max(xs), max(ys))


def outline_path(contours, bounds, height, x, y):
    x0, y0, x1, y1 = bounds
    scale = height / (y1 - y0)
    width = (x1 - x0) * scale

    def p(v):
        return f"{fmt(x - width * 0.5 + (v[0] - x0) * scale)},{fmt(y - (v[1] - y0) * scale)}"

    d = []
    for contour in contours:
        d.append("M" + p(contour[0][0]))
        for i in range(len(contour)):
            a = contour[i]
            b = contour[(i + 1) % len(contour)]
            d.append(f"C{p(a[2])} {p(b[1])} {p(b[0])}")
        d.append("Z")
    return " ".join(d), width


def wordmark(prefix, cx, top):
    word, word_bounds = text_outline("SUPERVOID", 1.06)
    studio, studio_bounds = text_outline("STUDIOS", 1.95)
    cap = 118.0
    word_path, word_width = outline_path(word, word_bounds, cap, cx, top + cap)
    small = 30.0
    studio_y = top + cap + 72.0
    studio_path, studio_width = outline_path(studio, studio_bounds, small, cx, studio_y)
    gap = 34.0
    reach = 300.0
    line_y = studio_y - small * 0.5
    lines = ""
    for side in (-1.0, 1.0):
        inner = cx + side * (studio_width * 0.5 + gap)
        outer = inner + side * reach
        lines += f'<path d="M{fmt(inner)},{fmt(line_y - 0.8)} L{fmt(outer)},{fmt(line_y - 0.2)} L{fmt(outer)},{fmt(line_y + 0.2)} L{fmt(inner)},{fmt(line_y + 0.8)} Z" fill="url(#{prefix}line{int(side > 0)})"/>'
        lines += f'<path d="{sparkle(outer + side * 6.0, line_y, 9.0, 9.0, 9.0, 0.08)}" fill="{Lilac}" opacity="0.8"/>'
    defs = f"""
    <linearGradient id="{prefix}word" gradientUnits="userSpaceOnUse" x1="0" y1="{fmt(top)}" x2="0" y2="{fmt(top + cap)}">
      <stop offset="0" stop-color="#FFFFFF"/><stop offset="0.45" stop-color="#E2DCFA"/><stop offset="1" stop-color="#9A86E6"/>
    </linearGradient>"""
    for side in (0, 1):
        x_inner = cx + (1 if side else -1) * (studio_width * 0.5 + gap)
        x_outer = x_inner + (1 if side else -1) * reach
        defs += f"""
    <linearGradient id="{prefix}line{side}" gradientUnits="userSpaceOnUse" x1="{fmt(x_inner)}" y1="0" x2="{fmt(x_outer)}" y2="0">
      <stop offset="0" stop-color="{Lilac}" stop-opacity="0.85"/><stop offset="1" stop-color="{Violet}" stop-opacity="0"/>
    </linearGradient>"""
    body = f"""
    <g filter="url(#{prefix}textglow)"><path d="{word_path}" fill="url(#{prefix}word)" fill-rule="nonzero"/></g>
    <path d="{studio_path}" fill="#CFC6F4" fill-rule="nonzero"/>
    {lines}"""
    defs += f"""
    <filter id="{prefix}textglow" x="-20%" y="-40%" width="140%" height="180%">
      <feGaussianBlur stdDeviation="9" result="blur"/>
      <feColorMatrix in="blur" type="matrix" values="0 0 0 0 0.55  0 0 0 0 0.4  0 0 0 0 1  0 0 0 0.55 0" result="tint"/>
      <feMerge><feMergeNode in="tint"/><feMergeNode in="SourceGraphic"/></feMerge>
    </filter>"""
    return defs, body, word_width


def background(prefix, w, h):
    return f"""
    <radialGradient id="{prefix}sky" cx="{fmt(w * 0.5)}" cy="{fmt(h * 0.4)}" r="{fmt(w * 0.62)}" gradientUnits="userSpaceOnUse">
      <stop offset="0" stop-color="#170D33"/><stop offset="0.55" stop-color="#080515"/><stop offset="1" stop-color="#020108"/>
    </radialGradient>
    <radialGradient id="{prefix}teal" cx="{fmt(w * 0.22)}" cy="{fmt(h * 0.62)}" r="{fmt(w * 0.3)}" gradientUnits="userSpaceOnUse">
      <stop offset="0" stop-color="#0E4A5C" stop-opacity="0.45"/><stop offset="1" stop-color="#0E4A5C" stop-opacity="0"/>
    </radialGradient>
    <radialGradient id="{prefix}plum" cx="{fmt(w * 0.8)}" cy="{fmt(h * 0.3)}" r="{fmt(w * 0.32)}" gradientUnits="userSpaceOnUse">
      <stop offset="0" stop-color="#4A1A6E" stop-opacity="0.5"/><stop offset="1" stop-color="#4A1A6E" stop-opacity="0"/>
    </radialGradient>"""


def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print("wrote", path)


def svg(width, height, defs, body):
    return f"""<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="0 0 {width} {height}">
  <defs>{defs}
  </defs>{body}
</svg>
"""


def render(svg_path, png_path, width, height, scale=1.0):
    os.makedirs(os.path.dirname(png_path), exist_ok=True)
    if os.path.exists(png_path):
        os.remove(png_path)
    url = "file:///" + svg_path.replace("\\", "/") + f"?v={time.time_ns()}"
    profile = tempfile.mkdtemp(prefix="supervoid-edge-")
    subprocess.run([Edge, "--headless=new", f"--user-data-dir={profile}", "--disable-gpu", "--hide-scrollbars", f"--force-device-scale-factor={scale}", f"--window-size={width},{height}",
                    "--default-background-color=00000000", f"--screenshot={png_path}", url], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    for _ in range(100):
        if os.path.exists(png_path) and os.path.getsize(png_path) > 0:
            break
        time.sleep(0.1)
    time.sleep(0.3)
    shutil.rmtree(profile, ignore_errors=True)
    if not os.path.exists(png_path):
        raise RuntimeError(f"Edge did not write {png_path}")
    print("rendered", png_path)


def main():
    lockup_w, lockup_h = 1600, 1000
    mark_scale = 1.0
    mark_y = 372.0
    defs = mark_defs("v")
    word_defs, word_body, _ = wordmark("v", lockup_w * 0.5, 612.0)
    lockup_body = f"""
  <g transform="translate({fmt(lockup_w * 0.5)},{fmt(mark_y)}) scale({mark_scale})">{mark("v")}
  </g>{word_body}"""
    transparent = svg(lockup_w, lockup_h, defs + word_defs, lockup_body)
    dark = svg(lockup_w, lockup_h, defs + word_defs + background("v", lockup_w, lockup_h),
               f'\n  <rect width="{lockup_w}" height="{lockup_h}" fill="url(#vsky)"/><rect width="{lockup_w}" height="{lockup_h}" fill="url(#vteal)"/><rect width="{lockup_w}" height="{lockup_h}" fill="url(#vplum)"/>' + lockup_body)
    size = 1024
    mark_only = svg(size, size, defs, f"""
  <g transform="translate({size // 2},{size // 2 + 40}) scale(1.0)">{mark("v")}
  </g>""")
    paths = {
        "lockup": os.path.join(Branding, "SupervoidStudios.svg"),
        "dark": os.path.join(Branding, "SupervoidStudios-Dark.svg"),
        "mark": os.path.join(Branding, "SupervoidMark.svg"),
    }
    write(paths["lockup"], transparent)
    write(paths["dark"], dark)
    write(paths["mark"], mark_only)
    render(paths["dark"], os.path.join(Branding, "SupervoidStudios-Dark.png"), lockup_w, lockup_h)
    if not Preview:
        render(paths["lockup"], Texture, lockup_w, lockup_h, 1.28)


main()
