#!/usr/bin/env python3
"""guest.py <job>: one start of 86Box with one or more programs in it, on this computer (Mac, Linux or Windows). regress starts it.

<job> is base64 of JSON: the run from programs.py plus binary, roms, disk (folder), folder (for this run), env. The last line
printed is "RESULT " and JSON: the measured pieces, checksums of 86Box and of this script, how 86Box ended, and of a failed run its
picture and log. The machine is held and advanced in emulated milliseconds, so every build
does the same work; its clock does not come from the host. Works on a copy of the disk and deletes it at the end."""
import base64
import ctypes
import glob
import hashlib
import json
import os
import re
import shutil
import signal
import socket
import struct
import subprocess
import sys
import threading
import time

MAC, WIN = sys.platform == 'darwin', os.name == 'nt'
HERE = os.path.dirname(os.path.abspath(__file__))
OWN = {'Xvfb', 'perf', 'WindowServer', 'ps'}     # not "other programs": they work for the run itself, as 86Box and this script do
KERNEL = 0.2                                     # of a core: the Mac's kernel_task (12 to 16% when quiet) is in the total, but no program and not shown by ps


# --- processor time ----------------------------------------------------------------------------------------------------
if MAC:
    LIB = ctypes.CDLL('/usr/lib/libproc.dylib')
    LEVELS = int(subprocess.run(['sysctl', '-n', 'hw.nperflevels'], capture_output=True, text=True).stdout)
    LIBC = ctypes.CDLL('/usr/lib/libSystem.dylib')
    MACHINE = LIBC.mach_host_self()
if WIN:
    from ctypes import wintypes
    K = ctypes.WinDLL('kernel32', use_last_error=True)

    class ThreadEntry(ctypes.Structure):
        _fields_ = [('size', wintypes.DWORD), ('usage', wintypes.DWORD), ('tid', wintypes.DWORD), ('pid', wintypes.DWORD),
                    ('base', wintypes.LONG), ('delta', wintypes.LONG), ('flags', wintypes.DWORD)]
    K.CreateToolhelp32Snapshot.restype = K.OpenThread.restype = K.OpenProcess.restype = K.CreateFileW.restype = wintypes.HANDLE


def windows_times(function, handle, n):
    t = [ctypes.c_uint64() for _ in range(n)]
    function(*([wintypes.HANDLE(handle)] if handle else []), *map(ctypes.byref, t))
    return [x.value / 1e7 for x in t]


def threads(pid):
    """{thread: (name, seconds of processor time, instructions on the Mac, processor cycles on Windows)}"""
    out = {}
    if MAC:
        ids = (ctypes.c_uint64 * 512)()
        n = LIB.proc_pidinfo(pid, 28, ctypes.c_uint64(0), ids, 4096) // 8
        for t in ids[:n]:
            a, b = ctypes.create_string_buffer(112), ctypes.create_string_buffer(8 + 40 * LEVELS)
            LIB.proc_pidinfo(pid, 15, ctypes.c_uint64(t), a, 112)
            LIB.proc_pidinfo(pid, 34, ctypes.c_uint64(t), b, len(b))
            user, system = struct.unpack_from('<2Q', a.raw, 0)
            out[t] = a.raw[48:112].split(b'\0')[0].decode(errors='replace'), (user + system) / 1e9, sum(
                struct.unpack_from('<Q', b.raw, 8 + 40 * i)[0] for i in range(LEVELS))
    elif WIN:
        snap, e = K.CreateToolhelp32Snapshot(4, 0), ThreadEntry()
        e.size = ctypes.sizeof(e)
        more = K.Thread32First(wintypes.HANDLE(snap), ctypes.byref(e))
        while more:
            handle = K.OpenThread(0x0800, False, e.tid) if e.pid == pid else None
            if handle:
                name, text = ctypes.c_void_p(), ''
                if K.GetThreadDescription(wintypes.HANDLE(handle), ctypes.byref(name)) >= 0 and name.value:
                    text = ctypes.wstring_at(name.value)
                    K.LocalFree(name)
                cycles = ctypes.c_uint64()       # GetThreadTimes counts in steps of 15.6 ms, too coarse for short pieces
                K.QueryThreadCycleTime(wintypes.HANDLE(handle), ctypes.byref(cycles))
                out[e.tid] = text, sum(windows_times(K.GetThreadTimes, handle, 4)[2:]), cycles.value
                K.CloseHandle(wintypes.HANDLE(handle))
            more = K.Thread32Next(wintypes.HANDLE(snap), ctypes.byref(e))
        K.CloseHandle(wintypes.HANDLE(snap))
    else:
        for t in os.listdir(f'/proc/{pid}/task'):
            try:
                out[int(t)] = (open(f'/proc/{pid}/task/{t}/comm').read().strip(),
                               int(open(f'/proc/{pid}/task/{t}/schedstat').read().split()[0]) / 1e9, 0)
            except (FileNotFoundError, ProcessLookupError):
                pass
    return out


