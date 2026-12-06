import os
import sys

import aud
import numpy as np

Rate = 48000
Here = os.path.dirname(os.path.abspath(__file__))
Out = os.path.normpath(os.path.join(Here, "..", "..", "..", "bin", "windows-x86_64", "Game", "res", "Audio", "Sfx", "Menu"))
Args = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
Src = Args[0] if Args else os.path.join(Here, "src")
Cache = {}


def norm(x):
    return x / max(np.abs(x).max(), 1e-9)


def full(name):
    if name not in Cache:
        sound = aud.Sound(os.path.join(Src, name))
        rate = sound.specs[0]
        data = sound.data().astype(np.float64).mean(axis=1)
        if rate != Rate:
            t = np.arange(0.0, len(data) - 1, rate / Rate)
            data = np.interp(t, np.arange(len(data)), data)
        Cache[name] = data - data.mean()
    return Cache[name]


def seg(name, start, length, fade=0.05):
    x = full(name)
    a = max(int((start - 0.005) * Rate), 0)
    y = x[a : a + int(length * Rate)].copy()
    f = min(int(fade * Rate), len(y))
    y[len(y) - f :] *= np.linspace(1.0, 0.0, f) ** 2
    return norm(y)


def shift(x, semis):
    if semis == 0:
        return x.copy()
    t = np.arange(0.0, len(x) - 1, 2.0 ** (semis / 12.0))
    return np.interp(t, np.arange(len(x)), x)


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


def env(x, points):
    a, b = zip(*points)
    return x * np.interp(np.arange(len(x)) / Rate, a, b)


def decay(x, tau):
    return x * np.exp(-np.arange(len(x)) / (tau * Rate))


def place(buf, x, at, gain=1.0):
    i = int(at * Rate)
    if i < 0:
        x = x[-i:]
        i = 0
    n = min(len(x), len(buf) - i)
    if n > 0:
        buf[i : i + n] += x[:n] * gain


def space(rng, x, seconds=3.0, tau=1.0, wet=0.35, hi=1600.0):
    n = int(seconds * Rate)
    ir = rng.standard_normal(n) * np.exp(-np.arange(n) / (tau * Rate))
    ir *= np.clip(np.arange(n) / (0.03 * Rate), 0.0, 1.0)
    ir = filt(ir, 90.0, hi)
    ir /= np.sqrt(np.sum(ir ** 2))
    size = 1 << int(np.ceil(np.log2(len(x) + n)))
    tail = np.fft.irfft(np.fft.rfft(x, size) * np.fft.rfft(ir, size), size)[: len(x)]
    return x + wet * norm(tail) * np.abs(x).max()


def save(name, x, seconds=None, fade=0.3, folder=None, drive=0.0):
    if seconds:
        n = int(seconds * Rate)
        x = np.concatenate([x, np.zeros(max(n - len(x), 0))])[:n]
    x = filt(x, 30.0, 3200.0, 2)
    f = int(fade * Rate)
    x[-f:] *= np.linspace(1.0, 0.0, f) ** 2
    if drive > 0.0:
        x = np.tanh(drive * norm(x)) / np.tanh(drive)
    x = norm(x) * 0.89
    target = folder or Out
    os.makedirs(target, exist_ok=True)
    path = os.path.join(target, name + ".ogg")
    aud.Sound.buffer(x.astype(np.float32).reshape(-1, 1), Rate).write(path, rate=Rate, channels=aud.CHANNELS_MONO, format=aud.FORMAT_FLOAT32, container=aud.CONTAINER_OGG, codec=aud.CODEC_VORBIS, bitrate=160000)
    print("wrote", path, f"{len(x) / Rate:.2f}s")


Handpan = "fs_handpan_e.mp3"
Tongue = "fs_tongue_drum_mallet.mp3"
Gong = "fs_gong_felt.mp3"
Bowed = "fs_bowed_cymbal_low.mp3"
Ocean = "fs_ocean_drum.mp3"
Udu = "fs_udu.mp3"
HandpanE3 = (4.99, 6.01, 2.02)
TongueD4, TongueE4, TongueFs4 = 0.07, 21.05, 41.11


def handpan(i=0, length=0.97):
    return filt(seg(Handpan, HandpanE3[i], min(length, 0.97), 0.25), 50.0, 2600.0)


def tongue(at, length=3.6, semis=0):
    return filt(shift(seg(Tongue, at, length, 0.6), semis), 60.0, 2600.0)


def gong(semis=-3, length=9.0):
    return norm(filt(shift(seg(Gong, 0.92, length, 1.0), semis), 45.0, 1800.0))


def sand(start, length, semis=-7, lo=180.0, hi=1800.0):
    return norm(filt(shift(seg(Ocean, start, length * 2.0 ** (semis / -12.0) + 0.1, 0.2), semis), lo, hi))


def bowed(semis=-2, length=11.0):
    x = filt(shift(seg(Bowed, 1.3, length, 0.05), semis), 60.0, 1700.0)
    w = int(0.25 * Rate)
    level = np.sqrt(np.convolve(x * x, np.ones(w) / w, "same"))
    return norm(x / np.maximum(level, level.max() * 0.05))


def hover(rng):
    for v, x in enumerate((tongue(TongueE4, 1.4), tongue(TongueD4, 1.4, 2)), start=1):
        x = decay(x, 0.35)
        save(f"Hover_{v}", space(rng, x, 1.4, 0.35, 0.3, 1400.0), 1.0, 0.25)


def clicks(rng):
    for v in (1, 2):
        tap = decay(filt(seg(Handpan, HandpanE3[v - 1], 0.4, 0.1), 60.0, 2000.0), 0.06)
        save(f"Click_{v}", space(rng, tap, 0.6, 0.1, 0.12, 1500.0), 0.5, 0.1)


