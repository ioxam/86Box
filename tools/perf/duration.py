"""How long a DOS test keeps rendering: steps 1 s at a time from the key press
and reports when the screen stops changing for 3 s or DOS prints BENCH-DONE.
Usage: BENCH_DOS_VM=<vm> python3 -I duration.py <86Box binary> <test> [max_s]"""
import hashlib, os, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dosbench import TESTS, launch, boot_to_menu, press

binary, test = sys.argv[1], sys.argv[2]
max_s = int(sys.argv[3]) if len(sys.argv) > 3 else 120
shot = os.path.join(tempfile.mkdtemp(), 's.png')
p, c = launch(binary)
try:
    boot_to_menu(c)
    press(c, TESTS[test]['key'])
    last, same, end = None, 0, None
    for s in range(1, max_s + 1):
        c.cmd('step 1000')
        try:
            rows = [bytes.fromhex(r).decode('cp437') for r in c.cmd('text')['chars']]
            if any('BENCH-DONE' in r for r in rows):
                end = s
                break
        except RuntimeError:
            pass
        c.cmd(f'screenshot {shot}')
        h = hashlib.sha1(open(shot, 'rb').read()).hexdigest()
        same = same + 1 if h == last else 0
        last = h
        if same >= 3:
            end = s - 3
            break
    print(f'{test}: renders for about {end if end else ">" + str(max_s)} s of emulated time after the key press')
    c.cmd('quit')
finally:
    try:
        p.wait(timeout=20)
    except Exception:
        p.kill()
