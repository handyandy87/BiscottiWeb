#!/usr/bin/env python3
"""Packs the browser's own Mii body, books and animations from reference/browser-ui/vendor/models into
out/content/preload.oma, the way the browser's pack holds them, for mii-open-book-test.

  mii3d-real-pack.py <models dir> <out>
"""
import os
import struct
import sys
import zlib

FILES = ['MiiBodyMid.bfres', 'MiiAnim.bfres', 'ClosedBook.bfres', 'ClosedBookAnim.bfres', 'Book.bfres', 'BookAnim.bfres']


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    models, out = sys.argv[1:3]
    blob = bytearray()
    entries = []
    for name in FILES:
        with open(os.path.join(models, name), 'rb') as f:
            data = f.read()
        blob += bytes(-len(blob) % 0x100)
        entries.append(('g3ds/models/' + name, len(blob), len(data)))
        blob += data
    blob += bytes(-len(blob) % 4)
    table = struct.pack('>I', len(entries))
    names = b''
    for name, offset, size in entries:
        text = name.encode() + b'\0'
        table += struct.pack('>IIII', len(text), len(names), offset, size)
        names += text
    os.makedirs(os.path.join(out, 'content'), exist_ok=True)
    with open(os.path.join(out, 'content', 'preload.oma'), 'wb') as f:
        f.write(zlib.compress(bytes(blob + table + names), 9))


main()
