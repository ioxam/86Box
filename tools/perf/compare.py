"""Compare two result files (dossuite.sh / bench.py JSON lines): speedup and identical guest output."""
import json, sys
def load(f): return {d.get('test') or d.get('vm'): d for d in map(json.loads, open(f))}
a, b = load(sys.argv[1]), load(sys.argv[2])
print(f"{'test':10} {'before':>7} {'after':>7}  faster  same-output")
for t in a:
    if t not in b: continue
    key = 'end_state' if 'end_state' in a[t] else 'end_screen'
    same = (a[t].get(key) == b[t].get(key) and len(a[t][key]) == 1) if key in a[t] else (a[t]['guest_iterations'] == b[t]['guest_iterations'])
    print(f"{t:10} {a[t]['median_s']:7.3f} {b[t]['median_s']:7.3f}  {(a[t]['median_s']/b[t]['median_s']-1)*100:+5.1f}%  {same}")
