"""Time 86Box on real DOS benchmarks (FreeDOS + Phil's DOS Benchmark Pack).

Usage:
  python3 -I dosbench.py <86Box binary> <test> [--runs N]          time one test
  python3 -I dosbench.py <86Box binary> <test> --explore <dir>     screenshots every 5 s

Tests: doom, quake, pcpbench, 3dbench, chrisb, qloop.

Every run starts from a fresh copy of the pristine disk, held, with a fixed
seed: the guest's timeline is the same in every build. The harness boots to
the menu in fdauto.bat, presses the test's key, runs `lead_ms` of emulated
time untimed (loading), then times `window_ms` of emulated time. The guest
state at the end (16 MB of RAM, CPU and FPU registers) must hash the same in
every build and run, or the builds did not emulate the same thing and the
timing comparison is void.
"""
import argparse, hashlib, json, os, shutil, statistics, subprocess, sys, tempfile, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bench import Client, ROMS, reset_vm, headless_env  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
# The DOS VM: dos_p200 (Pentium 200) by default, BENCH_DOS_VM=dos_mmx233 for a Pentium MMX 233
VM = os.path.join(HERE, 'vm', os.environ.get('BENCH_DOS_VM', 'dos_p200'))
PRISTINE = os.path.join(HERE, 'dos', 'dosbench-pristine.img')

# key: set-1 scancode of the menu letter in fdauto.bat
TESTS = {
    'doom':     {'key': 0x20, 'lead_ms': 10000, 'window_ms': 20000},
    'quake':    {'key': 0x10, 'lead_ms': 10000, 'window_ms': 20000},
    'pcpbench': {'key': 0x19, 'lead_ms': 10000, 'window_ms': 20000},
    '3dbench':  {'key': 0x04, 'lead_ms': 10000, 'window_ms': 20000},
    'chrisb':   {'key': 0x2e, 'lead_ms': 5000, 'window_ms': 20000},
    # Quake's attract mode: its demos in a loop, rendered as fast as the CPU
    # allows, for as long as it runs. The load for a fast guest CPU.
    'qloop':    {'key': 0x26, 'lead_ms': 15000, 'window_ms': 20000},
}


def disk_geometry_bytes(vm):
    """The disk size the VM's hdd_01_parameters (sectors, heads, cylinders) declare."""
    for line in open(os.path.join(vm, '86box.cfg.template')):
        if line.startswith('hdd_01_parameters'):
            spt, hpc, cyl = (int(x) for x in line.split('=')[1].split(',')[:3])
            return spt * hpc * cyl * 512
    return 0


def launch(binary):
    reset_vm(VM)
    run = os.path.join(VM, 'run.img')
    shutil.copyfile(PRISTINE, run)
    os.chmod(run, 0o644)
    # A VM may declare a bigger disk than the image: the copy grows (sparse)
    # to it, the partition staying as it is. The Award BIOS of the ASUS CUBX
    # and P3B-F runs a disk of 1024 cylinders or fewer in CHS mode, and its
    # INT 13h extended read then fills the task file with an LBA but leaves
    # the LBA bit clear, so FreeDOS, which reads through INT 13h extensions,
    # gets the wrong sectors; a bigger disk runs in LBA mode.
    want = disk_geometry_bytes(VM)
    if want > os.path.getsize(run):
        with open(run, 'r+b') as f:
            f.truncate(want)
            # The partition's CHS end (64/15/63) matches a 16-head CHS
            # geometry, which the Award BIOS's auto detection keeps: mark it
            # as past CHS addressing (1023/254/63), as tools do for an LBA
            # partition, so the BIOS picks LBA mode.
            f.seek(446 + 5)
            f.write(bytes([0xfe, 0xff, 0xff]))
    sock = os.path.join(tempfile.mkdtemp(prefix='86dos'), 's')
    log = open(os.path.join(VM, 'bench-86box.log'), 'w')
    p = subprocess.Popen([binary, '--automation', 'unix:' + sock, '--automation-hold',
                          '--automation-seed', '1', '-P', VM, '-R', ROMS],
                         stdout=log, stderr=log, env=headless_env())
    return p, Client(sock, timeout=600)


