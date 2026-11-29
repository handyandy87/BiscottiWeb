#!/usr/bin/env python3
"""Writes the made-up files the 3D Mii tests read, all from a fixed seed:

  out/parts/MiiBodyMid.bfres      FemaleBody (32 bones, 670 vertices) and MaleBody (32, 647)
  out/parts/MiiAnim.bfres         Wait (160 frames, repeating), ReadBookMark (35) and QuatTurn
                                  (quaternion curves)
  out/parts/ClosedBook.bfres      ClosedBook (5 bones, 60 vertices)
  out/parts/ClosedBookAnim.bfres  ClosedBook_Wait (160 frames)
  out/pack.oma                    the four in a browser-style pack: one zlib stream of the files,
                                  a filler file, the file table and the names
  out/content/preload.oma         the same pack under the name the loader opens
  out/pack-sarc.oma               the same files in a SARC
  out/hostile/*.oma               packs broken one way each, listed in manifest.txt with the
                                  reason the loader has to give

The BFRES files use the Wii U layout, version 3.5.0.3, big endian, with random skeletons, vertices,
triangles and curves: every frame and key encoding, cubic and linear curves, all four wrap modes,
Maya segment scale compensation, and half float, float and 10_10_10_2 vertex attributes. Only the
names MiiBodyFiles looks up are the browser's.

  python3 mii3d-fixtures.py <out dir>
"""
import os
import random
import struct
import sys
import zlib

SEED = 693

FLAG_EULER = 1 << 12
SCALING_STANDARD = 1 << 8
SCALING_MAYA = 2 << 8
SSC = 1 << 23
ANIM_LOOP = 1 << 2

ATTR_UINT8 = 0x100
ATTR_SNORM_10_10_10_2 = 0x20B
ATTR_HALF4 = 0x80F
ATTR_FLOAT3 = 0x811

TARGETS = {0x04: 6, 0x08: 7, 0x0C: 8, 0x20: 9, 0x24: 10, 0x28: 11, 0x2C: 12, 0x10: 13, 0x14: 14, 0x18: 15}


class Writer:
    """A BFRES being written: relative offsets point at labels and get filled in at the end."""

    def __init__(self):
        self.b = bytearray()
        self.fixups = []
        self.labels = {}
        self.strings = {}

    def here(self, label):
        self.labels[label] = len(self.b)

    def align(self, n):
        self.b += bytes(-len(self.b) % n)

    def put(self, fmt, *values):
        self.b += struct.pack('>' + fmt, *values)

    def rel(self, label):
        if label is not None:
            self.fixups.append((len(self.b), label))
        self.put('i', 0)

    def name(self, text):
        self.rel(self.strings.setdefault(text, 'str:' + text))

    def finish(self):
        self.align(4)
        self.here('strings')
        start = len(self.b)
        for text, label in self.strings.items():
            self.put('I', len(text))
            self.here(label)
            self.b += text.encode() + b'\0'
            self.align(4)
        for at, label in self.fixups:
            struct.pack_into('>i', self.b, at, self.labels[label] - at)
        struct.pack_into('>I', self.b, 0x0C, len(self.b))
        struct.pack_into('>i', self.b, 0x18, len(self.b) - start)
        return bytes(self.b)


def group(w, label, entries):
    w.align(4)
    w.here(label)
    w.put('Ii', 8 + 16 * (len(entries) + 1), len(entries))
    w.put('IHH', 0xFFFFFFFF, 1, 0)
    w.rel(None)
    w.rel(None)
    for name, data in entries:
        w.put('IHH', 0, 0, 0)
        w.name(name)
        w.rel(data)


