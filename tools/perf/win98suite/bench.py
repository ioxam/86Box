#!/usr/bin/env python3
"""The Windows 98 suite in one command.

    bench.py list                          tests, their light/full variants, presets, builds
    bench.py run quick --bin new           one run of a preset or tests on a build
    bench.py run full --bin new --rounds 3
    bench.py run superpi:light,dos:doom+quake --bin new
    bench.py compare quick --builds old,new --rounds 2    builds in turn (A B A B ...), then a
                                           table against the first
    bench.py build <branch> --name new     worktree and Optimized build of that name
    bench.py pgo <name>                    profile-guided build <name>-pgo: instrumented build,
                                           training runs (full preset, then fpu on the
                                           softfloat FPU), merged profile, build
    bench.py summary <folder>              mean/min/max/cv of the runs in a folder
    bench.py report <compare folder> --builds old,new     Markdown tables

Presets (run.py PRESETS): quick (one short test per kind of load, ~2 min a run
unpaced: for checking a change while iterating), light (every benchmark, light
variant), full (every benchmark, full variant: for final numbers), fpu (the
FPU-heavy tests; with --softfloat, 86Box's softfloat FPU instead of the
recompiler's). Runs are
unpaced unless --mode paced: host speed is emulated time over wall time, which is
what an A/B of builds needs. Builds, the golden image and results are where
../hosts/config.sh says.
"""
import argparse
import datetime
import os
import subprocess
import sys

import run as runmod
import summarize
import w98

GOLDEN, BUILD, REPO = w98.GOLDEN, w98.BUILDS, w98.REPO

# Results where a bigger number is better; the rest (times) smaller is better.
HIGHER = ('fps', 'speed %', '3dm', 'sandra_', 'fr_', 'cb_', 'kpolys', 'mpixels', 'mbytes', 'winbench_')
LOWER = ('_ms', 'wall s', '_seconds', 'rec_s')
# Host speed: wall time and 86Box's speed over a window. Unpaced, the guest's own
# scores are measured in emulated time, so they are not host speed: a difference
# there means the guest behaved differently, and is marked "changed".
HOST = ('wall s', 'speed %')

# Emulated seconds before a run is given up, by preset.
TIMEOUT = {'quick': 1200, 'light': 3000, 'full': 7200, 'fpu': 4000}


def builds():
    return sorted(d for d in (os.listdir(BUILD) if os.path.isdir(BUILD) else [])
                  if os.path.exists(os.path.join(BUILD, d, 'src', '86Box.app', 'Contents', 'MacOS', '86Box')))


def need(names):
    """Stops if one of these is neither a build nor the path of an 86Box."""
    missing = [b for b in names if b not in builds() and not (os.sep in b and os.path.exists(b))]
    if missing:
        sys.exit(f'no build {", ".join(missing)} in {BUILD}; there: {", ".join(builds()) or "none"} (../hosts/build-mac.sh makes one)')


def run_once(args, test, build, out):
    cmd = [sys.executable, os.path.join(w98.HERE, 'run.py'), args.golden, test, '--bin', build,
           '--mode', args.mode, '--out', out, '--mhz', str(args.mhz),
           '--timeout-s', str(args.timeout_s or TIMEOUT.get(test, 3600))]
    for o in args.opt:
        cmd += ['--opt', o]
    if getattr(args, 'softfloat', False):
        cmd += ['--softfloat']
    t = datetime.datetime.now()
    r = subprocess.run(cmd, capture_output=True, text=True)
    lines = r.stdout.strip().splitlines()
    status = next((l for l in lines if l.startswith(('OK', 'FAILED'))), 'FAILED (no status)')
    print(f'  {t:%H:%M:%S} {build:14} {status}', *[l for l in lines if l.startswith('NOTE')], sep='\n    ', flush=True)
    if r.returncode != 0 and r.stderr.strip():
        print('    ' + r.stderr.strip().splitlines()[-1], flush=True)
    return r.returncode == 0


def out_dir(args, kind):
    return os.path.abspath(args.out or os.path.join(
        w98.RUNS, f'{kind}-{args.test.replace(",", "+").replace(":", "-")}-'
        + datetime.datetime.now().strftime('%Y%m%d-%H%M%S')))


def better_or_worse(k, d, cv, mode, runs):
    if runs < 2 or abs(d) < max(cv, 0.5):                   # one run has no spread to judge a difference by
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
                mark = better_or_worse(k, d, max(a['cv_pct'], b['cv_pct']), mode, min(a['n'], b['n']))
                diffs.append(f'{d:+7.2f}% {mark[:7]:7}')
            else:
                diffs.append(f'{"":>15}')
        print('  ' + ' '.join([f'{k[:40]:40}'] + cells + diffs))
    for n in have:
        for p in by[n]['failed']:
            print(f'  FAILED {n}: {p}')
    if len(have) > 1 and any(by[n]['ok'] < 2 for n in have):
        print('\n  One run of a build: no better or worse. Use --rounds 2 or more.')
    print(f'\n  runs: {out}')


