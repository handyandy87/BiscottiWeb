#!/usr/bin/env python3
# Checks the About page make-about.py builds: the lines and links it has to carry, that what gets
# filled in is escaped, and that every library the app links is in its notices.
#   about-test.py <BiscottiWeb folder> [webapp CMakeLists.txt]
import html
import os
import re
import subprocess
import sys
import tempfile
from html.parser import HTMLParser

root = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else ".")
failures = 0


def check(condition, what):
    global failures
    if not condition:
        print(f"about-test: failed: {what}")
        failures += 1


def build(out, version, commit, notice=None):
    subprocess.run([sys.executable, os.path.join(root, "make-about.py"), os.path.join(root, "about.html"),
                    notice or os.path.join(root, "NOTICE"), version, commit, out], check=True)
    return open(out, encoding="utf-8").read()


class Page(HTMLParser):
    def __init__(self):
        super().__init__()
        self.tags = []
        self.links = []
        self.text = []

    def handle_starttag(self, tag, attrs):
        self.tags.append(tag)
        for name, value in attrs:
            if name in ("href", "src", "action", "data"):
                self.links.append((tag, name, value))

    def handle_data(self, data):
        self.text.append(data)


def parse(page):
    parser = Page()
    parser.feed(page)
    return parser


# libraries the link line names, each one's word in NOTICE
def linked_libraries():
    path = sys.argv[2] if len(sys.argv) > 2 else os.path.join(root, "..", "mk", "webapp", "CMakeLists.txt")
    with open(path, encoding="utf-8") as f:
        cmake = f.read()
    names = set(re.search(r"set\(DEPS_LIBRARIES (.*?)\)", cmake, re.S).group(1).split())
    names |= set(re.findall(r"/lib(WebKitLegacy|WebCore|PAL|JavaScriptCore|WTF|icui18n|icuuc|icudata|z)\.a", cmake))
    if "moonlight/" in cmake:
        names.add("moonlight")
    return names


NOTICE_WORD = [
    (r"WebKitLegacy|WebCore|PAL|JavaScriptCore|WTF", "WebKit"),
    (r"cairo", "Cairo"),
    (r"pixman-1", "pixman"),
    (r"fontconfig", "Fontconfig"),
    (r"freetype", "FreeType"),
    (r"harfbuzz.*", "HarfBuzz"),
    (r"png16", "libpng"),
    (r"jpeg", "libjpeg-turbo"),
    (r"webpdemux|webp|sharpyuv", "libwebp"),
    (r"woff2.*", "woff2"),
    (r"brotli.*", "Brotli"),
    (r"xml2", "libxml2"),
    (r"sqlite3", "SQLite"),
    (r"curl", "curl"),
    (r"nghttp2", "nghttp2"),
    (r"ssl|crypto", "OpenSSL"),
    (r"psl", "libpsl"),
    (r"avformat|avcodec|swresample|avutil", "FFmpeg"),
    (r"wiiucompat", "libwiiucompat"),
    (r"icui18n|icuuc|icudata", "ICU"),
    (r"z", "zlib"),
    (r"moonlight", "moonlight"),
]

with tempfile.TemporaryDirectory() as folder:
    out = os.path.join(folder, "about.html")
    page = build(out, "1.2.3", "abc1234")
    parsed = parse(page)
    text = html.unescape(" ".join(" ".join(parsed.text).split()))

    # The lines the page has to carry.
    for line in ["Biscotti Web", "Version 1.2.3, build abc1234", "A web browser for the Wii U that looks and feels like the console's own, built on a modern engine.",
                 "Created by HandyAndy87 on GitHub.", "© 2026 HandyAndy87 on GitHub.", "Not affiliated with or endorsed by Nintendo. Wii U is a trademark of Nintendo.",
                 "What it adds", "Credits", "Open-source notices", "built on WebKit"]:
        check(line in text, f"the page says {line!r}")
    notice = open(os.path.join(root, "NOTICE"), encoding="utf-8").read()
    if "has not been chosen" in notice:
        check("No license has been chosen for Biscotti Web yet." in text, "the page says no license was chosen, as NOTICE does")
    else:
        check("Free software under the GNU General Public License, version 3." in text, "the page names NOTICE's license")
    check("all rights reserved" not in text.lower() or "all rights reserved" in notice.lower(), "no license the NOTICE doesn't name")
    items = page.count("<li>")
    check(5 <= items <= 7, f"five to seven lines of what it adds, not {items}")

    # Links are https, to the profile and nothing else, and the page has no script, picture or form.
    check(parsed.links == [("a", "href", "https://github.com/handyandy87"), ("a", "href", "#biscottiweb-testpages")], f"the links are the profile and the test pages, got {parsed.links}")
    for tag in ("script", "img", "form", "iframe", "object", "embed", "link"):
        check(tag not in parsed.tags, f"no <{tag}>")
    check(chr(0x2014) not in page, "no em dash")
    check(re.search(r"(?i)\bmiiverse\b|nintendo\.net|\.bfres|\.bflim", page) is None, "no Nintendo service or art")

    # The notices are NOTICE's text, in a details block.
    check("<details>" in page, "the notices sit in a details block")
    pre = re.search(r"<pre>(.*?)</pre>", page, re.S)
    check(pre is not None and html.unescape(pre.group(1)) == notice.strip(), "the page carries NOTICE whole")

    # Everything that is filled in comes out escaped.
    hostile = os.path.join(folder, "NOTICE")
    open(hostile, "w", encoding="utf-8").write("Lib <b>&\"'\n</pre><script>alert(1)</script>\n")
    bad = build(out, "<i>1</i>&\"'", "</p><script>x()</script>", hostile)
    check("<script" not in bad and "<b>" not in bad and "<i>" not in bad, "no markup got through")
    check("&lt;script&gt;alert(1)&lt;/script&gt;" in bad and "&lt;i&gt;1&lt;/i&gt;&amp;&quot;&#x27;" in bad, "the fills are escaped")
    check(parse(bad).tags.count("script") == 0, "the parser sees no script")

    # A template missing a marker fails, so a fill can't go missing quietly.
    broken = os.path.join(folder, "broken.html")
    open(broken, "w").write(open(os.path.join(root, "about.html")).read().replace("<!-- commit -->", ""))
    result = subprocess.run([sys.executable, os.path.join(root, "make-about.py"), broken, os.path.join(root, "NOTICE"), "1", "2", out],
                            capture_output=True)
    check(result.returncode != 0, "a template with no commit marker fails")

    # Every library the app links is in the page's notices.
    notices = html.unescape(pre.group(1)) if pre else ""
    libraries = linked_libraries()
    check(len(libraries) > 20, f"read the link line ({len(libraries)} libraries)")
    for name in sorted(libraries):
        words = [word for pattern, word in NOTICE_WORD if re.fullmatch(pattern, name)]
        check(bool(words), f"{name} is linked and has no entry in this test's table, so add it here and to NOTICE")
        # Each library has an entry of its own, starting a line, not a mention in another's.
        for word in words[:1]:
            check(re.search(r"^" + re.escape(word) + r"\b", notices, re.M), f"{name} is linked and {word} has no entry in the page's notices")
    for word in ("wut", "Mozilla root certificates"):
        check(re.search(r"^" + re.escape(word) + r"\b", notices, re.M), f"{word} has an entry in the page's notices")

if failures:
    print(f"about-test: {failures} checks failed")
    sys.exit(1)
print("about-test: ok")
