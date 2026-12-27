#!/usr/bin/env python3
"""sound-gaps.py <folder> [run.json]: the gaps in the sound that an 86Box with sound-gaps.patch played

<folder> is the SOUND_GAPS_DIR of that run. For every source of sound: how often it ran dry and for how long, blocks thrown away
because the queue was full, and the shortest time that was left before it would have run dry (an estimate by the clock). With the run.json of a win98suite run also the speed of
every test and the gaps inside it. A gap while the guest is silent is not heard: the column "with sound" tells."""
import collections
import json
import os
import statistics
import sys

if len(sys.argv) < 2 or sys.argv[1][:1] == '-':
    sys.exit(__doc__)
if not os.path.exists(f'{sys.argv[1]}/log.txt'):
    sys.exit(f'no log.txt in {sys.argv[1]}: was SOUND_GAPS_DIR set, and is sound-gaps.patch in the build?')
source = collections.defaultdict(lambda: {'gaps': [], 'lost': [], 'margin': [], 'loud': 0, 'rate': 0})
end = 0
for line in open(f'{sys.argv[1]}/log.txt'):
    w = line.split()
    end = float(w[0])
    s = source[int(w[2])]
    if w[1] == 'SOURCE':
        s['rate'] = int(w[4])
    elif w[1] == 'GAP':
        s['gaps'].append((float(w[0]), float(w[4])))
    elif w[1] == 'LOST':
        s['lost'].append(float(w[0]))
    elif w[1] == 'SECOND':
        s['margin'].append(float(w[4]))
        s['loud'] += int(w[10])
print(f'{"source":>6} {"rate":>6} {"seconds":>8} {"with sound":>10} {"gaps":>5} {"longest ms":>10} {"lost":>5} {"least ms left":>13} {"usual":>6}')
switching_off = 0                                           # then the last blocks of all sources come at once
for s in source.values():
    kept = [t for t in s['lost'] if t < end - 0.5]
    switching_off, s['lost'] = switching_off + len(s['lost']) - len(kept), kept
for n, s in sorted(source.items()):
    print(f'{n:6d} {s["rate"]:6d} {len(s["margin"]):8d} {s["loud"]:10d} {len(s["gaps"]):5d} {max([g for _, g in s["gaps"]], default=0):10.1f} '
          f'{len(s["lost"]):5d} {min(s["margin"], default=0):13.1f} {statistics.median(s["margin"] or [0]):6.1f}')
if switching_off:
    print(f'not counted: {switching_off} blocks lost in the last half second, while the machine switched off')
if len(sys.argv) > 2:
    run = json.load(open(sys.argv[2]))
    trace, window = run['trace'], collections.defaultdict(dict)
    heard = max(source.values(), key=lambda s: s['loud'])

    def wall(ms):
        """Seconds since the start of the run at an emulated millisecond."""
        w0 = m0 = 0
        for w, m, _ in trace:
            if m >= ms:
                return w0 + (w - w0) * (ms - m0) / max(1, m - m0)
            w0, m0 = w, m
        return trace[-1][0]
    for s in run['steps']:
        if s['event'] in ('begin', 'end') and s.get('emulated_ms') is not None:
            window[s['detail']][s['event']] = s['emulated_ms']
    print('\ngaps of the source that had sound most of the time, per test:')
    for name, w in window.items():
        if len(w) == 2:
            a, b = wall(w['begin']), wall(w['end'])
            gaps = [g for t, g in heard['gaps'] if a <= t - run.get('released', run['launched']) <= b]
            print(f'  {name:20s} {b - a:6.1f} s at {(w["end"] - w["begin"]) / (b - a) / 10:6.1f}% of normal speed: {len(gaps)} gaps, {sum(gaps):.0f} ms in all')