def clock_text(t):
    """[[dd-]hh:]mm:ss.cc as ps prints it, in seconds"""
    days, _, rest = t.rpartition('-')
    s = 0.0
    for x in rest.split(':'):
        s = 60 * s + float(x)
    return s + 86400 * int(days or 0)


def programs_time():
    """What every program on this computer has used so far: {(pid, name): seconds}, and (0, 'all') for all together: programs that
    began and ended between two readings are only in that. On Windows nothing else."""
    if MAC:
        text = subprocess.run(['ps', '-Ao', 'pid=,time=,comm='], capture_output=True, text=True).stdout
        rows = (line.split(None, 2) for line in text.splitlines())
        out = {(int(p), os.path.basename(c)): clock_text(t) for p, t, c in rows}
        ticks, n = (ctypes.c_uint32 * 4)(), ctypes.c_uint32(4)              # user, system, idle, nice, of all cores
        if LIBC.host_statistics(MACHINE, 3, ticks, ctypes.byref(n)):
            raise RuntimeError('host_statistics failed')
        out[0, 'all'] = (ticks[0] + ticks[1] + ticks[3]) / os.sysconf('SC_CLK_TCK')
        return out
    if WIN:
        idle, kernel, user = windows_times(K.GetSystemTimes, None, 3)
        return {(0, 'all'): kernel + user - idle}
    out, tick = {}, os.sysconf('SC_CLK_TCK')
    for f in glob.glob('/proc/[0-9]*/stat'):
        try:
            head, rest = open(f).read().rsplit(')', 1)
        except (FileNotFoundError, ProcessLookupError):
            continue
        rest = rest.split()
        out[int(head.split()[0]), head.split('(', 1)[1]] = (int(rest[11]) + int(rest[12])) / tick
    busy = list(map(int, open('/proc/stat').readline().split()[1:9]))
    out[0, 'all'] = (sum(busy) - busy[3] - busy[4]) / tick             # the times of the kernel's short threads are far too high one by one
    return out


def others(before, after, own, seconds, pid):
    """Load by other programs between two readings of programs_time(): (% of a core, the largest). own, pid: 86Box's processor time and process"""
    if WIN:
        return 100 * max(0.0, after[0, 'all'] - before[0, 'all'] - own) / seconds, ''
    used = {k: v - before.get(k, 0.0) for k, v in after.items()}
    total = used.pop((0, 'all'))
    own = max(own, sum(v for k, v in used.items() if k[0] == pid))         # with the threads that have ended
    helpers = sum(v for k, v in used.items() if k[1] in OWN or k[0] == os.getpid())
    foreign = {k: v for k, v in used.items() if k[1] not in OWN and k[0] not in (pid, os.getpid())}
    top = max(foreign, key=foreign.get, default=(0, ''))
    if MAC:                                      # what ps shows, and what it does not show: programs that began and ended in between
        unseen = total - sum(used.values()) - KERNEL * seconds
        return 100 * (sum(foreign.values()) + max(0.0, unseen)) / seconds, top[1]
    return 100 * max(0.0, total - own - helpers) / seconds, top[1]


