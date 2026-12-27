#!/usr/bin/env python3
"""One run of one test on the golden image.

    run.py <golden folder> <test> --bin <build or path of 86Box> [--mode paced|unpaced]
           [--opt q3.demo=four ...] [--out <folder>] [--tag name] [--mhz 450]

The run gets an APFS clone of the golden disk and NVRAM with C:\\BENCH\\JOB.INI
written in, boots with the window shown, and the guest runner does the rest and
powers off. Nothing is sent into the guest while it runs: the host only watches
(speed, a screenshot every 15 emulated s, 86Box's own recording of the sound
card's output) and reads C:\\BENCH\\RESULTS from the disk copy afterwards.

  paced    real time, as a user runs it: the speed trace shows whether the host
           keeps up (for the clock ladder).
  unpaced  fast forward, as fast as the host goes: emulated time over wall time
           is the host's headroom (for A/B builds).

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

import dos
import scores
import w98

# Pentium II Deschutes on the P3B-F's 100 MHz bus: MHz -> multiplier. 86Box has 350, 400 and 450.
# 500 and up need a build with such entries added to that CPU in cpu_table.c.
CLOCKS = {m: f'{m / 100:g}' for m in range(350, 1201, 50)}

# Each test's light and full variants ("<test>:light", "<test>:full"): the options
# they set. light keeps the kind of load and drops repetition, for iterating; full
# is the whole benchmark, for final numbers. A test given without a variant runs
# with its own defaults (mostly the full benchmark).
VARIANTS = {
    'superpi': {'light': {'superpi.digits': '256K'}, 'full': {'superpi.digits': '1M'}},
    # Prime95's benchmark: x87 FFTs, then trial factoring. light stops after the
    # 512K..1024K FFTs (~1/8 of the time); full runs it all. The benchmark times the
    # FFTs and checks nothing: check is Prime95's torture test, 1024K FFTs with known
    # results (~20 emulated min). The default FPU fails it at once, for want of precision.
    'prime95': {'light': {'prime95.last': '1024K FFT length'}, 'full': {}, 'check': {'prime95.torture': '1'}},
    'cinebench': {'light': {'cinebench.tests': 'raytracing'},
                  'full': {'cinebench.tests': 'raytracing,shading_c4d'}},
    'q3': {'light': {}, 'full': {}},
    'unreal': {'light': {'unreal.cycles': '1'}, 'full': {'unreal.cycles': '2'}},
    '3dmark99': {'light': {'3dmark99.tests': 'cpu'}, 'full': {'3dmark99.tests': 'all'}},
    '3dmark2000': {'light': {'3dmark2000.tests': 'cpu'}, 'full': {'3dmark2000.tests': 'all'}},
    'finalreality': {'light': {'finalreality.tests': 'robots,city'}, 'full': {'finalreality.tests': 'all'}},
    'sandra': {'light': {'sandra.modules': 'CPUBench,CPUMMBench'},
               'full': {'sandra.modules': 'CPUBench,CPUMMBench,MemBench,DriveBench'}},
    # WinBench 99's Graphics WinMarks: Windows GDI drawing through the Voodoo3's 2D
    # engine, which nothing else covers. CPUmark 99 (~6 emulated min) and FPU
    # WinMark repeat what the CPU and FPU tests measure; Disk WinMark measures the
    # host's file cache.
    'winbench': {'light': {'winbench.tests': 'business'}, 'full': {'winbench.tests': 'business,highend'}},
    # AIDA64's stability test: CPU, FPU, caches and memory loaded at once for a fixed
    # guest time, checked by AIDA64. No score: compare the speed over its window.
    'aida64': {'light': {'aida64.seconds': '60'}, 'full': {'aida64.seconds': '300'}},
    # Half-Life's software renderer: 3D drawn by the CPU.
    'halflife': {'light': {}, 'full': {}},
    # 7-Zip's LZMA benchmark: integer work and memory, no FPU or graphics.
    '7zip': {'light': {'7zip.dict': '18'}, 'full': {'7zip.dict': '21'}},
    # Video in Media Player and an MP3 in Winamp. No score: compare the speed.
    'media': {'light': {}, 'full': {'media.mp3_s': '60'}},
    # Real DOS before Windows (dos.py).
    'dos': {'light': {'dos.tests': 'doom,quake'},
            'full': {'dos.tests': 'doom,doommin,quake,quake640,pcpbench,pcpbench640,chris,chris640'}},
}
ALL = ['dos', 'superpi', 'prime95', 'cinebench', 'q3', 'unreal', '3dmark99', '3dmark2000', 'finalreality', 'sandra',
       'winbench', 'aida64', 'halflife', '7zip', 'media']

# Named sets of tests run in one boot.
#   cpu    integer/MMX/raytracing only, ~1 min a run, for CPU work
#   quick  one short test per kind of load: DOS games (real mode/DPMI), x87
#          integer/FPU, Glide/OpenGL game, Direct3D with software T&L; ~2 min a
#          run unpaced, for checking a change while iterating
#   light  every benchmark, light variant
#   full   every benchmark, full variant, for final numbers
PRESETS = {
    # The FPU-heavy tests, for the softfloat FPU (--softfloat) and FPU work.
    'fpu': {'test': 'dos:light,superpi:full,prime95:full,cinebench:full,q3,3dmark99:light,3dmark2000:light',
            'settle_s': 10},
    'quick': {'test': 'dos:light,superpi:light,prime95:light,q3,3dmark2000:light', 'settle_s': 10},
    # CPU work only, ~1 min a run unpaced: integer DOS games (real mode/DPMI), Sandra's
    # integer and MMX modules, Cinebench raytracing (the clock ladder's load). No FPU-bound
    # or Voodoo-bound tests: for iterating on the recompiler and the emulation thread.
    'cpu': {'test': 'dos:light,sandra:light,cinebench:light', 'settle_s': 10},
    # FPU iteration (~2-3 min): x87 throughput (Super Pi, Sandra Whetstone and
    # FP multimedia, Cinebench) and Prime95's FFTs; prime95:check checks x87 accuracy
    'fpu-fast': {'test': 'superpi:light,prime95:light,sandra:light,cinebench:light', 'settle_s': 10},
    'light': {'test': ','.join(f'{t}:light' for t in ALL), 'settle_s': 10},
    'full': {'test': ','.join(f'{t}:full' for t in ALL), 'settle_s': 20},
}


def expand(spec):
    """'superpi:light,q3' -> ('superpi,q3', {'superpi.digits': '256K'}). dos:<a>+<b>
    names DOS tests directly."""
    tests, opts = [], {}
    for t in spec.split(','):
        name, _, variant = t.strip().partition(':')
        if name == 'dos' and variant and variant not in ('light', 'full'):
            opts['dos.tests'] = variant.replace('+', ',')
        elif variant:
            if variant not in VARIANTS.get(name, {}):
                sys.exit(f'{name} has no variant "{variant}"; it has: {", ".join(VARIANTS.get(name, {})) or "none"}')
            opts.update(VARIANTS[name][variant])
        tests.append(name)
    return ','.join(tests), opts


def without_demo(tests, opts, preset):
    """Half-Life needs a demo that everyone records on their own (README): without one a preset
    leaves the test out, and anything else stops. Returns the tests."""
    names = tests.split(',')
    if 'halflife' not in names or os.path.exists(w98.DEMO) or 'halflife.record' in opts or 'halflife.demo' in opts:
        return tests
    if not preset:
        sys.exit(f'halflife has no demo: record {w98.DEMO} first, see "Half-Life\'s demo" in the README')
    print('NOTE: halflife left out, it has no demo yet (see the README)')
    return ','.join(n for n in names if n != 'halflife')


def watch(a, mode, timeout_ms):
    """Run until Windows powers off (86Box closes the socket) or the timeout.
    Returns (trace [(wall s, emulated ms, speed %)], ended by power-off?, epoch).

    paced runs in real time; unpaced in fast forward (ff on), as fast as the host
    goes. Both are one release from held, so 86Box syncs the guest's RTC to the
    host clock once, at that moment, and from then on it runs on emulated time
    (86Box resyncs it whenever emulation resumes: stepping would keep it on wall
    time). epoch is the host time the guest's clock started from: a guest clock
    reading minus epoch is emulated time, to the RTC's whole second."""
    trace = []
    if mode == 'unpaced':
        a.cmd('ff on')
    t0 = time.time()
    r = a.cmd('release')
    epoch = float(int(time.time())) - r.get('ms', 0) / 1000  # nvr_time_sync uses whole seconds
    last = (0.0, r.get('ms', 0))
    try:
        while True:
            time.sleep(0.25)
            r = a.cmd('info')
            w = time.time() - t0
            dw, dms = w - last[0], r['ms'] - last[1]
            trace.append((w, r['ms'], round(dms / dw / 10, 1) if dw > 0 else None))
            last = (w, r['ms'])
            if r['ms'] >= timeout_ms:
                return trace, False, epoch
    except EOFError:
        return trace, True, epoch


