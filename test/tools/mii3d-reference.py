#!/usr/bin/env python3
"""Bone matrices, posed vertices and decoded normals for the 3D Mii tests, worked out here in
doubles from the fixture files alone, so the C++ readers and player have something to be compared
with. Its own BFRES reader, separate from the C++ one and from mii3d-fixtures.py's writer.

  python3 mii3d-reference.py <fixture dir> > expected.txt

Reads <fixture dir>/parts/*.bfres. Each line it prints is one of
  pose <model file> <model> <anim file> <anim> <frame> <bone> <3x4 matrix, row by row>
  vertex <model file> <model> <anim file> <anim> <frame> <shape> <index> <x> <y> <z>
  normal <model file> <model> <buffer> <vertex> <x> <y> <z>
with - for the anim file and anim of the bind pose. A vertex line is the vertex the shape's
index'th index names, posed.
"""
import bisect
import math
import os
import struct
import sys

SSC = 1 << 23

CASES = [
    ('MiiBodyMid.bfres', 'FemaleBody', '-', '-', [0]),
    ('MiiBodyMid.bfres', 'FemaleBody', 'MiiAnim.bfres', 'Wait',
     [0, 0.5, 1, 7.25, 40, 59.97, 99.5, 100, 130.3, 159.9, 160, -45.5, 230, 420]),
    ('MiiBodyMid.bfres', 'FemaleBody', 'MiiAnim.bfres', 'ReadBookMark', [0, 2.5, 17, 34.9, 35, 60]),
    ('MiiBodyMid.bfres', 'FemaleBody', 'MiiAnim.bfres', 'QuatTurn', [0, 3.3, 11, 24]),
    ('MiiBodyMid.bfres', 'MaleBody', 'MiiAnim.bfres', 'Wait', [12.5, 77]),
    ('ClosedBook.bfres', 'ClosedBook', 'ClosedBookAnim.bfres', 'ClosedBook_Wait', [0, 33.3, 159]),
]


def be(fmt, b, at):
    return struct.unpack_from('>' + fmt, b, at)


def rel(b, at):
    value = be('i', b, at)[0]
    return at + value if value else 0


def text(b, at):
    return b[at:b.index(0, at)].decode()


def group(b, at):
    count = be('i', b, at + 4)[0]
    return [(text(b, rel(b, at + 8 + 16 * i + 8)), rel(b, at + 8 + 16 * i + 12)) for i in range(1, count + 1)]


def snorm10(word, shift):
    value = (word >> shift) & 0x3FF
    if value & 0x200:
        value -= 0x400
    return max(value / 511.0, -1.0)


def read_model(b, name):
    m = dict(group(b, rel(b, 0x20)))[name]
    skl = rel(b, m + 0x0C)
    flags = be('I', b, skl + 4)[0]
    count, smooth, rigid = be('HHH', b, skl + 8)
    array = rel(b, skl + 0x14)
    bones = []
    for i in range(count):
        at = array + 0x40 * i
        bones.append({
            'name': text(b, rel(b, at)),
            'parent': be('h', b, at + 6)[0],
            'flags': be('I', b, at + 0x10)[0],
            'scale': be('3f', b, at + 0x14),
            'rotate': be('4f', b, at + 0x20),
            'translate': be('3f', b, at + 0x30),
        })
    slots = list(be('%dH' % (smooth + rigid), b, rel(b, skl + 0x18))) if smooth + rigid else []
    buffers = []
    vb = rel(b, m + 0x10)
    for i in range(be('H', b, m + 0x20)[0]):
        at = vb + 0x20 * i
        attribs, vertices = b[at + 4], be('I', b, at + 8)[0]
        attrib_array, buffer_array = rel(b, at + 0x10), rel(b, at + 0x18)
        out = {'pos': [None] * vertices, 'normal': [(0.0, 0.0, 0.0)] * vertices, 'slot': [0] * vertices}
        for a in range(attribs):
            attrib = attrib_array + 12 * a
            kind = text(b, rel(b, attrib))
            buffer = buffer_array + 0x18 * b[attrib + 4]
            offset, fmt = be('H', b, attrib + 6)[0], be('I', b, attrib + 8)[0]
            stride, data = be('H', b, buffer + 0x0C)[0], rel(b, buffer + 0x14)
            for v in range(vertices):
                e = data + v * stride + offset
                if kind == '_i0':
                    out['slot'][v] = b[e]
                elif kind in ('_p0', '_n0'):
                    if fmt == 0x80F:
                        value = be('3e', b, e)
                    elif fmt == 0x20B:
                        word = be('I', b, e)[0]
                        value = (snorm10(word, 0), snorm10(word, 10), snorm10(word, 20))
                    else:
                        value = be('3f', b, e)
                    out['pos' if kind == '_p0' else 'normal'][v] = value
        buffers.append(out)
    shapes = []
    for _, at in group(b, rel(b, m + 0x14)):
        mesh = rel(b, at + 0x24)
        fmt, count = be('II', b, mesh + 4)
        data = rel(b, rel(b, mesh + 0x14) + 0x14)
        first = be('I', b, mesh + 0x18)[0]
        code, size = {4: ('>H', 2), 9: ('>I', 4), 0: ('<H', 2), 1: ('<I', 4)}[fmt]
        indices = [struct.unpack_from(code, b, data + size * i)[0] + first for i in range(count)]
        shapes.append({'bone': be('H', b, at + 0x10)[0], 'vb': be('H', b, at + 0x12)[0], 'skin': b[at + 0x16],
                       'indices': indices})
    return {'flags': flags, 'bones': bones, 'slots': slots, 'buffers': buffers, 'shapes': shapes}


