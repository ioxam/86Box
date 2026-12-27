#!/usr/bin/env python3
"""dos-cpus.py <mac|linux> [--cpus all|<name,...>] [--mode default|softfloat] [--parallel <n>] <build> [<build> ...]

Starts DOS on one CPU of every group 86Box has, with each build, and checks that the guest sees exactly the same with all of them:
x87 errors in the ordinary case, Doom, Quake, their results and the emulated time they took, then x87 errors while the interrupt
is masked, and a hard reset out of a stuck one. The guest is stepped, so its clock doesn't depend on the host.
Prints OK or LOOK for each CPU; the exit code is 1 if there is something to look at. mode softfloat: the exact x87.
Needs make-disks.py once. The files of each run are in $PERF_RUNS/doscpus/<machine>-<time>/<cpu>-<build>/."""
import argparse
import datetime
import json
import os
import re
import socket
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, '../hosts'), os.path.join(HERE, '../win98suite')]

# cpu (cpu_family in 86box.cfg): board, disk, what it has. "mmx": the MMX cases too. "old": no PCI graphics and no usable IDE
# in its BIOS, so ISA VGA, the XTIDE ROM and one IDE channel. 86Box is asked for the highest clock it
# has for the family and takes a lower one if the board doesn't allow it; the clock used is printed.
CPUS = {
    'i386dx': ('acc386', '386', 'old'),
    'i486dx2': ('vli486sv2g', 'notsc', 'old'),
    'am5x86': ('vli486sv2g', 'notsc', 'old'),
    'cx5x86': ('atc1762', 'notsc', 'old'),       # on the vli486sv2g it often misses our commands over COM1, in every build
    'cx486dx2': ('atc1762', 'notsc', 'old'),
    'pentium_p5': ('p5mp3', 'tsc', 'old'),
    'pentium_p54c': ('p55t2p4', 'tsc', ''),
    'pentium_p55c': ('p55t2p4', 'tsc', 'mmx'),
    'k5_ssa5': ('p55t2p4', 'tsc', ''),
    'k5_5k86': ('p55t2p4', 'tsc', ''),
    'winchip': ('p55t2p4', 'tsc', 'mmx'),
    'winchip2': ('p55t2p4', 'tsc', 'mmx'),
    'k6_m6': ('p55t2p4', 'tsc', 'mmx'),
    'k6_2': ('p55t2p4', 'tsc', 'mmx'),
    'k6_2p': ('p55t2p4', 'tsc', 'mmx'),
    'cx6x86': ('p55t2p4', 'notsc', ''),
    'cx6x86mx': ('p55t2p4', 'notsc', 'mmx'),
    'mii': ('5ax', 'notsc', 'mmx'),
    'pentiumpro': ('ap440fx', 'tsc', ''),
    'pentium2_klamath': ('p3bf', 'tsc', 'mmx'),
    'pentium2_deschutes': ('p3bf', 'tsc', 'mmx'),
    'celeron_mendocino': ('cubx', 'tsc', 'mmx'),
    'c3_samuel': ('cubx', 'tsc', 'mmx'),
}
# With empty CMOS memory a BIOS stops and asks for a key: F1, on this board Esc.
CONTINUE = {'ap440fx': '0x01'}
# This one insists on its setup: wait 10 s, F1, 3 s, F10, 0.5 s, Y, Enter ("write to CMOS and exit").
SETUP = {'acc386': [10000, '0x3b', 3000, '0x44', 500, '0x15', '0x1c']}
READY = 'FERR READY'                             # x87-errors.S waits for commands


def clock(family, table):
    """The last (highest) clock of a CPU family in 86Box's cpu_table.c: (Hz, multiplier)"""
    start = table.index(f'.internal_name = "{family}"')
    end = table.find('.internal_name', start + 20)
    speed, multiplier = re.findall(r'\.rspeed\s*=\s*(\d+),\s*\.multi\s*=\s*([\d./ ]+)', table[start:end if end > 0 else None])[-1]
    number, _, divisor = multiplier.partition('/')
    return speed, str(round(float(number) / float(divisor or 1), 4))


def settings(text, cpu, speed, multiplier):
    board, _, has = CPUS[cpu]
    old, is386 = 'old' in has, cpu.startswith('i386')
    text = re.sub(r'(?s)\[3dfx Voodoo3 3500 AGP\].*?\n\n', '', text)
    for key, value in {
            'machine': board, 'cpu_family': cpu, 'cpu_speed': speed, 'cpu_multi': multiplier,
            'fpu_type': '387' if is386 else 'internal', 'mem_size': '16384' if is386 else '32768',
            'gfxcard': 'vga' if old else 'voodoo3_3k_pci', 'hdc_1': 'xtide_at' if old else 'none',
            'sndcard': 'none', 'net_01_card': 'none', 'keyboard_type': 'keyboard_at', 'mouse_type': 'none'}.items():
        text, found = re.subn(rf'(?m)^{key} = .*$', f'{key} = {value}', text)
        assert found == 1, key
    if old:
        text = text.replace('hdd_01_ide_channel = 0:1', 'hdd_01_ide_channel = 0:0').replace(
            'cdrom_01_ide_channel = 0:0', 'cdrom_01_ide_channel = 0:1').replace(
            'cdrom_01_parameters = 1, atapi', 'cdrom_01_parameters = 0, none')
    # The guest's clock must not come from the host, or no two runs are the same.
    text = re.sub(r'(?m)^time_sync = .*\n', '', text).replace('[Machine]\n', '[Machine]\ntime_sync = disabled\n', 1)
    return text + '\n[Ports (COM & LPT)]\nserial1_enabled = 1\nserial1_device = automation\n'


