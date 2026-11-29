# Draws settings-render's quads into an 854x480 PNG the way the screen's layer draws them: each
# texel run from the quad's black to its white, times the corner's color, kept where it passes the
# alpha test, then blended by its kind. Textures are the kit's PNGs, which already have each
# texture's comp_map applied. Pixel centers are sampled once each, with no antialiasing. A quad with
# a projected map takes its color from that one. PROJECTED=0, 1 (the faces with a warp, the default)
# and all pick which, the way BISCOTTI_WEB_PROJECTED_MAPS does on the console, and BAR_FACES=0 turns
# the bars' added faces off the way BISCOTTI_WEB_BAR_FACES=0 does. A quad with a pattern multiplies
# its texel by it, one texel to the pixel from the screen's center, turned and moved by its matrix.
# A quad with a second map reads it at its own coordinates and combines it as its material says;
# SECOND_MAPS=0 leaves it out the way BISCOTTI_WEB_SECOND_MAPS=0 does. SIZE=1280x720 draws a TV's
# frame.
#   python3 settings-render.py QUADS_DIR KIT_DIR OUT.png [QUADS_FILE]

import os
import sys
from pathlib import Path

import numpy as np
from PIL import Image

W, H = (int(v) for v in os.environ.get("SIZE", "854x480").split("x"))
OVER, ADD, MULTIPLY, PREMULTIPLIED, REPLACE, MASK_ONLY = range(6)
CLAMP, REPEAT, MIRROR = range(3)
COMPARES = [
    lambda a, r: np.zeros_like(a, bool), lambda a, r: a < r, lambda a, r: a <= r, lambda a, r: a == r,
    lambda a, r: a != r, lambda a, r: a >= r, lambda a, r: a > r, lambda a, r: np.ones_like(a, bool),
]

textures = {}


def texture(name, quads_dir, kit):
    if name not in textures:
        if name.startswith("image"):
            size = name.split("_")[-1][:-5]
            w, h = (int(v) for v in size[:-1].split("x"))
            data = np.fromfile(Path(quads_dir) / name, np.uint8).reshape(h, w, 4).astype(np.float32) / 255
            if size.endswith("p"):
                # Back to straight, which the blend below expects.
                a = np.maximum(data[..., 3:], 1e-6)
                data[..., :3] = np.where(data[..., 3:] > 0, data[..., :3] / a, 0)
            textures[name] = data
        else:
            png = Path(kit) / "vendor" / Path(name).with_suffix(".png")
            textures[name] = np.asarray(Image.open(png).convert("RGBA"), np.float32) / 255
    return textures[name]


def wrap(coord, size, mode):
    if mode == REPEAT:
        return np.mod(coord, size)
    if mode == MIRROR:
        period = np.mod(coord, 2 * size)
        return np.where(period >= size, 2 * size - 1 - period, period)
    return np.clip(coord, 0, size - 1)


def sample(tex, u, v, wrap_u, wrap_v, linear):
    h, w = tex.shape[:2]
    x = u * w - 0.5
    y = v * h - 0.5
    if not linear:
        xi = wrap(np.floor(x + 0.5).astype(int), w, wrap_u)
        yi = wrap(np.floor(y + 0.5).astype(int), h, wrap_v)
        return tex[yi, xi]
    x0 = np.floor(x).astype(int)
    y0 = np.floor(y).astype(int)
    fx = (x - x0)[..., None]
    fy = (y - y0)[..., None]
    xa, xb = wrap(x0, w, wrap_u), wrap(x0 + 1, w, wrap_u)
    ya, yb = wrap(y0, h, wrap_v), wrap(y0 + 1, h, wrap_v)
    top = tex[ya, xa] * (1 - fx) + tex[ya, xb] * fx
    bottom = tex[yb, xa] * (1 - fx) + tex[yb, xb] * fx
    return top * (1 - fy) + bottom * fy


