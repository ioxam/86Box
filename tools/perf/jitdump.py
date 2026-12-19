"""Sample a DOS test, then disassemble the hottest JIT addresses in the live (held) process.
Usage: python3 -I jitdump.py <86Box binary> <test> <outdir> [top]"""
import collections, os, re, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dosbench import TESTS, launch, boot_to_menu, press

binary, test, out = sys.argv[1], sys.argv[2], sys.argv[3]
top = int(sys.argv[4]) if len(sys.argv) > 4 else 6
os.makedirs(out, exist_ok=True)
t = TESTS[test]
p, c = launch(binary)
try:
    boot_to_menu(c); press(c, t['key']); c.cmd(f"step {t['lead_ms']}")
    samp = os.path.join(out, 'sample.txt')
    sp = subprocess.Popen(['sample', str(p.pid), '4', '1', '-mayDie', '-file', samp],
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    for line in sp.stdout:
        if 'Sampling process' in line:
            break
    c.cmd('step 30000')
    sp.wait()
    # self samples per JIT address: '???' frames with no deeper frame
    L = open(samp, errors='replace').read().splitlines()
    pat = re.compile(r'^([\s+!:|]*?)(\d+) \?\?\?\s+\(in <unknown binary>\)\s+\[(0x[0-9a-f]+)\]')
    hits = collections.Counter()
    lines = [l for l in L]
    for i, l in enumerate(lines):
        m = pat.match(l)
        if not m:
            continue
        d = len(m.group(1))
        nxt = re.match(r'^([\s+!:|]*?)\d+ ', lines[i + 1]) if i + 1 < len(lines) else None
        if nxt and len(nxt.group(1)) > d:
            continue  # has callees: not self time
        hits[int(m.group(3), 16)] += int(m.group(2))
    total = sum(hits.values())
    # bucket by 256-byte region to find hot blocks
    regions = collections.Counter()
    for a, n in hits.items():
        regions[a & ~0xff] += n
    cmds = []
    with open(os.path.join(out, 'hot.txt'), 'w') as f:
        f.write(f'JIT self samples: {total}\n')
        for r, n in regions.most_common(top):
            f.write(f'region {r:#x}: {n} samples ({100 * n / total:.1f}%)\n')
            cmds += ['-o', f'disassemble -s {r:#x} -e {r + 0x200:#x}']
    res = subprocess.run(['lldb', '-p', str(p.pid), '--batch'] + cmds + ['-o', 'detach'],
                         capture_output=True, text=True, timeout=120)
    open(os.path.join(out, 'disasm.txt'), 'w').write(res.stdout + res.stderr)
    print(open(os.path.join(out, 'hot.txt')).read())
    c.cmd('quit')
finally:
    try:
        p.wait(timeout=20)
    except subprocess.TimeoutExpired:
        p.kill()
