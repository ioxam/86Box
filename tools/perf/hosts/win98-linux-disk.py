#!/usr/bin/env python3
"""win98-linux-disk.py <disk name> <tests>: prepares a Windows 98 disk that runs these tests, for win98-linux.py

<tests> as the suite's run.py takes them, for example cinebench:light,q3 or dos:doom+quake. The disk is a copy of the
golden image ($PERF_GOLDEN), made here because the suite needs mtools, and sent to the second computer as its difference
from the golden image; the first time, the golden image itself is sent (about 2 GB)."""
import json
import os
import shutil
import subprocess
import sys

import config
sys.path.insert(0, os.path.join(config.HOSTS, '../win98suite'))
os.environ['BENCH_WINDOW'] = '0,0'               # the virtual screen on Linux has no menu bar to avoid
import dos
import run
import w98


def send(name, folder, reference_here=None, reference_there=''):
    blocks = subprocess.Popen([sys.executable, os.path.join(config.HOSTS, 'diskblocks.py'), 'send', f'{folder}/hd1.vhd',
                               *([reference_here] if reference_here else [])], stdout=subprocess.PIPE)
    copy = f'cp --sparse=always {reference_there} {name}/hd1.vhd && ' if reference_there else ''
    config.linux(f'rm -rf disks/{name} && mkdir -p disks/{name} && cd disks && {copy}'
                 f'python3 ../tools/hosts/diskblocks.py recv {name}/hd1.vhd', stdin=blocks.stdout, check=True)
    if blocks.wait():
        sys.exit('reading the disk failed')


if len(sys.argv) != 3 or '/' in sys.argv[1] or sys.argv[1] == 'golden':
    sys.exit(__doc__)
name, golden = sys.argv[1], config.PERF_GOLDEN
subprocess.run(['bash', '-c', '. "$0/load.sh" && send_tools', config.HOSTS], check=True)
version = json.load(open(f'{golden}/manifest.json'))['sha256']
if config.linux('cat disks/golden/version', capture_output=True, text=True).stdout.strip() != version:
    print('sending the golden image, once', flush=True)
    send('golden', golden)
    config.linux(f'echo {version} > disks/golden/version', check=True)

folder = f'{config.PERF_WORK}/disks/{name}'
shutil.rmtree(folder, ignore_errors=True)
os.makedirs(folder)
w98.clone_vm(golden, folder)
image = w98.partition(f'{folder}/hd1.vhd')
w98.install_guest(image)
tests, options = run.expand(sys.argv[2])
run.without_demo(tests, options, False)
windows_tests = [t for t in tests.split(',') if t != 'dos']
if 'dos' in tests.split(','):
    dos.prepare(image, options.get('dos.tests', 'doom,quake').split(','))
if not windows_tests:
    windows_tests, options = ['idle'], {**options, 'idle.seconds': '1'}
w98.put_text(image, w98.job_ini(','.join(windows_tests), settle_s=20, options=options), '::/BENCH/JOB.INI')
w98.render_cfg(f'{folder}/86box-default.cfg')
w98.render_cfg(f'{folder}/86box-softfloat.cfg', softfloat=True)
send(name, folder, f'{golden}/hd1.vhd', 'golden/hd1.vhd')
files = subprocess.Popen(['tar', '-C', folder, '--exclude', 'hd1.vhd', '-cf', '-', '.'], stdout=subprocess.PIPE,
                         env={**os.environ, 'COPYFILE_DISABLE': '1'})
config.linux(f'tar --warning=no-unknown-keyword -C disks/{name} -xf -', stdin=files.stdout, check=True)
print(f'disk {name}: {tests} {options}')
