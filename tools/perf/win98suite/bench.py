#!/usr/bin/env python3
"""The Windows 98 suite in one command.

    bench.py list                          tests, their light/full variants, presets, builds
    bench.py run quick                     one run of a preset or tests on a build
    bench.py run full --bin base --rounds 3
    bench.py run superpi:light,dos:doom+quake
    bench.py compare quick                 builds interleaved (A B C A B C ...), then a
    bench.py compare full --builds base,integration,pgo --rounds 2   table against the first
    bench.py build perf/pgo --name pgo     worktree wt/<name> + Optimized build/<name>
    bench.py summary runs/<folder>         mean/min/max/cv of the runs in a folder

Presets (run.py PRESETS): quick (one short test per kind of load, ~2 min a run
unpaced: for checking a change while iterating), light (every benchmark, light
variant), full (every benchmark, full variant: for final numbers). Runs are
unpaced unless --mode paced: host speed is emulated time over wall time, which is
what an A/B of builds needs. The golden image is ../../../../../golden/win98-v1
unless --golden.
"""
import argparse
import datetime
import os
import subprocess
import sys

import run as runmod
import summarize
import w98

GOLDEN = os.path.join(w98.WORKSPACE, 'golden', 'win98-v1')
BUILD = os.path.join(w98.WORKSPACE, 'build')
REPO = os.path.join(w98.WORKSPACE, '86Box')

# Results where a bigger number is better; the rest (times) smaller is better.
HIGHER = ('fps', 'speed %', '3dm', 'sandra_', 'fr_', 'cb_', 'kpolys', 'mpixels', 'mbytes')
LOWER = ('_ms', 'wall s', '_seconds', 'rec_s')
# Host speed: wall time and 86Box's speed over a window. Unpaced, the guest's own
# scores are measured in emulated time, so they are not host speed: a difference
# there means the guest behaved differently, and is marked "changed".
HOST = ('wall s', 'speed %')

# Emulated seconds before a run is given up, by preset.
TIMEOUT = {'quick': 1200, 'light': 3000, 'full': 7200}


def builds():
    return sorted(d for d in os.listdir(BUILD)
                  if os.path.exists(os.path.join(BUILD, d, 'src', '86Box.app', 'Contents', 'MacOS', '86Box')))


def run_once(args, test, build, out):
    cmd = [sys.executable, os.path.join(w98.HERE, 'run.py'), args.golden, test, '--bin', build,
           '--mode', args.mode, '--out', out, '--mhz', str(args.mhz),
           '--timeout-s', str(args.timeout_s or TIMEOUT.get(test, 3600))]
    for o in args.opt:
        cmd += ['--opt', o]
    t = datetime.datetime.now()
    r = subprocess.run(cmd, capture_output=True, text=True)
    lines = r.stdout.strip().splitlines()
    status = next((l for l in lines if l.startswith(('OK', 'FAILED'))), 'FAILED (no status)')
    print(f'  {t:%H:%M:%S} {build:14} {status}', flush=True)
    if r.returncode != 0 and r.stderr.strip():
        print('    ' + r.stderr.strip().splitlines()[-1], flush=True)
    return r.returncode == 0


def out_dir(args, kind):
    return os.path.abspath(args.out or os.path.join(
        w98.HERE, 'runs', f'{kind}-{args.test.replace(",", "+").replace(":", "-")}-'
        + datetime.datetime.now().strftime('%Y%m%d-%H%M%S')))


def better_or_worse(k, d, cv, mode):
    if abs(d) < max(cv, 0.5):
        return ''
    higher = any(h in k for h in HIGHER) and not any(h in k for h in LOWER)
    if mode == 'unpaced' and not any(h in k for h in HOST):
        return 'changed'
    return 'better' if (d > 0) == higher else 'worse'


def table(out, names, mode):
    groups = summarize.summarize(summarize.load([os.path.join(out, d) for d in sorted(os.listdir(out))]))
    by = {g['build']: g for g in groups}
    have = [n for n in names if n in by]
    if not have:
        print('no results')
        return
    ref = by[have[0]]
    print()
    print('  ' + ' '.join([f'{"":40}'] + [f'{n[:12]:>12}' for n in have] + [f'{"vs " + have[0][:9]:>13}' for n in have[1:]]))
    print('  ' + ' '.join([f'{"runs ok":40}'] + [f'{str(by[n]["ok"]) + "/" + str(by[n]["runs"]):>12}' for n in have]))
    keys = list(ref['metrics'])
    for n in have[1:]:
        keys += [k for k in by[n]['metrics'] if k not in keys]
    for k in keys:
        cells, diffs = [], []
        for n in have:
            s = by[n]['metrics'].get(k)
            cells.append(f'{s["mean"]:12.2f}' if s else f'{"-":>12}')
        a = ref['metrics'].get(k)
        for n in have[1:]:
            b = by[n]['metrics'].get(k)
            if a and b and a['mean']:
                d = 100 * (b['mean'] - a['mean']) / a['mean']
                mark = better_or_worse(k, d, max(a['cv_pct'], b['cv_pct']), mode)
                diffs.append(f'{d:+7.2f}% {mark[:7]:7}')
            else:
                diffs.append(f'{"":>15}')
        print('  ' + ' '.join([f'{k[:40]:40}'] + cells + diffs))
    for n in have:
        for p in by[n]['failed']:
            print(f'  FAILED {n}: {p}')
    print(f'\n  runs: {out}')


