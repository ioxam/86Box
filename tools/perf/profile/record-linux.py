#!/usr/bin/env python3
"""record-linux.py <build> <run folder> <paced|unpaced>: hosts/guest-run.py with perf beside it, on the second computer
For win98-linux.py --runner profile/record-linux.py. The recording goes to profile/<run>/ in the work folder there: it is
large, and win98-linux.py brings the whole run folder back."""
import json
import os
import runpy
import signal
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '../win98suite'))
import run
import w98

out = os.path.abspath(os.path.join(HERE, '../../profile', os.path.basename(os.path.abspath(sys.argv[2]))))
os.makedirs(out)
os.environ['JIT_MAP'] = f'{out}/map'             # read by a build with name-routines.patch
# Precise samples (AMD's IBS), one per million cycles, tell where the cycles went. Plain cycle samples of the same
# threads check the total. User code only (/u): kernel.perf_event_paranoid may stay at 2.
EVENTS = ['-e', 'ibs_op/cnt_ctl=0,swfilt=1,period=1000000/u', '-e', 'cycles/freq=1499/u']
start_86box, watch, perf = w98.start_86box, run.watch, None


def start(*args, **options):
    """86Box is up and held: the guest has not run yet."""
    global perf
    started = start_86box(*args, **options)
    perf = subprocess.Popen(['perf', 'record', '-k', 'CLOCK_MONOTONIC', '-o', f'{out}/perf.data', '-p', str(started[0].pid), *EVENTS],
                            stdout=subprocess.DEVNULL, stderr=open(f'{out}/perf.log', 'w'))
    time.sleep(1)
    if perf.poll() is not None:
        started[1].cmd('quit')
        sys.exit('perf failed: ' + open(f'{out}/perf.log').read()[-500:])
    return started


def released(*args):
    json.dump(time.monotonic(), open(f'{out}/released.json', 'w'))
    return watch(*args)


w98.start_86box, run.watch = start, released
try:
    runpy.run_path(os.path.join(HERE, '../hosts/guest-run.py'), run_name='__main__')
finally:
    if perf:
        try:
            perf.wait(timeout=90)                # it ends with 86Box
        except subprocess.TimeoutExpired:
            perf.send_signal(signal.SIGINT)
            perf.wait()
