#!/usr/bin/env python3
"""win98-linux.py [--disk <name>] [--mode unpaced|paced] <build>[:softfloat] ...: Windows 98 and DOS runs on the second computer

Runs the builds (build-linux.sh) one after another on a disk made by win98-linux-disk.py, brings the results back and reads
them here, into $PERF_RUNS/linux/<run>/run.json. unpaced = as fast as the host can; paced = normal speed.
--runner <script> starts another script there in place of guest-run.py, --env NAME=value sets something for 86Box."""
import argparse
import datetime
import json
import os
import shlex
import subprocess
import sys
import time

# The guest's clock readings and the start of its clock are compared: both computers must use the same time zone.
os.environ['TZ'] = 'UTC'
time.tzset()
import config
sys.path.insert(0, os.path.join(config.HOSTS, '../win98suite'))
import dos
import run
import scores
import w98

SHOWN = ('fps', 'cb_raytracing', '3dm_score', '3dm_cpu_speed', 'error')


def fetch(command, *receiver):
    """The output of a command there is the input of one here."""
    source = subprocess.Popen(['ssh', '-n', '-o', 'BatchMode=yes', config.PERF_LINUX, f'cd {config.PERF_LINUX_DIR} && {command}'],
                              stdout=subprocess.PIPE)
    subprocess.run(receiver, stdin=source.stdout, stderr=subprocess.DEVNULL, check=True)
    if source.wait():
        raise RuntimeError(f'failed on the second computer: {command}')


def one(build, fpu, args):
    name = '-'.join([f'{datetime.datetime.now():%Y%m%d-%H%M%S}', args.disk, build, fpu, args.mode])
    here, there = f'{config.PERF_RUNS}/linux/{name}', f'runs/{name}'
    os.makedirs(here)
    settings = ' '.join(shlex.quote(e) for e in ['TZ=UTC', 'QT_QPA_PLATFORM=xcb', 'ALSOFT_DRIVERS=null', *args.env])
    r = config.linux(
        f'export BENCH_ROMS=$HOME/{config.PERF_LINUX_ROMS} && mkdir -p {there}/frames && '
        f'cp -r --sparse=always disks/{args.disk}/nvr disks/{args.disk}/hd1.vhd {there}/ && '
        f'cp disks/{args.disk}/86box-{fpu}.cfg {there}/86box.cfg && '
        f'env {settings} timeout 900 xvfb-run -a -s "-screen 0 1280x1024x24" taskset -c {config.PERF_LINUX_CPUS} '
        f'python3 tools/{args.runner} {build} {there} {args.mode} 2>&1', capture_output=True, text=True)
    if r.returncode:
        log = config.linux(f'tail -5 {there}/86box.log; rm -f {there}/hd1.vhd', capture_output=True, text=True).stdout
        print(name, 'FAILED', r.stdout[-600:], r.stderr[-300:], log, flush=True)
        return False

    # The disk after the run = the prepared disk (we have the same one here) + the blocks that changed.
    disk = f'{here}/hd1.vhd'
    subprocess.run(['cp', '-c', f'{config.PERF_WORK}/disks/{args.disk}/hd1.vhd', disk], check=True)
    fetch(f'python3 tools/hosts/diskblocks.py send {there}/hd1.vhd disks/{args.disk}/hd1.vhd',
          sys.executable, f'{config.HOSTS}/diskblocks.py', 'recv', disk)
    fetch(f'tar -C {there} --exclude hd1.vhd --exclude nvr -cf - .', 'tar', '-C', here, '-xf', '-')
    config.linux(f'rm -f {there}/hd1.vhd')

    host = json.load(open(f'{here}/host.json'))
    trace = [tuple(x) for x in host['trace']]
    image, results = w98.partition(disk), f'{here}/results'
    got = w98.get_dir(image, '::/BENCH/RESULTS', results)
    result, steps = w98.read_ini(f'{results}/RESULT.INI'), w98.read_steps(f'{results}/STEPS.TXT')
    if w98.get_dir(image, '::/BENCH/DOSRES', results):
        files = {f.upper(): open(f'{results}/{f}', encoding='cp437', errors='replace').read()
                 for f in os.listdir(results) if f.upper().endswith('.TXT')}
        steps = dos.steps(files.get('DOSTIME.TXT', '')) + steps
        result.update(dos.results(files))
    os.unlink(disk)
    for s in steps:
        s['emulated_ms'] = run.guest_ms(s['clock'], host['epoch'])
    for k, v in [*scores.parse_files(results).items(), *scores.read(here, steps)[1].items()]:
        result.setdefault(k, v)
    windows, begin = {}, {}
    for s in steps:
        if s['event'] == 'begin':
            begin[s['detail']] = s['emulated_ms']
        elif s['event'] == 'end' and s['detail'] in begin:
            windows[s['detail']] = run.window_stats(trace, begin[s['detail']], s['emulated_ms'])
    ok = bool(host['powered_off'] and got and not any(k.endswith('error') for k in result))
    json.dump({'id': name, 'build': build, 'fpu': fpu, 'mode': args.mode, 'ok': ok, 'windows': windows, 'result': result,
               'wall_s': host['wall'], 'released': host['released'], 'steps': steps, 'trace': trace},
              open(f'{here}/run.json', 'w'), indent=1)
    print(name, 'OK' if ok else 'FAILED', r.stdout.strip().splitlines()[-1])
    print('  speed %:', {k: v and v['speed_pct'] for k, v in windows.items()})
    print('  scores (guest time):', {k: v for k, v in result.items() if any(s in k for s in SHOWN)}, flush=True)
    return ok


p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
p.add_argument('--disk', default='games')
p.add_argument('--mode', choices=['unpaced', 'paced'], default='unpaced')
p.add_argument('--runner', default='hosts/guest-run.py', help='relative to tools/perf')
p.add_argument('--env', action='append', default=[])
p.add_argument('builds', nargs='+')
a = p.parse_args()
subprocess.run(['bash', '-c', '. "$0/load.sh" && send_tools', config.HOSTS], check=True)
good = [one(*(b.split(':') if ':' in b else (b, 'default')), a) for b in a.builds]
sys.exit(not all(good))
