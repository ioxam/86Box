#!/usr/bin/env python3
"""stress-reset.py <machine folder> <build> [--resets 200] [--exits 20]: hard resets, and exits, at random moments

Finds memory that is freed while another thread still uses it, threads that are not stopped, and exits that hang. Such a fault
may need thousands of tries in a normal build; use one from build-sanitized.sh, which reports the first bad access.
Works on a copy of the machine. Give the machine everything the fault may need (several disks, disk sounds, network card)."""
import argparse
import os
import random
import shutil
import socket
import subprocess
import sys
import time

import stacks
import vm

p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
p.add_argument('machine')
p.add_argument('build')
p.add_argument('--resets', type=int, default=200)
p.add_argument('--exits', type=int, default=20)
p.add_argument('--seed', type=int, default=1, help='of the random moments')
p.add_argument('--out', default=f'{vm.RUNS}/stress-reset-{time.strftime("%Y%m%d-%H%M%S")}')
a = p.parse_args()
random.seed(a.seed)
program, folder, bad = vm.binary(a.build), vm.copy(a.machine, f'{os.path.abspath(a.out)}/machine'), 0


def check(process, where):
    """Waits for 86Box to end after 'quit' or a crash; keeps the log if something was wrong."""
    global bad
    text = []
    try:
        code = process.wait(timeout=60)
        text = [f'exit code {code}'] if code else []
    except subprocess.TimeoutExpired:
        text = ['does not end', stacks.save(process.pid, a.out)]
        vm.stop(process)
    text += vm.reports(folder)
    if text:
        bad += 1
        shutil.copy(f'{folder}/86box.log', f'{a.out}/log-{bad}.txt')
        print(f'{where}: ' + '\n  '.join(text) + f'\n  log-{bad}.txt', flush=True)
    os.unlink(f'{folder}/86box.log')


done = 0
while done < a.resets and bad < 5:
    process, box = vm.start(program, folder)
    try:
        box.cmd('ff on')
        box.cmd('release')
        while done < a.resets:
            time.sleep(random.uniform(0.05, 0.5))
            box.cmd('reset hard')
            done += 1
        time.sleep(0.5)
        box.cmd('quit')
    except (OSError, EOFError, socket.timeout):
        pass                                                # crashed or hung: check() tells
    check(process, f'reset {done}')
    box.close()
print(f'{done} hard resets, {bad} bad', flush=True)
before, tried = bad, 0
while tried < a.exits and bad - before < 5:
    process, box = vm.start(program, folder)
    try:
        box.cmd('release')
        time.sleep(random.uniform(0.2, 3))
        box.cmd('quit')
    except (OSError, EOFError, socket.timeout):
        pass
    tried += 1
    check(process, f'exit {tried}')
    box.close()
print(f'{tried} exits, {bad - before} bad; {a.out}')
shutil.rmtree(folder)
sys.exit(bad > 0)
