"""Usage: analyze.py <run name>. Summarize a record.py run: per 30 s chunk the speed range and thread loads; then top functions overall."""
import collections, os, re, subprocess, sys
W = os.path.abspath(os.environ.get('BENCH_WIN98_VM', os.getcwd())); out = os.path.join(W, 'prof', sys.argv[1])
S = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'sampleself.py')
speed = collections.defaultdict(list)
for line in open(os.path.join(out, 'speed.tsv')).readlines()[1:]:
    _, c, _, sp = line.split('\t')
    if sp.strip() not in ('None', '-1'): speed[int(c)].append(int(sp))
threads = ['main_thread', 'voodoo_render_thread_1', 'voodoo_render_thread_2', 'voodoo_fifo_thread', 'fifo_thread', 's3_virge_render']
def busy(f, t):
    r = subprocess.run(['python3', '-I', S, f, t, '30'], capture_output=True, text=True).stdout.splitlines()
    if not r: return None, []
    m = re.search(r'total (\d+) samples, waiting (\d+)', r[0]); tot, wait = int(m.group(1)), int(m.group(2))
    funcs = [(int(x.split()[0]), x.split('% of busy')[1].strip()) for x in r[1:] if '% of busy' in x]
    return 100.0 * (tot - wait) / tot, funcs
agg = collections.Counter(); aggv = collections.Counter()
print('chunk  speed%(min/avg/max)  CPU-thread  Voodoo-r1  Voodoo-r2  Voodoo-fifo')
for c in sorted(speed):
    f = os.path.join(out, f'chunk{c:02d}.txt')
    if not os.path.exists(f): continue
    row = {}
    for t in threads[:4]:
        b, funcs = busy(f, t); row[t] = b
        if t == 'main_thread':
            for n, name in funcs: agg[name] += n
        if t.startswith('voodoo_render'):
            for n, name in funcs: aggv[name] += n
    sp = speed[c]
    fmt = lambda v: '  -  ' if v is None else f'{v:5.1f}%'
    print(f'{c:5d}  {min(sp):4d}/{sum(sp)/len(sp):5.1f}/{max(sp):4d}    {fmt(row["main_thread"])}     {fmt(row["voodoo_render_thread_1"])}     {fmt(row["voodoo_render_thread_2"])}     {fmt(row["voodoo_fifo_thread"])}')
tot = sum(agg.values())
print('\nguest-CPU thread, busy time over the whole run:')
for name, n in agg.most_common(16): print(f'  {100 * n / tot:5.1f}%  {name}')
totv = sum(aggv.values())
print('\nVoodoo render threads, busy time:')
for name, n in aggv.most_common(5): print(f'  {100 * n / totv:5.1f}%  {name}')
