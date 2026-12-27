#!/usr/bin/env python3
"""thread-counts.py <process id> <out.json>: macOS: cycles and instructions of every thread, 4 times a second, until the process ends
The kernel counts them anyway: nothing is stopped or slowed down. Needs no rights beyond owning the process."""
import ctypes
import json
import struct
import subprocess
import sys
import time

THREAD_IDS, THREAD_INFO, THREAD_COUNTS = 28, 15, 34     # PROC_PIDLISTTHREADIDS, PROC_PIDTHREADID64INFO, PROC_PIDTHREADCOUNTS of sys/proc_info*.h
lib = ctypes.CDLL('/usr/lib/libproc.dylib')
process, out = int(sys.argv[1]), sys.argv[2]
levels = int(subprocess.run(['sysctl', '-n', 'hw.nperflevels'], capture_output=True, text=True).stdout)
samples = []


def ask(what, which, size):
    """(bytes the kernel says it filled in, the buffer)"""
    buffer = ctypes.create_string_buffer(size)
    return lib.proc_pidinfo(process, what, ctypes.c_uint64(which), buffer, size), buffer.raw


while True:
    length, ids = ask(THREAD_IDS, 0, 4096)
    if length <= 0:
        break
    now = {}
    for thread, in struct.iter_unpack('<Q', ids[:length]):
        name = ask(THREAD_INFO, thread, 112)[1][48:112].split(b'\0')[0].decode(errors='replace')
        length, counts = ask(THREAD_COUNTS, thread, 8 + 40 * levels)
        if length > 0:
            # [instructions, cycles] for each kind of core, the fastest first
            now[f'{thread}:{name}'] = [struct.unpack_from('<2Q', counts, 8 + 40 * i) for i in range(levels)]
    samples.append((time.time(), now))
    time.sleep(0.25)
json.dump(samples, open(out, 'w'))