def write_model(w, m):
    p = 'm:%s:' % m['name']
    sk = m['skeleton']
    w.align(4)
    w.here('fmdl:' + m['name'])
    w.b += b'FMDL'
    w.name(m['name'])
    w.name(m['name'])
    w.rel(p + 'fskl')
    w.rel(p + 'fvtx')
    w.rel(p + 'shapes')
    w.rel(p + 'mats')
    w.rel(None)
    w.put('HHHH', len(m['buffers']), len(m['shapes']), len(m['materials']), 0)
    w.put('II', sum(v['count'] for v in m['buffers']), 0)

    w.align(4)
    w.here(p + 'fskl')
    w.b += b'FSKL'
    w.put('I', sk['flags'])
    w.put('HHHH', len(sk['bones']), 0, len(sk['slots']), 0)
    w.rel(p + 'bonegroup')
    w.rel(p + 'bones')
    w.rel(p + 'slots' if sk['slots'] else None)
    w.rel(None)
    w.put('I', 0)
    group(w, p + 'bonegroup', [(b['name'], p + 'bone%d' % i) for i, b in enumerate(sk['bones'])])
    w.align(4)
    w.here(p + 'bones')
    for i, b in enumerate(sk['bones']):
        w.here(p + 'bone%d' % i)
        w.name(b['name'])
        rigid = sk['slots'].index(i) if i in sk['slots'] else -1
        w.put('HHhhHHI', i, b['parent'] & 0xFFFF, -1, rigid, 0xFFFF, 0, b['flags'])
        w.put('3f', *b['scale'])
        w.put('4f', *b['rotate'])
        w.put('3f', *b['translate'])
        w.rel(None)
    if sk['slots']:
        w.align(4)
        w.here(p + 'slots')
        w.put('%dH' % len(sk['slots']), *sk['slots'])

    w.align(4)
    w.here(p + 'fvtx')
    for i, v in enumerate(m['buffers']):
        w.here(p + 'fvtx%d' % i)
        w.b += b'FVTX'
        w.put('BBHI', len(v['attribs']), 1, i, v['count'])
        w.put('B3x', v['skin'])
        w.rel(p + 'attr%d' % i)
        w.rel(None)
        w.rel(p + 'buf%d' % i)
        w.put('I', 0)
    for i, v in enumerate(m['buffers']):
        w.here(p + 'attr%d' % i)
        for name, offset, fmt in v['attribs']:
            w.name(name)
            w.put('BBHI', 0, 0, offset, fmt)
        w.here(p + 'buf%d' % i)
        w.put('IIIHHI', 0, len(v['data']), 0, v['stride'], 1, 0)
        w.rel(p + 'data%d' % i)
        w.align(64)
        w.here(p + 'data%d' % i)
        w.b += v['data']

    group(w, p + 'mats', [(n, p + 'mat%d' % i) for i, n in enumerate(m['materials'])])
    for i, n in enumerate(m['materials']):
        w.here(p + 'mat%d' % i)
        w.b += b'FMAT'
        w.name(n)
        w.put('8x')
    group(w, p + 'shapes', [(s['name'], p + 'shp%d' % i) for i, s in enumerate(m['shapes'])])
    for i, s in enumerate(m['shapes']):
        w.align(4)
        w.here(p + 'shp%d' % i)
        w.b += b'FSHP'
        w.name(s['name'])
        w.put('IHHHHHBBBBHf', 2, i, s['material'], s['bone'], s['vb'], 0, s['skin'], 1, 0, 0, 0, 1.0)
        w.rel(p + 'fvtx%d' % s['vb'])
        w.rel(p + 'mesh%d' % i)
        for _ in range(4):
            w.rel(None)
        w.put('I', 0)
        w.here(p + 'mesh%d' % i)
        w.put('IIIHH', s['prim'], s['fmt'], len(s['indices']), 1, 0)
        w.rel(p + 'sub%d' % i)
        w.rel(p + 'ibuf%d' % i)
        w.put('I', s['first'])
        w.here(p + 'sub%d' % i)
        w.put('II', 0, len(s['indices']))
        code = {4: '>H', 9: '>I', 0: '<H', 1: '<I'}[s['fmt']]
        data = b''.join(struct.pack(code, x) for x in s['indices'])
        w.here(p + 'ibuf%d' % i)
        w.put('IIIHHI', 0, len(data), 0, 0, 1, 0)
        w.rel(p + 'idata%d' % i)
        w.align(32)
        w.here(p + 'idata%d' % i)
        w.b += data


