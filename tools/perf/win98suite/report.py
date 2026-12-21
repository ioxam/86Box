#!/usr/bin/env python3
"""Data files for a results report, from bench.py compare folders.

    python3 report.py <out dir> <label>[@<ref>]=<compare folder>[,<folder>...] ...
                      --builds base,softfloat,... [--ref base]

Each <label> is one comparison (say full, fpu-softfloat); @<ref> gives it its own
reference build (one without runs of --ref's). For each, every
build's mean over its runs: per test window the wall time, the emulated time
and 86Box's speed over it (emulated over wall), and the guest's scores. The
host-speed gain of a build is the reference's wall time over the build's,
minus one; the guest's scores, measured in emulated time, should not move
(a change there means the guest ran differently).

Writes windows.json, scores.json and builds.json, each {rows, meta}, meta
holding this script and its inputs, so a report can show where its numbers
came from.
"""
import argparse
import json
import os
import re
import subprocess
import sys

import summarize

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
WORKSPACE = os.path.normpath(os.path.join(REPO, '..', '..'))


def commit(build, measured):
    """The commit a build's runs were made from (run.json build.commit), with its
    subject; else its worktree's (wt/<name>, or wt/<name> for a PGO build
    <name>-pgo, <name>-pgofull, ...) for a build without runs."""
    wt = os.path.join(WORKSPACE, 'wt', re.sub(r'-pgo\w*$', '', build))
    rev = measured.get(build, 'HEAD')
    r = subprocess.run(['git', '-C', wt, 'log', '-1', '--format=%h %s', rev], capture_output=True, text=True)
    return r.stdout.strip() if r.returncode == 0 else rev


def load(dirs):
    paths = [os.path.join(d, x) for d in dirs for x in sorted(os.listdir(d))
             if os.path.isfile(os.path.join(d, x, 'run.json'))]
    by = {}
    for g in summarize.summarize(summarize.load(paths)):
        by.setdefault(g['build'], g)
    return by, paths


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('out')
    ap.add_argument('sets', nargs='+', help='<label>[@<ref>]=<folder>[,<folder>...]')
    ap.add_argument('--builds', required=True)
    ap.add_argument('--ref', default=None, help='reference build (default: the first)')
    ap.add_argument('--what', action='append', default=[], metavar='BUILD=TEXT',
                    help='what a build changes, for builds.json')
    args = ap.parse_args()
    builds = args.builds.split(',')
    default_ref = args.ref or builds[0]
    windows, scores, inputs, measured = [], [], [], {}
    for spec in args.sets:
        label, folders = spec.split('=', 1)
        label, _, ref = label.partition('@')
        ref = ref or default_ref
        by, paths = load([os.path.abspath(f) for f in folders.split(',')])
        inputs += [os.path.relpath(p, HERE) for p in paths]
        for p in paths:
            built = json.load(open(os.path.join(p, 'run.json'))).get('build') or {}
            if built.get('name') and built.get('commit'):
                measured.setdefault(built['name'], built['commit'])
        if ref not in by:
            sys.exit(f'{label}: no runs of {ref}')
        base = by[ref]['metrics']
        names = [k[:-len(' wall s')] for k in base if k.endswith(' wall s')]
        for b in builds:
            if b not in by:
                continue
            m = by[b]['metrics']
            for w in names:
                wall = m.get(f'{w} wall s')
                if not wall:
                    continue
                speed = m.get(f'{w} speed %')
                windows.append({
                    'set': label, 'ref': ref, 'build': b, 'window': w,
                    'runs': wall['n'],
                    'wall_s': round(wall['mean'], 2),
                    'wall_cv_pct': round(wall['cv_pct'], 2),
                    'speed_pct': round(speed['mean'], 1) if speed else None,
                    'gain_pct': round(100 * (base[f'{w} wall s']['mean'] / wall['mean'] - 1), 1),
                })
            for k, s in m.items():
                if k.endswith((' wall s', ' speed %')):
                    continue
                r = base.get(k)
                scores.append({
                    'set': label, 'ref': ref, 'build': b, 'score': k, 'runs': s['n'],
                    'mean': round(s['mean'], 3), 'cv_pct': round(s['cv_pct'], 2),
                    'vs_ref_pct': round(100 * (s['mean'] / r['mean'] - 1), 2) if r and r['mean'] else None,
                })
    what = dict(w.split('=', 1) for w in args.what)
    rows_b = [{'build': b, 'commit': commit(b, measured), 'what': what.get(b, ''), 'reference': b == default_ref} for b in builds]
    code = open(os.path.abspath(__file__)).read()
    meta = [{'label': 'report.py', 'value': code, 'type': 'code', 'lang': 'python'},
            {'label': 'Command', 'value': ' '.join(['python3', 'report.py'] + sys.argv[1:])},
            {'label': 'Runs', 'value': '\n'.join(inputs)}]
    os.makedirs(args.out, exist_ok=True)
    for name, rows in (('windows', windows), ('scores', scores), ('builds', rows_b)):
        with open(os.path.join(args.out, f'{name}.json'), 'w') as f:
            json.dump({'rows': rows, 'meta': meta}, f, indent=1)
    print(f'{len(windows)} window rows, {len(scores)} score rows -> {args.out}')


if __name__ == '__main__':
    main()
