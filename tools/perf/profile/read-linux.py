#!/usr/bin/env python3
"""read-linux.py <run name> ...: the table of profile-linux.sh runs; several runs with different tests make one table
The samples are sorted on the second computer (samples-linux.py), which has the recording and the build. TOP=<n>: how many functions (40)"""
import json
import os
import shlex
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '../hosts'))
import config
from sort_samples import table, windows

if len(sys.argv) < 2 or sys.argv[1][:1] == '-':
    sys.exit(__doc__)
for name in sys.argv[1:]:
    if not os.path.exists(f'{config.PERF_RUNS}/linux/{name}/run.json'):
        sys.exit(f'no run {name} in {config.PERF_RUNS}/linux')
subprocess.run(['bash', '-c', '. "$0/load.sh" && send_tools', config.HOSTS], check=True)
tests = {}
for name in sys.argv[1:]:
    folder = f'{config.PERF_RUNS}/linux/{name}'
    where = json.dumps(windows(json.load(open(f'{folder}/run.json'))))
    r = config.linux(f'python3 tools/profile/samples-linux.py profile/{name} {shlex.quote(where)}', stdout=subprocess.PIPE, text=True)
    if r.returncode:
        sys.exit(f'{name}: sorting the samples failed')
    result = json.loads(r.stdout)
    json.dump(result, open(f'{folder}/profile.json', 'w'))
    for test, numbers in result.items():
        tests[test if test not in tests else f'{test} {len(tests)}'] = numbers
table(tests, int(os.environ.get('TOP', '40')))