def write_anim(w, a):
    p = 'a:%s:' % a['name']
    w.align(4)
    w.here('fska:' + a['name'])
    w.b += b'FSKA'
    w.name(a['name'])
    w.name(a['name'])
    w.put('Ii', a['flags'], a['frames'])
    w.put('HHiI', len(a['bones']), 0, sum(len(b['curves']) for b in a['bones']), 0)
    w.rel(p + 'bones')
    w.rel(None)
    w.rel(p + 'bind')
    w.rel(None)
    w.here(p + 'bind')
    w.put('%dH' % len(a['bones']), *([0xFFFF] * len(a['bones'])))
    w.align(4)
    w.here(p + 'bones')
    begin = 0
    for i, b in enumerate(a['bones']):
        flags = sum(1 << bit for bit, part in ((3, 'scale'), (4, 'rotate'), (5, 'translate')) if part in b['base'])
        flags |= sum(1 << TARGETS[c['target']] for c in b['curves'])
        flags |= b.get('extra', 0)
        w.here(p + 'ba%d' % i)
        w.put('I', flags)
        w.name(b['name'])
        w.put('BBBBi', 3, 6, len(b['curves']), 7, begin)
        begin += len(b['curves'])
        w.rel(p + 'curves%d' % i if b['curves'] else None)
        w.rel(p + 'base%d' % i if b['base'] else None)
    for i, b in enumerate(a['bones']):
        w.align(4)
        w.here(p + 'curves%d' % i)
        for j, c in enumerate(b['curves']):
            w.here(p + 'c%d_%d' % (i, j))
            w.put('HHI', c['flags'], len(c['frames']), c['target'])
            w.put('5f', c['start'], c['end'], c['scale'], c['offset'], c['delta'])
            w.rel(p + 'fr%d_%d' % (i, j))
            w.rel(p + 'ky%d_%d' % (i, j))
        w.here(p + 'base%d' % i)
        for part, n in (('scale', 3), ('rotate', 4), ('translate', 3)):
            if part in b['base']:
                w.put('%df' % n, *b['base'][part])
        for j, c in enumerate(b['curves']):
            w.align(4)
            w.here(p + 'fr%d_%d' % (i, j))
            ft = c['flags'] & 3
            for f in c['frames']:
                w.b += struct.pack(('>f', '>h', 'B')[ft], f if ft == 0 else round(f * 32) if ft == 1 else int(f))
            w.align(4)
            w.here(p + 'ky%d_%d' % (i, j))
            kt = (c['flags'] >> 2) & 3
            for k in c['raw']:
                w.b += struct.pack(('>f', '>h', 'b')[kt], k)


def bfres(name, models=(), anims=()):
    w = Writer()
    w.b += b'FRES'
    w.put('IHHII', 0x03050003, 0xFEFF, 0x10, 0, 0x200)
    w.name(name)
    w.put('i', 0)
    w.rel('strings')
    for g in range(12):
        w.rel('group0' if g == 0 and models else 'group2' if g == 2 and anims else None)
    for g in range(12):
        w.put('H', len(models) if g == 0 else len(anims) if g == 2 else 0)
    w.put('I', 0)
    if models:
        group(w, 'group0', [(m['name'], 'fmdl:' + m['name']) for m in models])
        for m in models:
            write_model(w, m)
    if anims:
        group(w, 'group2', [(a['name'], 'fska:' + a['name']) for a in anims])
        for a in anims:
            write_anim(w, a)
    return w.finish(), w.labels


def half(x):
    return struct.unpack('>e', struct.pack('>e', x))[0]


