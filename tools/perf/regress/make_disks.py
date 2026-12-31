#!/usr/bin/env python3
"""make_disks.py make [<disk> ...]          makes the disks here in disks/, from copies of the prepared ones (needs mtools)
make_disks.py diff <host> [<disk> ...]   writes what differs from a disk that the other host has (reads 16 GB a disk, only here)
make_disks.py send <host> [<disk> ...]   brings scripts, CMOS files and those differences there and puts the disks together
make_disks.py send <host> scripts        only guest.py and what it needs, after a change here

dos, emm: DOS with the games, a menu that asks the host over COM1; emm loads EMM386. The others: Windows 98 with the tests of
programs.py. In config.ini a host has "reference <disk> = <disk here> <disk there>" for what it already has. The disks hold games
and a Half-Life demo with a hash of its owner's CD key: they are never published."""
import os
import re
import shutil
import subprocess
import sys

import configparser
import programs

HERE = os.path.dirname(os.path.abspath(__file__))
C = configparser.RawConfigParser()
C.read(f'{HERE}/config.ini')
A = C['all']
os.environ['BENCH_WINDOW'] = '0,0'
MARKS, GAMES = r'C:\dosbench\MARKS', r'C:\G'
MENU = [                                         # name, folder, commands
    ('DOOMBENCH', MARKS + r'\DOOMS', 'doom -config max.cfg -timedemo demo3 -nosound'),
    ('DOOMOPL', MARKS + r'\DOOMS', 'doom -config opl.cfg'),
    ('QTIME', MARKS + r'\QUAKES', 'if exist ID1\\QCONSOLE.LOG del ID1\\QCONSOLE.LOG\nquake -nosound -nocdaudio -condebug +timedemo demo1 +exec bench0.cfg\n'
                                  'C:\\WINDOWS\\COMMAND\\FIND "fps" ID1\\QCONSOLE.LOG'),
    ('KEEN4', GAMES + r'\KEEN4', 'KEEN4E'),
    ('DUKE2', GAMES + r'\DUKE3D', 'copy C:\\G\\M2.CFG DUKE3D.CFG\nDUKE3D /ns /nm /dDEMO1.DMO'),
    ('DUKE0', GAMES + r'\DUKE3D', 'copy C:\\G\\M0.CFG DUKE3D.CFG\nDUKE3D /ns /nm /dDEMO1.DMO'),
    *[(f'HER{n}', GAMES + r'\HR_PC', f'HERETIC -nosound -nomouse -nojoy -timedemo demo{n}') for n in (1, 2, 3)],
    ('BSTONE', GAMES + r'\BSTONE', 'BS_AOG'),
]


def clone(source, name):
    path = f'{HERE}/disks/{name}'
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if os.path.exists(path):
        os.unlink(path)
    subprocess.run(['cp', '-c' if sys.platform == 'darwin' else '--sparse=always', source, path], check=True)
    os.chmod(path, 0o644)
    return path


def make_dos(w98, name):
    image = w98.partition(clone(A['dosdisk'], f'{name}.vhd'))
    w98.mtools('mcopy', image, '-s', '-o', A['bstone'], '::/G/')
    menu = ['@echo off', 'SET BLASTER=A220 I5 D1 H5 P330 E620 T6', ':top']
    for i, (n, folder, commands) in enumerate(MENU):
        menu += [f'C:\\MARK ?{n}', 'if errorlevel 2 goto e', f'if errorlevel 1 goto r{i}', f'goto n{i}', f':r{i}', f'cd {folder}',
                 f'C:\\MARK begin {n}', commands, f'C:\\MARK end {n}', f':n{i}']
    w98.put_text(image, '\n'.join(menu + ['goto top', ':e']) + '\n', '::/AUTOEXEC.BAT')
    if name == 'emm':
        w98.put_text(image, 'DEVICE=C:\\WINDOWS\\HIMEM.SYS\nDEVICE=C:\\WINDOWS\\EMM386.EXE RAM\nDOS=HIGH,UMB\nFILES=30\n', '::/CONFIG.SYS')


def make_windows(run):
    """In a process of its own: the suite reads the card's settings when it is imported"""
    r = programs.RUNS[run]
    golden = r.get('golden', 'win98-v2')
    if 'golden' in r:
        os.environ['BENCH_TEMPLATE'] = A['templates'] + '/' + {'win98-voodoo1': 'v1', 'win98-voodoo2': 'v2', 'win98-voodoo2sli': 'sli'}[golden] + '.template'
    sys.path.insert(0, A['suite'])
    import run as suite
    import w98
    folder = f'{HERE}/disks/{r["disk"]}'
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)
    clone(f'{A["golden"]}/{golden}/hd1.vhd', f'{r["disk"]}/hd1.vhd')
    shutil.copytree(f'{A["golden"]}/{golden}/nvr', folder + '/nvr')
    image = w98.partition(folder + '/hd1.vhd')
    w98.install_guest(image)
    tests, options = suite.expand(r['tests'])
    options.update(r.get('options', {}))
    if options.get('bgaudio.wav') == '1':
        w98.put_bytes(image, suite.bg_wav(), '::/BENCH/BG.WAV')
    w98.put_text(image, w98.job_ini(tests, settle_s=20, options=options), '::/BENCH/JOB.INI')
    for soft in (False, True):
        path = f'{folder}/86box-{"softfloat" if soft else "default"}.cfg'
        w98.render_cfg(path, softfloat=soft)
        text = open(path).read()                 # no network: nothing here uses it, and the build of 20 December has a fault in it on the Mac
        text = re.sub(r'(?m)^(uuid = .*\n)', '', text)
        if 'golden' not in r:                    # the Voodoo guests keep theirs: without it Windows sets up hardware and waits for a click
            text = re.sub(r'(?m)^net_01_card = .*$', 'net_01_card = none', text)
        with open(path, 'w') as f:
            f.write(text)
    print(r['disk'], tests, options)


