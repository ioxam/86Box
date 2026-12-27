#!/usr/bin/env python3
"""undisturbed.py <watchload file> <run.json> [limit %]: did another program use more than the limit (30% of a core, averaged
over the run) while the guest ran? Exit 0 means it did not. watchload.sh must have run on the same machine as the run."""
import collections
import json
import sys

if len(sys.argv) < 3:
    sys.exit(__doc__)
run, limit = json.load(open(sys.argv[2])), float(sys.argv[3]) if len(sys.argv) > 3 else 30
start, end = run['released'], run['released'] + run['wall_s']
use, moments = collections.Counter(), set()
for line in open(sys.argv[1]):
    t, percent, program = line.rstrip('\n').split(' ', 2)
    if start <= float(t) <= end:
        moments.add(t)
        use[program.rsplit('/', 1)[-1]] += float(percent)
if len(moments) < max(1, (end - start) / 10):
    sys.exit(f'NOT WATCHED: {len(moments)} samples in {end - start:.0f} s')
worst, total = use.most_common(1)[0]
bad = total / len(moments) > limit
print(f'{"DISTURBED" if bad else "quiet"}: {len(moments)} samples in {end - start:.0f} s, most used by {worst}: '
      f'{total / len(moments):.0f}% of a core on average')
sys.exit(bad)