def wall_at(trace, ms):
    """Wall seconds at an emulated ms, interpolated in the trace."""
    prev = (0.0, 0)
    for w, m, _ in trace:
        if m >= ms:
            return prev[0] if m == prev[1] else prev[0] + (w - prev[0]) * (ms - prev[1]) / (m - prev[1])
        prev = (w, m)
    return trace[-1][0] if trace else None


def window_stats(trace, begin_ms, end_ms):
    """Speed over an emulated-time window: the samples inside it, and its wall time
    interpolated at its ends."""
    sp = [s for _, ms, s in trace if s is not None and begin_ms <= ms <= end_ms + 500]
    if not sp or end_ms <= begin_ms:
        return None
    wall = wall_at(trace, end_ms) - wall_at(trace, begin_ms)
    return {'samples': len(sp), 'min_speed_pct': min(sp), 'median_speed_pct': statistics.median(sp),
            'max_speed_pct': max(sp),
            'emulated_s': round((end_ms - begin_ms) / 1000, 1),
            'wall_s': round(wall, 2),
            'speed_pct': round(100 * (end_ms - begin_ms) / 1000 / wall, 1) if wall > 0 else None}


def guest_ms(clock, epoch):
    """A guest clock reading ('YYYY-MM-DD HH:MM:SS.mmm', local time) in emulated ms:
    see watch() for epoch."""
    try:
        t = datetime.datetime.strptime(clock, '%Y-%m-%d %H:%M:%S.%f').timestamp()
    except ValueError:
        return None
    return round((t - epoch) * 1000)



