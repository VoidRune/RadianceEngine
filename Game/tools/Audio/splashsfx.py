import os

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
    return data


def norm(x):
    return x / max(np.abs(x).max(), 1e-9)


def save(name, x):
    x = norm(x - x.mean()) * 0.9
    fade = int(1.0 * Rate)
    x[-fade:] *= np.linspace(1.0, 0.0, fade) ** 2
    path = os.path.join(Root, name + ".ogg")
    aud.Sound.buffer(x.astype(np.float32).reshape(-1, 1), Rate).write(path, rate=Rate, channels=aud.CHANNELS_MONO, format=aud.FORMAT_FLOAT32, container=aud.CONTAINER_OGG, codec=aud.CODEC_VORBIS, bitrate=160000)
    return x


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


def moving_lowpass(x, cutoff, order=2):
    size = 4096
    hop = size // 4
    window = 0.5 - 0.5 * np.cos(2.0 * np.pi * np.arange(size) / size)
    padded = np.concatenate([np.zeros(size), x, np.zeros(size)])
    out = np.zeros_like(padded)
    f = np.maximum(np.fft.rfftfreq(2 * size, 1.0 / Rate), 1.0)
    for start in range(0, len(padded) - size, hop):
        centre = int(np.clip(start + size // 2 - size, 0, len(x) - 1))
        h = 1.0 / np.sqrt(1.0 + (f / cutoff[centre]) ** (2 * order))
        segment = np.fft.irfft(np.fft.rfft(padded[start : start + size] * window, 2 * size) * h, 2 * size)
        out[start : start + 2 * size] += segment[: len(out) - start]
    return out[size : size + len(x)] / 2.0


def pink(rng, n):
    spectrum = np.fft.rfft(rng.standard_normal(n))
    spectrum /= np.sqrt(np.maximum(np.fft.rfftfreq(n, 1.0 / Rate), 20.0))
    return norm(np.fft.irfft(spectrum, n))


def supersaw(rng, t, freq, voices=5, spread=0.011):
    out = np.zeros_like(t)
    for v in range(voices):
        detune = 1.0 + spread * (2.0 * v / (voices - 1) - 1.0)
        drift = 1.0 + 0.0015 * np.sin(2.0 * np.pi * (0.05 + 0.08 * rng.random()) * t + 6.0 * rng.random())
        phase = np.cumsum(freq * detune * drift) / Rate + rng.random()
        out += 2.0 * (phase % 1.0) - 1.0
    return out / voices


def space(rng, x, seconds=4.5, decay=1.5, wet=0.45, hi=1400.0):
    n = int(seconds * Rate)
    ir = rng.standard_normal(n) * np.exp(-np.arange(n) / (decay * Rate))
    ir *= np.clip(np.arange(n) / (0.03 * Rate), 0.0, 1.0)
    ir = filt(ir, hi=hi, order=2)
    ir /= np.sqrt(np.sum(ir ** 2))
    size = 1 << int(np.ceil(np.log2(len(x) + n)))
    tail = np.fft.irfft(np.fft.rfft(x, size) * np.fft.rfft(ir, size), size)[: len(x)]
    return x + wet * norm(tail) * np.abs(x).max()


def sting():
    rng = np.random.default_rng(9090)
    length = 6.0
    hit = 1.1
    n = int(length * Rate)
    t = np.arange(n) / Rate
    after = np.maximum(t - hit, 0.0)
    rise = np.clip(t / hit, 0.0, 1.0)

    pad = np.zeros(n)
    for freq, gain in ((55.0, 1.0), (82.41, 0.7), (110.0, 0.6), (164.81, 0.45), (246.94, 0.28), (277.18, 0.22), (311.13, 0.16)):
        pad += gain * supersaw(rng, t, freq)
    cutoff = np.where(t < hit, 160.0 * (1700.0 / 160.0) ** (rise ** 1.6), 480.0 + 1220.0 * np.exp(-after / 0.9))
    pad = moving_lowpass(pad, cutoff)
    pad = norm(pad) * np.where(t < hit, rise ** 2.4, np.exp(-after / 2.0))

    sub_freq = np.where(t < hit, 36.0 + 19.0 * rise ** 2, 55.0)
    sub = np.sin(2.0 * np.pi * np.cumsum(sub_freq) / Rate)
    sub *= np.where(t < hit, rise ** 3, (1.0 + 0.35 * np.clip(after / 0.12, 0.0, 1.0) * np.exp(-after / 0.5)) * np.exp(-after / 1.7))

    shimmer = np.zeros(n)
    for freq in (220.0, 277.18, 329.63, 440.0, 554.37, 659.26):
        rate = 0.6 + 1.1 * rng.random()
        twinkle = 0.55 + 0.45 * np.sin(2.0 * np.pi * rate * t + 6.0 * rng.random())
        for detune in (0.9985, 1.0015):
            shimmer += twinkle * np.sin(2.0 * np.pi * freq * detune * t + 6.0 * rng.random())
    shimmer = filt(shimmer, hi=1300.0) * np.clip(after / 0.45, 0.0, 1.0) ** 2 * np.exp(-after / 1.9) * (t >= hit)

    rush = filt(pink(rng, n), lo=180.0, hi=900.0)
    rush = norm(rush) * np.where(t < hit, rise ** 4, np.exp(-after / 0.3))

    x = 0.55 * pad + 0.5 * sub + 0.22 * norm(shimmer) + 0.1 * rush
    x = filt(x, lo=25.0, hi=2200.0)
    return space(rng, x)


def a_weighted_peak(x):
    size = 1 << int(np.ceil(np.log2(len(x))))
    f = np.maximum(np.fft.rfftfreq(size, 1.0 / Rate), 1.0)
    f2 = f * f
    ra = (12194.0 ** 2 * f2 * f2) / ((f2 + 20.6 ** 2) * np.sqrt((f2 + 107.7 ** 2) * (f2 + 737.9 ** 2)) * (f2 + 12194.0 ** 2))
    y = np.fft.irfft(np.fft.rfft(x, size) * ra * 10 ** (2.0 / 20.0), size)[: len(x)]
    window = int(0.1 * Rate)
    power = np.convolve(y * y, np.ones(window) / window, mode="valid")
    return 10.0 * np.log10(power.max() + 1e-12)


def peaks(x):
    spectrum = np.abs(np.fft.rfft(x * np.hanning(len(x))))
    f = np.fft.rfftfreq(len(x), 1.0 / Rate)
    top = np.argsort(spectrum)[-6:][::-1]
    return ", ".join(f"{f[i]:.0f}" for i in top)


def profile(x):
    step = int(0.25 * Rate)
    levels = []
    for i in range(0, len(x) - step, step):
        rms = np.sqrt(np.mean(x[i : i + step] ** 2))
        levels.append(f"{20.0 * np.log10(rms + 1e-9):.0f}")
    return " ".join(levels)


def main():
    reference = "UI/Rift"
    reference_level = a_weighted_peak(load(reference)) + 20.0 * np.log10(0.55)
    print(f"{reference}: {reference_level:.1f} dB(A) at cue volume 0.55")
    x = save("UI/SplashSting", sting())
    level = a_weighted_peak(x)
    volume = 10.0 ** ((reference_level - 1.0 - level) / 20.0)
    print(f"UI/SplashSting: {len(x) / Rate:.2f} s, file {level:.1f} dB(A), cue volume {volume:.2f} (cue x play) matches {reference} -1 dB, peaks Hz {peaks(x)}")
    print(f"RMS dB per 0.25 s: {profile(x)}")


main()
