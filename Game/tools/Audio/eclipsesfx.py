import os
import sys

import aud
import numpy as np

Rate = 48000
Here = os.path.dirname(os.path.abspath(__file__))
Root = os.path.normpath(os.path.join(Here, "..", "..", "..", "bin", "windows-x86_64", "Game", "res", "Audio", "Sfx"))
Args = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
Spectra = Args[Args.index("--spectra") + 1] if "--spectra" in Args else None


def norm(x):
    return x / max(np.abs(x).max(), 1e-9)


def load(name):
    sound = aud.Sound(os.path.join(Root, name + ".ogg"))
    rate = sound.specs[0]
    data = sound.data().astype(np.float64).mean(axis=1)
    if rate != Rate:
        t = np.arange(0.0, len(data) - 1, rate / Rate)
        data = np.interp(t, np.arange(len(data)), data)
    return norm(data - data.mean())


def save(name, x, level, release=0.02):
    x = norm(x - x.mean()) * level
    fade = min(len(x), int(release * Rate))
    x[-fade:] *= np.linspace(1.0, 0.0, fade)
    path = os.path.join(Root, name + ".ogg")
    aud.Sound.buffer(x.astype(np.float32).reshape(-1, 1), Rate).write(path, rate=Rate, channels=aud.CHANNELS_MONO, format=aud.FORMAT_FLOAT32, container=aud.CONTAINER_OGG, codec=aud.CODEC_VORBIS, bitrate=160000)
    if Spectra:
        spectrogram(name, x)
    print(f"{name}: {len(x) / Rate:.2f} s")


