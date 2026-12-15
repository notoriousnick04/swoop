#!/usr/bin/env python3
"""Draws the Swoop app icon (512x512 PNG): a navy tile with a
cyan-to-white swoosh arrow. No third-party dependencies."""

import math
import struct
import zlib

SIZE = 512
SS = 2  # supersampling factor
N = SIZE * SS

BACKGROUND = (16, 24, 48)
GRADIENT_START = (90, 170, 255)
GRADIENT_END = (255, 255, 255)

# Cubic bezier control points (in 512-space), a swoosh like a check mark.
P0 = (140, 270)
P1 = (230, 380)
P2 = (300, 380)
P3 = (390, 170)

THICKNESS = 52.0
ARROW_LEN = 58.0
ARROW_HALF_WIDTH = 40.0


def bezier(t):
    mt = 1.0 - t
    x = (mt ** 3 * P0[0] + 3 * mt * mt * t * P1[0]
         + 3 * mt * t * t * P2[0] + t ** 3 * P3[0])
    y = (mt ** 3 * P0[1] + 3 * mt * mt * t * P1[1]
         + 3 * mt * t * t * P2[1] + t ** 3 * P3[1])
    return x * SS, y * SS


def lerp(a, b, t):
    return a + (b - a) * t


def lerp_color(c0, c1, t):
    return (lerp(c0[0], c1[0], t), lerp(c0[1], c1[1], t), lerp(c0[2], c1[2], t))


def dist_to_segment(px, py, ax, ay, bx, by):
    dx, dy = bx - ax, by - ay
    length2 = dx * dx + dy * dy
    if length2 == 0.0:
        return math.hypot(px - ax, py - ay)
    t = ((px - ax) * dx + (py - ay) * dy) / length2
    t = max(0.0, min(1.0, t))
    cx, cy = ax + t * dx, ay + t * dy
    return math.hypot(px - cx, py - cy)


def fill_triangle(pixels, a, b, c, color):
    xs = [a[0], b[0], c[0]]
    ys = [a[1], b[1], c[1]]
    x0, x1 = int(min(xs)), int(max(xs)) + 1
    y0, y1 = int(min(ys)), int(max(ys)) + 1
    for y in range(max(0, y0), min(N, y1)):
        for x in range(max(0, x0), min(N, x1)):
            px, py = x + 0.5, y + 0.5
            d1 = (px - b[0]) * (a[1] - b[1]) - (a[0] - b[0]) * (py - b[1])
            d2 = (px - c[0]) * (b[1] - c[1]) - (b[0] - c[0]) * (py - c[1])
            d3 = (px - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (py - a[1])
            if (d1 >= 0 and d2 >= 0 and d3 >= 0) or (d1 <= 0 and d2 <= 0 and d3 <= 0):
                pixels[y][x] = color


def main():
    pixels = [[BACKGROUND for _ in range(N)] for _ in range(N)]

    steps = 240
    points = [bezier(i / steps) for i in range(steps + 1)]
    half = THICKNESS * SS / 2.0
    pad = int(half) + 2

    for i in range(steps):
        ax, ay = points[i]
        bx, by = points[i + 1]
        t = i / steps
        color = lerp_color(GRADIENT_START, GRADIENT_END, t)
        x0 = max(0, int(min(ax, bx)) - pad)
        x1 = min(N, int(max(ax, bx)) + pad + 1)
        y0 = max(0, int(min(ay, by)) - pad)
        y1 = min(N, int(max(ay, by)) + pad + 1)
        for y in range(y0, y1):
            for x in range(x0, x1):
                if dist_to_segment(x + 0.5, y + 0.5, ax, ay, bx, by) <= half:
                    pixels[y][x] = color

    # Arrow head at the end of the curve.
    ex, ey = points[-1]
    px_, py_ = points[-6]
    dx, dy = ex - px_, ey - py_
    length = math.hypot(dx, dy) or 1.0
    dx, dy = dx / length, dy / length
    nx, ny = -dy, dx
    tip = (ex + dx * ARROW_LEN * SS, ey + dy * ARROW_LEN * SS)
    base_a = (ex - nx * ARROW_HALF_WIDTH * SS, ey - ny * ARROW_HALF_WIDTH * SS)
    base_b = (ex + nx * ARROW_HALF_WIDTH * SS, ey + ny * ARROW_HALF_WIDTH * SS)
    fill_triangle(pixels, tip, base_a, base_b, GRADIENT_END)

    rows = []
    for y in range(SIZE):
        row = bytearray()
        for x in range(SIZE):
            r = g = b = 0
            for sy in range(SS):
                for sx in range(SS):
                    c = pixels[y * SS + sy][x * SS + sx]
                    r += c[0]
                    g += c[1]
                    b += c[2]
            count = SS * SS
            row += bytes((int(r / count), int(g / count), int(b / count)))
        rows.append(bytes(row))

    raw = b"".join(b"\x00" + row for row in rows)
    compressed = zlib.compress(raw, 9)

    def chunk(tag, data):
        block = tag + data
        return (struct.pack(">I", len(data)) + block
                + struct.pack(">I", zlib.crc32(block) & 0xFFFFFFFF))

    ihdr = struct.pack(">IIBBBBB", SIZE, SIZE, 8, 2, 0, 0, 0)
    png = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr)
           + chunk(b"IDAT", compressed) + chunk(b"IEND", b""))

    out = "sce_sys/icon0.png"
    with open(out, "wb") as f:
        f.write(png)
    print(f"wrote {out} ({len(png)} bytes)")


if __name__ == "__main__":
    main()
