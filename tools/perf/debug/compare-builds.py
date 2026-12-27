#!/usr/bin/env python3
"""compare-builds.py <machine folder> <build A> <build B> [--seconds 30] [--step-ms 100] [--memory-mb 1]

Runs one copy of the machine in each build, held and in equal steps of emulated time, and compares after every step: CPU and
FPU registers, the cycle counter, the picture and the first --memory-mb of memory; at the end, more memory (--end-memory-mb 16).
Stops at the first difference and shows it. Use it to find where a change first shows.

First compare a build with itself: only a machine that then runs the same twice can be used. The copies get no time from the
host and the same random numbers; network cards and sound that runs on its own thread can still differ, so take them out.
Two correct builds may differ too, if they end recompiled blocks at different instructions or fill the code memory at
different moments: then compare what the guest calculates, not each step."""
import argparse
import hashlib
import os
import shutil
import sys
import time

import vm

p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
p.add_argument('machine')
p.add_argument('build', nargs=2)
p.add_argument('--seconds', type=float, default=30, help='of emulated time')
p.add_argument('--step-ms', type=int, default=100)
p.add_argument('--memory-mb', type=float, default=1)
p.add_argument('--end-memory-mb', type=float, default=16)
p.add_argument('--out', default=f'{vm.RUNS}/compare-{time.strftime("%Y%m%d-%H%M%S")}')
a = p.parse_args()
a.out = os.path.abspath(a.out)


def state(box, picture, memory_mb):
    s = {f'{c}.{k}': v for c in ('status', 'regs', 'fpu') for k, v in box.cmd(c).items() if k not in ('ok', 'error', 'version')}
    r = box.cmd(f'screenshot {picture}')
    s['picture'] = hashlib.sha1(open(picture, 'rb').read()).hexdigest() if r.get('ok') else None
    for at in range(0, int(memory_mb * 1048576), 65536):
        s[f'memory {at:#x}'] = box.cmd(f'memr {at:#x} 65536').get('data', '')
    return s


boxes, ended, same = [], [False, False], True
try:
    for i, b in enumerate(a.build):
        folder = vm.copy(a.machine, f'{a.out}/{"AB"[i]}')
        vm.setting(folder, 'Machine', 'time_sync', 'disabled')
        boxes.append(vm.start(vm.binary(b), folder, seed=1))
    steps = round(a.seconds * 1000 / a.step_ms)
    for n in range(1, steps + 1):
        s = []
        for i, (_, box) in enumerate(boxes):
            try:
                box.cmd(f'step {a.step_ms}')
                s.append(state(box, f'{a.out}/{"AB"[i]}.png', a.end_memory_mb if n == steps else a.memory_mb))
            except EOFError:
                ended[i] = True
        if any(ended):
            same = all(ended)
            print(f'step {n}: ' + ('both have switched off' if same else f'only {a.build[ended.index(True)]} has switched off'))
            break
        different = [k for k in s[0] if s[0][k] != s[1].get(k)]
        if different:
            same = False
            print(f'first difference after {n * a.step_ms} ms (the step before it was equal), in {len(different)} values:')
            for k in different[:20]:
                x, y, name = str(s[0][k]), str(s[1].get(k)), k
                if k.startswith('memory'):                      # the first byte that differs, and the 16 from there on
                    at = next((i for i in range(0, min(len(x), len(y)), 2) if x[i:i + 2] != y[i:i + 2]), 0)
                    x, y, name = x[at:at + 32], y[at:at + 32], f'memory {int(k[7:], 16) + at // 2:#x}'
                print(f'  {name:20s} {x[:40]:40s} {y[:40]}')
            print(f'  pictures: {a.out}/A.png and B.png')
            break
    else:
        print(f'no difference in {steps} steps of {a.step_ms} ms')
finally:
    for process, box in boxes:
        vm.stop(process)
        box.close()
    for x in 'AB':
        shutil.rmtree(f'{a.out}/{x}', ignore_errors=True)
sys.exit(not same)
