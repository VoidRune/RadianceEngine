import os
import sys
import zlib
import struct
import numpy as np

SIZE = 384


def load(path):
    data = np.fromfile(path, dtype=np.uint8).reshape(SIZE, SIZE, 4)
    return data[..., [2, 1, 0]].astype(np.float32) / 255.0


def save(path, img):
    rgb = (np.clip(img, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8)
    h, w, _ = rgb.shape
    raw = b"".join(b"\x00" + rgb[y].tobytes() for y in range(h))

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(raw, 9)))
        f.write(chunk(b"IEND", b""))


def luma(img):
    return img[..., 0] * 0.3 + img[..., 1] * 0.59 + img[..., 2] * 0.11


def integral(img, pad):
    p = np.pad(img, [(pad + 1, pad), (pad + 1, pad)] + [(0, 0)] * (img.ndim - 2), mode="edge")
    p[0] = 0
    p[:, 0] = 0
    return p.cumsum(0).cumsum(1)


def rect_mean(s, pad, y0, y1, x0, x1, h, w):
    a = s[pad + y1 + 1:pad + y1 + 1 + h, pad + x1 + 1:pad + x1 + 1 + w]
    b = s[pad + y0:pad + y0 + h, pad + x1 + 1:pad + x1 + 1 + w]
    c = s[pad + y1 + 1:pad + y1 + 1 + h, pad + x0:pad + x0 + w]
    d = s[pad + y0:pad + y0 + h, pad + x0:pad + x0 + w]
    return (a - b - c + d) / float((y1 - y0 + 1) * (x1 - x0 + 1))


def box(img, r):
    h, w = img.shape[:2]
    return rect_mean(integral(img, r), r, -r, r, -r, r, h, w)


def kuwahara(img, r, q=6.0):
    h, w = img.shape[:2]
    s1 = integral(img, r)
    s2 = integral(img * img, r)
    total = np.zeros_like(img)
    weight = np.zeros((h, w, 1), np.float32)
    half = r // 2
    windows = [(y0, y1, x0, x1) for y0, y1 in ((-r, 0), (0, r)) for x0, x1 in ((-r, 0), (0, r))]
    windows += [(-r, 0, -half, half), (0, r, -half, half), (-half, half, -r, 0), (-half, half, 0, r)]
    for y0, y1, x0, x1 in windows:
            m = rect_mean(s1, r, y0, y1, x0, x1, h, w)
            v = rect_mean(s2, r, y0, y1, x0, x1, h, w) - m * m
            wv = 1.0 / (1.0 + (np.maximum(v.sum(-1, keepdims=True), 0.0) * 255.0) ** (q * 0.5))
            total += m * wv
            weight += wv
    return box(total / weight, 1)


def warp(img, seed, amount):
    dx = (fbm(seed, 40, 3) - 0.5) * amount
    dy = (fbm(seed + 7, 40, 3) - 0.5) * amount
    yy, xx = np.mgrid[0:SIZE, 0:SIZE].astype(np.float32)
    x = np.clip(xx + dx, 0, SIZE - 1.001)
    y = np.clip(yy + dy, 0, SIZE - 1.001)
    x0 = x.astype(int)
    y0 = y.astype(int)
    fx = (x - x0)[..., None]
    fy = (y - y0)[..., None]
    a = img[y0, x0] * (1 - fx) + img[y0, x0 + 1] * fx
    b = img[y0 + 1, x0] * (1 - fx) + img[y0 + 1, x0 + 1] * fx
    return a * (1 - fy) + b * fy


def erode(m, r=1):
    return ~dilate(~m, r)