def read_anim(b, name):
    a = dict(group(b, rel(b, 0x28)))[name]
    flags, frames = be('Ii', b, a + 0x0C)
    array = rel(b, a + 0x20)
    bones = {}
    for i in range(be('H', b, a + 0x14)[0]):
        at = array + 0x18 * i
        bone_flags = be('I', b, at)[0]
        values = {}
        base = rel(b, at + 0x14)
        for bit, part, n in ((3, 'scale', 3), (4, 'rotate', 4), (5, 'translate', 3)):
            if bone_flags & (1 << bit):
                values[part] = be('%df' % n, b, base)
                base += 4 * n
        curves = []
        curve_array = rel(b, at + 0x10)
        for c in range(b[at + 0x0A]):
            co = curve_array + 0x24 * c
            flags_c, keys, target = be('HHI', b, co)
            start, end, scale, offset, delta = be('5f', b, co + 8)
            ft, kt, cubic = flags_c & 3, (flags_c >> 2) & 3, ((flags_c >> 4) & 7) == 0
            fr, ky = rel(b, co + 0x1C), rel(b, co + 0x20)
            per = 4 if cubic else 2
            frame_list = [be('f', b, fr + 4 * k)[0] if ft == 0 else be('h', b, fr + 2 * k)[0] / 32 if ft == 1 else b[fr + k]
                          for k in range(keys)]
            raw = [be(('f', 'h', 'b')[kt], b, ky + (4, 2, 1)[kt] * k)[0] for k in range(keys * per)]
            curves.append({'target': target, 'cubic': cubic, 'pre': (flags_c >> 8) & 3, 'post': (flags_c >> 12) & 3,
                           'start': start, 'end': end, 'delta': delta, 'frames': frame_list,
                           'coef': [r * scale + (offset if k % per == 0 else 0) for k, r in enumerate(raw)]})
        bones.setdefault(text(b, rel(b, at + 4)), {'values': values, 'curves': curves})
    return {'flags': flags, 'frames': frames, 'bones': bones}


def curve_value(c, frame):
    low, high = c['start'], c['end']
    span = high - low
    added = 0.0
    at = frame
    if span > 0 and (at < low or at > high):
        wrap = c['pre'] if at < low else c['post']
        if wrap:
            cycles = math.floor((at - low) / span)
            inside = at - low - cycles * span
            if wrap == 2 and cycles % 2:
                inside = span - inside
            if wrap == 3:
                added = cycles * c['delta']
            at = low + inside
    at = min(max(at, low), high)
    f, k = c['frames'], c['coef']
    per = 4 if c['cubic'] else 2
    if at <= f[0]:
        return k[0] + added
    if at >= f[-1]:
        return k[(len(f) - 1) * per] + added
    i = bisect.bisect_right(f, at) - 1
    length = f[i + 1] - f[i]
    t = (at - f[i]) / length if length > 0 else 0.0
    c0 = k[i * per:(i + 1) * per]
    if c['cubic']:
        return c0[0] + t * (c0[1] + t * (c0[2] + t * c0[3])) + added
    return c0[0] + t * c0[1] + added


