#!/usr/bin/env python3
"""watchdog.py [--limit s] [--quiet s] [--out folder] -- <command...>: runs a command; if it hangs, saves what it was doing

Hung means: still running after --limit seconds (600), or no new output for --quiet seconds (off unless given). Then the stacks
of all its processes are saved (stacks.py) and it is ended; exit code 124. Otherwise the command's own exit code.
Its output goes to <folder>/output.txt and to the screen. On Linux the debugger only gets at the command itself, not at what a
script starts: end the script with "exec <program>", or run this as root."""
import argparse
import os
import signal
import subprocess
import sys
import threading
import time

import stacks
from vm import RUNS, allow_debugger

p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
p.add_argument('--limit', type=float, default=600)
p.add_argument('--quiet', type=float)
p.add_argument('--out', default=f'{RUNS}/watchdog-{time.strftime("%Y%m%d-%H%M%S")}')
p.add_argument('command', nargs=argparse.REMAINDER)
a = p.parse_args()
command = a.command[1:] if a.command[:1] == ['--'] else a.command
if not command:
    p.error('no command')
os.makedirs(a.out, exist_ok=True)


def prepare():
    os.setsid()                                             # a process group of its own, to find and end all of it
    allow_debugger()


start = last = time.time()
process = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, preexec_fn=prepare)


def pass_on():
    global last
    with open(f'{a.out}/output.txt', 'wb') as f:
        for line in process.stdout:
            last = time.time()
            for o in (f, sys.stdout.buffer):
                o.write(line)
                o.flush()


reader = threading.Thread(target=pass_on, daemon=True)
reader.start()


def end_group(*_):
    try:
        os.killpg(process.pid, signal.SIGKILL)
    except (ProcessLookupError, PermissionError):           # all ended already; macOS says EPERM for that
        pass


signal.signal(signal.SIGTERM, lambda *_: (end_group(), sys.exit(143)))
try:
    while process.poll() is None:
        time.sleep(0.2)
        now = time.time()
        why = (f'still running after {a.limit:g} s' if now - start > a.limit else
               f'no output for {a.quiet:g} s' if a.quiet and now - last > a.quiet else None)
        if why:
            print(f'watchdog: {why}', flush=True)
            ids = subprocess.run(['ps', '-A', '-o', 'pid=,pgid='], capture_output=True, text=True).stdout.split('\n')
            for pid in [int(l.split()[0]) for l in ids if l.split()[1:] == [str(process.pid)]]:
                print(stacks.save(pid, a.out), flush=True)
            end_group()
            process.wait()
            sys.exit(124)
finally:
    end_group()
reader.join(timeout=5)
sys.exit(process.returncode if process.returncode >= 0 else 128 - process.returncode)
