#!/usr/bin/env python3
"""cycles.py <name> ...: macOS: what each test cost the CPU thread in the runs of profile-mac.sh, counted, not sampled
Prints millions of cycles per second of guest time and instructions per cycle; compare builds by the first."""
import glob
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '../hosts'))
from sort_samples import CPU, windows


def the_run(folder):
    """The run.json of a profile-mac.sh run."""
    found = glob.glob(f'{folder}/run/*/run.json')
    return json.load(open(found[0])) if found else sys.exit(f'no run in {folder}')


def counted(folder, run):
    """{test: (cycles, instructions)} of the CPU thread, all kinds of cores together."""
    samples = json.load(open(f'{folder}/count.json'))
    thread = next(k for _, threads in samples for k in threads if k.endswith(':' + CPU))
    series = [(t, sum(c[1] for c in x[thread]), sum(c[0] for c in x[thread])) for t, x in samples if thread in x]

    def at(t):
        for a, b in zip(series, series[1:]):
            if a[0] <= t <= b[0]:
                part = (t - a[0]) / (b[0] - a[0])
                return [a[i] + part * (b[i] - a[i]) for i in (1, 2)]
        raise SystemExit(f'{folder}: the counts do not cover the whole run')
    out = {}
    for test, (begin, end, _) in windows(run).items():
        first, last = at(run['released'] + begin), at(run['released'] + end)
        out[test] = (last[0] - first[0], last[1] - first[1])
    return out


if __name__ == '__main__':
    if len(sys.argv) < 2 or sys.argv[1][:1] == '-':
        sys.exit(__doc__)
    import config
    for name in sys.argv[1:]:
        folder = f'{config.PERF_RUNS}/profile/{name}'
        run = the_run(folder)
        tests = windows(run)
        print(f'{name:20}', ', '.join(f'{test} {cycles / 1e6 / tests[test][2]:.0f} (IPC {instructions / cycles:.2f})'
                                      for test, (cycles, instructions) in counted(folder, run).items()))