def markdown(dirs, names):
    """Markdown tables for a report: per test window, wall time and the speedup over
    the first build (its wall time over each build's: host speed, what a user feels),
    then the guest's own scores."""
    paths = [os.path.join(d, x) for d in dirs for x in sorted(os.listdir(d))]
    groups = summarize.summarize(summarize.load(paths))
    by = {}
    for g in groups:
        by.setdefault(g['build'], g)
    have = [n for n in names if n in by]
    ref = by[have[0]]
    windows = [k[:-len(' wall s')] for k in ref['metrics'] if k.endswith(' wall s') and k != 'run wall s']
    counts = ', '.join(f"{n} {by[n]['ok']}/{by[n]['runs']}" for n in have)
    lines = [f'Runs: {counts} ok; mean of the runs, '
             f'cv = largest coefficient of variation.', '',
             '| Test window | ' + ' | '.join(f'{n} wall s' for n in have) + ' | ' +
             ' | '.join(f'{n} vs {have[0]}' for n in have[1:]) + ' | cv |',
             '|---|' + '---:|' * (2 * len(have) - 1) + '---:|']
    for w in windows + ['run']:
        k = f'{w} wall s'
        ss = [by[n]['metrics'].get(k) for n in have]
        if not ss[0]:
            continue
        cells = [f'{x["mean"]:.1f}' if x else '-' for x in ss]
        sp = [f'{100 * (ss[0]["mean"] / x["mean"] - 1):+.1f}%' if x else '-' for x in ss[1:]]
        cv = max(x['cv_pct'] for x in ss if x)
        lines.append(f'| {w} | ' + ' | '.join(cells) + ' | ' + ' | '.join(sp) + f' | {cv:.1f}% |')
    lines += ['', '| Guest score | ' + ' | '.join(have) + ' | cv |', '|---|' + '---:|' * len(have) + '---:|']
    for k in ref['metrics']:
        if k.endswith((' wall s', ' speed %')) or k.endswith('_ms') and not k.startswith(('superpi', 'p95_fft_sum', 'p95_ms')):
            continue
        ss = [by[n]['metrics'].get(k) for n in have]
        cells = [f'{x["mean"]:.2f}' if x else '-' for x in ss]
        cv = max(x['cv_pct'] for x in ss if x)
        lines.append(f'| {k} | ' + ' | '.join(cells) + f' | {cv:.1f}% |')
    return '\n'.join(lines)


def cmd_report(args):
    print(markdown([os.path.abspath(d) for d in args.dirs], args.builds.split(',')))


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
    print(f'\nBuilds ({BUILD}):')
    for b in builds() or ['none yet: ../hosts/build-mac.sh makes one']:
        print(f'  {b}')


def cmd_run(args):
    need([args.bin])
    out = out_dir(args, 'run')
    os.makedirs(out, exist_ok=True)
    print(f'{args.test} on {args.bin}, {args.rounds} round(s), {args.mode} -> {out}')
    for n in range(args.rounds):
        run_once(args, args.test, args.bin, out)
    table(out, [os.path.basename(args.bin)], args.mode)


def cmd_compare(args):
    names = args.builds.split(',')
    need(names)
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
    wt = os.path.join(w98.TREES, name)
    bd = os.path.join(BUILD, name)
    if not os.path.isdir(wt):
        ref = args.ref if subprocess.run(['git', '-C', REPO, 'rev-parse', '--verify', '-q', args.ref],
                                         capture_output=True).returncode == 0 else f'origin/{args.ref}'
        subprocess.run(['git', '-C', REPO, 'worktree', 'add', '--detach', wt, ref], check=True)
    configure_build(wt, bd, args.cmake)
    print(f'built {name}: {bd}/src/86Box.app ({subprocess.run(["git", "-C", wt, "log", "--oneline", "-1"], capture_output=True, text=True).stdout.strip()})')


def configure_build(src, bd, extra):
    brew = lambda f: subprocess.run(['brew', '--prefix', f], capture_output=True, text=True, check=True).stdout.strip()
    qt = brew('qt')
    subprocess.run(['cmake', '-S', src, '-B', bd, '-G', 'Ninja', '-D', 'CMAKE_BUILD_TYPE=Optimized',
                    '-D', 'AUTOMATION=ON', '-D', 'QT=ON', '-D', 'USE_QT6=ON', '-D', 'LIBRASHADER=OFF',
                    '-D', 'DISCORD=OFF', '-D', f'Qt6_ROOT={qt}', '-D', f'Qt6LinguistTools_ROOT={qt}',
                    '-D', f'OpenAL_ROOT={brew("openal-soft")}', '-D', f'LIBSERIALPORT_ROOT={brew("libserialport")}',
                    '-D', f'LibArchive_ROOT={brew("libarchive")}', *extra], check=True)
    subprocess.run(['cmake', '--build', bd], check=True)


