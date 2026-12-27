#!/usr/bin/env python3
"""thread-states.py <export.xml> [thread name, default main_thread]: is a thread computing or waiting, and for what? (macOS, Instruments)

A sampling profile shows where a thread computes; this shows when it did not run, how long, and who woke it. Record and export:
  xcrun xctrace record --template 'System Trace' --attach <process id> --time-limit 5s --output x.trace
  xcrun xctrace export --input x.trace --output export.xml --xpath '/trace-toc/run[@number="1"]/data/table[@schema="thread-state"]'
Keep it short: the export has about a megabyte per second and running thread."""
import collections
import os
import sys
import xml.etree.ElementTree as ET

if len(sys.argv) < 2 or sys.argv[1][:1] == '-':
    sys.exit(__doc__)
if not os.path.exists(sys.argv[1]):
    sys.exit(f'no file {sys.argv[1]}')
want = sys.argv[2] if len(sys.argv) > 2 else 'main_thread'
known = {}                                      # the export writes a value once, with an id, and then only refers to it


def value(e):
    if e.get('ref'):
        return known.get(e.get('ref'), (None, None))
    return e.get('fmt'), e.text


state, core, waits = collections.Counter(), collections.Counter(), []
start, columns = None, None
for _, e in ET.iterparse(sys.argv[1]):
    if e.tag == 'schema':
        columns = [c.findtext('mnemonic') for c in e.findall('col')]
    if e.tag != 'row':
        continue
    for x in e.iter():
        if x.get('id'):
            known[x.get('id')] = x.get('fmt'), x.text
    row = dict(zip(columns, map(value, e)))
    e.clear()
    if want not in (row['thread'][0] or ''):
        continue
    at, length, what = int(row['start'][1]), int(row['duration'][1]), row['state'][0]
    start = at if start is None else start
    state[what] += length
    if what == 'Running':
        core[row['core'][0]] += length
    else:
        waits.append((length, at, what, row))
total = sum(state.values())
if not total:
    sys.exit(f'no thread whose name contains {want!r}')
print(f'{want}: {total / 1e9:.2f} s')
for k, t in state.most_common():
    print(f'  {k:16s} {100 * t / total:5.1f}%')
print('on:', ', '.join(f'{k} {100 * t / max(1, state["Running"]):.0f}%' for k, t in core.most_common(6)))
print('longest times it did not run:')
for length, at, what, row in sorted(waits, key=lambda w: -w[0])[:15]:
    print(f'  at {(at - start) / 1e9:7.3f} s, {length / 1e6:7.2f} ms, {what}', *[f'{k}: {v[0]}' for k, v in row.items() if v[0] and k not in
          ('start', 'thread', 'state', 'duration', 'process', 'core', 'priority')], sep=', ')
