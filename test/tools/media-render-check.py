# Checks media-render's poses: the bar's face is light, as the browser's is, not the face art's dark
# gray, and the same in every pose that has the bar at rest.
#   python3 media-render-check.py DIR

import sys

import numpy as np
from PIL import Image

POSES = ["playing", "paused", "play-pressed", "knob-held", "spinner", "loading"]
failures = 0

for pose in POSES:
    frame = np.asarray(Image.open(f"{sys.argv[1]}/{pose}.png").convert("RGB"), np.float32)
    strip = frame[440:476, :, 0]
    median = float(np.median(strip))
    # The browser's bar measures 230 to 240 there over a black picture, and the face art alone 120.
    if not 200 <= median <= 250:
        print(f"media-render-check: {pose}: the bar's median is {median:.0f}, not 200 to 250")
        failures += 1
    # Above the bar there is only the picture, which is black here.
    if frame[100:140, 20:60].max() != 0:
        print(f"media-render-check: {pose}: the picture isn't black above the bar")
        failures += 1

# The spinner draws as wide as the browser's does: 54 px across on the GamePad and 80 on the TV in the
# capture, glow included. A render at the layout's size reads 139 on both.
for name, expected in (("spinner", (50, 58)), ("spinner-tv", (76, 86))):
    frame = np.asarray(Image.open(f"{sys.argv[1]}/{name}.png").convert("RGB"), np.float32)
    picture = frame[:420].max(axis=2) > 12
    columns = np.where(picture.any(axis=0))[0]
    width = int(columns.max() - columns.min() + 1) if len(columns) else 0
    if not expected[0] <= width <= expected[1]:
        print(f"media-render-check: {name}: the ring is {width} px across, not {expected[0]} to {expected[1]}")
        failures += 1

if failures:
    sys.exit(1)
print("media-render-check: ok")