def boot_to_menu(c):
    for _ in range(90):
        if c.cmd('wait text 1000 BENCH-MENU-READY').get('matched'):
            return
        c.cmd('key down 0x3b')   # F1 past the BIOS's CMOS error stop
        c.cmd('key up 0x3b')
    raise RuntimeError('DOS did not reach the benchmark menu')


def press(c, code):
    c.cmd(f'key down {code:#x}')
    c.cmd(f'key up {code:#x}')


def state_hash(c):
    """The guest's whole state that matters: all 16 MB of RAM and the CPU
    and FPU registers. Unlike a screenshot (the last frame the display
    thread took, which can lag a frame by host timing), this depends only
    on what was emulated."""
    h = hashlib.sha256()
    for addr in range(0, 16 << 20, 65536):
        h.update(bytes.fromhex(c.cmd(f'memr {addr} 65536')['data']))
    for cmd in ('regs', 'fpu'):
        r = c.cmd(cmd)
        h.update(json.dumps({k: v for k, v in r.items() if k not in ('ms', 'frames', 'held')}, sort_keys=True).encode())
    return h.hexdigest()[:16]


def shot_hash(c, path):
    c.cmd(f'screenshot {path}')
    return hashlib.sha256(open(path, 'rb').read()).hexdigest()[:16]


def run_once(binary, t, shots):
    p, c = launch(binary)
    try:
        boot_to_menu(c)
        press(c, t['key'])
        c.cmd(f"step {t['lead_ms']}")
        t0 = time.perf_counter()
        c.cmd(f"step {t['window_ms']}")
        wall = time.perf_counter() - t0
        h = state_hash(c)
        c.cmd('quit')
    finally:
        try:
            p.wait(timeout=20)
        except subprocess.TimeoutExpired:
            p.kill()
    return wall, h


def explore(binary, t, outdir):
    os.makedirs(outdir, exist_ok=True)
    p, c = launch(binary)
    try:
        boot_to_menu(c)
        press(c, t['key'])
        for i in range(1, 25):
            c.cmd('step 5000')
            c.cmd(f'screenshot {os.path.join(outdir, f"{i * 5:03d}s.png")}')
            try:
                rows = [bytes.fromhex(r).decode('cp437').rstrip() for r in c.cmd('text')['chars']]
                txt = [r for r in rows if r.strip()]
                print(f'{i * 5}s text:', ' / '.join(txt[-4:]))
                if any('BENCH-DONE' in r for r in rows):
                    break
            except RuntimeError:
                print(f'{i * 5}s graphics mode')
        c.cmd('quit')
    finally:
        try:
            p.wait(timeout=20)
        except subprocess.TimeoutExpired:
            p.kill()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('binary')
    ap.add_argument('test', choices=TESTS)
    ap.add_argument('--runs', type=int, default=3)
    ap.add_argument('--explore')
    a = ap.parse_args()
    t = TESTS[a.test]
    if a.explore:
        explore(a.binary, t, a.explore)
        return
    shots = tempfile.mkdtemp(prefix='86dosshots')
    res = [run_once(a.binary, t, shots) for _ in range(a.runs)]
    walls = [w for w, _ in res]
    hashes = sorted({h for _, h in res})
    med = statistics.median(walls)
    print(json.dumps({'test': a.test, 'emulated_ms': t['window_ms'],
                      'wall_s': [round(w, 3) for w in walls], 'median_s': round(med, 3),
                      'speed_x_realtime': round(t['window_ms'] / 1000 / med, 2),
                      'end_state': hashes, 'deterministic': len(hashes) == 1}))


if __name__ == '__main__':
    main()
