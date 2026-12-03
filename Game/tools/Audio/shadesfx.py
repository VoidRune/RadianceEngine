import os
import sys

import aud
import numpy as np

Rate = 48000
Here = os.path.dirname(os.path.abspath(__file__))
Root = os.path.normpath(os.path.join(Here, "..", "..", "..", "bin", "windows-x86_64", "Game", "res", "Audio", "Sfx"))


def load(name):
    sound = aud.Sound(os.path.join(Root, name + ".ogg"))
    rate = sound.specs[0]
    data = sound.data()[:, 0].astype(np.float64)
    if rate != Rate:
        t = np.arange(0.0, len(data) - 1, rate / Rate)
        data = np.interp(t, np.arange(len(data)), data)
    return data / max(np.abs(data).max(), 1e-6)


def save(name, x, tail=True):
    x = norm(x - x.mean()) * 0.9
    if tail:
        fade = min(len(x), int(0.03 * Rate))
        x[-fade:] *= np.linspace(1.0, 0.0, fade)
    path = os.path.join(Root, name + ".ogg")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    aud.Sound.buffer(x.astype(np.float32).reshape(-1, 1), Rate).write(path, rate=Rate, channels=aud.CHANNELS_MONO, format=aud.FORMAT_FLOAT32, container=aud.CONTAINER_OGG, codec=aud.CODEC_VORBIS, bitrate=160000)
    if Spectra:
        spectrogram(name, x)
    rms = np.sqrt(np.mean(x ** 2))
    print(f"{name}: {len(x) / Rate:.2f} s, rms {20.0 * np.log10(rms + 1e-9):.1f} dBFS")


def norm(x):
    return x / max(np.abs(x).max(), 1e-9)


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
    t = np.arange(0.0, len(x) - 1, factor)
    return np.interp(t, np.arange(len(x)), x)


def fit(x, n):
    out = np.zeros(n)
    out[: min(n, len(x))] = x[:n]
    return out


def noise(rng, n, pink=False):
    x = rng.standard_normal(n)
    if pink:
        spectrum = np.fft.rfft(x)
        spectrum /= np.sqrt(np.maximum(np.fft.rfftfreq(n, 1.0 / Rate), 20.0))
        x = np.fft.irfft(spectrum, n)
    return norm(x)


def curve(n, times, values):
    t = np.arange(n) / Rate
    return np.exp(np.interp(t, times, np.log(values)))


def shape(n, times, values):
    return np.interp(np.arange(n) / Rate, times, values)


def lowpass(x, cutoff, q=0.707, passes=1):
    f = 2.0 * np.sin(np.pi * np.minimum(cutoff, 3800.0) / Rate)
    damp = 1.0 / q
    for _ in range(passes):
        out = np.empty_like(x)
        low = 0.0
        band = 0.0
        for i in range(len(x)):
            high = x[i] - low - damp * band
            band += f[i] * high
            low += f[i] * band
            out[i] = low
        x = out
    return x


def glide(length, times, freqs, harmonics=((1.0, 1.0),)):
    n = int(length * Rate)
    t = np.arange(n) / Rate
    phase = 2.0 * np.pi * np.cumsum(np.interp(t, times, freqs)) / Rate
    return sum(gain * np.sin(mult * phase) for mult, gain in harmonics)


class Library:
    def __init__(self):
        self.heavy = [load(f"Whoosh/Heavy_{i}") for i in range(1, 5)]
        self.light = [load(f"Whoosh/Light_{i}") for i in range(1, 5)]
        self.cloth = [load(f"Player/Cloth_{i}") for i in range(1, 5)]

    def pick(self, rng, items):
        return items[rng.integers(len(items))]


def pressure(rng, n, cutoff=170.0):
    return norm(lowpass(noise(rng, n, pink=True), np.full(n, cutoff), 0.707, 2))


def envelope(n, start, attack, decay):
    i = np.arange(n) - start * Rate
    return np.clip(i / (attack * Rate), 0.0, 1.0) * np.exp(-np.maximum(i, 0.0) / (decay * Rate)) * (i >= 0)


def kick(rng, n, at, top=140.0, low=46.0, decay=0.2, knocked=0.45):
    m = int(0.6 * Rate)
    hit = glide(0.6, [0.0, 0.045, 0.6], [top, low, low * 0.88], ((1.0, 1.0), (2.0, 0.3)))
    hit *= np.minimum(np.arange(m) / (0.002 * Rate), 1.0) * np.exp(-np.arange(m) / (decay * Rate))
    knock = norm(filt(noise(rng, m), lo=90, hi=600, order=2)) * np.minimum(np.arange(m) / (0.0015 * Rate), 1.0) * np.exp(-np.arange(m) / (0.035 * Rate))
    out = np.zeros(n)
    start = int(at * Rate)
    out[start : start + m] = (norm(hit) + knocked * knock)[: n - start]
    return out


def weight(x, drive=2.2):
    return np.tanh(drive * norm(x)) / np.tanh(drive)


