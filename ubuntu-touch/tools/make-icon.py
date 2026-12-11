#!/usr/bin/env python3
# Makes the launcher icon of the Ubuntu Touch port from the game's own application icon,
# Code/Commando/Renegade.ico, which is part of the source code Electronic Arts released (a single
# 32x32 image with a 256-colour palette). The image is enlarged with the EPX pixel-art scaler (x8,
# keeps the edges sharp without blocks), then smoothly to 240x240, centred on a transparent 256x256
# PNG. No dependencies besides the Python standard library.
# usage: make-icon.py <out.png> [path to the .ico]
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
out_path = sys.argv[1]
ico_path = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, '..', '..', 'Code', 'Commando', 'Renegade.ico')
SIZE = 256
CONTENT = 240


def read_ico_largest(path):
    """RGBA rows of the largest image of an .ico file (BMP entries: 4, 8, 24 or 32 bits per pixel)."""
    data = open(path, 'rb').read()
    count = struct.unpack('<H', data[4:6])[0]
    best = None
    for i in range(count):
        w, h, _, _, _, _, size, offset = struct.unpack('<BBBBHHII', data[6 + 16 * i: 22 + 16 * i])
        w, h = w or 256, h or 256
        img = data[offset: offset + size]
        if img[:4] == b'\x89PNG':
            continue
        bpp = struct.unpack('<H', img[14:16])[0]
        if bpp not in (4, 8, 24, 32):
            continue
        if best is None or (w * h, bpp) > (best[0] * best[1], best[2]):
            best = (w, h, bpp, img)
    if best is None:
        sys.exit('no usable image in ' + path)
    w, h, bpp, img = best
    header = struct.unpack('<I', img[:4])[0]
    palette = []
    if bpp <= 8:
        colours = struct.unpack('<I', img[32:36])[0] or (1 << bpp)
        table = img[header: header + 4 * colours]
        palette = [(table[4 * i + 2], table[4 * i + 1], table[4 * i]) for i in range(colours)]
        header += 4 * colours
    stride = ((w * bpp + 31) // 32) * 4
    and_stride = ((w + 31) // 32) * 4
    xor = img[header: header + stride * h]
    mask = img[header + stride * h:]
    rows = []
    for y in range(h):
        src = h - 1 - y  # stored bottom-up
        line = xor[src * stride:(src + 1) * stride]
        bits = mask[src * and_stride:(src + 1) * and_stride]
        row = []
        for x in range(w):
            transparent = bool(bits) and (bits[x // 8] >> (7 - x % 8)) & 1
            if bpp == 32:
                b, g, r, a = line[4 * x: 4 * x + 4]
            else:
                if bpp == 24:
                    b, g, r = line[3 * x: 3 * x + 3]
                elif bpp == 8:
                    r, g, b = palette[line[x]]
                else:
                    r, g, b = palette[(line[x // 2] >> (0 if x % 2 else 4)) & 15]
                a = 0 if transparent else 255
            row.append((r, g, b, a) if a else (0, 0, 0, 0))
        rows.append(row)
    return rows


def epx(px):
    h, w = len(px), len(px[0])
    out = [[None] * (2 * w) for _ in range(2 * h)]
    for y in range(h):
        for x in range(w):
            p = px[y][x]
            a = px[y - 1][x] if y > 0 else p
            b = px[y][x + 1] if x < w - 1 else p
            c = px[y][x - 1] if x > 0 else p
            d = px[y + 1][x] if y < h - 1 else p
            out[2 * y][2 * x] = a if (c == a and c != d and a != b) else p
            out[2 * y][2 * x + 1] = b if (a == b and a != c and b != d) else p
            out[2 * y + 1][2 * x] = c if (d == c and d != b and c != a) else p
            out[2 * y + 1][2 * x + 1] = d if (b == d and b != a and d != c) else p
    return out


def resize(px, size):
    """Bilinear resize with premultiplied alpha (no dark fringes at transparent edges)."""
    h, w = len(px), len(px[0])
    pm = [[(p[0] * p[3] / 255.0, p[1] * p[3] / 255.0, p[2] * p[3] / 255.0, float(p[3])) for p in row] for row in px]
    out = []
    for y in range(size):
        sy = (y + 0.5) * h / size - 0.5
        y0 = max(0, min(h - 1, int(sy // 1)))
        y1 = min(h - 1, y0 + 1)
        fy = min(max(sy - y0, 0.0), 1.0)
        row = []
        for x in range(size):
            sx = (x + 0.5) * w / size - 0.5
            x0 = max(0, min(w - 1, int(sx // 1)))
            x1 = min(w - 1, x0 + 1)
            fx = min(max(sx - x0, 0.0), 1.0)
            v = [0.0, 0.0, 0.0, 0.0]
            for yy, wy in ((y0, 1 - fy), (y1, fy)):
                for xx, wx in ((x0, 1 - fx), (x1, fx)):
                    q = pm[yy][xx]
                    for i in range(4):
                        v[i] += q[i] * wy * wx
            a = v[3]
            if a >= 0.5:
                row.append(tuple(int(min(255.0, v[i] * 255.0 / a + 0.5)) for i in range(3)) + (int(a + 0.5),))
            else:
                row.append((0, 0, 0, 0))
        out.append(row)
    return out


def write_png(path, px):
    h, w = len(px), len(px[0])
    raw = b''.join(b'\x00' + bytes(v for p in row for v in p) for row in px)

    def chunk(kind, payload):
        c = struct.pack('>I', len(payload)) + kind + payload
        return c + struct.pack('>I', zlib.crc32(kind + payload) & 0xffffffff)

    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0))
                + chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))


src = read_ico_largest(ico_path)
big = resize(epx(epx(epx(src))), CONTENT)
offset = (SIZE - CONTENT) // 2
canvas = [[(0, 0, 0, 0)] * SIZE for _ in range(SIZE)]
for y in range(CONTENT):
    canvas[offset + y] = canvas[offset + y][:offset] + big[y] + canvas[offset + y][offset + CONTENT:]
write_png(out_path, canvas)
print('%s: %dx%d from the %dx%d image of %s' % (out_path, SIZE, SIZE, len(src[0]), len(src), ico_path))
