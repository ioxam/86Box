"""Run a DOS test to its end and print what the guest reports (its own score,
timed by the emulated clock). A host-side change must not move it.
Usage: python3 -I guestscore.py <86Box binary> <test> [max_s]"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dosbench import TESTS, launch, boot_to_menu, press

binary, test = sys.argv[1], sys.argv[2]
max_s = int(sys.argv[3]) if len(sys.argv) > 3 else 300
p, c = launch(binary)
try:
    boot_to_menu(c)
    press(c, TESTS[test]['key'])
    r = c.cmd(f'wait text {max_s * 1000} BENCH-DONE')
    if not r.get('matched'):
        print('did not finish'); sys.exit(1)
    rows = [bytes.fromhex(x).decode('cp437').rstrip() for x in c.cmd('text')['chars']]
    print(f"{test} finished at {r['ms']} ms:", ' | '.join(x.strip() for x in rows if x.strip())[-300:])
    c.cmd('quit')
finally:
    try:
        p.wait(timeout=20)
    except Exception:
        p.kill()
