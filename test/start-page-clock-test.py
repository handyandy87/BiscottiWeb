#!/usr/bin/env python3
# Renders start.html in a headless browser with the clock set and checks the date, weekday, time
# and a.m./p.m. it writes, and that the page logs the sound lines the shell listens for. Skips
# when the Mac has no Chromium-based browser.
#   start-page-clock-test.py <BiscottiWeb folder>
import os
import re
import shutil
import subprocess
import sys
import tempfile

root = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else ".")
failures = 0


def check(condition, what):
    global failures
    if not condition:
        print(f"start-page-clock-test: failed: {what}")
        failures += 1


browser = next((path for path in [
    shutil.which("google-chrome"), shutil.which("chromium"), shutil.which("chrome"),
    "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
    "/Applications/Microsoft Edge.app/Contents/MacOS/Microsoft Edge",
] if path and os.path.exists(path)), None)
if not browser:
    print("start-page-clock-test: skipped, no browser")
    sys.exit(0)

template = open(os.path.join(root, "start.html"), encoding="utf-8").read()
check("<!-- clock -->" in template, "start.html has the clock marker")


def dump(path, folder):
    # A fresh profile on Linux; the Mac's browser takes minutes to start one, so it uses its own.
    flags = ["--headless=new", "--disable-gpu", "--no-sandbox", "--dump-dom"]
    if sys.platform != "darwin":
        flags.append("--user-data-dir=" + os.path.join(folder, "profile"))
    # A browser already running on the Mac takes the page over and prints nothing, so it gets a second try.
    for _ in range(2):
        try:
            out = subprocess.run([browser] + flags + ["file://" + path], capture_output=True, text=True, timeout=40).stdout
        except subprocess.TimeoutExpired:
            break
        if "<html" in out:
            return out
    print("start-page-clock-test: skipped, the browser didn't answer")
    sys.exit(0)


def render(script, fixed_ms, layout=None):
    # The Date the page sees is fixed to fixed_ms, so the check doesn't depend on when it runs.
    fake = "<script>(function(){var Real=Date;var base=%d;Date=function(a){return arguments.length?new Real(a):new Real(base)};Date.now=function(){return base};})();</script>" % fixed_ms
    page = template.replace("<!-- favorites -->", "").replace("<!-- clock -->", fake + script)
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "start.html")
        open(path, "w", encoding="utf-8").write(page)
        out = dump(path, folder)
    def text(name):
        found = re.search(r'id="%s">([^<]*)<' % name, out)
        return found.group(1) if found else None
    if layout is not None:
        layout.append("hours24" in (re.search(r'<div id="page"[^>]*>', out) or [""])[0])
    return text("date"), text("week"), text("time"), text("ampm")


WEEKS = '["(Sun)", "(Mon)", "(Tue)", "(Wed)", "(Thu)", "(Fri)", "(Sat)"]'


def clock(offset, date="%0M/%0d/%Y", time="%0H:%0M", weeks=WEEKS, twelve=True):
    return ('<script>var consoleClock = { offset: %d, date: "%s", time: "%s", weeks: %s, twelveHour: %s };</script>'
            % (offset, date, time, weeks, "true" if twelve else "false"))


# 2026-10-04 07:21:30 UTC.
moment = 1791098490000
# UTC-5: 02:21 a.m. Sunday the 4th.
check(render(clock(-300), moment) == ("10/04/2026", "(Sun)", "02:21", "a.m."), "US English, UTC-5")
# UTC+9, Japanese's date format, 24 hour.
check(render(clock(540, date="%Y/%0M/%0d", twelve=False), moment) == ("2026/10/04", "(Sun)", "16:21", ""), "Japanese, UTC+9")
# Across midnight into the previous day, German's date format and weekdays.
german = '["(So)", "(Mo)", "(Di)", "(Mi)", "(Do)", "(Fr)", "(Sa)"]'
check(render(clock(-480, date="%0d.%0M.%Y", weeks=german, twelve=False), moment) == ("03.10.2026", "(Sa)", "23:21", ""), "German, UTC-8 the day before")
# The 24 hour layout goes on the page only for a 24 hour clock.
layouts = []
render(clock(0, twelve=False), moment, layouts)
render(clock(0), moment, layouts)
check(layouts == [True, False], "the 24 hour layout follows the clock")
# 12 a.m. shows 12.
check(render(clock(-427), moment)[2:] == ("12:14", "a.m."), "midnight hour is 12")
# A page with no consoleClock still shows a clock.
check(render("", moment)[3] in ("a.m.", "p.m."), "no consoleClock is US English")