class Guest:
    def __init__(self, box, folder):
        self.box, self.folder, self.read = box, folder, 0
        box.s.settimeout(60)

    def key(self, code):
        self.box.cmd(f'key down {code}')
        self.box.cmd(f'key up {code}')

    def wait(self, text, ms, step, nudge=None):
        """Runs until this text has come over COM1; returns all that came, '' if the text didn't. nudge: a key for BIOS questions."""
        got = ''
        for now in range(step, ms + step, step):
            self.box.cmd(f'step {step}')
            answer = self.box.cmd(f'serial read 1 {self.read}')
            self.read = answer.get('next', self.read)
            got += bytes.fromhex(answer.get('data', '')).decode('latin1')
            if text in got:
                return got
            if nudge and now > 8000 and now % 4000 == 0:
                self.key(nudge)
        return ''

    def send(self, command):
        self.box.cmd('serial write 1 ' + (command + '\n').encode().hex())

    def case(self, command):
        self.send(command)
        answer = self.wait('\r\n', 4000, 20).strip()
        if not answer:
            raise EOFError(f'no answer to {command}')
        return answer

    def screen(self):
        lines = self.box.cmd('text').get('chars', [])
        return [t for t in (bytes.fromhex(x).decode('cp437').replace('\xa0', ' ').rstrip() for x in lines) if t]


def one(build, cpu, args, disks, out):
    """One machine from power-on to the end; returns everything the guest showed."""
    board, disk, has = CPUS[cpu]
    folder = f'{out}/{cpu}-{build}'
    os.makedirs(f'{folder}/nvr')
    subprocess.run(['cp', '-c' if sys.platform == 'darwin' else '--sparse=always', f'{disks}/{disk}.vhd', f'{folder}/hd1.vhd'], check=True)
    binary = args.binary(build)
    source = w98.build_info(binary)['source']
    with open(f'{folder}/86box.cfg', 'w') as f:
        f.write(settings(open(f'{disks}/86box-{args.mode}.cfg').read(), cpu, *clock(cpu, open(f'{source}/src/cpu/cpu_table.c').read())))
    r = {'build': build, 'cpu': cpu, 'board': board, 'state': 'DOS did not start', 'cases': {}, 'masked': {}}
    begun = time.time()
    process, box, _ = w98.start_86box(binary, folder, hold=True, seed=1)
    guest, nudge = Guest(box, folder), CONTINUE.get(board, '0x3b')
    r['cpu_hz'] = box.cmd('info').get('cpu_hz')
    instructions = '0123456' if 'mmx' in has else '0126'
    try:
        for step in SETUP.get(board, []):
            box.cmd(f'step {step}') if isinstance(step, int) else (guest.key(step), box.cmd('step 60'))
        if not guest.wait(READY, 90000, 500, nudge):
            r['screen'] = guest.screen()
            raise EOFError('no DOS')
        r['boot_ms'] = box.cmd('status')['ms']
        box.cmd('step 1000')
        r['state'] = 'stuck at an x87 error'
        for case in [f'C{i}{warm}' for i in instructions for warm in ('0000', '0040')] + ['C70040', 'C80040', 'D70040', 'D80040']:
            r['cases'][case] = guest.case(case)
        r['state'] = 'games did not end'
        guest.send('Q')
        if not guest.wait(READY, 3000000, 250):
            raise EOFError('no end')
        r['end_ms'], r['screen'], r['state'] = box.cmd('status')['ms'], guest.screen(), 'stuck at a masked x87 error'
        box.cmd(f'screenshot {folder}/end.png')
        for case in [f'{c}{i}{warm}' for c in 'AEF' for i in instructions for warm in ('0000', '0040')]:
            r['masked'][case] = guest.case(case)
        # Interrupts off as well: only a write to port F0h ends it, or a reset.
        guest.send('B00000')
        box.cmd('step 500')
        box.cmd('iow 0xf0 1 0')
        r['masked']['B00000, port F0h'] = guest.wait('\r\n', 2000, 50).strip()
        guest.send('B00000')
        box.cmd('step 500')
        box.cmd('reset hard')
        r['state'] = 'done' if guest.wait(READY, 90000, 500, nudge) else 'not up again after the reset'
        box.cmd('quit')
        process.wait(timeout=20)
    except (EOFError, OSError, KeyError, socket.timeout, subprocess.TimeoutExpired) as e:
        r['error'] = repr(e)
        if r['state'] != 'done' and process.poll() is None:
            try:
                box.s.settimeout(5)
                box.cmd(f'screenshot {folder}/end.png')
            except (EOFError, OSError):
                pass
    finally:
        if process.poll() is None:
            process.kill()
            process.wait()
        os.unlink(f'{folder}/hd1.vhd')
    r['real_s'] = round(time.time() - begun, 1)
    json.dump(r, open(f'{folder}/result.json', 'w'), indent=1)
    return r