def cmd_pgo(args):
    """Profile-guided build of an existing worktree wt/<name> (its CMake needs the
    PGO option of perf/pgo): build/<name>-pgogen instrumented, the training preset
    on it (each 86Box writes a raw profile), llvm-profdata merge, build/<name>-pgo."""
    src = os.path.join(w98.TREES, args.name)
    out = args.build or f'{args.name}-pgo'
    gen, use = os.path.join(BUILD, f'{args.name}-pgogen'), os.path.join(BUILD, out)
    prof = os.path.join(BUILD, f'{out}-profile')
    if 'set(PGO ' not in open(os.path.join(src, 'cmake', 'CompilerFlags.cmake')).read():
        sys.exit(f'{src} has no PGO option (perf/pgo)')
    configure_build(src, gen, ['-D', 'PGO=GENERATE'])
    os.makedirs(prof, exist_ok=True)
    for f in os.listdir(prof):
        os.unlink(os.path.join(prof, f))
    os.environ['LLVM_PROFILE_FILE'] = os.path.join(prof, '%p.profraw')
    print(f'training: {args.train}' + (f' and {args.train_softfloat} (softfloat)' if args.train_softfloat else '')
          + f' on {args.name}-pgogen ({args.rounds} round(s))')
    train_dir = os.path.join(w98.RUNS, f'pgo-train-{args.name}-' + datetime.datetime.now().strftime('%Y%m%d-%H%M%S'))
    os.makedirs(train_dir, exist_ok=True)
    args.mode, args.mhz, args.timeout_s, args.opt = 'unpaced', 450, None, []
    for _ in range(args.rounds):
        for spec, soft in [(args.train, False)] + ([(args.train_softfloat, True)] if args.train_softfloat else []):
            args.test, args.softfloat = spec, soft
            run_once(args, spec, f'{args.name}-pgogen', train_dir)
    del os.environ['LLVM_PROFILE_FILE']
    raws = [os.path.join(prof, f) for f in os.listdir(prof) if f.endswith('.profraw')]
    if not raws:
        sys.exit(f'no raw profiles in {prof}')
    data = os.path.join(prof, 'merged.profdata')
    subprocess.run(['xcrun', 'llvm-profdata', 'merge', '-o', data, *raws], check=True)
    configure_build(src, use, ['-D', f'PGO={data}'])
    print(f'built {out}: {use}/src/86Box.app (profile {data}, from {len(raws)} run(s) of {args.train})')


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
        p.add_argument('--softfloat', action='store_true', help="86Box's softfloat FPU")

    p = sub.add_parser('run')
    common(p)
    p.add_argument('--bin', required=True, help='name of a build, or the path of 86Box')
    p.set_defaults(fn=cmd_run)
    p = sub.add_parser('compare')
    common(p)
    p.add_argument('--builds', required=True, help='for example old,new; the first is the reference')
    p.set_defaults(fn=cmd_compare)
    p = sub.add_parser('build')
    p.add_argument('ref', help='branch, tag or commit (origin/<ref> when not local)')
    p.add_argument('--name', default=None, help='default: the last part of ref')
    p.add_argument('cmake', nargs='*', help='extra cmake -D options, after --')
    p.set_defaults(fn=cmd_build)
    p = sub.add_parser('pgo')
    p.add_argument('name', help='a worktree in $PERF_TREES that has the PGO option of branch perf/pgo')
    # Train on every benchmark and on the softfloat FPU: a profile from light alone
    # slowed softfloat by ~6% against no profile (its code went unprofiled).
    p.add_argument('--train', default='full', help='preset or tests to train on (default full)')
    p.add_argument('--build', default=None, help='name of the build made (default <name>-pgo)')
    p.add_argument('--train-softfloat', default='fpu',
                   help="a preset also trained on with the softfloat FPU, so its code is profiled too "
                        "(default fpu; '' for none)")
    p.add_argument('--golden', default=GOLDEN)
    p.add_argument('--rounds', type=int, default=1)
    p.set_defaults(fn=cmd_pgo)
    p = sub.add_parser('report')
    p.add_argument('dirs', nargs='+', help='run folders (compare-...)')
    p.add_argument('--builds', required=True, help='for example old,new; the first is the reference')
    p.set_defaults(fn=cmd_report)
    p = sub.add_parser('summary')
    p.add_argument('runs', nargs='+')
    p.set_defaults(fn=cmd_summary)
    args = ap.parse_args()
    args.fn(args)


if __name__ == '__main__':
    main()
