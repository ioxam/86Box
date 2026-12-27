#!/usr/bin/env python3
"""profile-loop.py <name> <scene> [mode number]: where one block of generated code spends its time, instruction by instruction.
Runs on the Linux computer (sends itself there from the Mac): AMD, perf and objdump. `harness modes` lists the numbers."""
import collections
import os
import platform
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
if not 3 <= len(sys.argv) <= 4:
    sys.exit(__doc__)
if platform.system() != 'Linux':
    sys.path.insert(0, os.path.join(HERE, '..', 'hosts'))
    import config
    if not os.environ.get('PERF_IN_LOCK_linux'):
        sys.exit(subprocess.run([config.HOSTS + '/measure.sh', 'linux', 'voodoo', os.path.abspath(__file__)] + sys.argv[1:]).returncode)
    cpu = re.match(r'\d+', config.PERF_LINUX_CPUS)[0]
    sys.exit(config.linux(f'cd voodoo/out && taskset -c {cpu} python3 ../../tools/voodoo/profile-loop.py ' + ' '.join(sys.argv[1:])).returncode)

name, scene, number = sys.argv[1], sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else '0'
if not os.path.exists(scene):
    scene = '../scenes/' + scene
shutil.rmtree('profile', ignore_errors=True)
os.mkdir('profile')
harness = [f'./harness-{name}', 'code', f'lib-{name}.so', scene, number, 'profile', '2']


def run(before):
    r = subprocess.run(before + harness, capture_output=True, text=True, stdin=subprocess.DEVNULL)
    if r.returncode:
        sys.exit(r.stdout + r.stderr)
    return r


# Counts per pixel; the harness itself and voodoo_triangle() are in them
r = run(['perf', 'stat', '-x', ';', '-e', 'cycles:u,instructions:u,branch-misses:u,ex_div_count:u'])
pixels = int(re.search(r'pixels (\d+)', r.stdout)[1])
print('per pixel: ' + ', '.join(f'{f[2].split(":")[0]} {int(f[0]) / pixels:.2f}' for f in (l.split(';') for l in r.stderr.splitlines())
                                if len(f) > 2 and f[0].isdigit()))

# Samples that name the exact instruction (AMD's IBS)
shutil.rmtree('profile')
os.mkdir('profile')
r = run(['perf', 'record', '-q', '-o', 'profile/perf.data', '-c', '100003', '-e', 'ibs_op/cnt_ctl=0,swfilt=1/u'])
blocks = {int(l.split()[1], 16): ' '.join(l.split()[2:]) for l in r.stdout.splitlines() if l.startswith('block')}
size = {b: os.path.getsize(f'profile/code-{b:x}.bin') for b in blocks}
out = subprocess.run(['perf', 'script', '-i', 'profile/perf.data', '-F', 'ip,sym'], capture_output=True, text=True, stdin=subprocess.DEVNULL).stdout
at, where = collections.Counter(), collections.Counter()
for line in out.splitlines():
    f = line.split()
    ip = int(f[0], 16)
    block = next((b for b in blocks if b <= ip < b + size[b]), None)
    at[ip] += 1
    where['generated code' if block else f[1] if len(f) > 1 else '?'] += 1
total = sum(where.values())
print(', '.join(f'{100 * n / total:.1f}% {w}' for w, n in where.most_common(6)))

hot = max(blocks, key=lambda b: sum(n for ip, n in at.items() if b <= ip < b + size[b]))
print(blocks[hot])
inside = sum(n for ip, n in at.items() if hot <= ip < hot + size[hot]) or 1
asm = subprocess.run(['objdump', '-D', '-b', 'binary', '-mi386:x86-64', '-Mintel', f'--adjust-vma={hot:#x}', f'profile/code-{hot:x}.bin'],
                     capture_output=True, text=True).stdout
code = [(int(m[1], 16), m[2].strip()) for m in re.finditer(r'^\s*([0-9a-f]+):\t[0-9a-f ]+\t(.*)$', asm, re.M)]
last = max([i for i, (ip, _) in enumerate(code) if at.get(ip)], default=0)  # behind the block: left overs
for i, (ip, text) in enumerate(code):
    print(f'{100 * at.get(ip, 0) / inside:5.2f}% {text}')
    if i >= last and text.startswith('ret'):
        break
