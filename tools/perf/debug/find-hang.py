#!/usr/bin/env python3
"""find-hang.py <machine folder> <build> [--runs 10] [--parallel 1] [--end-ms 300000] [--stall 20] [--paced]

Starts copies of a machine again and again and tells for each run how it ended:
  powered off   the guest switched itself off: what a prepared machine should do before --end-ms of emulated time
  still on      it was not off by then: the guest hangs, or --end-ms is too short. Screenshot, registers and interrupt masks are kept
  stands still  86Box answers, but the emulated time does not move for --stall seconds
  no answer     86Box itself hangs: no answer for --stall seconds
  exit <code>   86Box crashed or stopped
For the last three (not a crash) the stacks of all threads are saved too. Runs go flat out unless --paced. A rare hang needs many
runs: with 0 in N runs, a hang in up to 3/N of the runs is still possible."""
import argparse
import collections
import json
import os
import shutil
import socket
import sys
import time
from concurrent.futures import ThreadPoolExecutor

import stacks
import vm

p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
p.add_argument('machine')
p.add_argument('build')
p.add_argument('--runs', type=int, default=10)
p.add_argument('--parallel', type=int, default=1)
p.add_argument('--end-ms', type=int, default=300000)
p.add_argument('--stall', type=float, default=20)
p.add_argument('--paced', action='store_true', help='at normal speed')
p.add_argument('--out', default=f'{vm.RUNS}/find-hang-{time.strftime("%Y%m%d-%H%M%S")}')
a = p.parse_args()
program = vm.binary(a.build)


def watch(process, box):
    """Runs the machine until something of the above happens. Returns (what, emulated ms)."""
    ms, moved = 0, time.time()
    try:
        if not a.paced:
            box.cmd('ff on')
        box.cmd('release')
        while True:
            time.sleep(0.25)
            now = box.cmd('status')['ms']
            if now >= a.end_ms:
                return 'still on', now
            if now != ms:
                ms, moved = now, time.time()
            elif time.time() - moved > a.stall:
                return 'stands still', ms
    except (TimeoutError, socket.timeout):
        return 'no answer', ms
    except EOFError:
        try:
            code = process.wait(timeout=a.stall)
        except Exception:
            return 'no answer', ms                          # the socket is closed, but the program does not end
        return ('powered off' if code == 0 else f'exit {code}'), ms


def one(i):
    folder = vm.copy(a.machine, f'{os.path.abspath(a.out)}/{i:03d}')
    process, box = vm.start(program, folder, answer_s=a.stall)
    try:
        what, ms = watch(process, box)
        text = f'run {i:3d}: {what}, emulated {ms / 1000:.1f} s'
        if what in ('still on', 'stands still'):
            state = {}
            try:
                box.cmd('hold')
                box.cmd(f'screenshot {folder}/end.png')
                state = {c: box.cmd(c) for c in ('regs', 'ior 0x21 1', 'ior 0xa1 1')}
            except (OSError, EOFError):
                pass
            with open(f'{folder}/state.json', 'w') as f:
                json.dump(state, f, indent=1)
        if what in ('stands still', 'no answer'):
            text += '\n' + stacks.save(process.pid, folder)
        for r in vm.reports(folder):
            text += f'\n  {r}'
    finally:
        vm.stop(process)
        box.close()
    if what == 'powered off' and not vm.reports(folder):
        shutil.rmtree(folder)                               # nothing to see there
    else:
        for n in os.listdir(folder):                        # keep the evidence, not the disk
            if os.path.isfile(f'{folder}/{n}') and os.path.getsize(f'{folder}/{n}') > 50 << 20:
                os.unlink(f'{folder}/{n}')
    print(text, flush=True)
    return what


os.makedirs(a.out)
with ThreadPoolExecutor(a.parallel) as pool:
    count = collections.Counter(pool.map(one, range(1, a.runs + 1)))
print(f'{a.runs} runs of {a.build}: ' + ', '.join(f'{n} {k}' for k, n in count.most_common()) + f'; {a.out}')
sys.exit(count['powered off'] != a.runs)
