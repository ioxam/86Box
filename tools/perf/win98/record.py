"""Usage: record.py <run name> <chunks>, with the VM started by start.sh.
Record speed every 3 s, a screenshot and a 30 s host profile chunk at a time, for N chunks."""
import json, os, socket, subprocess, sys, time
W = os.path.abspath(os.environ.get('BENCH_WIN98_VM', os.getcwd())); out = os.path.join(W, 'prof', sys.argv[1]); n = int(sys.argv[2])
pid = subprocess.run(['pgrep', '-f', 'MacOS/86Box --automation unix:' + W], capture_output=True, text=True).stdout.split()[0]
def cmd(line):
    s = socket.socket(socket.AF_UNIX); s.connect(os.path.join(W, 'auto.sock')); s.settimeout(30); f = s.makefile('rb')
    s.sendall(line.encode() + b'\n'); r = json.loads(f.readline()); s.close(); return r
log = open(os.path.join(out, 'speed.tsv'), 'w'); log.write('wall_s\tchunk\temulated_ms\tspeed_percent\n')
t0 = time.time()
for c in range(n):
    cmd(f'screenshot {os.path.join(out, f"chunk{c:02d}.png")}')
    sp = subprocess.Popen(['sample', pid, '30', '1', '-mayDie', '-file', os.path.join(out, f'chunk{c:02d}.txt')],
                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    while sp.poll() is None:
        r = cmd('info'); log.write(f'{time.time() - t0:.1f}\t{c}\t{r.get("ms")}\t{r.get("speed_percent")}\n'); log.flush()
        time.sleep(3)
print('recorded', n, 'chunks in', round(time.time() - t0), 's')
