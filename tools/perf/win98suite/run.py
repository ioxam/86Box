#!/usr/bin/env python3
"""One run of one test on the golden image.

    run.py <golden folder> <test> [--bin base|integration|<86Box>] [--mode paced|unpaced]
           [--opt q3.demo=four ...] [--out runs] [--tag name] [--mhz 450]

The run gets an APFS clone of the golden disk and NVRAM with C:\\BENCH\\JOB.INI
written in, boots with the window shown, and the guest runner does the rest and
powers off. Nothing is sent into the guest while it runs: the host only watches
(speed, a screenshot every 15 emulated s, 86Box's own recording of the sound
card's output) and reads C:\\BENCH\\RESULTS from the disk copy afterwards.

  paced    real time, as a user runs it: the speed trace shows whether the host
           keeps up (for the clock ladder).
  unpaced  held and stepped 1 emulated s at a time as fast as the host goes:
           emulated time over wall time is the host's headroom (for A/B builds).

Writes <out>/<run id>/run.json with the scores, each guest step in emulated
seconds, and speed over each test's begin..end window.
"""
import argparse
import datetime
import json
import os
import statistics
import sys
import time

import scores
import w98

# Deschutes multipliers on the P3B-F's 100 MHz bus, by MHz (cpu_table.c entries).
CLOCKS = {350: '3.5', 400: '4', 450: '4.5'}

# Named sets of tests run in one boot. quick: one short test per kind of load (x87
# integer/FPU, Glide/OpenGL game, Direct3D with software T&L), ~1.5 min a run
# unpaced, for checking a change while iterating; full: the long runs, for final
# numbers.
PRESETS = {
    'quick': {'test': 'superpi,q3,3dmark2000', 'settle_s': 10,
              'opts': {'superpi.digits': '256K', '3dmark2000.tests': 'cpu'}},
    'full': {'test': 'superpi,prime95,cinebench,q3,unreal,3dmark2000', 'settle_s': 20,
             'opts': {'superpi.digits': '1M', '3dmark2000.tests': 'all'}},
}


def watch(a, mode, timeout_ms):
    """Run until Windows powers off (86Box closes the socket) or the timeout.
    Returns (trace [(wall s, emulated ms, speed %)], ended by power-off?)."""
    trace = []
    t0 = time.time()
    if mode == 'paced':
        a.cmd('release')
    try:
        while True:
            if mode == 'paced':
                time.sleep(1.0)
                r = a.cmd('info')
                trace.append((time.time() - t0, r['ms'], r.get('speed_percent')))
            else:
                w = time.time()
                r = a.cmd('step 1000')
                dt = time.time() - w
                trace.append((time.time() - t0, r['ms'], round(100.0 / dt, 1) if dt > 0 else None))
            if r['ms'] >= timeout_ms:
                return trace, False
    except EOFError:
        return trace, True


def window_stats(trace, begin_ms, end_ms):
    """Speed over an emulated-time window: samples whose interval lies in it."""
    sp = [s for _, ms, s in trace if s is not None and begin_ms <= ms <= end_ms + 1000]
    if not sp:
        return None
    walls = [(w, ms) for w, ms, _ in trace if begin_ms <= ms <= end_ms + 1000]
    return {'samples': len(sp), 'min_speed_pct': min(sp), 'median_speed_pct': statistics.median(sp),
            'max_speed_pct': max(sp),
            'emulated_s': round((end_ms - begin_ms) / 1000, 1),
            'wall_s': round(walls[-1][0] - walls[0][0], 1) if len(walls) > 1 else None}