def euler_rows(r):
    cx, sx = math.cos(r[0]), math.sin(r[0])
    cy, sy = math.cos(r[1]), math.sin(r[1])
    cz, sz = math.cos(r[2]), math.sin(r[2])
    rx = [[1, 0, 0], [0, cx, -sx], [0, sx, cx]]
    ry = [[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]]
    rz = [[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]]
    return mul3(rz, mul3(ry, rx))


def quaternion_rows(q):
    length = math.sqrt(sum(x * x for x in q))
    x, y, z, w = [v / length for v in q] if length > 0 else (0, 0, 0, 1)
    return [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
            [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
            [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]


def mul3(a, b):
    return [[sum(a[r][k] * b[k][c] for k in range(3)) for c in range(3)] for r in range(3)]


def mul34(a, b):
    """a times b, both 3x4 affine, as 4x4 with a last row of 0 0 0 1."""
    return [[sum(a[r][k] * b[k][c] for k in range(3)) + (a[r][3] if c == 3 else 0) for c in range(4)] for r in range(3)]


def pose(model, anim, frame):
    euler_skeleton = bool(model['flags'] & (1 << 12))
    maya = (model['flags'] & (3 << 8)) == (2 << 8)
    scales, world = [], []
    for bone in model['bones']:
        s, r, t = list(bone['scale']), list(bone['rotate']), list(bone['translate'])
        euler = euler_skeleton
        animated = anim['bones'].get(bone['name']) if anim else None
        if animated:
            values = animated['values']
            from_anim = 'rotate' in values
            s = list(values.get('scale', s))
            r = list(values.get('rotate', r))
            t = list(values.get('translate', t))
            for c in animated['curves']:
                v = curve_value(c, frame)
                if c['target'] >= 0x20:
                    r[(c['target'] - 0x20) // 4] = v
                    from_anim = True
                elif c['target'] >= 0x10:
                    t[(c['target'] - 0x10) // 4] = v
                else:
                    s[(c['target'] - 0x04) // 4] = v
            if from_anim:
                euler = bool(anim['flags'] & (1 << 12))
        rows = euler_rows(r) if euler else quaternion_rows(r)
        parent = bone['parent']
        undo = [1.0, 1.0, 1.0]
        if maya and parent >= 0 and bone['flags'] & SSC:
            undo = [1 / x if x else 1.0 for x in scales[parent]]
        local = [[undo[i] * rows[i][j] * s[j] for j in range(3)] + [t[i]] for i in range(3)]
        scales.append(s)
        world.append(mul34(world[parent], local) if parent >= 0 else local)
    return world


def number(x):
    return '%.9g' % x


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    parts = os.path.join(sys.argv[1], 'parts')

    def load(name):
        with open(os.path.join(parts, name), 'rb') as f:
            return f.read()

    lines = []
    normals_done = set()
    for model_file, model_name, anim_file, anim_name, frames in CASES:
        model = read_model(load(model_file), model_name)
        anim = read_anim(load(anim_file), anim_name) if anim_file != '-' else None
        if (model_file, model_name) not in normals_done:
            normals_done.add((model_file, model_name))
            for i, buffer in enumerate(model['buffers']):
                for v in range(0, len(buffer['normal']), 5):
                    lines.append(' '.join(['normal', model_file, model_name, str(i), str(v)] + [number(x) for x in buffer['normal'][v]]))
        for frame in frames:
            world = pose(model, anim, frame)
            head = [model_file, model_name, anim_file, anim_name, number(frame)]
            for i, m in enumerate(world):
                lines.append(' '.join(['pose'] + head + [str(i)] + [number(x) for row in m for x in row]))
            for s, shape in enumerate(model['shapes']):
                buffer = model['buffers'][shape['vb']]
                for k in range(0, len(shape['indices']), 7):
                    v = shape['indices'][k]
                    bone = model['slots'][buffer['slot'][v]] if shape['skin'] else shape['bone']
                    m, p = world[bone], buffer['pos'][v]
                    out = [m[r][0] * p[0] + m[r][1] * p[1] + m[r][2] * p[2] + m[r][3] for r in range(3)]
                    lines.append(' '.join(['vertex'] + head + [str(s), str(k)] + [number(x) for x in out]))
    print('\n'.join(lines))


if __name__ == '__main__':
    main()
