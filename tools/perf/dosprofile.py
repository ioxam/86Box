"""Sample the host CPU while 86Box runs a DOS benchmark.

Usage: python3 -I dosprofile.py <86Box binary> <test> <out.txt> [--emulated-ms N] [--seconds S]

Boots the DOS suite disk as dosbench.py does, runs the test's lead untimed,
then runs `step N` (unpaced) while macOS `sample` records the process's
stacks every 1 ms. The report's "Sort by top of stack" section is self time;
JIT-generated code has no symbol and shows as ??? addresses.
"""
import argparse, os, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dosbench import TESTS, launch, boot_to_menu, press  # noqa: E402


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('binary')
    ap.add_argument('test', choices=TESTS)
    ap.add_argument('out')
    ap.add_argument('--emulated-ms', type=int, default=60000)
    ap.add_argument('--seconds', type=int, default=10)
    a = ap.parse_args()
    t = TESTS[a.test]
    p, c = launch(a.binary)
    try:
        boot_to_menu(c)
        press(c, t['key'])
        c.cmd(f"step {t['lead_ms']}")
        # sample needs a few seconds to attach: start it first, wait until it
        # says it is sampling, and only then let emulated time run.
        sp = subprocess.Popen(['sample', str(p.pid), str(a.seconds), '1', '-mayDie', '-file', a.out],
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        for line in sp.stdout:
            if 'Sampling process' in line:
                break
        t0 = time.perf_counter()
        c.cmd(f'step {a.emulated_ms}')
        wall = time.perf_counter() - t0
        sp.wait()
        print(f"step {a.emulated_ms} ms took {wall:.2f} s wall; sampled {a.seconds} s")
        if wall > a.seconds - 0.5:
            print('warning: the step outlasted sampling; lower --emulated-ms')
        c.cmd('quit')
    finally:
        try:
            p.wait(timeout=20)
        except subprocess.TimeoutExpired:
            p.kill()


if __name__ == '__main__':
    main()
