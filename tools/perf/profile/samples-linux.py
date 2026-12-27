#!/usr/bin/env python3
"""samples-linux.py <profile folder> <windows as JSON>: sorts the samples of one perf recording, on the second computer; read-linux.py starts it"""
import json
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sort_samples import CPU, Map, Sorter

folder = sys.argv[1]
released = json.load(open(f'{folder}/released.json'))
sys.stdout, answer = sys.stderr, sys.stdout      # only the result goes to standard output
sorter = Sorter(json.loads(sys.argv[2]), Map(f'{folder}/map'))
code = sorter.code
line = re.compile(r'\s*(.+?)\s+(\d+)\s+([\d.]+):\s+(\d+)\s+(\S+?):\s+([0-9a-f]+)\s+(.+?)\s+\((.*)\)')
perf = subprocess.Popen(['perf', 'script', '-i', f'{folder}/perf.data', '-F', 'comm,tid,time,event,period,ip,sym,dso'],
                        stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
for sample in perf.stdout:
    m = line.match(sample)
    test = m and sorter.at(float(m[3]) - released)
    if not test:
        continue
    thread = m[1] + (' ' + m[2] if 'render' in m[1] else '')     # all Voodoo drawing threads have the same name
    cycles, address = int(m[4]), int(m[6], 16)
    if 'ibs' not in m[5]:                        # the plain cycles
        if thread == CPU:
            test['counted'] = (test['counted'] or 0) + cycles
        continue
    name = re.sub(r'(\.\w+)+$', '', m[7].split('+')[0])
    generated = code.start <= address < code.end or ('unknown' in name and '86Box' not in m[8] and '.so' not in m[8])
    sorter.add(test, thread, cycles, [name], address, generated)
if perf.wait():
    sys.exit('perf script failed')
json.dump(sorter.out, answer)