def draw(frame, row, quads_dir, kit):
    name = row[0]
    kind, compare, ref = int(row[1]), int(row[2]), float(row[3])
    wrap_u, wrap_v, linear = int(row[4]), int(row[5]), row[6] == "1"
    corners = np.array(row[7:7 + 32], np.float32).reshape(4, 8)
    black = np.array(row[39:43], np.float32)
    white = np.array(row[43:47], np.float32)
    if kind == MASK_ONLY:
        return
    # Corners go left top, right top, left bottom, right bottom. A quad is drawn as the
    # parallelogram its first three corners make, which every Settings quad is.
    lt, rt, lb, rb = corners
    ex, ey = rt[:2] - lt[:2], lb[:2] - lt[:2]
    det = ex[0] * ey[1] - ex[1] * ey[0]
    if abs(det) < 1e-6:
        return
    xs, ys = corners[:, 0], corners[:, 1]
    x0, x1 = max(0, int(np.floor(xs.min()))), min(W, int(np.ceil(xs.max())))
    y0, y1 = max(0, int(np.floor(ys.min()))), min(H, int(np.ceil(ys.max())))
    if x0 >= x1 or y0 >= y1:
        return
    px, py = np.meshgrid(np.arange(x0, x1) + 0.5, np.arange(y0, y1) + 0.5)
    dx, dy = px - lt[0], py - lt[1]
    s = (dx * ey[1] - dy * ey[0]) / det
    t = (ex[0] * dy - ex[1] * dx) / det
    inside = (s >= 0) & (s < 1) & (t >= 0) & (t < 1)
    if not inside.any():
        return
    weights = [((1 - s) * (1 - t))[..., None], (s * (1 - t))[..., None], ((1 - s) * t)[..., None], (s * t)[..., None]]
    def lerp(first, count):
        return sum(w * corners[i, first:first + count] for i, w in enumerate(weights))
    uv = lerp(2, 2)
    color = lerp(4, 4)
    if name == "-":
        texel = np.ones(color.shape, np.float32)
    else:
        texel = sample(texture(name, quads_dir, kit), uv[..., 0], uv[..., 1], wrap_u, wrap_v, linear)
    projected, warp = row[48], row[49]
    which = os.environ.get("PROJECTED", "1")
    tile = float(row[56]) if len(row) > 56 else 0
    matrix = [float(value) for value in row[57:63]] if len(row) > 62 else [1, 0, 0, 0, 1, 0]
    if tile > 0 and projected != "-":
        # The layer shader's pattern: the screen's pixels over its width, v down, from the center,
        # then the matrix around the texture's middle.
        du, dv = (px - W / 2) / tile, (py - H / 2) / tile
        pu = 0.5 + matrix[0] * du + matrix[1] * dv + matrix[2]
        pv = 0.5 + matrix[3] * du + matrix[4] * dv + matrix[5]
        second = sample(texture(projected, quads_dir, kit), pu, pv, REPEAT, REPEAT, True)
        texel = texel * second
        projected = "-"
    if len(row) > 73 and row[63] == "1" and projected != "-":
        if os.environ.get("SECOND_MAPS", "1") != "0":
            # A second map read at u2, v2: 0 times, 1 added up to white, 2 taken away down to
            # black, 3 in place, 4 left out, for color and for alpha.
            uv2 = sum(w * np.array([float(row[66 + i * 2]), float(row[67 + i * 2])], np.float32) for i, w in enumerate(weights))
            second = sample(texture(projected, quads_dir, kit), uv2[..., 0], uv2[..., 1], int(row[50]), int(row[51]), True)
            def combine(first, other, how):
                return [first * other, np.minimum(1, first + other), np.maximum(0, first - other), other, first][how]
            rgb = combine(texel[..., :3], second[..., :3], int(row[64]))
            alpha = combine(texel[..., 3:], second[..., 3:], int(row[65]))
            texel = np.concatenate([rgb, alpha], -1)
        projected = "-"
    # BAR_FACES=0 leaves the bars' added faces as their art alone, the way BISCOTTI_WEB_BAR_FACES=0 does.
    if len(row) > 55 and row[55] == "1" and os.environ.get("BAR_FACES", "1") == "0":
        projected = "-"
    if projected != "-" and (which == "all" or (which == "1" and row[54] == "2")):
        # The layer shader's second texture: read at the pixel's place on the screen, v bottom to
        # top, moved by the warp texture's red and green less a half times its scale.
        pu, pv = px / W, 1 - py / H
        if warp != "-":
            moved = sample(texture(warp, quads_dir, kit), uv[..., 0], uv[..., 1], CLAMP, CLAMP, linear)
            pu = pu + (moved[..., 0] - 0.5) * float(row[52])
            pv = pv + (moved[..., 1] - 0.5) * float(row[53])
        second = sample(texture(projected, quads_dir, kit), pu, pv, int(row[50]), int(row[51]), True)
        rgb = second[..., :3]
        if len(row) > 55 and row[55] == "1":
            rgb = np.minimum(1, texel[..., :3] + rgb)
        texel = np.concatenate([rgb, texel[..., 3:] * second[..., 3:]], -1)
    src = (black + (white - black) * texel) * color
    keep = inside & COMPARES[compare](src[..., 3], ref)
    dst = frame[y0:y1, x0:x1]
    a = src[..., 3:]
    if kind == ADD:
        out = dst + src[..., :3] * a
    elif kind == MULTIPLY:
        out = dst * src[..., :3]
    elif kind == PREMULTIPLIED:
        out = src[..., :3] + dst * (1 - a)
    elif kind == REPLACE:
        out = src[..., :3]
    else:
        out = src[..., :3] * a + dst * (1 - a)
    dst[keep] = np.clip(out, 0, 1)[keep]


def main():
    quads_dir, kit, out = sys.argv[1:4]
    quads_file = sys.argv[4] if len(sys.argv) > 4 else "quads.txt"
    frame = np.zeros((H, W, 3), np.float32)
    for line in open(Path(quads_dir) / quads_file):
        draw(frame, line.split(), quads_dir, kit)
    Image.fromarray((frame * 255 + 0.5).astype(np.uint8)).save(out)
    print(f"settings-render: wrote {out}")


main()
