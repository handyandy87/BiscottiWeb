#!/usr/bin/env python3
# look-real-check's helpers, from Biscotti Web's CMake files and the kit in reference/:
#   look-real.py headers <out>   the layout headers and LayoutList.h, as the build writes them
#   look-real.py packed <out>    a packed folder laid out as the wuhb's with BISCOTTI_WEB_PACK_NINTENDO_ASSETS
#   look-real.py globe <rgba> <png>   the decoded globe against the kit's PNG of it, pixel by pixel

import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
BISCOTTI_WEB = os.path.normpath(os.path.join(HERE, "..", ".."))
KIT = os.path.normpath(os.path.join(BISCOTTI_WEB, "..", "..", "reference", "browser-ui"))
PLAYER_KIT = os.path.normpath(os.path.join(KIT, "..", "browser-player-ui"))


def cmake_list(filename, name):
    with open(os.path.join(BISCOTTI_WEB, filename), encoding="utf-8") as f:
        text = f.read()
    found = re.search(r"set\(" + name + r"\s+([^)]*)\)", text)
    if not found:
        raise SystemExit(f"look-real: no {name} in {filename}")
    return found.group(1).split()


def headers(out):
    layouts = cmake_list("app.cmake", "UI_LAYOUTS")
    os.makedirs(out, exist_ok=True)
    subprocess.run([sys.executable, os.path.join(KIT, "tools", "gen_header.py"), out] + layouts, check=True, stdout=subprocess.DEVNULL)
    includes = "".join(f'#include "{layout}.h"\n' for layout in layouts)
    entries = "".join(f"    &browser_ui::{layout}::kLayout,\n" for layout in layouts)
    with open(os.path.join(out, "LayoutList.h"), "w") as f:
        f.write("// The layouts Biscotti Web draws, written by look-real.py.\n#pragma once\n\n" + includes
                + "\nnamespace BiscottiWeb {\n\ninline const browser_ui::Layout* const kPackagedLayouts[] = {\n" + entries
                + "};\n\n} // namespace BiscottiWeb\n")
    print(f"look-real: {len(layouts)} layout headers in {out}")


def packed(out):
    if os.path.exists(out):
        shutil.rmtree(out)
    os.makedirs(os.path.join(out, "ui"))
    os.makedirs(os.path.join(out, "browser"))
    os.makedirs(os.path.join(out, "mediaplayer"))
    os.symlink(os.path.join(KIT, "vendor", "layouts"), os.path.join(out, "ui", "layouts"))
    for name in ("Skin.dat", "UserCss.dat", "error.html"):
        shutil.copy(os.path.join(KIT, "vendor", "browser", name), os.path.join(out, "browser", name))
    shutil.copy(os.path.join(KIT, "vendor", "layouts", "BmStartPage", "timg", "DummyFavicon^o.png"), os.path.join(out, "browser", "DummyFavicon.png"))
    shutil.copy(os.path.join(PLAYER_KIT, "vendor", "mediaplayer", "AudioOnly.gtx"), os.path.join(out, "mediaplayer", "AudioOnly.gtx"))
    subprocess.run([sys.executable, os.path.join(KIT, "tools", "sound_pack.py"), os.path.join(KIT, "vendor", "sound", "wiiu_surf.bfsar"),
                    os.path.join(out, "browser", "sounds.bin"), "--only"] + cmake_list("content.cmake", "UI_SOUNDS"), check=True, stdout=subprocess.DEVNULL)
    print(f"look-real: packed folder in {out}")


def globe(rgba_path, png_path):
    from PIL import Image
    image = Image.open(png_path).convert("RGBA")
    with open(rgba_path, "rb") as f:
        decoded = f.read()
    expected = image.tobytes()
    if len(decoded) != len(expected):
        raise SystemExit(f"look-real: the globe is {len(decoded) // 4} pixels, the PNG {len(expected) // 4}")
    # Fully transparent pixels can hold any color.
    differ = sum(1 for at in range(0, len(expected), 4)
                 if expected[at + 3] != decoded[at + 3] or (expected[at + 3] and expected[at:at + 3] != decoded[at:at + 3]))
    if differ:
        raise SystemExit(f"look-real: the globe differs from {png_path} in {differ} pixels")
    print(f"look-real: the globe matches the kit's PNG, {image.width}x{image.height}")


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "headers":
        headers(sys.argv[2])
    elif len(sys.argv) == 3 and sys.argv[1] == "packed":
        packed(sys.argv[2])
    elif len(sys.argv) == 4 and sys.argv[1] == "globe":
        globe(sys.argv[2], sys.argv[3])
    else:
        print("usage: look-real.py headers <out> | packed <out> | globe <rgba> <png>", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
