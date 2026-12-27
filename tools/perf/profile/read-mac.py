#!/usr/bin/env python3
"""read-mac.py <name>: the table of one profile-mac.sh run; also writes result.json beside it. TOP=<n>: how many functions (40)"""
import datetime
import glob
import json
import os
import re
import subprocess
import sys
import xml.etree.ElementTree as ET

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '../hosts'))
import config
from cycles import counted
from sort_samples import NOTHING, Map, Sorter, table, windows

if len(sys.argv) != 2:
    sys.exit(__doc__)
folder = f'{config.PERF_RUNS}/profile/{sys.argv[1]}'
run = json.load(open(glob.glob(f'{folder}/run/*/run.json')[0]))
tools = {**os.environ, 'TMPDIR': f'{config.PERF_WORK}/tmp',
         'DEVELOPER_DIR': os.environ.get('DEVELOPER_DIR', '/Applications/Xcode.app/Contents/Developer')}
for what, file in ((['--toc'], 'toc.xml'), (['--xpath', '/trace-toc/run/data/table[@schema="cpu-profile"]'], 'cpu.xml')):
    if not os.path.exists(f'{folder}/{file}'):
        subprocess.run(['xcrun', 'xctrace', 'export', '--input', f'{folder}/r.trace', *what, '--output', f'{folder}/{file}'],
                       env=tools, check=True, stdout=subprocess.DEVNULL)

started = datetime.datetime.fromisoformat(re.search(r'<start-date>(.*?)<', open(f'{folder}/toc.xml').read())[1]).timestamp()
offset = started - run['released']               # sample times count from the start of the recording, windows from the release
sorter = Sorter(windows(run), Map(f'{folder}/map'))
root = ET.parse(f'{folder}/cpu.xml').getroot().find('node')
# Every value is written out once; later rows only refer to it.
known = {e.attrib['id']: e for e in root.iter() if 'id' in e.attrib}


def value(e):
    return known[e.attrib['ref']] if 'ref' in e.attrib else e


cores = {e.attrib['fmt'] for e in root.iter('core') if 'fmt' in e.attrib}
fastest = '(S' if any('(S' in c for c in cores) else '(P'     # chips with super cores call the next kind P
for row in root.findall('row'):
    cell = {c.tag: value(c) for c in row}
    test = sorter.at(int(cell['sample-time'].text) / 1e9 + offset)
    if test is None:
        continue
    thread = re.sub(r' \(0x.*', '', cell['thread'].attrib['fmt'])
    cycles = int(cell['cycle-weight'].text)
    if fastest not in cell['core'].attrib['fmt']:
        test['slow'][thread] += cycles
    stack = cell.get('tagged-backtrace', cell.get('backtrace'))
    frames = [value(f) for f in stack.iter('frame')] if stack is not None else []
    if not frames:
        sorter.add(test, thread, cycles, [NOTHING], 0, False)
        continue
    # Generated code has no name: xctrace gives its address instead.
    generated = frames[0].find('binary') is None and not frames[0].attrib['name'][:1].isalpha()
    sorter.add(test, thread, cycles, [re.sub(r'\.\w+(\.\d+)?$', '', f.attrib['name']) for f in frames],
               int(frames[0].attrib['addr'], 16), generated)
for test, (cycles, _) in counted(folder, run).items():
    sorter.out[test]['counted'] = cycles
json.dump(sorter.out, open(f'{folder}/result.json', 'w'))
table(sorter.out, int(os.environ.get('TOP', '40')))
