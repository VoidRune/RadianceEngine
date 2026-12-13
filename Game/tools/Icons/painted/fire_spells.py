from kit import *

FBG = ("#4a160a", "#1d0809", "#070308")


def embers(s, c, ang, L, spread, n=40, pal=FIRE):
    d = (math.cos(ang), math.sin(ang))
    p = perp(d)
    s.sparks(n, lambda r: add(c, add(mul(d, r.uniform(-0.1, 1) * L), mul(p, r.gauss(0, spread)))), pal, sizes=(1, 1.5, 2, 2.5, 3.5))


def ember_1():
    s = Paint(3)
    s.ground(FBG, (340, 180), 420)
    a = math.radians(136)
    fire(s, (334, 178), 84, a, 330, seed=4, sc=0.18)
    embers(s, (334, 178), a, 360, 80)
    s.vignette()
    return s.out()


def ember_2():
    s = Paint(5)
    s.ground(FBG, (370, 150), 420)
    a = math.radians(143)
    fire(s, (372, 152), 54, a, 400, seed=12, conv=0.7, wob=0.16, n=240, w=0.30, sc=0.12)
    embers(s, (372, 152), a, 400, 52, 46)
    s.streaks(9, lambda r: (r.uniform(60, 330), r.uniform(120, 450)), norm((1, -0.75)), (40, 110), FIRE, (2, 4.5), 0.35, 0.6)
    s.vignette()
    return s.out()


def ember_3():
    s = Paint(7)
    s.ground(FBG, (286, 276), 420)
    a = math.radians(-141)
    fire(s, (296, 290), 128, a, 300, seed=22, conv=0.75, wob=0.08, n=320, stretch=0.66, sc=-0.1, w=0.2)
    embers(s, (296, 290), a, 330, 120, 50)
    s.vignette()
    return s.out()


def ember_4():
    s = Paint(9)
    s.ground(FBG, (320, 200), 430)
    a = math.radians(150)
    fire(s, (236, 96), 30, a, 190, seed=31, n=120, w=0.34, conv=0.6)
    fire(s, (392, 372), 34, a, 220, seed=35, n=130, w=0.34, conv=0.6)
    fire(s, (358, 208), 74, a, 330, seed=33, n=260, sc=0.1)
    embers(s, (358, 208), a, 380, 100, 46)
    s.vignette()
    return s.out()


def ember_5():
    s = Paint(11)
    s.ground(FBG, (320, 190), 430)
    a = math.radians(176)
    fire(s, (336, 170), 82, a, 380, seed=44, bend=-0.62, conv=0.62, n=300, stretch=0.9)
    s.sparks(44, lambda r: (r.uniform(50, 470), r.uniform(60, 470)), FIRE, sizes=(1, 1.5, 2, 3))
    s.vignette()
    return s.out()


def comet_1():
    s = Paint(13)
    s.ground(("#4d1a0c", "#1a090c", "#06030a"), (200, 320), 450)
    a = math.radians(-50)
    c = (188, 332)
    fire(s, c, 108, a, 400, seed=51, ball=False, n=330, conv=0.35, stretch=0.82, w=0.2)
    s.path(circle(c, 100), "#ffb040", filter=s.blur(12), opacity=0.95)
    rock(s, c, 92, 8, hot=(-0.6, 0.8), rim="#ffc860")
    fire(s, c, 104, a, 330, seed=57, ball=False, body=False, n=90, conv=0.3, w=0.13, inner=0.96, outer=1.3)
    for p, r, k in (((330, 96), 11, 1), ((92, 196), 9, 2), ((342, 372), 13, 3), ((236, 470), 8, 4), ((56, 300), 7, 5)):
        chip(s, p, r, k)
    embers(s, c, a, 420, 120, 60)
    s.vignette()
    return s.out()


def comet_2():
    s = Paint(17)
    s.ground(("#5a1c0a", "#220a0a", "#080308"), (230, 300), 430)
    a = math.radians(-58)
    c = (226, 304)
    fire(s, c, 168, a, 330, seed=61, ball=False, n=330, conv=0.2, stretch=0.5, w=0.16, glow=0.8)
    s.path(circle(c, 156), "#ffa030", filter=s.blur(14), opacity=0.9)
    rock(s, c, 148, 14, hot=(-0.55, 0.84), facets=34, rim="#ffb84a", vwidth=0.05, vfreq=0.0125)
    fire(s, c, 160, a, 280, seed=67, ball=False, body=False, n=90, conv=0.2, w=0.09, inner=0.98, outer=1.2)
    embers(s, c, a, 360, 170, 60)
    s.vignette()
    return s.out()


def hills(s, y, amp, col, seed, step=34):
    rnd = random.Random(seed)
    top = [(x, y - amp * rnd.random() ** 1.4) for x in range(-20, 560, step)]
    pts = []
    for i in range(len(top) - 1):
        pts += bolt_path(top[i], top[i + 1], rnd, 0.12, 3)[:-1]
    s.path(pts + [(540, 530), (-20, 530)], col)