# --- the copy of the disk ----------------------------------------------------------------------------------------------
def copy_disk(source, target):
    if MAC:
        subprocess.run(['cp', '-c', source, target], check=True)
    elif not WIN:
        subprocess.run(['cp', '--sparse=always', source, target], check=True)
    else:                                        # only the blocks that hold something; the list of them is kept beside the disk
        block, size, index = 1 << 20, os.path.getsize(source), source + '.blocks'
        if not os.path.exists(index) or os.path.getmtime(index) < os.path.getmtime(source):
            with open(source, 'rb') as f:
                used = [i for i in range(-(-size // block)) if any(f.read(block))]
            json.dump(used, open(index, 'w'))
        open(target, 'wb').close()
        h, n = wintypes.HANDLE(K.CreateFileW(ctypes.c_wchar_p(target), 0x40000000, 0, None, 3, 0, None)), wintypes.DWORD()
        K.DeviceIoControl(h, 0x000900c4, None, 0, None, 0, ctypes.byref(n), None)    # FSCTL_SET_SPARSE
        K.CloseHandle(h)
        with open(source, 'rb') as f, open(target, 'r+b') as g:
            g.truncate(size)
            for i in json.load(open(index)):
                f.seek(i * block)
                g.seek(i * block)
                g.write(f.read(block))
    os.chmod(target, 0o644)


def copy_nvr(source, target):
    shutil.copytree(source, target)
    for x in [target, *glob.glob(target + '/*')]:
        os.chmod(x, 0o755)                       # Windows can't delete the copy of a read-only folder


def read_folder(disk, path):
    """The text files of a folder on the disk's first partition (FAT32): {name: text}; no mtools needed"""
    with open(disk, 'rb') as f:
        def at(offset, length):
            f.seek(offset)
            return f.read(length)
        start = struct.unpack_from('<I', at(446 + 8, 4))[0] * 512
        boot = at(start, 512)
        sector, per, reserved, copies = struct.unpack_from('<HBHB', boot, 11)
        length, root = struct.unpack_from('<I', boot, 36)[0], struct.unpack_from('<I', boot, 44)[0]
        fat, data = start + reserved * sector, start + (reserved + copies * length) * sector

        def chain(c):
            out = b''
            while 1 < c < 0x0ffffff0:
                out += at(data + (c - 2) * per * sector, per * sector)
                c = struct.unpack('<I', at(fat + 4 * c, 4))[0] & 0x0fffffff
            return out

        def entries(c):
            long, raw = '', chain(c)
            for i in range(0, len(raw), 32):
                e = raw[i:i + 32]
                if not e[0]:
                    return
                if e[0] == 0xe5:
                    long = ''
                elif e[11] == 15:
                    long = (e[1:11] + e[14:26] + e[28:32]).decode('utf-16le', 'replace').split('\0')[0] + long
                else:
                    name, ext = e[:8].decode('cp437').rstrip(), e[8:11].decode('cp437').rstrip()
                    yield (long or name + ('.' + ext if ext else '')).upper(), e[11], struct.unpack_from('<H', e, 20)[0] << 16 | struct.unpack_from('<H', e, 26)[0], struct.unpack_from('<I', e, 28)[0]
                    long = ''
        c = root
        for name in path.upper().split('/'):
            c = next((x[2] for x in entries(c) if x[0] == name and x[1] & 16), None)
            if c is None:
                return {}
        return {n: chain(first)[:size].decode('cp437') for n, attr, first, size in entries(c) if not attr & 24 and size < 1 << 20}


# --- 86Box -------------------------------------------------------------------------------------------------------------
class Box:
    def __init__(self, job, folder):
        endpoint, token = os.path.join(job['sockets'], f'r{os.getpid()}.sock') if not WIN else None, os.path.join(folder, 'automation.token')
        if WIN:
            s = socket.socket()
            s.bind(('127.0.0.1', 0))
            port = s.getsockname()[1]
            s.close()
        else:
            os.makedirs(job['sockets'], mode=0o700, exist_ok=True)
        front = MAC and self.front()
        self.process = subprocess.Popen(
            [job['binary'], '--automation', f'tcp:{port}' if WIN else f'unix:{endpoint}', '--automation-hold', '--automation-seed', '1', '-P', folder, '-R', job['roms']],
            cwd=folder, env={**os.environ, 'TZ': 'UTC', 'ALSOFT_DRIVERS': 'null', **job.get('env', {})}, stdout=open(os.path.join(folder, '86box.log'), 'w'), stderr=subprocess.STDOUT)
        self.s, self.killed = None, False
        for _ in range(300):
            if self.process.poll() is not None:
                raise RuntimeError('86Box ended at once: ' + open(os.path.join(folder, '86box.log')).read()[-300:])
            try:
                if WIN:
                    key = open(token).read().strip()
                    self.s = socket.create_connection(('127.0.0.1', port), 5)
                else:
                    self.s = socket.socket(socket.AF_UNIX)
                    self.s.connect(endpoint)
                break
            except OSError:
                time.sleep(0.1)
        else:
            raise RuntimeError('86Box did not open its automation socket')
        self.s.settimeout(job.get('answer_s', 400))
        self.f = self.s.makefile('rb')
        if WIN:
            self.cmd('auth ' + key)
        if front:                                # the window took the keyboard: give it back
            for _ in range(50):
                if self.front('pid') == str(self.process.pid):
                    break
                time.sleep(0.1)
            subprocess.run(['open', '-b', front], capture_output=True)

    @staticmethod
    def front(what='bundleid'):
        asn = subprocess.run(['lsappinfo', 'front'], capture_output=True, text=True).stdout.strip()
        text = subprocess.run(['lsappinfo', 'info', '-only', what, asn], capture_output=True, text=True).stdout
        return text.partition('=')[2].strip().strip('"')

    def cmd(self, line):
        try:
            self.s.sendall(line.encode() + b'\n')
            answer = self.f.readline()
        except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError):
            answer = b''
        if not answer:
            raise EOFError('86Box closed the automation socket')
        return json.loads(answer)

    def key(self, code):
        self.cmd(f'key down {code}')
        self.cmd('step 60')
        self.cmd(f'key up {code}')

    def ms(self):
        return self.cmd('status')['ms']

    def end(self):
        try:
            self.s.settimeout(10)
            self.cmd('quit')
            self.process.wait(timeout=15)
        except (OSError, EOFError, ValueError, subprocess.TimeoutExpired):
            pass
        if self.process.poll() is None:
            self.killed = True                   # it hangs at the end: said in the report
            self.process.kill()
            self.process.wait()


def measure(box, step):
    """Runs step() and returns what it cost: real and emulated time, the emulation thread's processor time and instructions, other load"""
    perf, pid = None, box.process.pid
    first = threads(pid)
    main = next((t for t, x in first.items() if x[0] == 'main_thread'), max(first, key=lambda t: first[t][1]))
    if not MAC and not WIN:
        log = os.path.join(box.folder, 'perf.txt')
        perf = subprocess.Popen(['perf', 'stat', '-x;', '-e', 'instructions:u', '-o', log, '-t', str(main)], stderr=subprocess.DEVNULL)
        time.sleep(0.3)
    load0, t0, e0, w0 = programs_time(), threads(pid), box.cmd('status'), time.perf_counter()
    step()
    w1 = time.perf_counter()
    e1, t1, load1 = box.cmd('status'), threads(pid), programs_time()
    if perf:
        perf.send_signal(signal.SIGINT)
        perf.wait(timeout=20)
    own = sum(x[1] - t0.get(t, (0, 0))[1] for t, x in t1.items())
    load, top = others(load0, load1, own, w1 - w0, pid)
    r = {'real_s': w1 - w0, 'emu_ms': e1['ms'] - e0['ms'], 'frames': e1['frames'] - e0['frames'], 'thread_s': t1[main][1] - t0[main][1], 'all_s': own,
         'other': round(load, 1), 'top': top}
    instructions = t1[main][2] - t0[main][2]
    if perf:
        found = re.search(r'^(\d+);;instructions', open(log).read(), re.M)
        instructions = int(found[1]) if found else 0
    if instructions > 0:
        r['cycles' if WIN else 'instructions'] = instructions
    return r


def gaps(folder, t0, t1):
    """From the log of sound-gaps.patch: seconds without sound between two moments, and how many gaps; None without the patch"""
    if not os.path.exists(folder + '/log.txt'):
        return None
    lines = [x.split() for x in open(folder + '/log.txt')]
    loud = {}
    for x in lines:
        if x[1] == 'SECOND' and t0 <= float(x[0]) <= t1:
            loud[x[2]] = loud.get(x[2], 0) + int(x[10])
    if not any(loud.values()):
        return {'silent': True}
    source = max(loud, key=loud.get)
    found = [float(x[4]) for x in lines if x[1] == 'GAP' and x[2] == source and t0 <= float(x[0]) <= t1]
    return {'gaps': len(found), 'gap_s': sum(found) / 1000, 'longest_ms': max(found, default=0), 'seconds': t1 - t0}


# --- the kinds of runs -------------------------------------------------------------------------------------------------
def settings(job, folder):
    """86box.cfg for a DOS machine, from base.cfg"""
    old = job.get('old')
    is386 = job['cpu'].startswith('i386')
    text = open(os.path.join(HERE, 'base.cfg')).read()
    values = {'machine': job['machine'], 'cpu_family': job['cpu'], 'cpu_speed': job['clock'][0], 'cpu_multi': job['clock'][1], 'gfxcard': job['card']}
    if job['machine'] != 'p3bf':
        values.update(mem_size=16384 if is386 else 32768, keyboard_type='keyboard_at', mouse_type='none', fpu_type='387' if is386 else 'internal',
                      cpu_use_dynarec=0 if is386 or 'i486' in job['cpu'] or 'cx486' in job['cpu'] else 1, hdc_1='xtide_at' if old else 'none',
                      sndcard='sbprov2' if is386 else 'sb16' if old else 'sbawe32')
    for k, v in values.items():
        text, n = re.subn(rf'(?m)^{k} = .*$', f'{k} = {v}', text)
        assert n == 1, k
    if old:
        text = text.replace('hdd_01_ide_channel = 0:1', 'hdd_01_ide_channel = 0:0').replace('cdrom_01_ide_channel = 0:0', 'cdrom_01_ide_channel = 0:1').replace(
            'cdrom_01_parameters = 1, atapi', 'cdrom_01_parameters = 0, none')
    return text


def dos(job, folder, out):
    box = out['box']
    position, text, up = 0, '', False
    nudge = '0x01' if job['machine'] == 'ap440fx' else '0x3b'

    def word(ms):
        """The next word the guest sends over COM1 (they end with ;), or None after so many emulated ms"""
        nonlocal position, text, up
        until = box.ms() + ms
        while ';' not in text:
            now = box.ms()
            if now >= until:
                return None
            if up:
                box.cmd(f'wait serial {until - now} 1 {position} ;')
            else:                                # still in the BIOS: with an empty CMOS memory it asks for a key
                box.cmd('step 1000')
                if now >= 8000 and now // 1000 % 4 == 0:
                    box.key(nudge)
            r = box.cmd(f'serial read 1 {position}')
            position = r.get('next', position)
            text += bytes.fromhex(r.get('data', '')).decode('latin1')
        up = True
        w, _, text = text.partition(';')
        return w.strip()

    def until_end(name):
        while True:
            w = word(600000)
            if w is None:
                raise EOFError(f'{name} did not end')
            if w == f'end {name}':
                return

    busy = None                                  # a program that is still running
    for part in job['parts']:
        name = part['ask']
        if busy:
            until_end(busy)
        while True:                              # the menu asks for one program after another
            w = word(200000)
            if w is None:
                raise EOFError('no answer from the guest')
            if w.startswith('?'):
                yes = w[1:] == name
                box.cmd(f'serial write 1 {2 if name is None else int(yes):02x}')
                if name is None:
                    break
            elif w == f'begin {name}':
                break
        start = box.ms()

        def go(ms):
            left = ms - (box.ms() - start)
            if left > 0:
                box.cmd(f'step {left}')
        for at, code in part.get('keys', []):
            go(at)
            box.key(code)
        go(part['from'])
        busy = name
        counter = lambda: int.from_bytes(bytes.fromhex(box.cmd(f'memr {part["addr"]:#x} 4')['data']), 'little')
        if part['win'] or not part.get('paced'):
            before = picture(box, 'before')
            c0 = counter() if part.get('addr') else 0
            r = measure(box, lambda: box.cmd(f'step {part["win"]}') if part['win'] else until_end(name))
            if not part['win']:
                busy = None
            if name and part['win'] and picture(box, 'after') == before:
                raise EOFError(f'{part["name"]}: the picture does not move, it does not seem to run')
            if part.get('addr'):
                r['count'] = counter() - c0
            elif part.get('count'):
                r['count'] = part['count']
            if part.get('result'):
                until_end(name)
                busy = None
                box.cmd('step 1500')             # what the program printed is on the screen now
                screen = bytes.fromhex(box.cmd('memr 0xb8000 4000')['data'])[::2].decode('cp437')
                found = re.search(r'([\d.]+) ' + part['result'], screen)
                r['score'] = float(found[1]) if found else None
            out['parts'].append({'name': part['name'], 'mode': 'no limit', **r})
        if part.get('paced'):
            paced(box, part, folder, out)


def checksum(*files):
    h = hashlib.sha1()
    for path in files:
        with open(path, 'rb') as f:
            h.update(f.read())
    return h.hexdigest()[:12]


def picture(box, name):
    path = f'{box.folder}/{name}.png'
    box.cmd(f'screenshot {path}')
    with open(path, 'rb') as f:
        return hashlib.sha1(f.read()).digest()


def paced(box, part, folder, out):
    box.cmd('step 2000 paced')                   # the first moments still catch up
    t0 = time.time()
    r = measure(box, lambda: box.cmd(f'step {part["paced"]} paced'))
    if part.get('gaps'):
        r['sound'] = gaps(folder + '/sound', t0, time.time())
    out['parts'].append({'name': part['name'], 'mode': '100%', **r})


def basic(job, folder, out):
    """An IBM AT without a disk starts its BASIC from ROM; the program is typed in"""
    box = out['box']
    codes = dict(zip('1234567890', range(2, 12))) | dict(zip('qwertyuiop', range(16, 26))) | dict(zip('asdfghjkl', range(30, 39))) | dict(
        zip('zxcvbnm', range(44, 51))) | {' ': 57, ',': 51, '\n': 28, '=': 13, ';': 39, '/': 53}
    shifted = {'(': 10, ')': 11, ':': 39, '*': 9}
    box.cmd('step 45000')
    box.key('0x3b')
    box.cmd('step 6000')
    for c in '\n10 for i=1 to 9999:print i;sin(i)*i:next\nrun\n':
        if c in shifted:
            box.cmd('key down 0x2a')
            box.cmd('step 40')
        box.key(hex(shifted.get(c) or codes[c]))
        box.cmd('step 40')
        if c in shifted:
            box.cmd('key up 0x2a')
            box.cmd('step 40')
    box.cmd('step 1000')
    before = box.cmd('memr 0xb8000 4000')['data']
    part = job['parts'][0]
    out['parts'].append({'name': part['name'], 'mode': 'no limit', **measure(box, lambda: box.cmd(f'step {part["win"]}'))})
    if box.cmd('memr 0xb8000 4000')['data'] == before:
        raise EOFError('BASIC does not run')


def w98(job, folder, out):
    """Windows 98 runs its tests by itself and switches off. Its clock is set from ours when it is released and then runs on emulated time."""
    box = out['box']
    if box.cmd('info').get('cpu_hz') != 450000000:
        raise RuntimeError('the guest CPU does not run at 450 MHz')
    if not job.get('normal'):
        box.cmd('ff on')
    pid, t0 = box.process.pid, time.time()
    base = box.cmd('release').get('ms', 0)
    out.update(epoch=float(int(time.time())) - base / 1000, released=t0, trace=[], load=[], off=False)
    first, own0, nth = programs_time(), sum(x[1] for x in threads(pid).values()), 0
    try:
        while time.time() - t0 < job['limit'] - 8:      # before the watchdog, so that a picture is left
            time.sleep(0.25)
            out['trace'].append((round(time.time() - t0, 3), box.cmd('info')['ms']))
            nth += 1
            if nth % 8 == 0:                     # every 2 s: the load of the other programs, and our threads
                t = threads(pid)
                now = programs_time()
                main = next((x for x in t.values() if x[0] == 'main_thread'), (0, 0, 0))
                own = sum(x[1] for x in t.values()) - own0
                passed = time.time() - t0
                load, top = others(first, now, own, passed, pid)
                out['load'].append((round(passed, 2), round(load * passed / 100, 3), top, round(main[1], 3), round(own, 3), main[2]))
    except EOFError:
        out['off'] = True
    if not out['off']:
        box.cmd(f'screenshot {folder}/fail.png')
        raise EOFError('Windows did not switch off in time')
    box.process.wait(timeout=60)
    if out.get('error'):
        raise EOFError('Windows was still busy')
    disk = folder + '/hd1.vhd'
    out['files'] = {**read_folder(disk, 'BENCH/RESULTS'), **{'DOSRES/' + k: v for k, v in read_folder(disk, 'BENCH/DOSRES').items()}}
    if 'RESULT.INI' not in out['files']:
        raise EOFError(f'no results on the disk (86Box ended with code {box.process.returncode})')
    if job.get('gaps'):
        out['sound'] = [x.split() for x in open(folder + '/sound/log.txt')] if os.path.exists(folder + '/sound/log.txt') else None


def main():
    job = json.loads(base64.b64decode(sys.argv[1]))
    folder = os.path.abspath(job['folder']).replace('\\', '/')
    base, n = folder, 0
    shutil.rmtree(folder, ignore_errors=True)
    while os.path.exists(folder):                # Windows keeps a folder while anything still has it open
        n += 1
        folder = f'{base}.{n}'
        shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)
    out, begun = {'state': 'failed', 'parts': [], 'guest': checksum(__file__, os.path.join(HERE, 'base.cfg'))}, time.time()
    signal.signal(signal.SIGTERM, lambda *_: sys.exit('stopped'))      # so that 86Box and the copy of the disk do not stay behind
    try:
        out['binary'] = checksum(job['binary'])
        if job['kind'] == 'w98':
            copy_nvr(job['disk'] + '/nvr', folder + '/nvr')
            text = open(job['disk'] + ('/86box-softfloat.cfg' if job.get('softfloat') else '/86box-default.cfg')).read()
            copy_disk(job['disk'] + '/hd1.vhd', folder + '/hd1.vhd')
        elif job['kind'] == 'dos':
            kept = f'{HERE}/nvr/{job["machine"]}-{job["cpu"]}'
            if os.path.isdir(kept):
                copy_nvr(kept, folder + '/nvr')
            text = settings(job, folder)
            copy_disk(job['disk'] + '.vhd', folder + '/hd1.vhd')
        else:
            text = (f'[General]\nvid_renderer = qt_software\n\n[Machine]\nmachine = {job["machine"]}\ncpu_family = {job["cpu"]}\ncpu_speed = {job["clock"][0]}\n'
                    f'cpu_multi = {job["clock"][1]}\ncpu_use_dynarec = 0\nmem_size = 1024\ntime_sync = disabled\n\n[Video]\ngfxcard = {job["card"]}\n\n'
                    '[Input devices]\nkeyboard_type = keyboard_at\nmouse_type = none\n\n[Sound]\nsndcard = none\n')
        with open(folder + '/86box.cfg', 'w') as f:
            f.write(re.sub(r'(?m)^uuid = .*\n', '', text))
        if MAC and (job.get('gaps') or any(p.get('gaps') for p in job['parts'] if isinstance(p, dict))):
            os.makedirs(folder + '/sound')
            job.setdefault('env', {})['SOUND_GAPS_DIR'] = folder + '/sound'
        box = out['box'] = Box(job, folder)
        box.folder = folder
        def cut_off():                           # then the next answer is missing and the run counts as failed
            out['error'] = f'cut off after {job["limit"]} s'
            box.process.kill()
        watchdog = threading.Timer(job['limit'], cut_off)
        watchdog.daemon = True
        watchdog.start()
        out['cpu_hz'] = box.cmd('info').get('cpu_hz')
        if job.get('clock') and out['cpu_hz'] != job['clock'][0]:
            raise RuntimeError(f'the guest CPU runs at {out["cpu_hz"]} Hz, not {job["clock"][0]}: this build or board does not have that processor')
        {'dos': dos, 'basic': basic, 'w98': w98}[job['kind']](job, folder, out)
        out['state'] = 'done'
    except Exception as e:                       # whatever goes wrong here is a failed run, never the end of the series
        out['error'] = (out.get('error', '') + f' {type(e).__name__}: {e}').strip()[:400]
        try:
            out['box'].cmd(f'screenshot {folder}/fail.png')
        except Exception:
            pass
    finally:
        box = out.pop('box', None)
        if box:
            box.end()
            out.update(exit=box.process.returncode, killed=box.killed)
        for x in [folder + '/hd1.vhd', *glob.glob(folder + '/sound/*.raw')]:
            for _ in range(40):
                try:
                    if os.path.exists(x):
                        os.unlink(x)
                    break
                except PermissionError:          # Windows: still open for a moment
                    time.sleep(0.25)
        shutil.rmtree(folder + '/nvr', ignore_errors=True)
    if out['state'] != 'done':                   # goes back with the result, for the next run here clears the folder
        out['kept'] = {}
        for name in ('fail.png', '86box.log', '86box.cfg'):
            if os.path.exists(f'{folder}/{name}'):
                with open(f'{folder}/{name}', 'rb') as f:
                    out['kept'][name] = base64.b64encode(f.read()[-1000000:]).decode()
    out['total_s'] = round(time.time() - begun, 1)
    print('RESULT ' + json.dumps(out), flush=True)


if __name__ == '__main__':
    main()
