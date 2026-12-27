#!/usr/bin/env python3
"""game-fps.py <reference build> <run.json> ...: real frames per second of the games in unpaced runs, and each build's gain

A game counts its frames against the guest's clock, which runs faster than ours in an unpaced run, so its own score is not
the host's speed. And the speed over a whole test includes loading and quitting. This takes the part each game times itself
(its own seconds, up to the end of its test) and multiplies its frames per second by 86Box's speed in just that part.
Reads runs of the suite's bench.py and of win98-linux.py."""
import collections
import json
import statistics
import sys

TIC_COUNT = 2134                                 # Doom's demo3
QUAKE_FRAMES = 969                               # Quake's demo1


def timed_parts(result, windows):
    """{game: (its fps, begin, end of the part it timed, in emulated seconds)}"""
    parts = {}
    cycles = [int(k[8:-8]) for k in result if k.startswith('unreal_c') and k.endswith('_seconds')]
    last = f'unreal_c{max(cycles)}' if cycles else ''
    for window, prefix in (('q3', 'q3'), ('unreal', last), ('halflife', 'halflife')):
        if window in windows and f'{prefix}_seconds' in result:
            end = windows[window][1] - 0.5       # the runner looks for the score every 0.25-0.5 s
            parts[window] = float(result[f'{prefix}_fps']), end - float(result[f'{prefix}_seconds']), end
    if 'dos_doom' in windows and 'dos_doom_fps' in result:
        fps, end = float(result['dos_doom_fps']), windows['dos_doom'][1] - 0.5
        parts['doom'] = fps, end - TIC_COUNT / fps, end
    if 'dos_quake' in windows and 'dos_quake_fps' in result:   # stays on for a while after its demo: counted from its start
        fps, begin = float(result['dos_quake_fps']), windows['dos_quake'][0] + 4
        parts['quake'] = fps, begin, begin + QUAKE_FRAMES / fps - 0.8
    return parts


def real_fps(path):
    run = json.load(open(path))
    build = run['build']                         # a name, or what the suite knows of it: .../<name>/src/86Box...
    if not isinstance(build, str):
        build = build['name'] or build['binary'].split('/src/')[0].split('/')[-1]
    trace = [(0.0, 0.0)] + [(wall, ms / 1000) for wall, ms, *_ in run['trace']]
    windows = {}
    for s in run['steps']:
        if s['event'] in ('begin', 'end') and s['emulated_ms'] is not None:
            windows.setdefault(s['detail'].split()[0], {})[s['event']] = s['emulated_ms'] / 1000
    windows = {k: (v['begin'], v['end']) for k, v in windows.items() if len(v) == 2}

    def wall_at(emulated):
        for (w0, e0), (w1, e1) in zip(trace, trace[1:]):
            if e0 <= emulated <= e1:
                return w0 + (w1 - w0) * (emulated - e0) / ((e1 - e0) or 1)
        return trace[-1][0]

    return build, {game: fps * (end - begin) / (wall_at(end) - wall_at(begin))
                   for game, (fps, begin, end) in timed_parts(run['result'], windows).items()}


if len(sys.argv) < 3:
    sys.exit(__doc__)
reference, table = sys.argv[1], collections.defaultdict(lambda: collections.defaultdict(list))
for path in sys.argv[2:]:
    build, games = real_fps(path)
    for game, fps in games.items():
        table[game][build].append(fps)
print(f'{"game":10}{"build":16}{"mean fps":>9}  gain   each run')
for game, builds in table.items():
    for build, fps in builds.items():
        mean = statistics.mean(fps)
        gain = f'{100 * (mean / statistics.mean(builds[reference]) - 1):+.1f}%' if reference in builds else '-'
        print(f'{game:10}{build:16}{mean:9.1f} {gain:>6}  {" ".join(f"{x:.1f}" for x in fps)}')
