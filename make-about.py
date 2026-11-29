#!/usr/bin/env python3
# Writes the About page: about.html with the version, the build's commit and NOTICE filled in.
# Each is escaped, so none of them can add markup.
#   make-about.py about.html NOTICE <version> <commit> <out.html>
import html
import sys


def main():
    if len(sys.argv) != 6:
        sys.exit(__doc__)
    template, notice, version, commit, out = sys.argv[1:]
    page = open(template, encoding="utf-8").read()
    fills = {
        "<!-- version -->": version,
        "<!-- commit -->": commit,
        "<!-- notices -->": open(notice, encoding="utf-8").read().strip(),
    }
    for marker, text in fills.items():
        if page.count(marker) != 1:
            sys.exit(f"make-about: {template} needs {marker} exactly once")
        page = page.replace(marker, html.escape(text, quote=True))
    open(out, "w", encoding="utf-8").write(page)


main()
