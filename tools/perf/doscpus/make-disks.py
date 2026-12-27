#!/usr/bin/env python3
"""make-disks.py [--send]: makes the three DOS disks for dos-cpus.py from the golden Windows 98 image; --send: sends them to the second computer

Each is a copy of $PERF_GOLDEN that starts x87-errors, runs Doom and Quake, prints their results and starts x87-errors again;
Windows never starts. tsc: the usual one; notsc: for CPUs without a time stamp counter; 386: the same without Quake."""
import os
import shutil
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, '../hosts'), os.path.join(HERE, '../win98suite')]
import config
os.environ['BENCH_WINDOW'] = '0,0'
import dos
import w98

GAMES = ['doom', 'quake']
RESULTS = r'C:\BENCH\DOSRES'


def assemble(out, *options):
    """A .COM file is the bare code of the object file, which must not need a linker."""
    subprocess.run(['clang', '-target', 'i386-unknown-none-elf', '-m16', '-x', 'assembler-with-cpp', '-c', *options,
                    f'{HERE}/x87-errors.S', '-o', out], check=True)
    elf = open(out, 'rb').read()
    os.unlink(out)
    table, = struct.unpack_from('<I', elf, 32)
    number, names = struct.unpack_from('<HH', elf, 48)
    sections = [struct.unpack_from('<10I', elf, table + 40 * i) for i in range(number)]
    named = {elf[sections[names][4] + s[0]:].split(b'\0')[0].decode(): s for s in sections}
    if any(n.startswith('.rel') for n in named):
        sys.exit('x87-errors.S needs relocations')
    return elf[named['.text'][4]:named['.text'][4] + named['.text'][5]]


def games(names):
    """The suite's batch file without its pauses and clock readings, which depend on real time."""
    return ''.join(line for line in dos.bat(names).splitlines(True) if 'choice.exe' not in line and 'RTCTIME' not in line)


def make(golden, folder):
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)
    for disk, tsc, names in (('tsc', True, GAMES), ('notsc', False, GAMES), ('386', False, GAMES[:1])):
        vhd = f'{folder}/{disk}.vhd'
        subprocess.run(['cp', '-c', f'{golden}/hd1.vhd', vhd], check=True)
        os.chmod(vhd, 0o644)
        image = w98.partition(vhd)
        dos.prepare(image, names)                # boots to DOS instead of Windows, Quake's settings
        w98.put_bytes(image, assemble(f'{folder}/x87.o', *(['-DTSC'] if tsc else [])), '::/FERR.COM')
        w98.put_text(image, games(names), '::/BENCH/DOSBENCH.BAT')
        find = r'C:\WINDOWS\COMMAND\FIND.EXE'
        w98.put_text(image, '\n'.join([
            '@echo off', r'C:\FERR.COM', r'call C:\BENCH\DOSBENCH.BAT', 'cls',
            rf'{find} "timed" {RESULTS}\DOOM.TXT', *([rf'{find} "frames" {RESULTS}\QUAKE.TXT'] if len(names) > 1 else []),
            r'C:\FERR.COM', '']), '::/AUTOEXEC.BAT')
    for name, softfloat in (('default', False), ('softfloat', True)):
        w98.render_cfg(f'{folder}/86box-{name}.cfg', softfloat=softfloat)
    print(f'made {folder}')


def send(golden, folder):
    subprocess.run(['bash', '-c', '. "$0/load.sh" && send_tools', config.HOSTS], check=True)
    if config.linux('test -f disks/golden/version').returncode:
        sys.exit('the second computer has no golden image yet: hosts/win98-linux-disk.py sends it')
    config.linux('rm -rf disks/doscpus && mkdir -p disks/doscpus', check=True)
    for disk in ('tsc', 'notsc', '386'):
        blocks = subprocess.Popen([sys.executable, f'{config.HOSTS}/diskblocks.py', 'send', f'{folder}/{disk}.vhd',
                                   f'{golden}/hd1.vhd'], stdout=subprocess.PIPE)
        config.linux(f'cp --sparse=always disks/golden/hd1.vhd disks/doscpus/{disk}.vhd && '
                     f'python3 tools/hosts/diskblocks.py recv disks/doscpus/{disk}.vhd', stdin=blocks.stdout, check=True)
        if blocks.wait():
            sys.exit('reading the disk failed')
    for name in ('default', 'softfloat'):
        config.linux(f'cat > disks/doscpus/86box-{name}.cfg', stdin=open(f'{folder}/86box-{name}.cfg'), check=True)
    print('sent')


if __name__ == '__main__':
    if sys.argv[1:] not in ([], ['--send']):
        sys.exit(__doc__)
    (send if sys.argv[1:] else make)(config.PERF_GOLDEN, f'{config.PERF_WORK}/disks/doscpus')