def dive(rng, lib, length=1.4):
    n = int(length * Rate)
    t = np.arange(n) / Rate
    drop = glide(length, [0.0, 0.08, 0.5, length], [72.0, 52.0, 36.0, 33.0], ((1.0, 1.0), (2.0, 0.45), (3.0, 0.18)))
    drop = norm(drop) * envelope(n, 0.0, 0.012, 0.42)
    whomp = norm(filt(noise(rng, n), lo=45, hi=260, order=3)) * envelope(n, 0.0, 0.018, 0.16)
    hull = norm(filt(fit(norm(pitch(lib.pick(rng, lib.heavy), rng.uniform(0.3, 0.36))), n), lo=40, hi=420, order=3))
    hull *= shape(n, [0.0, 0.03, 0.15, 0.7, length], [0.0, 1.0, 0.8, 0.15, 0.0])
    swell = shape(n, [0.0, 0.08, 0.35, 1.0, length], [0.0, 0.3, 1.0, 0.2, 0.0])
    deep = pressure(rng, n, 120.0) * swell
    groan = np.sin(2.0 * np.pi * np.cumsum(np.interp(t, [0.0, length], [41.0, 38.0])) / Rate) + 0.9 * np.sin(2.0 * np.pi * np.cumsum(np.interp(t, [0.0, length], [41.6, 38.4])) / Rate + 1.3)
    groan = norm(groan) * shape(n, [0.0, 0.15, 0.5, length], [0.0, 0.0, 1.0, 0.0])
    return weight(kick(rng, n, 0.0, 160.0, 46.0, 0.2, 0.9) * 1.0 + drop * 0.55 + whomp * 0.5 + hull * 0.4 + deep * 0.35 + groan * 0.15)


def surface(rng, lib, length=0.9):
    n = int(length * Rate)
    t = np.arange(n) / Rate
    peak = 0.09
    lift = glide(length, [0.0, peak, 0.4, length], [34.0, 58.0, 66.0, 66.0], ((1.0, 1.0), (2.0, 0.4), (3.0, 0.15)))
    lift = norm(lift) * shape(n, [0.0, peak, peak + 0.02, length], [0.15, 1.0, 1.0, 1.0]) * np.where(t < peak, 1.0, np.exp(-(t - peak) / 0.2))
    reverse = norm(filt(norm(pitch(lib.pick(rng, lib.heavy), rng.uniform(0.32, 0.38)))[::-1], lo=40, hi=380, order=3))
    top = int(np.argmax(np.abs(reverse)))
    lead = int(peak * Rate)
    rise = fit(np.concatenate([np.zeros(max(0, lead - top)), reverse[max(0, top - lead) :]]), n)
    rise *= shape(n, [0.0, peak, peak + 0.06, length], [1.0, 1.0, 0.0, 0.0])
    bloom = norm(filt(noise(rng, n), lo=60, hi=520, order=3)) * envelope(n, peak - 0.004, 0.008, 0.11)
    linger = pressure(rng, n, 120.0) * shape(n, [0.0, 0.05, peak, 0.45, length], [0.6, 0.9, 0.4, 0.0, 0.0])
    return weight(kick(rng, n, peak, 110.0, 52.0, 0.16) * 0.9 + lift * 0.5 + norm(rise) * 0.5 + bloom * 0.45 + linger * 0.3)


def depths(rng, length=2.0, overlap=0.4):
    total = length + overlap
    n = int(total * Rate)
    t = np.arange(n) / Rate
    swell = 0.75 + 0.25 * np.sin(2.0 * np.pi * 0.5 * t + 0.7)
    out = pressure(rng, n, 240.0) * swell * 0.8
    out += norm(lowpass(noise(rng, n, pink=True), np.full(n, 320.0), 0.9, 2)) * (0.6 + 0.4 * np.sin(2.0 * np.pi * 1.5 * t)) * 0.18
    tone = np.sin(2.0 * np.pi * 49.0 * t) + 0.8 * np.sin(2.0 * np.pi * 49.5 * t + 1.1) + 0.5 * np.sin(2.0 * np.pi * 98.0 * t + 0.4) + 0.3 * np.sin(2.0 * np.pi * 147.0 * t + 1.9)
    out += norm(tone) * 0.22
    keep = int(length * Rate)
    fade = int(overlap * Rate)
    ramp = np.sin(np.linspace(0.0, np.pi / 2.0, fade)) ** 2
    result = out[:keep].copy()
    result[:fade] = out[:fade] * ramp + out[keep : keep + fade] * (1.0 - ramp)
    return result


def spectrogram(name, x):
    import bpy

    window = 1024
    hop = 256
    frames = max(1, (len(x) - window) // hop)
    rows = np.stack([np.abs(np.fft.rfft(x[i * hop : i * hop + window] * np.hanning(window))) for i in range(frames)], axis=1)
    db = 20.0 * np.log10(rows + 1e-6)
    db = np.clip((db - db.max() + 70.0) / 70.0, 0.0, 1.0)
    bins = db.shape[0]
    edges = np.geomspace(1, bins - 1, 256).astype(int)
    image = db[edges, :]
    h, w = image.shape
    pixels = np.ones((h, w, 4), dtype=np.float32)
    pixels[..., 0] = image
    pixels[..., 1] = image ** 2
    pixels[..., 2] = image ** 4
    img = bpy.data.images.new(name.replace("/", "_"), w, h)
    img.pixels = pixels.ravel()
    img.filepath_raw = os.path.join(Spectra, name.replace("/", "_") + ".png")
    img.file_format = "PNG"
    img.save()


Spectra = None


def main():
    global Spectra
    args = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    if "--spectra" in args:
        Spectra = args[args.index("--spectra") + 1]
        os.makedirs(Spectra, exist_ok=True)
    lib = Library()
    for i in range(2):
        save(f"Spell/ShadeEnter_{i + 1}", dive(np.random.default_rng(901 + i), lib))
    save("Spell/ShadeLoop", depths(np.random.default_rng(951)), tail=False)
    for i in range(2):
        save(f"Spell/ShadeExit_{i + 1}", surface(np.random.default_rng(981 + i), lib))


main()