def open_page(rng):
    hit = 0.2
    b = np.zeros(int(3.6 * Rate))
    swell = bowed(-2, 3.0)[::-1]
    swell = env(swell[-int(hit * Rate) :], [(0.0, 0.0), (hit, 1.0)])
    place(b, swell, 0.0, 0.35)
    place(b, handpan(0, 3.0), hit, 1.0)
    place(b, tongue(TongueE4, 3.2), hit + 0.03, 0.4)
    place(b, tongue(TongueFs4, 3.2), hit + 0.07, 0.15)
    place(b, gong(-3, 3.4), hit, 0.35)
    place(b, env(sand(6.0, 1.6), [(0.0, 0.0), (0.3, 1.0), (0.8, 0.5), (1.5, 0.0)]), hit, 0.12)
    save("Open", space(rng, b, 3.0, 1.0, 0.35), 3.6, 0.8)


def close_page(rng):
    b = np.zeros(int(2.4 * Rate))
    x = filt(shift(handpan(1, 2.4), -5), 50.0, 1200.0)
    place(b, decay(x, 0.5), 0.0, 1.0)
    place(b, decay(gong(-8, 2.4), 0.6), 0.02, 0.3)
    place(b, env(sand(12.0, 0.9, -9), [(0.0, 1.0), (0.5, 0.3), (0.85, 0.0)]), 0.0, 0.1)
    save("Close", space(rng, b, 2.4, 0.8, 0.35), 2.4, 0.5)


def start(rng):
    hit = 2.6
    b = np.zeros(int(6.4 * Rate))
    swell = bowed(-2, 8.0)
    rise = env(swell[::-1][-int(hit * Rate) :], [(0.0, 0.0), (hit * 0.5, 0.3), (hit, 1.0)])
    place(b, rise, 0.0, 0.5)
    place(b, env(swell, [(0.0, 1.0), (3.6, 0.0)]), hit, 0.35)
    g = gong(-3, 6.0)
    place(b, env(g[::-1][-int(1.2 * Rate) :], [(0.0, 0.0), (1.2, 1.0)]), hit - 1.2, 0.25)
    place(b, g, hit, 0.7)
    place(b, handpan(0, 3.4), hit, 0.8)
    place(b, handpan(1, 3.4), hit + 0.09, 0.45)
    place(b, tongue(TongueE4), hit + 0.05, 0.45)
    place(b, tongue(TongueFs4), hit + 0.12, 0.2)
    rush = env(sand(4.0, 3.4), [(0.0, 0.0), (1.4, 0.3), (2.4, 1.0), (3.0, 0.0)])
    place(b, rush, hit - 2.4, 0.18)
    save("Start", space(rng, b, 4.0, 1.4, 0.4), 6.4, 1.2)


def shock(rng):
    for v, (at, semis) in enumerate([(2.85, 0), (2.53, -2)], start=1):
        b = np.zeros(int(1.6 * Rate))
        u = filt(shift(seg(Udu, at, 0.34, 0.08), semis), 40.0, 1800.0)
        place(b, u, 0.0, 1.0)
        place(b, env(sand(20.0 + 3.0 * v, 0.7, -5), [(0.0, 1.0), (0.2, 0.5), (0.6, 0.0)]), 0.01, 0.35)
        save(f"Shock_{v}", space(rng, b, 1.6, 0.5, 0.35), 1.6, 0.4)


def rise(rng):
    formed = 7.4
    b = np.zeros(int(11.0 * Rate))
    swell = bowed(-4, 11.0)
    grow = env(swell[::-1][-int(formed * Rate) :], [(0.0, 0.0), (3.0, 0.25), (formed, 1.0)])
    place(b, grow, 0.0, 0.5)
    place(b, env(swell, [(0.0, 1.0), (3.5, 0.0)]), formed, 0.3)
    pour = env(sand(8.0, formed + 0.6), [(0.0, 0.0), (1.5, 0.35), (formed - 0.4, 1.0), (formed + 0.5, 0.0)])
    place(b, pour, 0.0, 0.16)
    place(b, gong(-3, 3.6), formed, 0.5)
    place(b, handpan(0, 3.6), formed, 0.7)
    place(b, tongue(TongueE4), formed + 0.07, 0.35)
    place(b, tongue(TongueD4), formed + 0.16, 0.22)
    save("Rise", space(rng, b, 4.0, 1.4, 0.4), 11.0, 1.6)


def fall(rng):
    b = np.zeros(int(4.0 * Rate))
    place(b, filt(shift(seg(Udu, 2.85, 0.34, 0.08), -5), 35.0, 1200.0), 0.0, 0.9)
    slump = env(sand(28.0, 2.8, -10, 140.0, 1400.0), [(0.0, 0.0), (0.08, 1.0), (0.9, 0.55), (2.6, 0.0)])
    place(b, slump, 0.0, 0.4)
    down = filt(shift(bowed(-2, 4.0), -5), 50.0, 1000.0)
    place(b, env(down, [(0.0, 0.0), (0.1, 1.0), (2.8, 0.0)]), 0.0, 0.3)
    place(b, decay(gong(-10, 3.0), 0.9), 0.03, 0.25)
    save("Fall", space(rng, b, 3.0, 1.0, 0.35), 4.0, 0.8)


def main():
    rng = np.random.default_rng(13)
    hover(rng)
    clicks(rng)
    open_page(rng)
    close_page(rng)
    start(rng)
    shock(rng)
    rise(rng)
    fall(rng)


main()