def windows_disks():
    return {r['disk']: k for k, r in programs.RUNS.items() if r['kind'] == 'w98'}


def inside(disk):
    return f'{disk}.vhd' if disk in ('dos', 'emm') else f'{disk}/hd1.vhd'


def reference(host, disk):
    kind = 'dos' if disk in ('dos', 'emm') else programs.RUNS[windows_disks()[disk]].get('golden', 'win98')
    return C[host][f'reference {kind}'].split()


def diff(host, disks):
    """tmp/<host>-<disk>.blocks and the checksum of the whole disk"""
    for d in disks:
        path = f'{HERE}/tmp/{host}-{d}.blocks'
        with open(path + '.new', 'wb') as f:
            subprocess.run([sys.executable, f'{HERE}/diskblocks.py', 'send', f'{HERE}/disks/{inside(d)}', reference(host, d)[0]], stdout=f, check=True)
        total = subprocess.run(['shasum', f'{HERE}/disks/{inside(d)}'], capture_output=True, text=True, check=True).stdout.split()[0]
        with open(f'{HERE}/tmp/{host}-{d}.sum', 'w') as f:
            f.write(total)
        os.replace(path + '.new', path)
        print(host, d, os.path.getsize(path) >> 20, 'MB differ', flush=True)


def send(host, disks):
    h = C[host]
    windows = host == 'win'
    unix = '/d/' + h['work'][3:] if windows else h['work']
    ssh = ['ssh', '-o', 'BatchMode=yes', '-o', 'LogLevel=ERROR', h['ssh']]
    tar = r'D:\msys64\usr\bin\tar.exe' if windows else 'tar'
    if windows:
        subprocess.run([h['run'].split()[0], f'mkdir -p {unix}/disks'], check=True)
    else:
        subprocess.run([*ssh, '-n', f'mkdir -p {unix}/disks'], check=True)

    def files(names, folder='.'):
        p = subprocess.Popen(['tar', '-C', f'{HERE}/{folder}', '--no-xattrs', '-cf', '-', *names], stdout=subprocess.PIPE, env={**os.environ, 'COPYFILE_DISABLE': '1'})
        subprocess.run([*ssh, f'{tar} -C {unix}/{folder} -xf -'], stdin=p.stdout, check=True)
    files(['guest.py', 'base.cfg', 'nvr', 'diskblocks.py'])
    for d in disks:
        inner = inside(d)
        if d not in ('dos', 'emm'):
            files([f'{d}/{x}' for x in ('nvr', '86box-default.cfg', '86box-softfloat.cfg')], 'disks')
        python = r'D:\msys64\ucrt64\bin\python.exe' if windows else 'python3'
        copy = f'cp --sparse=always {reference(host, d)[1]} {unix}/disks/{inner} && chmod 644 {unix}/disks/{inner}'
        subprocess.run([h['run'].split()[0], copy] if windows else [*ssh, '-n', copy], check=True)
        check = 'import hashlib,sys;print(hashlib.file_digest(open(sys.argv[1],chr(114)+chr(98)),chr(115)+chr(104)+chr(97)+chr(49)).hexdigest())'
        with open(f'{HERE}/tmp/{host}-{d}.blocks', 'rb') as f:
            subprocess.run([*ssh, f'{python} {h["work"]}/diskblocks.py recv {h["work"]}/disks/{inner}'], stdin=f, check=True)
        there = subprocess.run([*ssh, '-n', f'{python} -c "{check}" {h["work"]}/disks/{inner}'], capture_output=True, text=True).stdout.strip()
        if there != open(f'{HERE}/tmp/{host}-{d}.sum').read():      # then the two references are not the same disk
            sys.exit(f'{d}: the disk there is not the one here')
        print(host, d, 'sent', flush=True)


if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == 'make':
        for d in sys.argv[2:] or ['dos', 'emm', *windows_disks()]:
            if d in ('dos', 'emm'):
                sys.path.insert(0, A['suite'])
                import w98
                make_dos(w98, d)
                print(d, 'made')
            else:
                subprocess.run([sys.executable, __file__, 'one', windows_disks()[d]], check=True)
    elif len(sys.argv) == 3 and sys.argv[1] == 'one':
        make_windows(sys.argv[2])
    elif len(sys.argv) > 2 and sys.argv[1] in ('diff', 'send'):
        host = sys.argv[2]
        used = {programs.RUNS[k].get('disk', 'dos') for s in ('quick', 'full', 'wide') for k in programs.chosen(s, host) if programs.RUNS[k]['kind'] != 'basic'}
        (send if sys.argv[1] == 'send' else diff)(host, [] if sys.argv[3:] == ['scripts'] else sys.argv[3:] or sorted(used))
    else:
        sys.exit(__doc__)
