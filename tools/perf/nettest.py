"""Boot a DOS VM with an NE2000 PCI on a network backend, measure the network
thread's load while held, then time how long 86Box takes to quit.
Usage: python3 -I nettest.py <86Box binary> <none|slirp>"""
import json, os, re, shutil, socket, subprocess, sys, tempfile, time
binary, backend = sys.argv[1], sys.argv[2]
HERE = os.path.dirname(os.path.abspath(__file__))
PERF = HERE
ROMS = os.environ.get('BENCH_ROMS', os.path.join(HERE, 'roms'))
vm = tempfile.mkdtemp(prefix='nettest-' + backend + '-')
cfg = open(os.path.join(PERF, 'vm/p200_dyn/86box.cfg.template')).read().replace('@BENCH@', PERF)
cfg += f'\n[Network]\nnet_01_card = ne2kpci\nnet_01_link = 0\nnet_01_net_type = {backend}\n'
open(os.path.join(vm, '86box.cfg'), 'w').write(cfg)
sock = os.path.join(tempfile.mkdtemp(), 's'); env = dict(os.environ, QT_QPA_PLATFORM='offscreen')
p = subprocess.Popen([binary, '--automation', 'unix:' + sock, '--automation-hold', '-P', vm, '-R',
                      ROMS], stdout=open(os.path.join(vm, 'log.txt'), 'w'),
                     stderr=subprocess.STDOUT, env=env)
for _ in range(300):
    try: s = socket.socket(socket.AF_UNIX); s.connect(sock); break
    except OSError: time.sleep(0.1)
f = s.makefile('rb')
def cmd(l): s.sendall(l.encode() + b'\n'); return json.loads(f.readline())
cmd('step 3000')
out = os.path.join(vm, 'sample.txt')
subprocess.run(['sample', str(p.pid), '3', '1', '-mayDie', '-file', out], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
txt = open(out).read() if os.path.exists(out) else ''
m = re.search(r'^\s+(\d+) Thread_\d+: (net_\w+_thread)\n((?:\s+[+!:| ].*\n)*)', txt, re.M)
busy = 'thread not found'
if m:
    total = int(m.group(1)); body = m.group(3)
    waits = sum(int(x) for x in re.findall(r'(\d+) (?:__poll|poll\s+\(in libsystem_kernel|__psynch_cvwait|kevent)', body))
    inbin = sum(int(x) for x in re.findall(r'(\d+) poll\s+\(in 86Box\)', body))
    busy = f'{m.group(2)}: {total} samples, waiting in libc poll {waits}, inside 86Box\'s own "poll" {inbin}'
crashed = p.poll() is not None
t0 = time.time()
if not crashed:
    try: cmd('quit')
    except Exception: pass
try: p.wait(timeout=15); exit_s = round(time.time() - t0, 2)
except subprocess.TimeoutExpired: exit_s = None; p.kill()
print(json.dumps({'backend': backend, 'net_thread': busy, 'crashed_before_quit': crashed,
                  'exit_code': p.returncode, 'quit_took_s': exit_s if exit_s is not None else 'HUNG (>15 s, killed)'}))
