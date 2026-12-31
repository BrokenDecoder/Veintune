"""Draws Veintune's icon: a blood drop with the pulse mark in it. Writes veintune.ico and veintune.png here.

After a change: python make.py, then llvm-rc /fo veintune.res veintune.rc
"""
import math, pathlib, struct, sys, zlib

SS = 4  # Samples across one pixel, each way.
BARS = [0.16, 0.34, 0.92, 0.5, 0.22]  # As `pulse_mark` in serumui/src/glyph.blood.
CX, CY, R, TIP = 0.5, 0.60, 0.36, 0.03


def in_drop(x, y):
    if (x - CX) ** 2 + (y - CY) ** 2 <= R * R:
        return True
    # Between the tip and the two lines that touch the circle.
    d = CY - TIP
    ty = CY - R * R / d
    if not TIP <= y <= ty:
        return False
    half = R * math.sqrt(1 - (R / d) ** 2) * (y - TIP) / (ty - TIP)
    return abs(x - CX) <= half


def in_bars(x, y, wide):
    for k, tall in enumerate(BARS):
        bx, half, r = CX + (k - 2) * 0.115, tall * 0.21, wide / 2
        near = min(max(y, CY - half), CY + half)
        if (x - bx) ** 2 + (y - near) ** 2 <= r * r:
            return True
    return False


def pixel(px, py, n):
    red = [0, 0, 0]
    inside = 0
    wide = max(0.062, 1.1 / n)  # Bars stay visible when the icon is small.
    for i in range(SS):
        for j in range(SS):
            x, y = (px + (i + 0.5) / SS) / n, (py + (j + 0.5) / SS) / n
            if not in_drop(x, y):
                continue
            inside += 1
            if in_bars(x, y, wide):
                c = (255, 255, 255)
            else:
                t = min(max((y - TIP) / (CY + R - TIP), 0), 1)
                c = tuple(round(a + (b - a) * t) for a, b in zip((255, 77, 94), (163, 8, 36)))
            red = [s + v for s, v in zip(red, c)]
    if not inside:
        return bytes(4)
    return bytes([round(v / inside) for v in red] + [round(255 * inside / SS**2)])


def png(n):
    rows = b"".join(b"\0" + b"".join(pixel(x, y, n) for x in range(n)) for y in range(n))
    part = lambda kind, data: struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    return b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", n, n, 8, 6, 0, 0, 0)) + part(b"IDAT", zlib.compress(rows, 9)) + part(b"IEND", b"")


def main():
    here = pathlib.Path(__file__).parent
    sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]
    images = [png(n) for n in sizes]
    head, at = struct.pack("<HHH", 0, 1, len(sizes)), 6 + 16 * len(sizes)
    for n, data in zip(sizes, images):
        head += struct.pack("<BBBBHHII", n % 256, n % 256, 0, 0, 1, 32, len(data), at)
        at += len(data)
    (here / "veintune.ico").write_bytes(head + b"".join(images))
    (here / "veintune.png").write_bytes(images[-1])


if __name__ == "__main__":
    main()