def cmd_list(args):
    print('Tests and variants (run.py VARIANTS):')
    for t in runmod.ALL:
        v = runmod.VARIANTS.get(t, {})
        for name, opts in v.items():
            print(f'  {t + ":" + name:22} {" ".join(f"{k}={x}" for k, x in opts.items()) or "(its defaults)"}')
    print('  other tests: idle, explore, prep (see README)')
    print('\nPresets:')
    for p, d in runmod.PRESETS.items():
        print(f'  {p:8} {d["test"]}')
    print('\nBuilds (build/<name>):')
    for b in builds():
        print(f'  {b}')


def cmd_run(args):
    out = out_dir(args, 'run')
    os.makedirs(out, exist_ok=True)
    print(f'{args.test} on {args.bin}, {args.rounds} round(s), {args.mode} -> {out}')
    for n in range(args.rounds):
        run_once(args, args.test, args.bin, out)
    table(out, [os.path.basename(args.bin)], args.mode)


def cmd_compare(args):
    names = args.builds.split(',')
    missing = [b for b in names if b not in builds()]
    if missing:
        sys.exit(f'no build for {missing}: have {builds()} (bench.py build <ref> --name <name>)')
    out = out_dir(args, 'compare')
    os.makedirs(out, exist_ok=True)
    print(f'{args.test}: {", ".join(names)}, {args.rounds} round(s), {args.mode} -> {out}')
    for n in range(args.rounds):
        print(f' round {n + 1}')
        for b in names:
            run_once(args, args.test, b, out)
    table(out, names, args.mode)


def cmd_build(args):
    name = args.name or args.ref.split('/')[-1]
    wt = os.path.join(w98.WORKSPACE, 'wt', name)
    bd = os.path.join(BUILD, name)
    if not os.path.isdir(wt):
        ref = args.ref if subprocess.run(['git', '-C', REPO, 'rev-parse', '--verify', '-q', args.ref],
                                         capture_output=True).returncode == 0 else f'origin/{args.ref}'
        subprocess.run(['git', '-C', REPO, 'worktree', 'add', '--detach', wt, ref], check=True)
    brew = lambda f: subprocess.run(['brew', '--prefix', f], capture_output=True, text=True, check=True).stdout.strip()
    qt = brew('qt')
    subprocess.run(['cmake', '-S', wt, '-B', bd, '-G', 'Ninja', '-D', 'CMAKE_BUILD_TYPE=Optimized',
                    '-D', 'AUTOMATION=ON', '-D', 'QT=ON', '-D', 'USE_QT6=ON', '-D', 'LIBRASHADER=OFF',
                    '-D', 'DISCORD=OFF', '-D', f'Qt6_ROOT={qt}', '-D', f'Qt6LinguistTools_ROOT={qt}',
                    '-D', f'OpenAL_ROOT={brew("openal-soft")}', '-D', f'LIBSERIALPORT_ROOT={brew("libserialport")}',
                    '-D', f'LibArchive_ROOT={brew("libarchive")}', *args.cmake], check=True)
    subprocess.run(['cmake', '--build', bd], check=True)
    print(f'built {name}: {bd}/src/86Box.app ({subprocess.run(["git", "-C", wt, "log", "--oneline", "-1"], capture_output=True, text=True).stdout.strip()})')


def cmd_summary(args):
    sys.argv = ['summarize.py', *args.runs]
    summarize.main()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    sub.add_parser('list').set_defaults(fn=cmd_list)

    def common(p):
        p.add_argument('test', help='a preset (quick, light, full) or tests as run.py takes them')
        p.add_argument('--golden', default=GOLDEN)
        p.add_argument('--rounds', type=int, default=1)
        p.add_argument('--mode', default='unpaced', choices=['paced', 'unpaced'])
        p.add_argument('--mhz', type=int, default=450)
        p.add_argument('--timeout-s', type=int, default=None, help='emulated seconds; default by preset')
        p.add_argument('--opt', action='append', default=[], help='section.key=value for JOB.INI')
        p.add_argument('--out', default=None)

    p = sub.add_parser('run')
    common(p)
    p.add_argument('--bin', default='integration')
    p.set_defaults(fn=cmd_run)
    p = sub.add_parser('compare')
    common(p)
    p.add_argument('--builds', default='base,integration', help='build names, the first is the reference')
    p.set_defaults(fn=cmd_compare)
    p = sub.add_parser('build')
    p.add_argument('ref', help='branch, tag or commit (origin/<ref> when not local)')
    p.add_argument('--name', default=None, help='default: the last part of ref')
    p.add_argument('cmake', nargs='*', help='extra cmake -D options, after --')
    p.set_defaults(fn=cmd_build)
    p = sub.add_parser('summary')
    p.add_argument('runs', nargs='+')
    p.set_defaults(fn=cmd_summary)
    args = ap.parse_args()
    args.fn(args)


if __name__ == '__main__':
    main()
