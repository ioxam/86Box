"""Send automation commands to the running VM. Usage: ctl.py 'cmd' ['cmd'...]
   'shot NAME'  screenshot to shots/NAME.png      'screen'      print the text screen
   'keys TEXT'  type ASCII text                    'press NAMES' named keys (enter esc tab f1..f12 up...)
   'combo A+B'  hold A while pressing B (e.g. alt+f, ctrl+esc)   'regs' short register summary"""
import json, os, socket, sys
# The VM folder started by start.sh: BENCH_WIN98_VM, or the current folder.
HERE = os.path.abspath(os.environ.get('BENCH_WIN98_VM', os.getcwd()))
SC = {'esc': 0x01, 'enter': 0x1c, 'tab': 0x0f, 'space': 0x39, 'bksp': 0x0e, 'up': 0x148, 'down': 0x150,
      'left': 0x14b, 'right': 0x14d, 'alt': 0x38, 'shift': 0x2a, 'ctrl': 0x1d, 'win': 0x15b,
      'pgdn': 0x151, 'pgup': 0x149, 'home': 0x147, 'end': 0x14f, 'del': 0x153}
for i, code in enumerate([0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x40, 0x41, 0x42, 0x43, 0x44, 0x57, 0x58]):
    SC[f'f{i + 1}'] = code
KEYS = {}
for row, codes in (('1234567890-=', range(0x02, 0x0e)), ('qwertyuiop[]', range(0x10, 0x1c)),
                   ("asdfghjkl;'`", list(range(0x1e, 0x29)) + [0x29]), ('zxcvbnm,./', range(0x2c, 0x36))):
    for ch, code in zip(row, codes):
        KEYS[ch] = (code, False)
for ch, base in zip('!@#$%^&*()_+', '1234567890-='):
    KEYS[ch] = (KEYS[base][0], True)
for ch in 'abcdefghijklmnopqrstuvwxyz':
    KEYS[ch.upper()] = (KEYS[ch][0], True)
    SC[ch] = KEYS[ch][0]
KEYS[' '] = (0x39, False); KEYS[':'] = (0x27, True); KEYS['\\'] = (0x2b, False); KEYS['"'] = (0x28, True)
s = socket.socket(socket.AF_UNIX); s.connect(os.path.join(HERE, 'auto.sock')); s.settimeout(3600); f = s.makefile('rb')
def cmd(line):
    s.sendall(line.encode() + b'\n'); return json.loads(f.readline())
for a in sys.argv[1:]:
    if a.startswith('shot '):
        os.makedirs(os.path.join(HERE, 'shots'), exist_ok=True)
        r = cmd('screenshot ' + os.path.join(HERE, 'shots', a[5:] + '.png'))
        print('shot', a[5:], r.get('w'), r.get('h'), r.get('error', ''))
    elif a == 'screen':
        r = cmd('text')
        if not r.get('ok'): print('text:', r.get('error')); continue
        for row in r['chars']:
            t = bytes.fromhex(row).decode('cp437').rstrip()
            if t.strip(): print('|', t)
    elif a.startswith('keys '):
        for ch in a[5:]:
            code, shift = KEYS[ch]
            for q in ((f'key down 0x2a {code:#x}', f'key up {code:#x} 0x2a') if shift else (f'key down {code:#x}', f'key up {code:#x}')):
                cmd(q)
        print('typed', len(a) - 5, 'chars')
    elif a.startswith('press '):
        for name in a[6:].split():
            code = SC[name]; cmd(f'key down {code:#x}'); cmd(f'key up {code:#x}')
        print('pressed', a[6:])
    elif a.startswith('combo '):
        parts = [SC[p] for p in a[6:].split('+')]
        cmd('key down ' + ' '.join(f'{c:#x}' for c in parts)); cmd('key up ' + ' '.join(f'{c:#x}' for c in reversed(parts)))
        print('combo', a[6:])
    elif a == 'speed':
        r = cmd('info'); print('emulated ms', r.get('ms'), 'speed', r.get('speed_percent'), '%', 'machine', r.get('machine'), r.get('cpu'))
    elif a == 'regs':
        r = cmd('regs'); print('cs:ip %04x:%08x cr0 %08x' % (r['cs'], r['eip'], r['cr0']))
    else:
        r = cmd(a); print(json.dumps(r)[:400])