def digit_boxes(strip_chars):
    # With glyph strips sent, the time and date become one box per character, and one with a
    # character the strip lacks stays plain text.
    glyphs = ",".join('"%s":[%d,10,1]' % (c, 10 * i) for i, c in enumerate(strip_chars))
    entry = '{"url":"data:image/png;base64,AA","w":200,"h":30,"top":5,"g":{%s}}' % glyphs
    script = (clock(-300) + '<script>var consoleDigits = {"time":%s,"date":%s};</script>' % (entry, entry))
    fake = "<script>(function(){var Real=Date;var base=%d;Date=function(a){return arguments.length?new Real(a):new Real(base)};Date.now=function(){return base};})();</script>" % moment
    page = template.replace("<!-- favorites -->", "").replace("<!-- clock -->", fake + script)
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "start.html")
        open(path, "w", encoding="utf-8").write(page)
        out = dump(path, folder)
    def inside(name, tag):
        found = re.search(r'id="%s"[^>]*>(.*?)</%s>' % (name, tag), out, re.S)
        return found.group(1) if found else ""
    return inside("time", "div"), inside("date", "span"), out


time_html, date_html, whole = digit_boxes("0123456789/:")
check(time_html.count("<i ") == 5 and date_html.count("<i ") == 10, "a box for each character of 02:21 and 10/04/2026")
check("200rem 30rem" in time_html and "margin: 5rem 1rem" in time_html and "width: 10rem" in time_html, "boxes carry the strip's cell and margin")
check('aria-label="02:21"' in whole, "the text stays as the label")
time_html, date_html, _ = digit_boxes("0123456789:")
check(time_html.count("<i ") == 5 and "<i " not in date_html and "10/04/2026" in date_html, "a date with a missing slash stays text")


def sound_lines():
    # Mouse events on a favorite and on the arrow, then on a favorite slid off and lifted elsewhere.
    drive = """<pre id="log"></pre><script>
        var lines = [];
        console.log = function (text) { lines.push(text); };
        function fire(type, node) { node.dispatchEvent(new MouseEvent(type, { bubbles: true })); }
        var favorite = document.getElementById("fav"), arrow = document.getElementById("arrowhit"), other = document.getElementById("manual");
        fire("mousedown", favorite); fire("mouseup", favorite);
        fire("mousedown", arrow); fire("mouseup", arrow);
        fire("mousedown", favorite); fire("mousemove", other); fire("mousemove", other); fire("mouseup", other);
        fire("mousemove", other);
        document.getElementById("log").textContent = lines.join("|");
    </script></body>"""
    page = template.replace("<!-- favorites -->", '<a class="favorite" id="fav" href="#favorite-0" onclick="return false">x</a>').replace("<!-- clock -->", "").replace("</body>", drive)
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "start.html")
        open(path, "w", encoding="utf-8").write(page)
        out = dump(path, folder)
    found = re.search(r'<pre id="log">([^<]*)<', out)
    return found.group(1).split("|") if found and found.group(1) else []


def manual_focus():
    # The Manual button takes focus, as the D-pad gives it, and its click replaces the entry.
    drive = """<pre id="log"></pre><script>
        var manual = document.getElementById("manual"), length = history.length;
        manual.focus();
        var focused = document.activeElement === manual;
        manual.click();
        document.getElementById("log").textContent = [focused, location.hash, history.length === length].join("|");
    </script></body>"""
    page = template.replace("<!-- favorites -->", "").replace("<!-- clock -->", "").replace("</body>", drive)
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "start.html")
        open(path, "w", encoding="utf-8").write(page)
        out = dump(path, folder)
    found = re.search(r'<pre id="log">([^<]*)<', out)
    return found.group(1) if found else ""


check(manual_focus() == "true|#manual|true", "the Manual button takes focus and its click replaces the entry")

prefix = "start page sound: "
check([line for line in sound_lines() if line.startswith(prefix)] == [prefix + text for text in [
    "down favorite", "up on", "down arrow", "up on", "down favorite", "off"]], "the page tells the shell each finger event")

if failures:
    sys.exit(1)
print("start-page-clock-test: ok")