def value_noise(cell, seed):
    rng = np.random.default_rng(seed)
    n = SIZE // cell + 2
    grid = rng.random((n, n)).astype(np.float32)
    t = np.arange(SIZE, dtype=np.float32) / cell
    i = t.astype(int)
    f = t - i
    f = f * f * (3 - 2 * f)
    a = grid[i][:, i]
    b = grid[i][:, i + 1]
    c = grid[i + 1][:, i]
    d = grid[i + 1][:, i + 1]
    fx = f[None, :]
    fy = f[:, None]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def fbm(seed, base=48, octaves=4):
    total = np.zeros((SIZE, SIZE), np.float32)
    amp, norm, cell = 1.0, 0.0, base
    for k in range(octaves):
        total += value_noise(max(cell, 2), seed + k) * amp
        norm += amp
        amp *= 0.5
        cell //= 2
    return total / norm


def dilate(m, r=1):
    out = m.copy()
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            out |= np.roll(np.roll(m, dy, 0), dx, 1)
    return out


def background(img):
    lum = luma(img)
    sat = img.max(-1) - img.min(-1)
    cand = (lum < 0.16) & (sat < 0.35)
    seed = np.zeros_like(cand)
    seed[0, :] = seed[-1, :] = seed[:, 0] = seed[:, -1] = True
    m = seed & cand
    while True:
        grown = dilate(m) & cand
        if (grown == m).all():
            break
        m = grown
    local = lum - 0.75 * box(lum[..., None], 14)[..., 0]
    halo = (local < 0.05) & (lum < 0.38) & (img.max(-1) < 0.75)
    for _ in range(10):
        m = m | (dilate(m) & halo)
    return box(m.astype(np.float32)[..., None], 2)[..., 0]


def saturate(img, amount):
    g = luma(img)[..., None]
    return g + (img - g) * amount


def limit_saturation(img, cap):
    g = luma(img)[..., None]
    chroma = img - g
    mag = np.abs(chroma).max(-1, keepdims=True)
    return g + chroma * np.minimum(1.0, cap / np.maximum(mag, 1e-4))


def compress_highlights(img, knee, slope):
    lum = luma(img)[..., None]
    target = np.where(lum > knee, knee + (lum - knee) * slope, lum)
    return img * target / np.maximum(lum, 1e-4)


def paper(seed, base, strength):
    grain = fbm(seed, 24, 5) - 0.5
    fibre = value_noise(2, seed + 50) - 0.5
    return 1.0 + (grain * 0.7 + fibre * 0.3) * strength


def backdrop(colour, seed):
    y, x = np.mgrid[0:SIZE, 0:SIZE].astype(np.float32) / SIZE - 0.5
    vignette = 1.0 - 0.55 * np.clip((x * x + y * y) * 2.2, 0.0, 1.0)
    cloud = 0.85 + 0.3 * fbm(seed, 96, 3)
    return np.array(colour, np.float32) * (vignette * cloud)[..., None]


def dominant(img, bg):
    lum = luma(img)
    sat = img.max(-1) - img.min(-1)
    w = (1.0 - bg) * sat * sat * (lum > 0.15)
    c = (img * w[..., None]).sum((0, 1)) / max(w.sum(), 1e-4)
    return c / max(c.max(), 1e-4)


def painterly(img, seed):
    s = kuwahara(warp(img, seed, 3.0), 4)
    s = kuwahara(s, 3)
    s = compress_highlights(s, 0.62, 0.45)
    halo = box(s, 18)
    s = s + (s - halo) * 0.4
    s = limit_saturation(s, 0.72)
    return np.clip(s * paper(seed, 0, 0.14)[..., None], 0.0, 1.0)