def bg_wav(seconds=600, rate=44100):
    """A deterministic 16-bit stereo 44.1 kHz PCM WAV (chords, a bass line, a little noise)
    for [bgaudio] wav=1: the guest plays it while the tests run. Cached next to this file."""
    import math, random, struct, wave
    path = os.path.join(w98.HERE, '.bg.wav')
    if not os.path.exists(path):
        rnd, notes = random.Random(1), [220.0, 246.9, 261.6, 293.7, 329.6, 349.2, 392.0]
        with wave.open(path, 'wb') as w:
            w.setnchannels(2)
            w.setsampwidth(2)
            w.setframerate(rate)
            for sec in range(seconds):
                a, b = notes[sec % 7], notes[(sec * 3 + 2) % 7]
                frames = bytearray()
                for i in range(rate):
                    t = sec + i / rate
                    v = 0.3 * math.sin(2 * math.pi * a * t) + 0.2 * math.sin(2 * math.pi * b * 1.5 * t)
                    v += 0.2 * math.sin(2 * math.pi * a / 4 * t) + 0.03 * (rnd.random() - 0.5)
                    l, r = int(12000 * v), int(12000 * (v * 0.8 + 0.1 * math.sin(2 * math.pi * 3 * t)))
                    frames += struct.pack('<hh', l, r)
                w.writeframes(bytes(frames))
    return open(path, 'rb').read()

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('golden')
    ap.add_argument('test', help='a test or tests separated by commas, each as <test> or <test>:light|full, '
                    'or a preset: ' + ', '.join(PRESETS))
    ap.add_argument('--bin', required=True, help='name of a build, or the path of 86Box')
    ap.add_argument('--mode', choices=['paced', 'unpaced'], default='paced')
    ap.add_argument('--opt', action='append', default=[], help='section.key=value for JOB.INI')
    ap.add_argument('--settle-s', type=int, default=None, help='default 20, or the preset\'s')
    ap.add_argument('--mhz', type=int, default=450, choices=sorted(CLOCKS))
    ap.add_argument('--timeout-s', type=int, default=1800, help='emulated seconds before giving up')
    ap.add_argument('--out', default=w98.RUNS)
    ap.add_argument('--tag', default='')
    ap.add_argument('--keep-disk', action='store_true', help="keep the run's disk copy")
    ap.add_argument('--audio', action='store_true',
                    help='record the sound cards to WAV files in audio/ (diagnostics only; about 2 GB per hour)')
    ap.add_argument('--frame-ms', type=int, default=5000, help='emulated ms between recorded frames')
    ap.add_argument('--softfloat', action='store_true', help="86Box's softfloat FPU (fpu_softfloat = 1)")
    args = ap.parse_args()
    # 86Box gets these paths as they are: relative ones would resolve against its own cwd.
    args.out, args.golden = os.path.abspath(args.out), os.path.abspath(args.golden)

    binary = w98.resolve_binary(args.bin)
    manifest = json.load(open(os.path.join(args.golden, 'manifest.json')))
    preset = PRESETS.get(args.test, {})
    name = args.test.replace(',', '+').replace(':', '-')
    tests, variant_opts = expand(preset.get('test', args.test))
    opts = {**variant_opts, **dict(o.split('=', 1) for o in args.opt)}
    tests = without_demo(tests, opts, bool(preset))
    if args.settle_s is None:
        args.settle_s = preset.get('settle_s', 20)
    stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
    tag = args.tag or (args.bin if os.sep not in args.bin else 'custom')
    run_id = f'{stamp}-{name}-{tag}-{args.mode}-{args.mhz}' + ('-softfloat' if args.softfloat else '')
    d = os.path.join(args.out, run_id)
    os.makedirs(os.path.join(d, 'frames'))
    if args.audio:
        os.makedirs(os.path.join(d, 'audio'))

    w98.clone_vm(args.golden, d)
    w98.render_cfg(os.path.join(d, '86box.cfg'), cpu_speed=args.mhz * 1000000, cpu_multi=CLOCKS[args.mhz],
                   softfloat=args.softfloat)
    img = w98.partition(os.path.join(d, 'hd1.vhd'))
    # The golden image holds the prep settings; the runner and tests come from this
    # checkout, so a new or fixed test needs no new golden image.
    w98.install_guest(img)
    # dos:<test>+<test> (or dos, for [dos] tests) runs in real DOS before Windows
    # starts, whatever its place in the list; the guest runner gets the rest.
    guest_tests, dos_tests = [], []
    for t in tests.split(','):
        if t == 'dos':
            dos_tests += opts.get('dos.tests', 'doom,quake').split(',')
        else:
            guest_tests.append(t)
    if dos_tests:
        dos.prepare(img, dos_tests)
    if not guest_tests:
        guest_tests, opts = ['idle'], {**opts, 'idle.seconds': '1'}
    if opts.get('bgaudio.wav') == '1':
        w98.put_bytes(img, bg_wav(), '::/BENCH/BG.WAV')
    w98.put_text(img, w98.job_ini(','.join(guest_tests), settle_s=args.settle_s, options=opts), '::/BENCH/JOB.INI')

    print(f'{run_id}: booting with {binary}')
    proc, a, launched = w98.start_86box(binary, d, hold=True)
    # 86Box quietly picks another CPU when none matches the configured speed and
    # multiplier (a build without the overclocked entries): check what it runs.
    hz = a.cmd('info').get('cpu_hz')
    if hz != args.mhz * 1000000:
        a.cmd('quit')
        sys.exit(f'{binary} runs the CPU at {hz} Hz, not {args.mhz} MHz: this build lacks that clock')
    for c in ([f'audio start {d}/audio'] if args.audio else []) + [f'record start {args.frame_ms} {d}/frames']:
        r = a.cmd(c)
        if not r.get('ok'):
            a.cmd('quit')
            sys.exit(f'86Box refused "{c}": {r.get("error")}')
    t = time.time()
    trace, powered_off, epoch = watch(a, args.mode, args.timeout_s * 1000)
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
    if dos_tests:
        got_dos = w98.get_dir(img, '::/BENCH/DOSRES', res)
        files = {f.upper(): open(os.path.join(res, f), encoding='cp437', errors='replace').read()
                 for f in os.listdir(res) if f.upper().endswith('.TXT')} if got_dos else {}
        steps = dos.steps(files.get('DOSTIME.TXT', '')) + steps
        result.update(dos.results(files))
        if not got_dos:
            result['dos_error'] = 'no C:\\BENCH\\DOSRES'
    for s in steps:
        s['emulated_ms'] = guest_ms(s['clock'], epoch)

    # Reports the tests copied into RESULTS, parsed on the host.
    for k, v in scores.parse_files(res).items():
        result.setdefault(k, v)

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
        'fpu': 'softfloat' if args.softfloat else 'dynarec',
        'ok': powered_off and got and not any(k.endswith('error') for k in result),
        'powered_off': powered_off, 'results_found': got,
        'result': result, 'windows': windows, 'ocr': ocr_text,
        'emulated_s': round(trace[-1][1] / 1000, 1) if trace else 0, 'wall_s': round(wall, 1),
        'build': w98.build_info(binary), 'golden': {'path': os.path.abspath(args.golden), 'sha256': manifest['sha256']},
        'guest': w98.guest_info(), 'host': w98.host_info(), 'launched': launched, 'released': t,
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