def guest_ms(clock, launched):
    """A guest clock reading ('YYYY-MM-DD HH:MM:SS.mmm', local time) in emulated ms.
    With time sync on, 86Box sets the guest clock from the host's at start-up and it
    then runs on emulated time, so its distance from the launch time is emulated
    time (to about a second: the clock is set at whole seconds)."""
    try:
        t = datetime.datetime.strptime(clock, '%Y-%m-%d %H:%M:%S.%f').timestamp()
    except ValueError:
        return None
    return round((t - launched) * 1000)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('golden')
    ap.add_argument('test', help='a test, tests separated by commas, or a preset: ' + ', '.join(PRESETS))
    ap.add_argument('--bin', default='integration')
    ap.add_argument('--mode', choices=['paced', 'unpaced'], default='paced')
    ap.add_argument('--opt', action='append', default=[], help='section.key=value for JOB.INI')
    ap.add_argument('--settle-s', type=int, default=None, help='default 20, or the preset\'s')
    ap.add_argument('--mhz', type=int, default=450, choices=sorted(CLOCKS))
    ap.add_argument('--timeout-s', type=int, default=1800, help='emulated seconds before giving up')
    ap.add_argument('--out', default=os.path.join(w98.HERE, 'runs'))
    ap.add_argument('--tag', default='')
    ap.add_argument('--keep-disk', action='store_true', help="keep the run's disk copy")
    ap.add_argument('--frame-ms', type=int, default=5000, help='emulated ms between recorded frames')
    args = ap.parse_args()
    # 86Box gets these paths as they are: relative ones would resolve against its own cwd.
    args.out, args.golden = os.path.abspath(args.out), os.path.abspath(args.golden)

    binary = w98.resolve_binary(args.bin)
    manifest = json.load(open(os.path.join(args.golden, 'manifest.json')))
    preset = PRESETS.get(args.test, {})
    name = args.test.replace(',', '+')
    tests = preset.get('test', args.test)
    opts = {**preset.get('opts', {}), **dict(o.split('=', 1) for o in args.opt)}
    if args.settle_s is None:
        args.settle_s = preset.get('settle_s', 20)
    stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
    tag = args.tag or (args.bin if os.sep not in args.bin else 'custom')
    run_id = f'{stamp}-{name}-{tag}-{args.mode}-{args.mhz}'
    d = os.path.join(args.out, run_id)
    os.makedirs(os.path.join(d, 'frames'))
    os.makedirs(os.path.join(d, 'audio'))

    w98.clone_vm(args.golden, d)
    w98.render_cfg(os.path.join(d, '86box.cfg'), cpu_speed=args.mhz * 1000000, cpu_multi=CLOCKS[args.mhz])
    img = w98.partition(os.path.join(d, 'hd1.vhd'))
    # The golden image holds the prep settings; the runner and tests come from this
    # checkout, so a new or fixed test needs no new golden image.
    w98.install_guest(img)
    w98.put_text(img, w98.job_ini(tests, settle_s=args.settle_s, options=opts), '::/BENCH/JOB.INI')

    print(f'{run_id}: booting with {binary}')
    proc, a, launched = w98.start_86box(binary, d, hold=True)
    for c in (f'audio start {d}/audio', f'record start {args.frame_ms} {d}/frames'):
        r = a.cmd(c)
        if not r.get('ok'):
            a.cmd('quit')
            sys.exit(f'86Box refused "{c}": {r.get("error")}')
    t = time.time()
    trace, powered_off = watch(a, args.mode, args.timeout_s * 1000)
    wall = time.time() - t
    if not powered_off:
        a.cmd(f'screenshot {d}/timeout.png')
        a.cmd('release')
        a.cmd('quit')
    a.close()
    proc.wait(timeout=60)

    res = os.path.join(d, 'results')
    got = w98.get_dir(img, '::/BENCH/RESULTS', res)
    result = w98.read_ini(os.path.join(res, 'RESULT.INI'))
    steps = w98.read_steps(os.path.join(res, 'STEPS.TXT'))
    for s in steps:
        s['emulated_ms'] = guest_ms(s['clock'], launched)

    # Scores only shown on screen: OCR of the frames in the guest's show windows.
    ocr_text, ocr_results = scores.read(d, steps)
    for k, v in ocr_results.items():
        result.setdefault(k, v)

    windows = {}
    begins = {}
    for s in steps:
        if s['event'] == 'begin':
            begins[s['detail']] = s['emulated_ms']
        elif s['event'] == 'end' and s['detail'] in begins and s['emulated_ms'] is not None:
            windows[s['detail']] = window_stats(trace, begins[s['detail']], s['emulated_ms'])

    run = {
        'id': run_id, 'test': args.test, 'tests': tests, 'mode': args.mode, 'mhz': args.mhz, 'options': opts,
        'ok': powered_off and got and not any(k.endswith('error') for k in result),
        'powered_off': powered_off, 'results_found': got,
        'result': result, 'windows': windows, 'ocr': ocr_text,
        'emulated_s': round(trace[-1][1] / 1000, 1) if trace else 0, 'wall_s': round(wall, 1),
        'build': w98.build_info(binary), 'golden': {'path': os.path.abspath(args.golden), 'sha256': manifest['sha256']},
        'guest': w98.guest_info(), 'host': w98.host_info(), 'launched': launched,
        'steps': steps, 'trace': trace,
    }
    with open(os.path.join(d, 'run.json'), 'w') as f:
        json.dump(run, f, indent=1)
    if not args.keep_disk:
        os.unlink(os.path.join(d, 'hd1.vhd'))

    print(f'{"OK" if run["ok"] else "FAILED"}  emulated {run["emulated_s"]} s in {run["wall_s"]} s wall')
    for k, v in result.items():
        print(f'  {k} = {v}')
    for name, w in windows.items():
        print(f'  window {name}: {w}')
    print(f'  {d}/run.json')
    sys.exit(0 if run['ok'] else 1)


if __name__ == '__main__':
    main()
