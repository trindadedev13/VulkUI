#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""bars.py android|ios FOLDER: in each picture of a phone, the clock of the system can be
read over what the program draws."""
import glob
import os
import struct
import sys
import zlib

# where the clock is, in parts of the width: x, y, and where they end
CLOCK = {"android": (0.045, 0.05, 0.115, 0.075), "ios": (0.135, 0.062, 0.235, 0.1)}
CONTRAST = 3  # what WCAG asks for icons and big text


def rows_of(path, count):
    """The first ones of a PNG of 8 bits, as bytes, and how many each pixel has."""
    with open(path, "rb") as png:
        data = png.read()
    at, packed = 8, b""
    while at < len(data):
        size, kind = struct.unpack_from(">I4s", data, at)
        if kind == b"IHDR":
            width, _, depth, color, _, _, laced = struct.unpack_from(">IIBBBBB", data, at + 8)
        elif kind == b"IDAT":
            packed += data[at + 8 : at + 8 + size]
        at += size + 12
    if depth not in (8, 16) or color not in (2, 6) or laced:
        sys.exit(f"{path}: not a kind of PNG that this reads")
    channel = depth // 8
    n = (3 if color == 2 else 4) * channel
    line = width * n
    raw = zlib.decompressobj().decompress(packed, (line + 1) * count)
    before, rows = bytearray(line), []
    for y in range(count):
        how, row = raw[y * (line + 1)], bytearray(raw[y * (line + 1) + 1 : (y + 1) * (line + 1)])
        for i in range(line if how else 0):
            left, up = row[i - n] if i >= n else 0, before[i]
            corner = before[i - n] if i >= n else 0
            if how == 1:
                add = left
            elif how == 2:
                add = up
            elif how == 3:
                add = (left + up) // 2
            else:
                p = left + up - corner
                add = min((left, up, corner), key=lambda v: abs(p - v))
            row[i] = (row[i] + add) & 255
        rows.append(row)
        before = row
    return rows, width, n, channel


def luminance(rgb):
    linear = [v / 3294.6 if v <= 10 else ((v / 255 + 0.055) / 1.055) ** 2.4 for v in rgb]
    return 0.2126 * linear[0] + 0.7152 * linear[1] + 0.0722 * linear[2]


def contrast(path, clock):
    with open(path, "rb") as png:
        width = struct.unpack(">I", png.read(20)[16:])[0]
    x, y, right, bottom = (int(v * width) for v in clock)
    rows, _, n, channel = rows_of(path, bottom)
    seen = sorted(
        luminance([row[i * n + k * channel] for k in range(3)])
        for row in rows[y:]
        for i in range(x, right)
    )
    behind = seen[len(seen) // 2]
    # not the most different one, that may be of the edge of something
    few = len(seen) // 50
    return max(
        (behind + 0.05) / (seen[few] + 0.05), (seen[-1 - few] + 0.05) / (behind + 0.05)
    )


def main():
    if len(sys.argv) != 3 or sys.argv[1] not in CLOCK:
        sys.exit(__doc__)
    paths = sorted(glob.glob(os.path.join(sys.argv[2], "*.png")))
    bad = 0
    for path in paths:
        found = contrast(path, CLOCK[sys.argv[1]])
        if found < CONTRAST:
            bad += 1
            print(f"FAIL the clock can not be seen in {os.path.basename(path)}: {found:.1f}")
    print(f"the clock can be seen in {len(paths) - bad} of {len(paths)} pictures")
    sys.exit(bad > 0 or not paths)


main()