def filt(x, lo=None, hi=None, order=2):
    n = len(x)
    size = 1 << int(np.ceil(np.log2(n + Rate // 10)))
    spectrum = np.fft.rfft(x, size)
    f = np.maximum(np.fft.rfftfreq(size, 1.0 / Rate), 1.0)
    h = np.ones_like(f)
    if lo:
        h /= np.sqrt(1.0 + (lo / f) ** (2 * order))
    if hi:
        h /= np.sqrt(1.0 + (f / hi) ** (2 * order))
    return np.fft.irfft(spectrum * h, size)[:n]


def pitch(x, factor):
    return np.interp(np.arange(0.0, len(x) - 1, factor), np.arange(len(x)), x)


def fit(x, n):
    out = np.zeros(n)
    out[: min(n, len(x))] = x[:n]
    return out


def add(out, x, at=0.0, gain=1.0):
    start = int(at * Rate)
    end = min(len(out), start + len(x))
    if end > start:
        out[start:end] += gain * x[: end - start]


def shape(n, times, values):
    return np.interp(np.arange(n) / Rate, times, values)


def decay(n, attack, fall):
    t = np.arange(n) / Rate
    return np.minimum(t / max(attack, 1e-4), 1.0) * np.exp(-np.maximum(t - attack, 0.0) / fall)


def sweep(n, times, freqs):
    return 2.0 * np.pi * np.cumsum(np.interp(np.arange(n) / Rate, times, freqs)) / Rate


def noise(rng, n):
    return norm(rng.standard_normal(n))


def drive(x, amount):
    return np.tanh(amount * norm(x)) / np.tanh(amount)


def crackle(rng, n, density, lo=500, hi=3200):
    out = np.zeros(n)
    count = rng.poisson(max(density.mean() * n / Rate, 1.0) * 3.0)
    peak = density.max()
    for at in rng.integers(0, n, count):
        if rng.random() > density[at] / peak:
            continue
        size = int(rng.uniform(0.003, 0.012) * Rate)
        add(out, noise(rng, size) * decay(size, 0.0003, rng.uniform(0.001, 0.004)), at / Rate, rng.uniform(0.2, 1.0))
    return filt(out, lo=lo, hi=hi)


def plasma(rng, n, times, freqs, rough):
    out = np.zeros(n)
    for detune, gain in ((1.0, 1.0), (1.009, 0.8), (1.5, 0.45), (2.006, 0.35)):
        phase = sweep(n, times, np.array(freqs) * detune)
        saw = sum(np.sin(k * phase + 0.4 * k) / k for k in range(1, 9))
        out += gain * saw
    flutter = filt(noise(rng, n), hi=38, order=2)
    return norm(out) * np.clip(1.0 + rough * flutter / max(flutter.std(), 1e-9), 0.1, 2.4)


def bronze(n, root, fall, attack=0.002):
    t = np.arange(n) / Rate
    out = np.zeros(n)
    for ratio, gain, hold in ((1.0, 1.0, 1.0), (1.006, 0.7, 0.9), (1.5, 0.5, 0.7), (2.01, 0.5, 0.5), (2.74, 0.32, 0.32), (3.9, 0.16, 0.2)):
        out += gain * np.sin(2.0 * np.pi * root * ratio * t + 1.7 * ratio) * np.exp(-t / (fall * hold))
    return norm(out) * np.minimum(t / attack, 1.0)


class Library:
    def __init__(self):
        self.explosion = [load(f"Impact/Explosion_{i}") for i in (1, 2)]
        self.thunder = [load(f"Impact/Thunder_{i}") for i in (1, 2, 3)]
        self.rock = [load(f"Impact/Rock_{i}") for i in range(1, 6)]
        self.heavy = [load(f"Weapon/HeavyHit_{i}") for i in (1, 2, 3)]
        self.fire = [load(f"Spell/FireImpact_{i}") for i in (1, 2, 3)]
        self.launch = [load(f"Spell/FireLaunch_{i}") for i in (1, 2, 3)]
        self.shock = [load(f"Spell/ShockHit_{i}") for i in (1, 2, 3)]
        self.gong = load("World/Gong")


def form(rng, lib):
    n = int(0.42 * Rate)
    low = plasma(rng, n, [0.0, 0.25, 0.42], [74.0, 112.0, 118.0], 0.35)
    high = plasma(rng, n, [0.0, 0.25, 0.42], [111.0, 166.0, 176.0], 0.45)
    swirl = 0.5 + 0.5 * np.sin(sweep(n, [0.0, 0.25, 0.42], [5.0, 13.0, 15.0]))
    body = filt(low * swirl + 0.7 * high * (1.0 - swirl), lo=70, hi=1400)
    sparks = crackle(rng, n, shape(n, [0.0, 0.25, 0.42], [20.0, 110.0, 10.0]))
    level = shape(n, [0.0, 0.03, 0.22, 0.3, 0.42], [0.0, 0.35, 1.0, 0.4, 0.0])
    return (norm(body) + 0.55 * norm(sparks)) * level


def arc(rng, lib, index):
    n = int(0.55 * Rate)
    push = filt(fit(pitch(lib.launch[index], 0.72), n), lo=70, hi=2600)
    hum = filt(plasma(rng, n, [0.0, 0.06, 0.55], [190.0, 150.0, 84.0], 0.6), lo=80, hi=1700)
    thump = np.sin(sweep(n, [0.0, 0.05, 0.55], [150.0, 70.0, 52.0])) * decay(n, 0.002, 0.07)
    sparks = crackle(rng, n, shape(n, [0.0, 0.08, 0.55], [260.0, 130.0, 20.0]))
    return drive(0.8 * norm(push) * decay(n, 0.003, 0.14) + 0.75 * norm(hum) * decay(n, 0.012, 0.16) + 0.8 * thump + 0.5 * norm(sparks) * decay(n, 0.004, 0.2), 1.3)


def rise(rng, lib, length):
    n = int(length * Rate)
    gap = 0.012
    peak = length - gap
    climb = norm(filt(plasma(rng, n, [0.0, 0.6 * length, peak, length], [62.0, 92.0, 188.0, 188.0], 0.5), lo=60, hi=1500))
    reverse = norm(pitch(lib.explosion[0], 0.8))[: int(0.9 * Rate)][::-1]
    strike = norm(lib.gong)[: int(1.0 * Rate)][::-1]
    pull = np.zeros(n)
    for source, gain, hi in ((reverse, 1.0, 1500), (strike, 0.4, 900)):
        tail = norm(filt(source, lo=60, hi=hi))[-int(peak * Rate) :]
        pull[int(peak * Rate) - len(tail) : int(peak * Rate)] += gain * tail
    sparks = norm(crackle(rng, n, shape(n, [0.0, peak, length], [30.0, 320.0, 0.0]), 400, 2800))
    level = (np.minimum(np.arange(n) / Rate / peak, 1.0)) ** 1.7
    x = (0.9 * climb + 0.8 * norm(pull) + 0.4 * sparks) * (0.06 + 0.94 * level)
    x *= shape(n, [0.0, 0.01, peak - 0.006, peak, length], [0.0, 1.0, 1.0, 0.0, 0.0])
    return x


def burst(rng, lib, index):
    n = int(1.9 * Rate)
    snap = filt(noise(rng, n), lo=700, hi=4200) * decay(n, 0.0004, 0.022)
    hit = filt(fit(pitch(lib.heavy[index], 0.78), n), lo=160, hi=4200) * decay(n, 0.0008, 0.2)
    stone = filt(fit(pitch(lib.rock[index], 0.6), n), lo=120, hi=3400) * decay(n, 0.0008, 0.1)
    punch = drive(np.sin(sweep(n, [0.0, 0.035, 0.16, 1.9], [185.0, 92.0, 50.0, 38.0])) * decay(n, 0.0015, 0.15), 1.8)
    boom = filt(fit(pitch(lib.explosion[index], 0.82), n), lo=55, hi=3000) * decay(n, 0.004, 0.24)
    roar = filt(fit(pitch(lib.fire[index], 0.62), n), lo=260, hi=2800) * shape(n, [0.0, 0.03, 0.1, 0.5, 1.2, 1.9], [0.0, 0.2, 1.0, 0.5, 0.12, 0.0])
    roll = filt(fit(pitch(lib.thunder[index], 0.75), n), lo=50, hi=900) * shape(n, [0.0, 0.08, 0.3, 1.1, 1.9], [0.0, 0.4, 1.0, 0.35, 0.0])
    halo = bronze(n, 98.0, 0.75, 0.02) * shape(n, [0.0, 0.05, 0.16, 1.9], [0.0, 0.3, 1.0, 1.0])
    halo = filt(halo, hi=900)
    gust = filt(plasma(rng, n, [0.0, 0.4, 1.9], [146.0, 96.0, 62.0], 0.9), lo=90, hi=1300) * shape(n, [0.0, 0.05, 0.14, 0.7, 1.5], [0.0, 0.2, 1.0, 0.25, 0.0])
    rubble = np.zeros(n)
    for _ in range(15):
        at = 0.16 + 1.0 * rng.random() ** 1.4
        piece = pitch(lib.rock[rng.integers(5)], rng.uniform(0.95, 1.7))[: int(0.09 * Rate)]
        add(rubble, piece * decay(len(piece), 0.001, 0.03), at, rng.uniform(0.3, 1.0) * (1.25 - at))
    rubble = filt(rubble, lo=250, hi=3200)
    blast = filt(fit(pitch(lib.explosion[1 - index], 1.1), n), lo=280, hi=3600) * decay(n, 0.003, 0.22)
    low = drive(punch + 0.8 * norm(boom) + 0.4 * norm(roll), 1.4)
    high = drive(0.9 * norm(snap) + 1.1 * norm(hit) + 0.7 * norm(stone) + 0.8 * norm(blast), 1.6)
    tail = 0.9 * norm(roar) + 0.3 * norm(halo) + 0.3 * norm(gust) + 0.32 * norm(rubble)
    return (0.42 * low + 1.15 * high + 0.6 * tail) * shape(n, [0.0, 1.3, 1.9], [1.0, 0.6, 0.0])


def core(rng, lib, index):
    n = int(0.75 * Rate)
    bell = filt(bronze(n, (147.0, 139.0)[index], 0.26), hi=1300)
    hit = filt(fit(pitch(lib.heavy[index + 1], 1.02), n), lo=180, hi=4000) * decay(n, 0.0006, 0.1)
    thud = drive(np.sin(sweep(n, [0.0, 0.04, 0.75], [210.0, 98.0, 74.0])) * decay(n, 0.001, 0.09), 1.8)
    crack = filt(noise(rng, n), lo=1200, hi=4200) * decay(n, 0.0003, 0.007)
    return 0.45 * drive(0.8 * bell + 0.7 * thud, 1.3) + 1.1 * norm(hit) + 0.55 * norm(crack)


def fizzle(rng, lib, index):
    n = int(0.5 * Rate)
    zap = filt(fit(pitch(lib.shock[index], 0.6), n), lo=120, hi=2600) * decay(n, 0.001, 0.09)
    stone = filt(fit(pitch(lib.rock[index + 2], 0.85), n), lo=120, hi=2800) * decay(n, 0.001, 0.06)
    hum = filt(plasma(rng, n, [0.0, 0.5], [130.0, 58.0], 1.0), lo=70, hi=1200) * decay(n, 0.004, 0.12)
    sparks = crackle(rng, n, shape(n, [0.0, 0.1, 0.5], [420.0, 160.0, 20.0]))
    thud = np.sin(sweep(n, [0.0, 0.04, 0.5], [160.0, 80.0, 60.0])) * decay(n, 0.001, 0.06)
    return drive(0.7 * norm(zap) + 0.6 * norm(stone) + 0.55 * norm(hum) + 0.5 * norm(sparks) * decay(n, 0.002, 0.16) + 0.6 * thud, 1.4)


def spectrogram(name, x):
    import bpy

    window, hop = 2048, 256
    x = np.pad(x, (0, window))
    frames = max(1, (len(x) - window) // hop)
    rows = np.stack([np.abs(np.fft.rfft(x[i * hop : i * hop + window] * np.hanning(window))) for i in range(frames)], axis=1)
    db = np.clip((20.0 * np.log10(rows + 1e-6) - 20.0 * np.log10(rows.max()) + 60.0) / 60.0, 0.0, 1.0)
    image = db[np.geomspace(1, 600, 256).astype(int), :]
    h, w = image.shape
    pixels = np.ones((h, w, 4), dtype=np.float32)
    pixels[..., 0], pixels[..., 1], pixels[..., 2] = image, image**2, image**4
    img = bpy.data.images.new(name.replace("/", "_"), w, h)
    img.pixels = pixels.ravel()
    os.makedirs(Spectra, exist_ok=True)
    img.filepath_raw = os.path.join(Spectra, name.replace("/", "_") + ".png")
    img.file_format = "PNG"
    img.save()


lib = Library()
save("Spell/EclipseForm", form(np.random.default_rng(31), lib), 0.8)
for i in range(2):
    save(f"Spell/EclipseArc_{i + 1}", arc(np.random.default_rng(51 + i), lib, i), 0.85)
for i, length in enumerate((0.24, 0.38, 0.6)):
    save(f"Spell/EclipseRise{('Short', 'Mid', 'Long')[i]}", rise(np.random.default_rng(71 + i), lib, length), 0.85, 0.002)
for i in range(2):
    save(f"Spell/EclipseBurst_{i + 1}", burst(np.random.default_rng(91 + i), lib, i), 0.95, 0.2)
    save(f"Spell/EclipseCore_{i + 1}", core(np.random.default_rng(111 + i), lib, i), 0.9)
    save(f"Spell/EclipseBreak_{i + 1}", fizzle(np.random.default_rng(131 + i), lib, i), 0.85)
