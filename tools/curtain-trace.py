#!/usr/bin/env python3
# Reads a syslog with BISCOTTI_WEB_CURTAIN_TRACE lines and gives a verdict for every stall in the curtain
# show: "stall" (a main loop frame gap with the roll's offset not moving), "draw" (a gap with the
# offset moving, so the audio kept going while the frame took long) or "AX" (the offset stopped with
# the frames on time). Usage: curtain-trace.py syslog.txt [more.txt]; no file reads stdin.
import re
import sys

LINE = re.compile(r'ctrace (\w+)(.*)')
STUCK_MS = 100


def parse(lines):
    shows = []
    show = None
    for text in lines:
        match = LINE.search(text)
        if not match:
            continue
        kind, rest = match.group(1), match.group(2)
        if kind == 'start':
            show = {'rate': 48000, 'gaps': [], 'samples': [], 'ax': [], 'capped': 0, 'wraps': 0}
            rate = re.search(r'rate=(\d+)', rest)
            if rate:
                show['rate'] = int(rate.group(1))
            shows.append(show)
        elif show is None:
            continue
        elif kind == 'gap':
            fields = re.match(r'\s*(\d+) t=(-?\d+)', rest)
            if fields:
                show['gaps'].append((int(fields.group(2)), int(fields.group(1))))
        elif kind == 'v':
            for pair in re.findall(r'(-?\d+):(\d+)', rest):
                show['samples'].append((int(pair[0]), int(pair[1])))
        elif kind == 'wrap':
            show['wraps'] += 1
        elif kind == 'ax':
            fields = re.match(r'\s*(\d+) in (\d+) t=(-?\d+)', rest)
            if fields:
                show['ax'].append((int(fields.group(3)), int(fields.group(1)), int(fields.group(2))))
        elif kind == 'capped':
            show['capped'] += int(rest.split()[0])
    return shows


def nearest_ax(show, t):
    if not show['ax']:
        return 'no AX line'
    at, count, span = min(show['ax'], key=lambda row: abs(row[0] - t))
    return 'AX %d frames in %d ms (t=%d)' % (count, span, at)


def verdicts(show):
    out = []
    samples = show['samples']
    rate = show['rate']
    for end, ms in show['gaps']:
        start = end - ms
        before = [s for s in samples if s[0] <= start]
        after = [s for s in samples if s[0] >= end]
        if not before or not after:
            out.append((start, 'unknown', 'gap %d ms at t=%d, no offset sample on both sides (sampling was capped or the roll had no voice)' % (ms, end)))
            continue
        b, a = before[-1], after[0]
        span = a[0] - b[0]
        expected = span * rate / 1000.0
        moved = a[1] - b[1]
        if moved < 0:
            kind, how = 'draw', 'offset wrapped, so it moved'
        elif expected > 0 and moved < expected * 0.5:
            kind, how = 'stall', 'offset moved %d of about %d frames' % (moved, expected)
        else:
            kind, how = 'draw', 'offset moved %d of about %d frames' % (moved, expected)
        out.append((start, kind, 'gap %d ms ending t=%d: %s, %s' % (ms, end, how, nearest_ax(show, end))))
    index = 0
    while index < len(samples):
        stop = index
        while stop + 1 < len(samples) and samples[stop + 1][1] == samples[index][1]:
            stop += 1
        if samples[stop][0] - samples[index][0] >= STUCK_MS:
            first, last = samples[index][0], samples[stop][0]
            covered = any(first - 50 <= end and end - ms <= last + 50 for end, ms in show['gaps'])
            if not covered:
                out.append((first, 'AX', 'offset stuck at %d from t=%d to t=%d with frames on time, %s' % (samples[index][1], first, last, nearest_ax(show, first))))
        index = stop + 1
    return sorted(out)


def main(argv):
    if len(argv) > 1:
        lines = []
        for name in argv[1:]:
            with open(name, errors='replace') as handle:
                lines.extend(handle.read().splitlines())
    else:
        lines = sys.stdin.read().splitlines()
    shows = parse(lines)
    if not shows:
        print('no curtain show in the log (BISCOTTI_WEB_CURTAIN_TRACE=1, close the curtain with X, then hold X)')
        return 1
    for number, show in enumerate(shows, 1):
        found = verdicts(show)
        print('show %d: %d samples, %d wraps, %d gaps over 20 ms%s' % (number, len(show['samples']), show['wraps'], len(show['gaps']),
            ', %d lines capped, sampling has holes' % show['capped'] if show['capped'] else ''))
        for start, kind, text in found:
            print('  %-7s t=%-6d %s' % (kind, start, text))
        if not found:
            print('  no stalls')
        tally = {}
        for _, kind, _ in found:
            tally[kind] = tally.get(kind, 0) + 1
        print('  verdicts: ' + (', '.join('%s %d' % item for item in sorted(tally.items())) or 'none'))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
