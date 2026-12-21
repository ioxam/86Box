"""DOS benchmarks in real DOS mode, before Windows starts.

Nothing is sent to the guest: in the run's own disk copy (never the golden image)
MSDOS.SYS gets BootGUI=0, so the machine boots to the DOS prompt as F8 > "Command
prompt only" would, and AUTOEXEC.BAT runs C:\\BENCH\\DOSBENCH.BAT, then WIN. Windows
then starts as usual, the runner runs the rest of the job and powers off; run.py
reads C:\\BENCH\\DOSRES afterwards.

Tests, from PhilsComputerLab's DOS Benchmark Pack in C:\\dosbench\\MARKS:
  doom        Doom 1.9 shareware, timedemo demo3, max details   dos_doom_fps
  doommin     the same, min details                            dos_doommin_fps
  quake       Quake 1.06 timedemo demo1, 320x200               dos_quake_fps
  quake640    the same, 640x480 (VESA)                         dos_quake640_fps
  pcpbench    PC Player 3D benchmark, 320x200                  dos_pcpbench_fps
  pcpbench640 the same, 640x480 (VESA)                         dos_pcpbench640_fps
  chris       Chris's 3D benchmark, 320x200                    dos_chris_fps (OCR)
  chris640    the same, 640x480 (VESA)                         dos_chris640_fps (OCR)
Each test's output goes to <SHORT>.TXT; its screen is held 9 s afterwards (a
show window for the OCR). DOSTIME.TXT has the RTC's time at each begin/end (see
RTCTIME), so each test gets a speed window like the Windows tests.
"""
import datetime
import re

import w98

MARKS = r'C:\dosbench\MARKS'
OUT = r'C:\BENCH\DOSRES'

# Quake stays in its demo loop after a timedemo: the config waits out demo1's 969
# frames (a wait is one frame) with room to spare, then quits from the console (a
# quit from the game would ask "are you sure?"). The waits are nested aliases:
# 1300 of them in the file would overflow Quake's 8 KB command buffer.


def quake_cfg(mode):
    return '\n'.join([
        'alias w10 "wait;wait;wait;wait;wait;wait;wait;wait;wait;wait"',
        'alias w100 "w10;w10;w10;w10;w10;w10;w10;w10;w10;w10"',
        f'exec {mode}',
        # A demo list: without one, the end of the timedemo leaves the demo
        # "playing" and the timedemo line is never printed.
        'startdemos demo1',
        'w100;w100;w100;w100;w100;w100;w100;w100;w100;w100;w100;w100;w100',
        'toggleconsole', 'quit']) + '\n'


# Output files are <short name>.TXT: DOS truncates names to 8.3.
# RTCTIME.COM waits for the CMOS real-time clock's next second and prints it,
# "hh:mm:ss". DOS's own TIME counts timer ticks, which games that reprogram the
# timer (Doom, Quake) throw off by tens of seconds; the RTC runs on emulated time
# (run.py watch()), so a stamp is exact at its tick. It only reads (setting DOS's
# time would write the RTC). 8086 code, assembled by asm():
#   mov ah,2 / int 1Ah           CH:CL:DH = hours:minutes:seconds, BCD
#   ... until DH changes
#   print CH ':' CL ':' DH CR LF (a BCD byte prints as two hex digits), exit
RTCTIME = [
    'B402', 'CD1A', '88F3',                       # mov ah,2 / int 1Ah / mov bl,dh
    'B402CD1A38DE74F8',                           # again: same / cmp dh,bl / je again
    '52', '51',                                   # push dx / push cx
    '88E8', ('call', 'pbcd'), 'B23A', ('call', 'pch'),   # mov al,ch ; ':'
    '59', '88C8', ('call', 'pbcd'), 'B23A', ('call', 'pch'),  # pop cx / mov al,cl ; ':'
    '5A', '88F0', ('call', 'pbcd'),               # pop dx / mov al,dh
    'B20D', ('call', 'pch'), 'B20A', ('call', 'pch'),     # CR LF
    'B8004C', 'CD21',                             # exit
    ('label', 'pbcd'),                            # print AL as two digits
    '50', 'C0E804', '0430', '88C2', ('call', 'pch'),      # push ax / shr al,4 / add al,'0' / mov dl,al
    '58', '240F', '0430', '88C2', ('call', 'pch'), 'C3',  # pop ax / and al,0Fh / add al,'0' / mov dl,al / ret
    ('label', 'pch'),                             # print DL, keep AX
    '50', 'B402', 'CD21', '58', 'C3',
]


def asm(items):
    """Bytes of hex strings, ('label', name) and ('call', name) (E8 rel16)."""
    pos, labels = 0, {}
    for it in items:
        if isinstance(it, tuple) and it[0] == 'label':
            labels[it[1]] = pos
        else:
            pos += 3 if isinstance(it, tuple) else len(bytes.fromhex(it))
    out = bytearray()
    for it in items:
        if isinstance(it, tuple):
            if it[0] == 'call':
                out += b'\xE8' + (labels[it[1]] - (len(out) + 3)).to_bytes(2, 'little', signed=True)
        else:
            out += bytes.fromhex(it)
    return bytes(out)


# Output files are <short name>.TXT: DOS truncates names to 8.3.
SHORT = {'doom': 'DOOM', 'doommin': 'DOOMMIN', 'quake': 'QUAKE', 'quake640': 'QUAKE640',
         'pcpbench': 'PCPB', 'pcpbench640': 'PCPB640', 'chris': 'CHRIS', 'chris640': 'CHRIS640'}