def skeleton(rng, names, flags, slots):
    bones = []
    for i, name in enumerate(names):
        parent = -1 if i == 0 else rng.choice([i - 1, i - 1, rng.randrange(i)])
        scale = [1.0, 1.0, 1.0] if rng.random() < 0.6 else [rng.uniform(0.7, 1.4) for _ in range(3)]
        bones.append({
            'name': name,
            'parent': parent,
            'flags': 1 | FLAG_EULER | (SSC if rng.random() < 0.5 else 0),
            'scale': scale,
            'rotate': [rng.uniform(-0.6, 0.6) for _ in range(3)] + [1.0],
            'translate': [rng.uniform(-3, 3) for _ in range(3)],
        })
    return {'flags': flags, 'bones': bones, 'slots': slots}


def skinned_buffer(rng, count, slot_count):
    data = bytearray()
    for _ in range(count):
        data += struct.pack('>4e', *[half(rng.uniform(-3, 3)) for _ in range(3)], 1.0)
        n = [rng.randint(-512, 511) & 0x3FF for _ in range(3)]
        data += struct.pack('>I', n[0] | n[1] << 10 | n[2] << 20 | 1 << 30)
        data += struct.pack('B3x', rng.randrange(slot_count))
    return {'count': count, 'skin': 1, 'stride': 16, 'data': bytes(data),
            'attribs': [('_p0', 0, ATTR_HALF4), ('_n0', 8, ATTR_SNORM_10_10_10_2), ('_i0', 12, ATTR_UINT8)]}


def plain_buffer(rng, count, floats):
    data = bytearray()
    for _ in range(count):
        if floats:
            data += struct.pack('>6f', *[rng.uniform(-2, 2) for _ in range(3)], *[rng.uniform(-1, 1) for _ in range(3)])
        else:
            data += struct.pack('>4e', *[half(rng.uniform(-2, 2)) for _ in range(3)], 1.0)
            n = [rng.randint(-511, 511) & 0x3FF for _ in range(3)]
            data += struct.pack('>I4x', n[0] | n[1] << 10 | n[2] << 20)
    attribs = [('_p0', 0, ATTR_FLOAT3), ('_n0', 12, ATTR_FLOAT3)] if floats else [('_p0', 0, ATTR_HALF4), ('_n0', 8, ATTR_SNORM_10_10_10_2)]
    return {'count': count, 'skin': 0, 'stride': 24 if floats else 16, 'data': bytes(data), 'attribs': attribs}


def triangles(rng, count, vertices, first=0):
    return [rng.randrange(vertices - first) for _ in range(count * 3)]


def body(rng, name, counts):
    names = ['root'] + ['bone%02d' % i for i in range(1, 32)]
    names[17] = 'head'
    slots = sorted(rng.sample(range(32), 22))
    m = {'name': name, 'skeleton': skeleton(rng, names, FLAG_EULER | SCALING_MAYA, slots),
         'materials': ['skin', 'pants'], 'buffers': [], 'shapes': []}
    for i, count in enumerate(counts):
        m['buffers'].append(skinned_buffer(rng, count, len(slots)))
        first = 2 if i == 1 else 0
        m['shapes'].append({'name': 'shape%d' % i, 'material': i, 'bone': 0, 'vb': i, 'skin': 1, 'prim': 4,
                            'fmt': 4, 'first': first, 'indices': triangles(rng, 300 + 40 * i, count, first)})
    return m


def book(rng):
    names = ['book%02d' % i for i in range(5)]
    m = {'name': 'ClosedBook', 'skeleton': skeleton(rng, names, FLAG_EULER | SCALING_STANDARD, []),
         'materials': ['MiiColor', 'paper', 'edge'], 'buffers': [], 'shapes': []}
    for i, count in enumerate([4, 18, 8, 18, 12]):
        m['buffers'].append(plain_buffer(rng, count, i == 0))
        m['shapes'].append({'name': 'page%d' % i, 'material': i % 3, 'bone': (i + 2) % 5, 'vb': i, 'skin': 0, 'prim': 4,
                            'fmt': [4, 9, 0, 1, 4][i], 'first': 0, 'indices': triangles(rng, 6 + i, count)})
    return m


