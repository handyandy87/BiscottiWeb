#!/usr/bin/env python3
# Fails when an app's content folder holds any of the console browser's own files: one with the same
# bytes as a file in the given vendor folders, or one named like the ones Biscotti Web reads from
# the browser title (textures, layouts, sound archives and packs, Skin.dat, UserCss.dat, error.html,
# the bookmark globe, the speaker picture).
#   check-content.py <content> [vendor folder]...
#   check-content.py --self-test

import hashlib
import os
import sys
import tempfile

NAMES = {"Skin.dat", "UserCss.dat", "error.html", "DummyFavicon.png", "sounds.bin", "AudioOnly.gtx"}
SUFFIXES = (".bflim", ".bflyt", ".bflan", ".bfsar", ".bfwav", ".bfres", ".oma", ".arc", ".msbt", ".bffnt")


def files(folder):
    for root, _, names in os.walk(folder):
        for name in names:
            yield os.path.join(root, name)


def digest(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


def found(content, vendors):
    known = set()
    for vendor in vendors:
        if not os.path.isdir(vendor):
            raise SystemExit(f"check-content: no folder {vendor}")
        known.update(digest(path) for path in files(vendor))
    bad = []
    for path in sorted(files(content)):
        name = os.path.basename(path)
        rel = os.path.relpath(path, content)
        if name in NAMES or name.lower().endswith(SUFFIXES):
            bad.append(f"{rel}: named like the browser's own")
        elif digest(path) in known:
            bad.append(f"{rel}: the same bytes as a vendor file")
    return bad


def self_test():
    with tempfile.TemporaryDirectory() as top:
        vendor = os.path.join(top, "vendor")
        content = os.path.join(top, "content")
        os.makedirs(os.path.join(vendor, "browser"))
        os.makedirs(os.path.join(content, "resources"))
        with open(os.path.join(vendor, "browser", "Language.dat"), "wb") as f:
            f.write(b"vendor bytes")
        with open(os.path.join(content, "start.html"), "wb") as f:
            f.write(b"<p>start")
        assert found(content, [vendor]) == [], "a clean folder passes"
        with open(os.path.join(content, "resources", "renamed.bin"), "wb") as f:
            f.write(b"vendor bytes")
        assert found(content, [vendor]) == ["resources/renamed.bin: the same bytes as a vendor file"]
        os.remove(os.path.join(content, "resources", "renamed.bin"))
        for name in ("ui/layouts/Bg/timg/Bg^s.bflim", "browser/Skin.dat", "browser/sounds.bin", "mediaplayer/AudioOnly.gtx"):
            path = os.path.join(content, name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "wb") as f:
                f.write(b"x")
            assert found(content, [vendor]) == [f"{name}: named like the browser's own"], name
            os.remove(path)
    print("check-content: self-test passed")


def main():
    if sys.argv[1:] == ["--self-test"]:
        self_test()
        return 0
    if len(sys.argv) < 2:
        print("usage: check-content.py <content> [vendor folder]... | --self-test", file=sys.stderr)
        return 2
    bad = found(sys.argv[1], sys.argv[2:])
    for line in bad:
        print(f"check-content: {line}", file=sys.stderr)
    if bad:
        return 1
    print(f"check-content: none of the browser's own files in {sys.argv[1]}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
