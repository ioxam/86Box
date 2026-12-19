"""Run fputest.S in 86Box and print a hash of its stored results.
Usage: python3 -I fputest.py <86Box binary> [--interp]"""
import hashlib, json, os, shutil, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bench import Client, ROMS, reset_vm, headless_env

HERE = os.path.dirname(os.path.abspath(__file__))


def main():
    vm = os.path.join(HERE, 'vm', 'fputest')
    reset_vm(vm)
    if '--interp' in sys.argv:
        cfg = os.path.join(vm, '86box.cfg')
        open(cfg, 'w').write(open(cfg).read().replace('cpu_use_dynarec = 1', 'cpu_use_dynarec = 0'))
    sock = os.path.join(tempfile.mkdtemp(prefix='86fpu'), 's')
    p = subprocess.Popen([sys.argv[1], '--automation', 'unix:' + sock, '--automation-hold',
                          '--automation-seed', '1', '-P', vm, '-R', ROMS],
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env=headless_env())
    try:
        c = Client(sock, timeout=600)
        done = False
        for _ in range(120):
            if c.cmd('wait mem 1000 0x600 efbe').get('matched'):
                done = True
                break
            c.cmd('key down 0x3b')
            c.cmd('key up 0x3b')
        if not done:
            raise RuntimeError('fputest did not finish')
        buf = bytes.fromhex(c.cmd('memr 131072 65536')['data'])
        chk = c.cmd('memr 0x604 4')['data']
        print(json.dumps({'results_sha': hashlib.sha256(buf).hexdigest()[:16], 'xor_checksum': chk,
                          'finished_ms': c.cmd('status')['ms']}))
        c.cmd('quit')
    finally:
        try:
            p.wait(timeout=20)
        except subprocess.TimeoutExpired:
            p.kill()


if __name__ == '__main__':
    main()
