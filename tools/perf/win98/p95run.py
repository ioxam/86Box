"""Prime95 torture test (Small FFTs) on the Windows 98 snapshot: wall time
of fixed spans of emulated time, and screenshots of its window.
Usage: python3 -I p95run.py <86Box binary> <tag> [--softfloat] [--runs N] [--window-ms N] [--profile FILE]
Prime95 runs about 3 minutes with the defaults under the softfloat FPU, past the boot."""
import argparse, json, os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import p95nav as n
ap = argparse.ArgumentParser(); ap.add_argument('binary'); ap.add_argument('tag')
ap.add_argument('--softfloat', action='store_true'); ap.add_argument('--runs', type=int, default=3)
ap.add_argument('--window-ms', type=int, default=12000)
ap.add_argument('--profile', help='sample the first window into this file')
a = ap.parse_args()
vm = n.open_prime95(a.binary, a.softfloat)
walls = []
try:
    n.alt(vm, 0x18); n.k(vm, 0x14, 3000)      # Options, Torture Test
    n.k(vm, 0x148); n.k(vm, 0x148)            # Up, Up: Small FFTs
    n.k(vm, 0x1c, 10000)                      # OK
    vm.shot(f'{a.tag}-p95-start')
    for i in range(a.runs):
        sp = None
        if a.profile and i == 0:
            import subprocess
            sp = subprocess.Popen(['sample', str(vm.p.pid), '10', '1', '-mayDie', '-file', a.profile],
                                  stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            time.sleep(2)
        t0 = time.perf_counter(); vm.cmd(f'step {a.window_ms}'); walls.append(time.perf_counter() - t0)
        if sp: sp.wait()
        vm.shot(f'{a.tag}-p95-{i}')
finally:
    vm.quit()
med = sorted(walls)[len(walls) // 2]
print(json.dumps({'test': 'prime95-smallfft', 'tag': a.tag, 'softfloat': a.softfloat, 'window_ms': a.window_ms,
                  'wall_s': [round(w, 3) for w in walls], 'median_s': round(med, 3),
                  'speed_x_realtime': round(a.window_ms / 1000 / med, 2)}))
