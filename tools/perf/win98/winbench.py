"""Windows 98 benchmark: boot a fresh clone of the snapshot, start AIDA64's
System Stability Test, then time fixed spans of emulated time, unpaced.
Usage: python3 -I winbench.py <86Box binary> [--explore] [--runs N] [--window-ms N]"""
import argparse, json, os, shutil, socket, subprocess, sys, tempfile, time
HERE = os.path.dirname(os.path.abspath(__file__))
# Snapshot data (snap.VHD, nvr.snap), run folder and screenshots live in
# BENCH_WIN98; the ROM set in BENCH_WIN98_ROMS (default BENCH_WIN98/roms).
DATA = os.path.abspath(os.environ.get('BENCH_WIN98', os.path.join(HERE, 'data')))
ROMS = os.path.abspath(os.environ.get('BENCH_WIN98_ROMS', os.path.join(DATA, 'roms')))
SC = {'r': 0x13, '3': 0x04, 'b': 0x30, 'f6': 0x40, 'f5': 0x3f, 'esc': 0x01, 'enter': 0x1c, 'a': 0x1e, 'alt': 0x38, 't': 0x14, 's': 0x1f, 'down': 0x150, 'up': 0x148, 'tab': 0x0f, 'space': 0x39}

class VM:
    def __init__(self, binary, softfloat=False):
        run = os.path.join(DATA, 'run'); shutil.rmtree(run, ignore_errors=True); os.makedirs(run)
        cfg = open(os.path.join(HERE, '86box.cfg.template')).read()
        if softfloat:
            cfg = cfg.replace('cpu_use_dynarec = 1', 'cpu_use_dynarec = 1\nfpu_softfloat = 1')
        open(os.path.join(run, '86box.cfg'), 'w').write(cfg)
        subprocess.run(['cp', '-c', os.path.join(DATA, 'snap.VHD'), os.path.join(run, 'run.VHD')], check=True)
        shutil.copytree(os.path.join(DATA, 'nvr.snap'), os.path.join(run, 'nvr'))
        self.sock = os.path.join(tempfile.mkdtemp(prefix='86win'), 's'); self.run = run
        env = dict(os.environ)
        if not env.get('BENCH_SHOW'): env['QT_QPA_PLATFORM'] = 'offscreen'
        self.p = subprocess.Popen([binary, '--automation', 'unix:' + self.sock, '--automation-hold', '--automation-seed', '1', '--assume_moved_vm',
                                   '-P', run, '-R', ROMS], stdout=open(os.path.join(run, 'log.txt'), 'w'), stderr=subprocess.STDOUT, env=env)
        for _ in range(300):
            try:
                self.s = socket.socket(socket.AF_UNIX); self.s.connect(self.sock); break
            except OSError:
                time.sleep(0.1)
        self.s.settimeout(1200); self.f = self.s.makefile('rb')
    def cmd(self, line):
        self.s.sendall(line.encode() + b'\n'); r = json.loads(self.f.readline())
        if not r.get('ok'): raise RuntimeError(f'{line}: {r}')
        return r
    def press(self, name):
        self.cmd(f'key down {SC[name]:#x}'); self.cmd(f'key up {SC[name]:#x}')
    def combo(self, a, b):
        self.cmd(f'key down {SC[a]:#x} {SC[b]:#x}'); self.cmd(f'key up {SC[b]:#x} {SC[a]:#x}')
    def shot(self, name):
        self.cmd(f'screenshot {os.path.join(DATA, "shots", name + ".png")}')
    def quit(self):
        try: self.cmd('quit')
        except Exception: pass
        try: self.p.wait(timeout=30)
        except subprocess.TimeoutExpired: self.p.kill()

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('binary'); ap.add_argument('--explore', action='store_true')
    ap.add_argument('--runs', type=int, default=3); ap.add_argument('--window-ms', type=int, default=20000)
    a = ap.parse_args(); os.makedirs(os.path.join(DATA, 'shots'), exist_ok=True)
    vm = VM(a.binary)
    try:
        if a.explore:
            for t in range(10, 121, 10):
                vm.cmd(f'step 10000'); vm.shot(f'x{t:03d}'); print('shot at', t, 's', flush=True)
            return
        # Network logon: cancel. Then the wizard for the monitor the
        # snapshot still has pending: cancel.
        vm.cmd('step 80000'); vm.press('esc'); vm.cmd('step 10000')
        vm.press('esc'); vm.cmd('step 10000'); vm.shot('desk')
        # AIDA64 from its desktop icon, then Tools > System Stability Test
        # (the fifth entry), then Start (Alt+S): CPU, FPU, cache, memory.
        vm.press('a'); vm.press('enter'); vm.cmd('step 40000')
        vm.combo('alt', 't'); vm.cmd('step 1500')
        for _ in range(4):
            vm.press('down'); vm.cmd('step 300')
        vm.press('enter'); vm.cmd('step 15000')
        vm.combo('alt', 's'); vm.cmd('step 15000')
        vm.shot('stress'); vm.cmd('step 10000')
        walls = []
        for _ in range(a.runs):
            t0 = time.perf_counter(); vm.cmd(f'step {a.window_ms}'); walls.append(time.perf_counter() - t0)
        vm.shot('end')
        med = sorted(walls)[len(walls) // 2]
        print(json.dumps({'test': 'win98-aida64-sst', 'emulated_ms': a.window_ms, 'wall_s': [round(w, 3) for w in walls],
                          'median_s': round(med, 3), 'speed_x_realtime': round(a.window_ms / 1000 / med, 2)}))
    finally:
        vm.quit()

if __name__ == '__main__':
    main()
