#!/usr/bin/env python3
# Mac check of tools/curtain-trace.py: the verdicts on logs of the three stalls (from the C++ test's
# simulation), on hand-written lines, and on a log with no show.
import os
import subprocess
import sys

here = os.path.dirname(os.path.abspath(__file__))
tool = os.path.join(here, '..', 'tools', 'curtain-trace.py')
folder = sys.argv[1]
failures = 0


def verdict(path=None, text=None):
    result = subprocess.run([sys.executable, tool] + ([path] if path else []), input=text, capture_output=True, text=True)
    return result.returncode, result.stdout


def check(condition, what):
    global failures
    if not condition:
        print('failed: ' + what)
        failures += 1


for name, expected, others in (('stall', 'stall', ('AX', 'draw')), ('draw', 'draw', ('AX', 'stall')), ('ax', 'AX', ('stall', 'draw'))):
    code, out = verdict(os.path.join(folder, name + '.log'))
    print(out, end='')
    check(code == 0, name + ' exits 0')
    last = out.strip().splitlines()[-1]
    check(last == '  verdicts: %s 1' % expected, '%s gives one %s verdict, got: %s' % (name, expected, last))
    for other in others:
        check(other + ' ' not in last, '%s has no %s verdict' % (name, other))

code, out = verdict(text='nothing here\n')
check(code == 1 and 'no curtain show' in out, 'no show gives 1')

hand = '''ctrace start rate=32000 loop=2679
ctrace v 100:1000 117:1533 133:2066 150:2600 200:4200
ctrace gap 50 t=250 f=15.0
ctrace v 250:5000 267:5533
ctrace capped 7 t=317
ctrace ax 320 in 1000 t=400
ctrace end t=500
'''
code, out = verdict(text=hand)
check('draw' in out and '7 lines capped' in out, 'hand-written log gives draw and notes the cap: ' + out)

if failures:
    sys.exit(1)
print('curtain-trace-test.py: ok')
