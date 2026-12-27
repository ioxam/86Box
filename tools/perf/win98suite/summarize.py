#!/usr/bin/env python3
"""Summarize run.py runs: per test/build/mode/clock, each numeric result and the
host speed over each test window, as mean, min, max and coefficient of variation.

    python3 summarize.py <folder>              # one run, or a folder of runs (bench.py makes one)
    python3 summarize.py --json <folder> ...   # the same as JSON
"""
import argparse
import json
import os
import statistics
import sys


def folders(paths):
    """A folder of runs stands for the runs in it."""
    out = []
    for p in paths:
        if os.path.isdir(p) and not os.path.exists(os.path.join(p, 'run.json')):
            out += [os.path.join(p, d) for d in sorted(os.listdir(p))]
        else:
            out.append(p)
    return out


def load(paths):
    runs = []
    for p in paths:
        f = os.path.join(p, 'run.json') if os.path.isdir(p) else p
        if not os.path.exists(f):
            continue
        with open(f) as fh:
            r = json.load(fh)
        r['_path'] = os.path.dirname(os.path.abspath(f))
        runs.append(r)
    return runs


def number(v):
    try:
        return float(v)
    except (TypeError, ValueError):
        return None


def stats(xs):
    m = statistics.fmean(xs)
    sd = statistics.stdev(xs) if len(xs) > 1 else 0.0
    return {'n': len(xs), 'mean': m, 'min': min(xs), 'max': max(xs), 'cv_pct': 100 * sd / m if m else 0.0}


def summarize(runs):
    groups = {}
    for r in runs:
        b = r.get('build') or {}
        parts = b.get('binary', '').split(os.sep)
        name = b.get('name') or (parts[parts.index('src') - 1] if 'src' in parts else b.get('commit', '?'))
        key = (r['test'] + ('+softfloat' if r.get('fpu') == 'softfloat' else ''), name, r['mode'], r['mhz'])
        groups.setdefault(key, []).append(r)
    out = []
    for (test, build, mode, mhz), rs in sorted(groups.items()):
        ok = [r for r in rs if r.get('ok')]
        metrics = {}
        for r in ok:
            for k, v in r['result'].items():
                x = number(v)
                if x is not None:
                    metrics.setdefault(k, []).append(x)
            for name, w in r.get('windows', {}).items():
                if w is None:  # too short for a speed sample (a 1 s idle)
                    continue
                if w.get('median_speed_pct') is not None:
                    metrics.setdefault(f'{name} median speed %', []).append(w['median_speed_pct'])
                if w.get('wall_s'):
                    metrics.setdefault(f'{name} wall s', []).append(w['wall_s'])
                if w.get('speed_pct'):
                    metrics.setdefault(f'{name} speed %', []).append(w['speed_pct'])
            metrics.setdefault('run wall s', []).append(r['wall_s'])
        out.append({'test': test, 'build': build, 'mode': mode, 'mhz': mhz,
                    'runs': len(rs), 'ok': len(ok), 'failed': [r['_path'] for r in rs if not r.get('ok')],
                    'metrics': {k: stats(v) for k, v in metrics.items()}})
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('runs', nargs='+')
    ap.add_argument('--json', action='store_true')
    args = ap.parse_args()
    out = summarize(load(folders(args.runs)))
    if not out:
        sys.exit(f'no run.json in {" ".join(args.runs)}')
    if args.json:
        json.dump(out, sys.stdout, indent=1)
        return
    for g in out:
        print(f"{g['test']}  {g['build']}  {g['mode']}  {g['mhz']} MHz  ({g['ok']}/{g['runs']} ok)")
        for k, s in g['metrics'].items():
            print(f"  {k:32} {s['mean']:12.3f}  min {s['min']:10.3f}  max {s['max']:10.3f}  cv {s['cv_pct']:5.2f}%")
        for p in g['failed']:
            print(f'  FAILED {p}')


if __name__ == '__main__':
    main()
