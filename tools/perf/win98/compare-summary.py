"""Summarize compare-builds.sh output: median speed per build and test,
relative to the first build, with the spread and the guest end states.
Usage: python3 -I compare-summary.py <out.jsonl>"""
import collections, json, statistics, sys
rows = [json.loads(l) for l in open(sys.argv[1]) if l.strip()]
walls = collections.defaultdict(list); states = collections.defaultdict(set); emu = {}; builds = []
for r in rows:
    k = (r['bench'], r['build']); walls[k] += r['wall_s']; emu[r['bench']] = r['emulated_ms']
    states[k] |= set(r.get('end_state', []))
    if r['build'] not in builds: builds.append(r['build'])
for bench in dict.fromkeys(r['bench'] for r in rows):
    base = statistics.median(walls[(bench, builds[0])])
    print(f'\n{bench} ({emu[bench] / 1000:.0f} s emulated per run)')
    for b in builds:
        w = walls[(bench, b)]
        if not w: continue
        m = statistics.median(w)
        st = ','.join(sorted(s[:8] for s in states[(bench, b)]))
        print(f'  {b:10} median {m:7.3f} s  {emu[bench] / 1000 / m:5.2f}x realtime  vs {builds[0]} {(base / m - 1) * 100:+6.1f}%'
              f'  spread {min(w):.2f}-{max(w):.2f}  {st}')