TESTS = {
    'doom': ('DOOMS', 'doom -config max.cfg -timedemo demo3 -nosound', None),
    'doommin': ('DOOMS', 'doom -config min.cfg -timedemo demo3 -nosound', None),
    'quake': ('QUAKES', 'quake -nosound -nocdaudio -condebug +timedemo demo1 +exec bench0.cfg', ('ID1/BENCH0.CFG', 'mode0.cfg')),
    'quake640': ('QUAKES', 'quake -nosound -nocdaudio -condebug +timedemo demo1 +exec bench12.cfg', ('ID1/BENCH12.CFG', 'mode12.cfg')),
    'pcpbench': ('PCPBENCH', 'pcpbench /vgamode /once', None),
    'pcpbench640': ('PCPBENCH', 'pcpbench 101 /once', None),
    'chris': ('CHRISB', 'bench', None),
    'chris640': ('CHRISB', 'svgabnch', None),
}


def bat(tests):
    """DOSBENCH.BAT for these tests."""
    t = OUT + r'\DOSTIME.TXT'
    stamp = lambda ev: [f'echo {ev} >> {t}', rf'C:\BENCH\RTCTIME.COM >> {t}']
    lines = ['@echo off', 'C:', f'if not exist {OUT}\\NUL md {OUT}', f'echo.|date > {t}']
    for name in tests:
        folder, cmd, _ = TESTS[name]
        out = f'{OUT}\\{SHORT[name]}.TXT'
        lines += [f'cd {MARKS}\\{folder}']
        if name.startswith('quake'):
            lines += [r'if exist ID1\QCONSOLE.LOG del ID1\QCONSOLE.LOG']
        lines += stamp(f'begin dos_{name}') + [f'{cmd} > {out}'] + stamp(f'end dos_{name}')
        if name.startswith('quake'):
            lines += [rf'copy ID1\QCONSOLE.LOG {out} > NUL']
        # Hold the result on screen for the OCR: CHOICE with a 6 s timeout.
        lines += stamp(f'show dos_{name}') + [r'C:\dosbench\choice.exe /n /c:yn /t:y,9 > NUL'] + stamp(f'hide dos_{name}')
    lines += [r'cd \BENCH', 'echo done >> ' + t]
    return '\n'.join(lines) + '\n'


def prepare(img, tests):
    """Set up the disk copy to run these DOS tests before Windows starts."""
    unknown = [t for t in tests if t not in TESTS]
    if unknown:
        raise SystemExit(f'unknown DOS tests {unknown}; known: {", ".join(TESTS)}')
    w98.put_text(img, bat(tests), '::/BENCH/DOSBENCH.BAT')
    w98.put_bytes(img, asm(RTCTIME), '::/BENCH/RTCTIME.COM')
    for name in tests:
        cfg = TESTS[name][2]
        if cfg:
            w98.put_text(img, quake_cfg(cfg[1]), f'::/dosbench/MARKS/{TESTS[name][0]}/{cfg[0]}')
    w98.put_text(img, '@echo off\ncall C:\\BENCH\\DOSBENCH.BAT\nwin\n', '::/AUTOEXEC.BAT')
    msdos = w98.mtools('mtype', img, '::/MSDOS.SYS').stdout
    if 'BootGUI=1' not in msdos:
        raise RuntimeError('MSDOS.SYS has no BootGUI=1')
    w98.mtools('mattrib', img, '-r', '-s', '-h', '::/MSDOS.SYS')
    w98.put_text(img, msdos.replace('\r\n', '\n').replace('BootGUI=1', 'BootGUI=0'), '::/MSDOS.SYS')
    w98.mtools('mattrib', img, '+r', '+s', '+h', '::/MSDOS.SYS')


def steps(text):
    """DOSTIME.TXT -> steps like the runner's ({'clock', 'event', 'detail'}).
    "Current date is Mon 12/21/2026" once, then pairs of an event line and the
    RTC's "hh:mm:ss" (24 h)."""
    m = re.search(r'Current date is \w+ (\d+)[-/](\d+)[-/](\d+)', text)
    if not m:
        return []
    month, day, year = (int(x) for x in m.groups())
    out, event = [], None
    for line in text.splitlines():
        line = line.strip()
        e = re.match(r'(begin|end|show|hide) (\S+)$', line)
        if e:
            event = e.groups()
            continue
        t = re.match(r'(\d\d):(\d\d):(\d\d)$', line)
        if t and event:
            h, mi, s = (int(x) for x in t.groups())
            clock = datetime.datetime(year, month, day, h, mi, s)
            out.append({'tick': None, 'clock': clock.strftime('%Y-%m-%d %H:%M:%S.%f')[:-3],
                        'event': event[0], 'detail': event[1]})
            event = None
    return out


def results(files):
    """{'DOOM.TXT': text, ...} (the files of C:\\BENCH\\DOSRES) -> scores."""
    out = {}
    by_file = {f'{v}.TXT': k for k, v in SHORT.items()}
    for fname, text in files.items():
        name = by_file.get(fname.upper())
        if not name:
            continue
        key = f'dos_{name}_fps'
        if name.startswith('doom'):
            g = re.search(r'timed (\d+) gametics in (\d+) realtics', text)
            if g:
                out[key] = round(35 * int(g.group(1)) / int(g.group(2)), 2)
        elif name.startswith('quake'):
            g = re.search(r'(\d+) frames\s+([\d.]+) seconds\s+([\d.]+) fps', text)
            if g:
                out[key] = float(g.group(3))
        elif name.startswith('chris'):
            continue  # writes to the screen only: read by the OCR (scores.PARSERS)
        else:
            g = re.search(r'([\d.]+) fps', text)
            if g:
                out[key] = float(g.group(1))
        if key not in out:
            out[f'dos_{name}_error'] = 'no score in its output: ' + ' '.join(text.split())[-200:]
    return out