def curve(rng, target, frames, kind=None, frame_type=None):
    """A random curve on target over an animation of frames frames."""
    cubic = rng.random() < 0.7 if kind is None else kind == 'cubic'
    ft = rng.randrange(3) if frame_type is None else frame_type
    kt = rng.randrange(3)
    start, end = 0.0, float(frames)
    roll = rng.random()
    if roll < 0.15:
        start = -60.0
    elif roll < 0.3:
        end = float(rng.randint(frames // 3, frames - 1))
    keys = rng.randint(2, 8)
    lo = 0 if start >= 0 else -60
    if ft == 2:
        lo = 0
    picks = sorted(rng.uniform(lo, end) for _ in range(keys - 1))
    pts = [float(lo)] + picks
    if ft == 1:
        pts = [round(x * 32) / 32 for x in pts]
    elif ft == 2:
        pts = [float(int(x)) for x in pts]
    if keys > 3 and rng.random() < 0.2:
        pts[2] = pts[1]
    if rng.random() < 0.3 and pts[0] + 3 < pts[1]:
        pts[0] += 2.0
    if target >= 0x20:
        size, middle = 0.8, 0.0
    elif target >= 0x10:
        size, middle = 3.0, 0.0
    else:
        size, middle = 0.3, 1.0
    per = 4 if cubic else 2
    if kt == 0:
        raw = [rng.uniform(-size, size) for _ in range(keys * per)]
        scale = 1.0
    else:
        top = 32767 if kt == 1 else 127
        raw = [rng.randint(-top, top) for _ in range(keys * per)]
        scale = size / top
    pre, post = rng.randrange(4), rng.randrange(4)
    flags = ft | kt << 2 | (0 if cubic else 1) << 4 | pre << 8 | post << 12
    return {'flags': flags, 'target': target, 'start': start, 'end': end, 'scale': scale,
            'offset': middle, 'delta': rng.uniform(-0.2, 0.2) if (pre == 3 or post == 3) else 0.0,
            'frames': pts, 'raw': raw}


def anim(rng, name, frames, flags, bone_names, quaternion=False):
    bones = []
    for bone in bone_names:
        base = {}
        if rng.random() < 0.85:
            base['scale'] = [rng.uniform(0.8, 1.2) for _ in range(3)] if rng.random() < 0.3 else [1.0, 1.0, 1.0]
        if quaternion or rng.random() < 0.85:
            if quaternion:
                q = [rng.uniform(-1, 1) for _ in range(4)]
                base['rotate'] = q
            else:
                base['rotate'] = [rng.uniform(-0.5, 0.5) for _ in range(3)] + [1.0]
        if rng.random() < 0.85:
            base['translate'] = [rng.uniform(-3, 3) for _ in range(3)]
        rotations = [0x20, 0x24, 0x28, 0x2C] if quaternion else [0x20, 0x24, 0x28]
        targets = sorted(rng.sample([0x04, 0x08, 0x0C, 0x10, 0x14, 0x18] + rotations, rng.randint(0, 4)))
        bones.append({'name': bone, 'base': base, 'curves': [curve(rng, t, frames) for t in targets],
                      'extra': SSC if rng.random() < 0.5 else 0})
    return {'name': name, 'frames': frames, 'flags': flags, 'bones': bones}


def build_parts():
    rng = random.Random(SEED)
    female = body(rng, 'FemaleBody', [416, 254])
    male = body(rng, 'MaleBody', [330, 317])
    closed = book(rng)
    body_names = [b['name'] for b in female['skeleton']['bones']]
    animated = rng.sample(body_names, 20) + ['ghost']
    wait = anim(rng, 'Wait', 160, ANIM_LOOP | SCALING_MAYA | FLAG_EULER, animated)
    # The hostile set breaks Wait's first bone: a cubic curve with byte frames, a linear one, and
    # its translation in the base values.
    wait['bones'][0]['curves'] = [curve(rng, 0x14, 160, 'cubic', 2), curve(rng, 0x20, 160, 'linear')]
    wait['bones'][0]['base'].setdefault('translate', [0.0, 1.0, 0.0])
    read = anim(rng, 'ReadBookMark', 35, SCALING_MAYA | FLAG_EULER, rng.sample(body_names, 12))
    quat = anim(rng, 'QuatTurn', 24, ANIM_LOOP | SCALING_MAYA, rng.sample(body_names, 8), quaternion=True)
    book_wait = anim(rng, 'ClosedBook_Wait', 160, ANIM_LOOP | SCALING_STANDARD | FLAG_EULER,
                     [b['name'] for b in closed['skeleton']['bones']][:3])
    return {
        'MiiBodyMid.bfres': bfres('MiiBodyMid', models=[female, male]),
        'MiiAnim.bfres': bfres('MiiAnim', anims=[wait, read, quat]),
        'ClosedBook.bfres': bfres('ClosedBook', models=[closed]),
        'ClosedBookAnim.bfres': bfres('ClosedBookAnim', anims=[book_wait]),
    }


PACK_NAMES = {
    'MiiBodyMid.bfres': 'g3ds/models/MiiBodyMid.bfres',
    'MiiAnim.bfres': 'g3ds/models/MiiAnim.bfres',
    'ClosedBook.bfres': 'g3ds/models/ClosedBook.bfres',
    'ClosedBookAnim.bfres': 'g3ds/models/ClosedBookAnim.bfres',
}


def pack_blob(files):
    blob = bytearray()
    entries = []
    for name, data in files:
        blob += bytes(-len(blob) % 0x100)
        entries.append((name, len(blob), len(data)))
        blob += data
    blob += bytes(-len(blob) % 4)
    table = struct.pack('>I', len(entries))
    names = b''
    for name, offset, size in entries:
        text = name.encode() + b'\0'
        table += struct.pack('>IIII', len(text), len(names), offset, size)
        names += text
    return bytes(blob + table + names)


def sarc_blob(files):
    count = len(files)
    names = b''
    name_offsets = []
    for name, _ in files:
        name_offsets.append(len(names))
        names += name.encode() + b'\0'
        names += bytes(-len(names) % 4)
    head = 0x20 + 16 * count + 8 + len(names)
    data_offset = head + (-head % 0x100)
    data = bytearray()
    nodes = b''
    for (name, body_bytes), name_offset in zip(files, name_offsets):
        data += bytes(-len(data) % 0x100)
        h = 0
        for ch in name.encode():
            h = (h * 0x65 + ch) & 0xFFFFFFFF
        nodes += struct.pack('>IIII', h, 0x01000000 | name_offset // 4, len(data), len(data) + len(body_bytes))
        data += body_bytes
    size = data_offset + len(data)
    out = b'SARC' + struct.pack('>HHIIHH', 0x14, 0xFEFF, size, data_offset, 0x100, 0)
    out += b'SFAT' + struct.pack('>HHI', 0xC, count, 0x65) + nodes + b'SFNT' + struct.pack('>HH', 8, 0) + names
    out += bytes(data_offset - len(out))
    return out + bytes(data)


def pack_files(parts, skip=None, replace=None):
    files = [('layouts/filler.arc', bytes(random.Random(SEED + 1).randrange(256) for _ in range(5000)))]
    for part, (data, _) in parts.items():
        if part == skip:
            continue
        files.append((PACK_NAMES[part], replace[1] if replace and replace[0] == part else data))
    return files


def mutate(parts, part, label, offset, fmt, value):
    data, labels = parts[part]
    out = bytearray(data)
    at = labels[label] + offset
    if value == 'past-end':
        value = len(out) + 64 - at
    elif value == 'to-start':
        value = -at
    struct.pack_into('>' + fmt, out, at, value)
    return part, bytes(out)


def hostile(parts):
    """(name, reason the loader gives, compressed pack bytes) for each broken pack."""
    good = pack_blob(pack_files(parts))
    cases = []

    def add(name, reason, blob):
        cases.append((name, reason, zlib.compress(blob, 9)))

    def add_part(name, reason, change):
        add(name, reason, pack_blob(pack_files(parts, replace=change)))

    compressed = zlib.compress(good, 9)
    cases.append(('stream-cut', 'pack is cut short', compressed[: len(compressed) // 2]))
    cases.append(('not-zlib', "pack isn't a zlib stream", b'NOTZLIB!' + bytes(random.Random(SEED + 2).randrange(256) for _ in range(4000))))
    bomb = zlib.compressobj(9)
    chunks = [bomb.compress(bytes(1 << 20)) for _ in range(66)]
    cases.append(('bomb', 'pack inflates past 64 MiB', b''.join(chunks) + bomb.flush()))
    add('no-table', 'pack has no file table', bytes(4096))

    files = pack_files(parts)
    table_at = len(good) - sum(len(name) + 1 for name, _ in files) - 4 - 16 * len(files)
    blob = bytearray(good)
    struct.pack_into('>I', blob, table_at, 0x7FFFFFFF)
    add('table-count-huge', 'pack has no file table', bytes(blob))
    blob = bytearray(good)
    struct.pack_into('>I', blob, table_at + 4 + 16 + 8, table_at)
    add('entry-past-table', 'pack has no file table', bytes(blob))
    blob = bytearray(good)
    struct.pack_into('>I', blob, table_at + 4 + 16, 3)
    add('name-length-wrong', 'pack has no file table', bytes(blob))
    add('missing-anim', 'no g3ds/models/MiiAnim.bfres', pack_blob(pack_files(parts, skip='MiiAnim.bfres')))

    body = 'MiiBodyMid.bfres'
    female = 'm:FemaleBody:'
    add_part('bfres-size-wrong', "BFRES size doesn't match", (body, parts[body][0][:0x0C] + struct.pack('>I', len(parts[body][0]) + 4) + parts[body][0][0x10:]))
    add_part('bfres-version', 'BFRES version', (body, parts[body][0][:4] + struct.pack('>I', 0x02040000) + parts[body][0][8:]))
    add_part('model-group-negative', 'BFRES index group is broken', mutate(parts, body, 'group0', 4, 'i', -1))
    add_part('anim-group-huge', 'BFRES index group is broken', mutate(parts, 'MiiAnim.bfres', 'group2', 4, 'i', 1000000))
    add_part('bone-count-huge', 'skeleton is broken', mutate(parts, body, female + 'fskl', 8, 'H', 0xFFFF))
    add_part('bone-array-past-end', 'skeleton is broken', mutate(parts, body, female + 'fskl', 0x14, 'i', 'past-end'))
    add_part('skeleton-at-start', 'model is broken', mutate(parts, body, 'fmdl:FemaleBody', 0x0C, 'i', 'to-start'))
    add_part('parent-loop', 'skeleton is broken', mutate(parts, body, female + 'bone5', 6, 'H', 5))
    add_part('bind-nan', 'skeleton is broken', mutate(parts, body, female + 'bone3', 0x14, 'I', 0x7FC00000))
    add_part('bone-name-past-end', 'skeleton is broken', mutate(parts, body, female + 'bone2', 0, 'i', 'past-end'))
    add_part('slot-bone-huge', 'skeleton is broken', mutate(parts, body, female + 'slots', 0, 'H', 999))
    add_part('vertex-count-huge', 'vertex buffer is broken', mutate(parts, body, female + 'fvtx0', 8, 'I', 0x7FFFFFFF))
    add_part('vertex-count-past-buffer', 'vertex buffer is broken', mutate(parts, body, female + 'fvtx0', 8, 'I', 417))
    add_part('stride-zero', 'vertex buffer is broken', mutate(parts, body, female + 'buf0', 0x0C, 'H', 0))
    add_part('vertex-data-past-end', 'vertex buffer is broken', mutate(parts, body, female + 'buf0', 0x14, 'i', 'past-end'))
    add_part('vertex-slot-out-of-range', 'vertex matrix slot out of range', mutate(parts, body, female + 'data0', 12, 'B', 200))
    add_part('smooth-skin', 'smooth skinning', mutate(parts, body, female + 'fvtx1', 0x0C, 'B', 4))
    add_part('index-count-huge', 'shape is broken', mutate(parts, body, female + 'mesh0', 8, 'I', 0x7FFFFFFE))
    add_part('index-past-vertices', 'index past the vertices', mutate(parts, body, female + 'idata0', 0, 'H', 0xFFFF))
    add_part('not-triangles', "mesh isn't a triangle list", mutate(parts, body, female + 'mesh1', 0, 'I', 1))
    add_part('shape-vertex-buffer-huge', 'shape is broken', mutate(parts, body, female + 'shp0', 0x12, 'H', 9))
    anims = 'MiiAnim.bfres'
    add_part('anim-frames-zero', 'animation is broken', mutate(parts, anims, 'fska:Wait', 0x10, 'i', 0))
    add_part('anim-baked', 'baked animation', mutate(parts, anims, 'fska:Wait', 0x0C, 'I', 0x1205))
    add_part('bone-anim-count-huge', 'animation is broken', mutate(parts, anims, 'fska:ReadBookMark', 0x14, 'H', 0xFFFF))
    add_part('base-past-end', 'animation is broken', mutate(parts, anims, 'a:Wait:ba0', 0x14, 'i', len(parts[anims][0]) - 8 - parts[anims][1]['a:Wait:ba0'] - 0x14))
    add_part('key-count-huge', 'animation curve is broken', mutate(parts, anims, 'a:Wait:c0_0', 2, 'H', 0xFFFF))
    flags = struct.unpack_from('>H', parts[anims][0], parts[anims][1]['a:Wait:c0_0'])[0]
    add_part('curve-type-baked', 'animation curve type', mutate(parts, anims, 'a:Wait:c0_0', 0, 'H', (flags & ~0x70) | 0x20))
    add_part('curve-target-bad', 'animation curve is broken', mutate(parts, anims, 'a:Wait:c0_0', 4, 'I', 0x1C))
    add_part('frames-decreasing', 'animation curve is broken', mutate(parts, anims, 'a:Wait:fr0_0', 0, 'B', 255))
    add_part('frames-past-end', 'animation curve is broken', mutate(parts, anims, 'a:Wait:c0_0', 0x1C, 'i', 'past-end'))
    add_part('curve-scale-nan', 'animation curve is broken', mutate(parts, anims, 'a:Wait:c0_1', 0x10, 'I', 0x7F800000))
    head = parts[body][1]['str:head']
    add_part('no-head', 'body has no head bone', (body, parts[body][0][:head] + b'hexd' + parts[body][0][head + 4:]))
    add_part('no-book-model', 'no model ClosedBook', mutate(parts, 'ClosedBook.bfres', 'str:ClosedBook', 0, 'B', ord('X')))
    return cases


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    out = sys.argv[1]
    for sub in ('parts', 'hostile', 'content'):
        os.makedirs(os.path.join(out, sub), exist_ok=True)
    parts = build_parts()
    for name, (data, _) in parts.items():
        with open(os.path.join(out, 'parts', name), 'wb') as f:
            f.write(data)
    with open(os.path.join(out, 'pack.oma'), 'wb') as f:
        f.write(zlib.compress(pack_blob(pack_files(parts)), 9))
    with open(os.path.join(out, 'content', 'preload.oma'), 'wb') as f:
        f.write(zlib.compress(pack_blob(pack_files(parts)), 9))
    with open(os.path.join(out, 'pack-sarc.oma'), 'wb') as f:
        f.write(zlib.compress(sarc_blob(pack_files(parts)), 9))
    with open(os.path.join(out, 'hostile', 'manifest.txt'), 'w') as manifest:
        for name, reason, data in hostile(parts):
            with open(os.path.join(out, 'hostile', name + '.oma'), 'wb') as f:
                f.write(data)
            manifest.write('%s\t%s\n' % (name, reason))


if __name__ == '__main__':
    main()
