"""Time 86Box running a fixed amount of guest work, unpaced.

Usage: python3 -I bench.py <86Box binary> <vm dir> [--step-ms N] [--runs N]

Starts 86Box held on a UNIX automation socket, lets the BIOS boot the
benchmark floppy (boot.S), then times `step N` (N ms of emulated time run as
fast as the host can) several times. Emulated time is fixed, so wall time is
the host's cost for that guest work; the guest's iteration counter at
0000:0600 must advance by the same amount in every build, or the guest work
differed and the comparison is void.
"""
import argparse, fcntl, json, os, shutil, socket, statistics, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
# The 86Box ROM set (https://github.com/86Box/roms): BENCH_ROMS, or roms/ here.
ROMS = os.environ.get('BENCH_ROMS', os.path.join(HERE, 'roms'))


class Client:
    def __init__(self, path, timeout=120):
        deadline = time.time() + 30
        while True:
            try:
                self.s = socket.socket(socket.AF_UNIX)
                self.s.connect(path)
                break
            except OSError:
                if time.time() > deadline:
                    raise
                time.sleep(0.1)
        self.s.settimeout(timeout)
        self.f = self.s.makefile('rb')

    def cmd(self, line):
        self.s.sendall(line.encode() + b'\n')
        r = json.loads(self.f.readline())
        if not r.get('ok'):
            raise RuntimeError(f'{line}: {r}')
        return r


def headless_env():
    """86Box under Qt's offscreen platform: no window, no focus stealing.
    Set BENCH_SHOW=1 to see the window."""
    env = dict(os.environ)
    if not env.get('BENCH_SHOW'):
        env['QT_QPA_PLATFORM'] = 'offscreen'
    return env


_vm_locks = {}


def lock_vm(vm):
    """One run at a time per VM folder: two would overwrite each other's
    config, saved state and disk copy. Held until this process exits."""
    if vm in _vm_locks:
        return
    f = open(os.path.join(vm, '.lock'), 'w')
    try:
        fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        raise SystemExit(f'{vm} is in use by another benchmark run')
    _vm_locks[vm] = f


def reset_vm(vm):
    """Every run starts from the same machine state: the template config
    (86Box rewrites 86box.cfg on exit) and no saved CMOS, RTC or flash
    (nvr/), which 86Box saves on exit and would carry into the next run."""
    lock_vm(vm)
    cfg = open(os.path.join(vm, '86box.cfg.template')).read().replace('@BENCH@', HERE)
    open(os.path.join(vm, '86box.cfg'), 'w').write(cfg)
    shutil.rmtree(os.path.join(vm, 'nvr'), ignore_errors=True)


def counter(c):
    d = bytes.fromhex(c.cmd('memr 0x600 2')['data'])
    return d[0] | d[1] << 8


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('binary')
    ap.add_argument('vm')
    ap.add_argument('--step-ms', type=int, default=5000)
    ap.add_argument('--runs', type=int, default=5)
    a = ap.parse_args()
    a.vm = os.path.abspath(a.vm)  # 86Box resolves a relative --vmpath elsewhere

    reset_vm(a.vm)
    sock = os.path.join(tempfile.mkdtemp(prefix='86bench'), 's')
    log = open(os.path.join(a.vm, 'bench-86box.log'), 'w')
    p = subprocess.Popen([a.binary, '--automation', 'unix:' + sock, '--automation-hold',
                          '--automation-seed', '1', '-P', a.vm, '-R', ROMS],
                         stdout=log, stderr=log, env=headless_env())
    try:
        c = Client(sock)
        info = c.cmd('info')
        # Boot: run until the boot sector's first bytes (cli; xor ax,ax) are at
        # 0000:7C00, pressing F1 now and then for a BIOS that stops on a
        # configuration error.
        booted = False
        for _ in range(60):
            if c.cmd('wait mem 1000 0x7c00 fa31c0').get('matched'):
                booted = True
                break
            c.cmd('key down 0x3b')
            c.cmd('key up 0x3b')
        if not booted:
            raise RuntimeError('guest did not boot the benchmark floppy')
        c.cmd('step 1000')          # warm up: first compiles, caches
        times, iters = [], []
        for _ in range(a.runs):
            n0 = counter(c)
            t0 = time.perf_counter()
            c.cmd(f'step {a.step_ms}')
            times.append(time.perf_counter() - t0)
            iters.append((counter(c) - n0) & 0xffff)
        c.cmd('quit')
    finally:
        try:
            p.wait(timeout=15)
        except subprocess.TimeoutExpired:
            p.kill()

    med = statistics.median(times)
    print(json.dumps({
        'vm': os.path.basename(a.vm.rstrip('/')),
        'machine': info.get('machine'), 'cpu': info.get('cpu'),
        'emulated_ms': a.step_ms, 'wall_s': [round(t, 3) for t in times],
        'median_s': round(med, 3), 'speed_x_realtime': round(a.step_ms / 1000 / med, 2),
        'guest_iterations': iters,
    }))


if __name__ == '__main__':
    main()