def comet_3():
    s = Paint(19)
    s.bg(s.lin((0, 0), (0, 512), [(0, "#0b0820"), (0.5, "#2a1030"), (0.78, "#8a2f20"), (0.9, "#e0702a")]))
    s.path("M0 0H512V512H0Z", "#5a2348", filter=s.mottle(0.006, 0.016, 4, 4, 0.5), opacity=0.7)
    s.path("M0 200H512V512H0Z", s.lin((0, 200), (0, 470), [(0, "#ff8a3a", 0), (1, "#ffb45a", 0.8)]), filter=s.mottle(0.005, 0.022, 9, 4.5, 0.5), opacity=0.8)
    s.sparks(60, lambda r: (r.uniform(0, 512), r.uniform(0, 210)), ["#8c9ce0", "#ffffff"], 0, 1, (0.5, 0.5, 1, 1.5))
    c, a = (170, 282), math.radians(-40)
    hills(s, 430, 70, "#3c1624", 3)
    s.glow((170, 420), 260, "#ff7a2a", 0.5)
    fire(s, c, 60, a, 430, seed=71, ball=False, n=300, conv=-0.1, wob=0.08, w=0.22, stretch=1.35)
    s.path(circle(c, 56), "#ffc050", filter=s.blur(9))
    rock(s, c, 48, 21, hot=(-0.75, 0.6), facets=18, rim="#ffe090", vwidth=0.08)
    fire(s, c, 58, a, 300, seed=73, ball=False, body=False, n=60, conv=0.1, w=0.15, inner=0.95, outer=1.3)
    hills(s, 480, 60, "#150812", 8, 46)
    embers(s, c, a, 440, 70, 50)
    s.vignette(0.5)
    return s.out()


def comet_4():
    s = Paint(23)
    s.ground(("#6a220c", "#260b0c", "#08040a"), (236, 340), 420)
    hit = (238, 384)
    a = math.radians(-64)
    c = (238, 296)
    s.glow(hit, 330, "#ff7a1a", 0.8)
    fire(s, c, 92, a, 380, seed=81, ball=False, n=300, conv=0.3, stretch=0.8)
    rays(s, hit, 60, 120, 300, 22, FIRE, 5, math.radians(-188), math.radians(8), 0.35, 0.8, 1.2, op=0.62)
    rays(s, hit, 44, 60, 200, 16, FIRE, 6, math.radians(-186), math.radians(6), 0.65, 0.95, 0, op=0.6)
    s.path(circle(c, 92), "#ffb040", filter=s.blur(11))
    rock(s, c, 84, 33, hot=(0.0, 1.0), rim="#ffd070", hotamt=1.4)
    rnd = random.Random(8)
    g = []
    for x in range(-12, 530, 18):
        near = math.exp(-((x - 238) / 90) ** 2)
        g.append((x, 404 - 26 * math.exp(-((abs(x - 238) - 104) / 34) ** 2) + 18 * near + rnd.uniform(-6, 6)))
    s.path(circle(hit, 120), "#ffce6a", filter=s.blur(18), opacity=0.9, transform="translate(0 260) scale(1 0.32)")
    terrain(s, g, STONE, (238, 400), 41)
    for k, (p, r) in enumerate((((84, 262), 20), ((130, 190), 12), ((404, 250), 22), ((444, 318), 14), ((52, 336), 13), ((368, 178), 11), ((318, 350), 9), ((158, 356), 10))):
        chip(s, p, r, 60 + k, light=40)
    s.sparks(80, lambda r: (238 + r.gauss(0, 120), 330 - abs(r.gauss(0, 120))), FIRE, 0.55, 0.95)
    s.vignette()
    return s.out()


def comet_5():
    s = Paint(29)
    s.ground(("#4a1a14", "#190a14", "#060310"), (250, 340), 450)
    c, a = (250, 340), math.radians(-86)
    fire(s, c, 104, a, 420, seed=91, ball=False, n=330, conv=0.5, stretch=0.85, sc=0.14)
    s.path(circle(c, 100), "#ffb040", filter=s.blur(12))
    rock(s, c, 92, 47, light=-90, hot=(0.1, 1.0), rim="#ffcf70", facets=28)
    fire(s, c, 104, a, 330, seed=93, ball=False, body=False, n=100, conv=0.4, w=0.14, inner=0.95, outer=1.3)
    for k, (p, r) in enumerate((((118, 232), 18), ((388, 250), 15), ((150, 130), 10), ((356, 140), 9), ((96, 390), 11), ((410, 400), 12))):
        fire(s, p, r * 1.1, a, 110, seed=100 + k, ball=False, n=40, w=0.4, glow=0.5)
        chip(s, p, r, 100 + k)
    embers(s, c, a, 420, 130, 60)
    s.vignette()
    return s.out()


SETS = {"ember_bolt": [ember_1, ember_2, ember_3, ember_4, ember_5], "comet": [comet_1, comet_2, comet_3, comet_4, comet_5]}
