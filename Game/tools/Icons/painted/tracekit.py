import math

import numpy as np


def blur(a, n):
    for _ in range(n):
        p = np.pad(a, 1, mode="edge")
        a = (p[:-2, 1:-1] + 2 * p[1:-1, 1:-1] + p[2:, 1:-1]) / 4
        p = np.pad(a, 1, mode="edge")
        a = (p[1:-1, :-2] + 2 * p[1:-1, 1:-1] + p[1:-1, 2:]) / 4
    return a


def contours(img, level):
    a = np.pad(img, 1, constant_values=0.0)
    b = a > level
    code = b[:-1, :-1] * 1 + b[:-1, 1:] * 2 + b[1:, 1:] * 4 + b[1:, :-1] * 8
    table = {1: [(3, 0)], 2: [(0, 1)], 3: [(3, 1)], 4: [(1, 2)], 5: [(3, 2), (1, 0)], 6: [(0, 2)], 7: [(3, 2)], 8: [(2, 3)], 9: [(2, 0)], 10: [(0, 3), (2, 1)], 11: [(2, 1)], 12: [(1, 3)], 13: [(1, 0)], 14: [(0, 3)]}
    nxt, pos = {}, {}
    def key(y, x, e): return ((y, x, 0) if e == 0 else (y, x + 1, 1) if e == 1 else (y + 1, x, 0) if e == 2 else (y, x, 1))
    def point(k):
        y, x, o = k
        p, q = a[y, x], (a[y, x + 1] if o == 0 else a[y + 1, x])
        t = float((level - p) / (q - p))
        return (x + t - 1, y - 1.0) if o == 0 else (x - 1.0, y + t - 1)
    for y, x in zip(*np.nonzero((code > 0) & (code < 15))):
        for s, e in table[int(code[y, x])]:
            nxt[key(y, x, s)] = key(y, x, e)
    loops = []
    while nxt:
        k = first = next(iter(nxt))
        loop = []
        while k in nxt:
            loop.append(point(k))
            k = nxt.pop(k)
        loops.append(loop)
    return loops


def simplify(p, eps):
    if len(p) < 4:
        return p
    keep = {0, len(p) - 1, len(p) // 2}
    stack = [(0, len(p) // 2), (len(p) // 2, len(p) - 1)]
    q = np.array(p)
    while stack:
        i, j = stack.pop()
        if j - i < 2:
            continue
        d = q[j] - q[i]
        l = math.hypot(*d) or 1
        r = np.abs((q[i + 1:j, 0] - q[i, 0]) * d[1] - (q[i + 1:j, 1] - q[i, 1]) * d[0]) / l
        m = int(r.argmax())
        if r[m] > eps:
            keep.add(i + 1 + m)
            stack += [(i, i + 1 + m), (i + 1 + m, j)]
    return [p[i] for i in sorted(keep)]


def area(p): return 0.5 * sum(p[i - 1][0] * p[i][1] - p[i][0] * p[i - 1][1] for i in range(len(p)))


def trace(img, level, eps, least, scale):
    return [[[round(x * scale, 1), round(y * scale, 1)] for x, y in simplify(p, eps)] for p in contours(img, level) if abs(area(p)) > least]


def pixels(image, size):
    return np.array(image.pixels[:], dtype=np.float32).reshape(size, size, 4)[::-1]