def differences(runs):
    """What is wrong with the runs of one CPU; [] if every build got to the end, answered everything and showed the same."""
    wrong = [f'{r["build"]}: {r["state"]}, {r.get("error")}' for r in runs if r['state'] != 'done']
    wrong += [f'{r["build"]}: writing to port F0h did not end the wait' for r in runs if r['masked'].get('B00000, port F0h') == '']
    wrong += [f'{r["build"]}: no Doom result' for r in runs if r['state'] == 'done' and not games(r)[0]]
    for r in runs[1:]:
        wrong += [f'{r["build"]}: other {k} than {runs[0]["build"]}' for k in ('cpu_hz', 'cases', 'boot_ms', 'end_ms', 'screen', 'masked')
                  if r.get(k) != runs[0].get(k)]
    return wrong


def games(r):
    text = '\n'.join(r.get('screen', []))
    doom, quake = re.search(r'timed \d+ gametics in (\d+) realtics', text), re.search(r'([\d.]+) fps', text)
    return doom and doom[1], quake and quake[1]


def here(args):
    """All of it on this computer."""
    global w98
    if sys.platform == 'darwin':
        import config
        import w98
        disks, args.binary = f'{config.PERF_WORK}/disks/doscpus', w98.resolve_binary
    else:
        work = os.path.abspath(os.path.join(HERE, '../..'))
        os.environ['BENCH_SOCKETS'] = f'{work}/sock'
        import w98
        w98.front_app = lambda: None             # macOS only
        disks, args.binary = f'{work}/disks/doscpus', lambda build: f'{work}/build/{build}/src/86Box'
    if not os.path.exists(f'{disks}/386.vhd'):
        sys.exit(f'no {disks}: make-disks.py makes it')
    cpus = list(CPUS) if args.cpus == 'all' else args.cpus.split(',')
    if unknown := set(cpus) - set(CPUS):
        sys.exit(f'unknown CPU {unknown}; known: {", ".join(CPUS)}')
    begun, bad = time.time(), 0
    with ThreadPoolExecutor(args.parallel) as pool:
        jobs = {cpu: [pool.submit(one, build, cpu, args, disks, args.out) for build in args.builds] for cpu in cpus}
        for cpu, runs in jobs.items():
            runs = [r.result() for r in runs]
            wrong, (doom, quake) = differences(runs), games(runs[0])
            bad += bool(wrong)
            print(f'{"LOOK" if wrong else "OK":4} {cpu:18} {runs[0]["board"]:10} {(runs[0].get("cpu_hz") or 0) / 1e6:4.0f} MHz  x87 errors {len(runs[0]["cases"])} + {len(runs[0]["masked"])} masked;'
                  f' Doom {doom} tics, Quake {quake} fps; ended at {runs[0].get("end_ms")} ms; took {[r["real_s"] for r in runs]} s', *wrong, sep='  ', flush=True)
    print(f'{args.mode}: {len(cpus)} CPUs, {bad} to look at, {time.time() - begun:.0f} s')
    return bad > 0


def there(args):
    """The same on the second computer; the results come back here."""
    import config
    subprocess.run(['bash', '-c', '. "$0/load.sh" && send_tools', config.HOSTS], check=True)
    name = f'runs/doscpus/{os.path.basename(args.out)}'
    r = config.linux(f'env BENCH_ROMS=$HOME/{config.PERF_LINUX_ROMS} QT_QPA_PLATFORM=xcb ALSOFT_DRIVERS=null '
                     f'xvfb-run -a -s "-screen 0 1280x1024x24" python3 tools/doscpus/dos-cpus.py here --out {name} --mode {args.mode} '
                     f'--cpus {args.cpus} --parallel {args.parallel} {" ".join(args.builds)}')
    os.makedirs(args.out)
    files = config.linux(f'tar -cf - -C {name} --exclude hd1.vhd .', stdout=subprocess.PIPE).stdout
    subprocess.run(['tar', '-xf', '-', '-C', args.out], input=files, check=True)
    return r.returncode


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('machine', choices=['mac', 'linux', 'here'], help='here: used on the second computer')
    p.add_argument('--cpus', default='all')
    p.add_argument('--mode', default='default', choices=['default', 'softfloat'])
    p.add_argument('--parallel', type=int, default=6, help='machines at a time')
    p.add_argument('--out', help=argparse.SUPPRESS)
    p.add_argument('builds', nargs='+')
    a = p.parse_args()
    if not a.out:
        import config
        a.out = f'{config.PERF_RUNS}/doscpus/{a.machine}-{datetime.datetime.now():%Y%m%d-%H%M%S}'
    a.out = os.path.abspath(a.out)
    sys.exit(there(a) if a.machine == 'linux' else here(a))
