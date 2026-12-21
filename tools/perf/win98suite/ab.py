#!/usr/bin/env python3
"""Compare two 86Box builds on the Windows 98 suite: runs a test or preset on A and
B in turn (A B A B ...), then prints each result and window speed for both with B's
difference from A. The quick preset takes about a minute per run unpaced.

    python3 ab.py <golden> [--a base] [--b integration] [--test quick] [--rounds 2]

Runs go to runs/ab-<time>/; summarize.py works on them too.
"""
import argparse
import datetime
import os
import subprocess
import sys

import summarize
import w98

# Results where a bigger number is better; for the rest (times) smaller is better.
HIGHER = ('fps', 'speed %')
# Host speed: wall time and 86Box's speed over a window. Unpaced, the guest's own
# scores are not host speed (the guest sees emulated time; Quake III's fps even drops
# when the host runs ahead of the Voodoo threads): a difference there means the guest
# behaved differently, so it is marked "changed", not better or worse.
HOST = ('wall s', 'speed %')


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('golden')
    ap.add_argument('--a', default='base')
    ap.add_argument('--b', default='integration')
    ap.add_argument('--test', default='quick')
    ap.add_argument('--rounds', type=int, default=2)
    ap.add_argument('--mode', default='unpaced', choices=['paced', 'unpaced'])
    ap.add_argument('--opt', action='append', default=[])
    ap.add_argument('--out', default=None)
    args = ap.parse_args()
    out = os.path.abspath(args.out or os.path.join(
        w98.HERE, 'runs', 'ab-' + datetime.datetime.now().strftime('%Y%m%d-%H%M%S')))
    os.makedirs(out, exist_ok=True)

    for n in range(args.rounds):
        for b in (args.a, args.b):
            cmd = [sys.executable, os.path.join(w98.HERE, 'run.py'), args.golden, args.test,
                   '--bin', b, '--mode', args.mode, '--out', out]
            for o in args.opt:
                cmd += ['--opt', o]
            r = subprocess.run(cmd, capture_output=True, text=True)
            first = (r.stdout.strip().splitlines() or ['?'])[-1]
            status = 'OK' if r.returncode == 0 else 'FAILED'
            print(f'round {n + 1} {b}: {status}  {first}', flush=True)

    groups = summarize.summarize(summarize.load([os.path.join(out, d) for d in sorted(os.listdir(out))]))
    by_build = {g['build']: g for g in groups}
    ga, gb = by_build.get(os.path.basename(args.a)), by_build.get(os.path.basename(args.b))
    if not ga or not gb:
        sys.exit(f'missing results for a build: have {list(by_build)}')
    print(f'\n{args.test} {args.mode}: A={args.a} ({ga["ok"]}/{ga["runs"]} ok)  B={args.b} ({gb["ok"]}/{gb["runs"]} ok)')
    print(f'  {"":34} {"A":>11} {"B":>11} {"B vs A":>8}  {"cv A":>6} {"cv B":>6}')
    for k, sa in ga['metrics'].items():
        sb = gb['metrics'].get(k)
        if not sb:
            continue
        d = 100 * (sb['mean'] - sa['mean']) / sa['mean'] if sa['mean'] else 0.0
        better = d > 0 if any(h in k for h in HIGHER) else d < 0
        if abs(d) < max(sa['cv_pct'], sb['cv_pct'], 0.5):
            mark = ''
        elif args.mode == 'unpaced' and not any(h in k for h in HOST):
            mark = ' changed'
        else:
            mark = ' better' if better else ' worse'
        print(f'  {k:34} {sa["mean"]:11.3f} {sb["mean"]:11.3f} {d:+7.2f}%  {sa["cv_pct"]:5.2f}% {sb["cv_pct"]:5.2f}%{mark}')
    print(f'  runs: {out}')


if __name__ == '__main__':
    main()
