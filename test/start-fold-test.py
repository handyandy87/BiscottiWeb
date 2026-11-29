#!/usr/bin/env python3
# The start page's fold moves the favorites with the divider: #bm sits inside #trans, the one element the
# slide moves, and both take the slide's 333 ms (20 frames at 60 per second) and the same 290 rem.
#   start-fold-test.py <BiscottiWeb folder>
import os
import re
import sys
from html.parser import HTMLParser

root = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else ".")
source = open(os.path.join(root, "start.html"), encoding="utf-8").read()
failures = 0


def check(condition, what):
    global failures
    if not condition:
        print(f"start-fold-test: failed: {what}")
        failures += 1


class Tree(HTMLParser):
    void = {"meta", "br", "img", "link", "input", "circle", "path", "rect"}

    def __init__(self):
        super().__init__()
        self.stack = []
        self.parents = {}

    def handle_starttag(self, tag, attrs):
        ident = dict(attrs).get("id")
        if ident:
            self.parents[ident] = [name for name in self.stack if name]
        if tag not in self.void:
            self.stack.append(ident)

    def handle_endtag(self, tag):
        if tag not in self.void and self.stack:
            self.stack.pop()


tree = Tree()
tree.feed(source)
check("trans" in tree.parents.get("bm", []), "#bm is inside #trans")
check("trans" in tree.parents.get("divider", []), "#divider is inside #trans")
check("trans" not in tree.parents.get("manual", []), "the Manual button stays out of the slide")
check("favorites" in source and "<!-- favorites -->" in source.split('id="bm"', 1)[1].split('id="divider"', 1)[0],
      "the favorites marker is inside #bm")

slide = re.search(r"#trans \{[^}]*transition: transform (\d+)ms", source)
hide = re.search(r"#page\.folded #bm \{[^}]*transition: visibility 0s linear (\d+)ms", source)
check(slide and hide and slide.group(1) == hide.group(1) == "333", "the slide and the hide wait both take 333 ms")
check(re.search(r"#page\.folded #trans \{ transform: translateX\(-290rem\); \}", source), "the slide is 290 rem")
check("#page.folded #bm { visibility: hidden;" in source, "the favorites go hidden when folded")
check(re.search(r'<a id="arrow" href="#fold">', source), "the arrow is a link the D-pad can focus")
check('getElementById("arrow").onclick = fold;' in source and 'getElementById("arrowhit").onclick = fold;' in source,
      "the arrow and its touch strip both fold")
check(re.search(r"function fold\(\) \{[^}]*return false;", source), "the fold link doesn't follow its #fold")
print("start-fold-test: failed" if failures else "start-fold-test: ok")
sys.exit(1 if failures else 0)