def ink_cel(img, seed):
    img = warp(img, seed, 5.0)
    bg = background(img)
    s = kuwahara(kuwahara(img, 5), 4)
    s = compress_highlights(s, 0.7, 0.5)
    lum = luma(s)
    smooth = box(box(lum[..., None], 2), 2)[..., 0]
    edges = [0.14, 0.34, 0.6]
    levels = [0.06, 0.24, 0.5, 0.86]
    q = np.full_like(lum, levels[0])
    for e, lo, hi in zip(edges, levels[:-1], levels[1:]):
        q += (hi - lo) * np.clip((smooth - e) / 0.03 + 0.5, 0.0, 1.0)
    ratio = s / np.maximum(lum, 0.03)[..., None]
    cel = limit_saturation(np.clip(ratio * q[..., None], 0.0, 1.2), 0.8)
    gx = np.roll(smooth, -1, 1) - np.roll(smooth, 1, 1)
    gy = np.roll(smooth, -1, 0) - np.roll(smooth, 1, 0)
    mag = np.sqrt(gx * gx + gy * gy)
    ink = np.clip((mag - 0.12) / 0.1, 0.0, 1.0) * 0.7
    subject = dilate(erode(bg < 0.5, 2), 2)
    rim = (dilate(subject, 2) & ~subject).astype(np.float32)
    ink = np.maximum(ink, box(rim[..., None], 1)[..., 0] * 1.5)
    ink = np.clip(box(ink[..., None], 1)[..., 0] * 1.3, 0.0, 1.0)
    keep = box(subject.astype(np.float32)[..., None], 1)
    tint = dominant(img, bg)
    back = backdrop(0.14 + tint * 0.08, seed) * paper(seed, 0, 0.25)[..., None]
    out = cel * keep + back * (1.0 - keep)
    out = out * (1.0 - ink[..., None] * 0.9) + np.array([0.04, 0.03, 0.05]) * ink[..., None] * 0.9
    return np.clip(out * paper(seed + 9, 0, 0.08)[..., None], 0.0, 1.0)


def gouache(img, seed):
    img = warp(img, seed, 4.0)
    bg = background(img)
    s = kuwahara(kuwahara(img, 6), 4)
    s = compress_highlights(s, 0.6, 0.42)
    s = limit_saturation(saturate(s, 0.9), 0.66)
    lum = luma(s)
    bands = 6
    t = lum * bands
    k = np.floor(t)
    f = t - k
    q = (k + np.clip((f - 0.5) / 0.12 + 0.5, 0.0, 1.0)) / bands
    q = np.maximum(q, 0.03)
    wash = limit_saturation(s / np.maximum(lum, 0.03)[..., None] * q[..., None], 0.66)
    gx = np.roll(q, -1, 1) - np.roll(q, 1, 1)
    gy = np.roll(q, -1, 0) - np.roll(q, 1, 0)
    pool = box(np.sqrt(gx * gx + gy * gy)[..., None], 1)[..., 0]
    wash = wash * (1.0 - np.clip(pool * 1.6, 0.0, 0.45))[..., None]
    granule = fbm(seed + 11, 6, 3) - 0.5
    wash = wash * (1.0 + granule * 0.35 * (1.0 - q))[..., None]
    tint = dominant(img, bg)
    back = backdrop(np.array([0.2, 0.17, 0.14]) * 0.8 + tint * 0.05, seed) * paper(seed, 0, 0.3)[..., None]
    keep = box(dilate(erode(bg < 0.5, 2), 2).astype(np.float32)[..., None], 2)
    out = wash * keep + back * (1.0 - keep)
    return np.clip(out * paper(seed + 5, 0, 0.16)[..., None], 0.0, 1.0)


TREATMENTS = [("A_Painterly", painterly), ("B_InkCel", ink_cel), ("C_Watercolour", gouache)]


def main():
    raw, out = sys.argv[1], sys.argv[2]
    os.makedirs(os.path.join(out, "Original"), exist_ok=True)
    for name, _ in TREATMENTS:
        os.makedirs(os.path.join(out, name), exist_ok=True)
    files = sorted(f for f in os.listdir(raw) if f.endswith(".bgra"))
    only = set(sys.argv[3:])
    for i, f in enumerate(files):
        key = f[:-5]
        if only and key not in only:
            continue
        img = load(os.path.join(raw, f))
        save(os.path.join(out, "Original", key + ".png"), img)
        for name, fn in TREATMENTS:
            save(os.path.join(out, name, key + ".png"), fn(img, 1000 + i * 17))
        print(key, flush=True)


if __name__ == "__main__":
    main()
