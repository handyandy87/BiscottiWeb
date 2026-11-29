#!/usr/bin/env python3
# Checks the app icon the wuhb carries: it exists, is a PNG, is 128x128 and is not blank,
# and the 512x512 source sits beside it.
#   icon-test.py <BiscottiWeb folder>
import os
import struct
import sys
import zlib

root = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else ".")
failures = 0


def check(condition, what):
    global failures
    if not condition:
        print(f"icon-test: failed: {what}")
        failures += 1


def read_png(path):
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        return None
    pos, idat, head = 8, b"", None
    while pos < len(data):
        n, kind = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + n]
        if kind == b"IHDR":
            head = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            idat += body
        pos += 12 + n
    return head, idat


for rel, size in (("branding/icon.png", 128), ("branding/source/icon-512.png", 512)):
    path = os.path.join(root, rel)
    check(os.path.isfile(path), f"{rel} exists")
    if not os.path.isfile(path):
        continue
    png = read_png(path)
    check(png is not None, f"{rel} is a PNG")
    if png is None:
        continue
    head, idat = png
    check(head[0] == size and head[1] == size, f"{rel} is {size}x{size}, not {head[0]}x{head[1]}")
    check(head[2] == 8 and head[3] in (2, 6), f"{rel} is 8-bit RGB or RGBA")

if failures == 0:
    # a blank or fully transparent image inflates to a few repeated bytes
    head, idat = read_png(os.path.join(root, "branding/icon.png"))
    raw = zlib.decompress(idat)
    check(len(set(raw)) > 16, "branding/icon.png is not blank")

if failures:
    sys.exit(1)
print("icon-test: ok")
