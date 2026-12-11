#!/usr/bin/env python3
"""Draws the dag2drawio icon and writes resources/app.ico (and app.png).

Pure standard library, so it runs anywhere:  python tools/make_icon.py
"""
import math
import os
import struct
import zlib

SS = 768  # drawing size, scaled down for every icon size


def lerp(a, b, t):
    return a + (b - a) * t


def hexrgb(h):
    h = h.lstrip("#")
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


# Shapes in drawing order: ("line", x1, y1, x2, y2, width, color) / ("box", x, y, w, h, r, fill, stroke, sw)
SHAPES = [
    ("round", 40, 40, 688, 688, 150, "#FFFFFF", "#D0D7E2", 14),
    ("line", 250, 384, 470, 230, 34, "#4D4D4D"),
    ("line", 250, 384, 470, 538, 34, "#4D4D4D"),
    ("round", 110, 300, 230, 168, 40, "#DAE8FC", "#3B6BB0", 26),
    ("round", 430, 160, 230, 150, 40, "#D5E8D4", "#5A9A44", 26),
    ("round", 430, 462, 230, 150, 40, "#FFE6CC", "#C27C00", 26),
]


def seg_dist(px, py, x1, y1, x2, y2):
    dx, dy = x2 - x1, y2 - y1
    t = max(0.0, min(1.0, ((px - x1) * dx + (py - y1) * dy) / (dx * dx + dy * dy)))
    cx, cy = x1 + t * dx, y1 + t * dy
    return math.hypot(px - cx, py - cy)


def round_sd(px, py, x, y, w, h, r):
    # signed distance to a rounded rectangle (negative inside)
    cx, cy = x + w / 2, y + h / 2
    qx, qy = abs(px - cx) - (w / 2 - r), abs(py - cy) - (h / 2 - r)
    ox, oy = max(qx, 0), max(qy, 0)
    return math.hypot(ox, oy) + min(max(qx, qy), 0) - r


def render():
    img = [[(0, 0, 0, 0)] * SS for _ in range(SS)]
    for y in range(SS):
        row = img[y]
        py = y + 0.5
        for x in range(SS):
            px = x + 0.5
            r = g = b = a = 0.0
            for s in SHAPES:
                if s[0] == "line":
                    _, x1, y1, x2, y2, w, col = s
                    if seg_dist(px, py, x1, y1, x2, y2) <= w / 2:
                        r, g, b = hexrgb(col)
                        a = 255
                else:
                    _, bx, by, bw, bh, rad, fill, stroke, sw = s
                    d = round_sd(px, py, bx, by, bw, bh, rad)
                    if d <= 0:
                        col = stroke if d > -sw else fill
                        r, g, b = hexrgb(col)
                        a = 255
            row[x] = (r, g, b, a)
    return img


def downsample(img, size):
    f = SS / size
    out = []
    for y in range(size):
        row = []
        y0, y1 = int(y * f), int((y + 1) * f)
        for x in range(size):
            x0, x1 = int(x * f), int((x + 1) * f)
            sr = sg = sb = sa = 0.0
            n = 0
            for yy in range(y0, y1):
                src = img[yy]
                for xx in range(x0, x1):
                    pr, pg, pb, pa = src[xx]
                    sr += pr * pa
                    sg += pg * pa
                    sb += pb * pa
                    sa += pa
                    n += 1
            if sa > 0:
                row.append((round(sr / sa), round(sg / sa), round(sb / sa), round(sa / n)))
            else:
                row.append((0, 0, 0, 0))
        out.append(row)
    return out


def png_bytes(px):
    size = len(px)
    raw = b"".join(b"\x00" + bytes(c for p in row for c in p) for row in px)

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def bmp_bytes(px):
    size = len(px)
    header = struct.pack("<IiiHHIIiiII", 40, size, size * 2, 1, 32, 0, size * size * 4, 0, 0, 0, 0)
    data = b"".join(bytes((p[2], p[1], p[0], p[3])) for row in reversed(px) for p in row)
    mask_row = ((size + 31) // 32) * 4
    return header + data + b"\x00" * (mask_row * size)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out_dir = os.path.join(here, "..", "resources")
    os.makedirs(out_dir, exist_ok=True)
    big = render()
    sizes = [16, 24, 32, 48, 64, 128, 256]
    images = []
    for s in sizes:
        px = downsample(big, s)
        images.append((s, png_bytes(px) if s >= 128 else bmp_bytes(px)))
        if s == 256:
            with open(os.path.join(out_dir, "app.png"), "wb") as f:
                f.write(png_bytes(px))
    offset = 6 + 16 * len(images)
    head = struct.pack("<HHH", 0, 1, len(images))
    entries = b""
    for s, data in images:
        entries += struct.pack("<BBBBHHII", s % 256, s % 256, 0, 0, 1, 32, len(data), offset)
        offset += len(data)
    with open(os.path.join(out_dir, "app.ico"), "wb") as f:
        f.write(head + entries + b"".join(d for _, d in images))
    print("written resources/app.ico and resources/app.png")


if __name__ == "__main__":
    main()
