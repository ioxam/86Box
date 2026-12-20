"""Group Instruments PMI samples (Discarded Sampling) of 86Box's main thread
by function and by instruction, symbolized with atos against the live pid.
Usage: python3 -I pmisym.py <pmi.xml> <pid>"""
import collections, re, subprocess, sys
import xml.etree.ElementTree as ET
root = ET.parse(sys.argv[1]).getroot()
ids = {e.attrib['id']: e for e in root.iter() if 'id' in e.attrib}
res = lambda e: ids[e.attrib['ref']] if 'ref' in e.attrib else e
cnt = collections.Counter()
for row in root.iter('row'):
    ch = [res(c) for c in row]
    if 'main_thread' in ch[1].attrib.get('fmt', ''):
        cnt[(ch[5].text, int(ch[6].text))] += 1
pcs = sorted({pc for _, pc in cnt})
syms = subprocess.run(['atos', '-p', sys.argv[2]] + [hex(p) for p in pcs], capture_output=True, text=True).stdout.splitlines()
sym = dict(zip(pcs, syms))
for cid in sorted({c for c, _ in cnt}):
    byfn, byins = collections.Counter(), collections.Counter()
    for (c, pc), n in cnt.items():
        if c != cid: continue
        s = sym.get(pc, hex(pc)); byins[s] += n
        f = re.sub(r'\(.*', '', re.sub(r' \(in 86Box\).*', '', s)).strip()
        byfn['[JIT/other]' if f.startswith('0x') else f] += n
    tot = sum(byfn.values())
    print(f'== counter {cid}: {tot} samples')
    for f, n in byfn.most_common(15): print(f'  {100*n/tot:5.1f}%  {f}')
    print('  -- top instructions')
    for s, n in byins.most_common(20): print(f'  {100*n/tot:5.1f}%  {s[:110]}')
