#!/usr/bin/env python3
"""guest-run.py <build> <run folder> <paced|unpaced>: one run of a prepared disk, on the second computer; win98-linux.py starts it
Writes host.json: wall time against emulated time, sampled every 0.25 s, and the moment the guest's clock started."""
import json
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
WORK = os.path.abspath(os.path.join(HERE, '../..'))
sys.path.insert(0, os.path.join(HERE, '../win98suite'))
os.environ['BENCH_SOCKETS'] = os.path.join(WORK, 'sock')
import run
import w98

w98.front_app = lambda: None                     # macOS only: gives the keyboard back to the program in front
build, folder, mode = sys.argv[1], os.path.abspath(sys.argv[2]), sys.argv[3]
process, box, _ = w98.start_86box(f'{WORK}/build/{build}/src/86Box', folder, hold=True)
hz = box.cmd('info').get('cpu_hz')
if hz != 450000000:                              # 86Box takes another CPU without a word if it lacks this one
    box.cmd('quit')
    sys.exit(f'the guest CPU runs at {hz} Hz, not 450 MHz')
answer = box.cmd(f'record start 5000 {folder}/frames')
if not answer.get('ok'):
    box.cmd('quit')
    sys.exit(str(answer))
start = time.time()
trace, powered_off, epoch = run.watch(box, mode, 1500 * 1000)
wall = time.time() - start
if not powered_off:
    for command in (f'screenshot {folder}/timeout.png', 'release', 'quit'):
        box.cmd(command)
box.close()
process.wait(timeout=60)
json.dump({'trace': trace, 'powered_off': powered_off, 'epoch': epoch, 'wall': wall, 'released': start},
          open(f'{folder}/host.json', 'w'))
print(f'powered off {powered_off}, emulated {trace[-1][1] / 1000:.1f} s in {wall:.1f} s')
