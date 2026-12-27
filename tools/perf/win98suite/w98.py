"""Shared pieces of the Windows 98 suite: the automation client, the disk image
(mtools on the FAT32 partition), the VM config, and starting 86Box."""
import hashlib
import json
import os
import re
import shutil
import socket
import struct
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
GUEST = os.path.join(HERE, 'guest')
# The settings of ../hosts/config.sh, if it is there
HOSTS = os.path.join(HERE, '../hosts')
if 'PERF_HOSTS' not in os.environ and (os.path.exists(f'{HOSTS}/config.sh') or 'PERF_CONFIG' in os.environ):
    sys.path.insert(0, HOSTS)
    import config                                           # noqa: F401  puts the settings into os.environ
# Without settings: the folder that holds 86Box/, build/, golden/ and wt/, if this file is in wt/<name>/tools/perf/win98suite.
WORKSPACE = os.path.abspath(os.path.join(HERE, '../../../../..'))
GOLDEN = os.environ.get('BENCH_GOLDEN', os.path.join(WORKSPACE, 'golden', 'win98-v2'))
BUILDS = os.environ.get('BENCH_BUILDS', os.path.join(WORKSPACE, 'build'))
RUNS = os.environ.get('BENCH_RUNS', os.path.join(HERE, 'runs'))
REPO = os.environ.get('BENCH_REPO', os.path.join(WORKSPACE, '86Box'))
TREES = os.environ.get('BENCH_TREES', os.path.join(WORKSPACE, 'wt'))
SOCKETS = os.environ.get('BENCH_SOCKETS', os.path.join(WORKSPACE, '.sock'))
ROMS = os.environ.get('BENCH_ROMS', os.path.expanduser('~/Library/Application Support/86Box/roms'))
DEMO = os.path.join(GUEST, 'ASSETS', 'HLBENCH.DEM')         # Half-Life's demo: everyone records their own, see the README
STARTUP = '::/WINDOWS/Start Menu/Programs/StartUp'


# --- automation socket -------------------------------------------------------

class Automation:
    """One-line requests, one-line JSON replies (doc/specifications/automation.md)."""

    def __init__(self, path, timeout=3600):
        self.s = socket.socket(socket.AF_UNIX)
        self.s.connect(path)
        self.s.settimeout(timeout)
        self.f = self.s.makefile('rb')

    def cmd(self, line):
        try:
            self.s.sendall(line.encode() + b'\n')
            raw = self.f.readline()
        except (BrokenPipeError, ConnectionResetError):
            raw = b''
        if not raw:
            raise EOFError('86Box closed the automation socket')
        return json.loads(raw)

    def close(self):
        try:
            self.s.close()
        except OSError:
            pass


def start_86box(binary, vmdir, hold=True, seed=None, log='86box.log'):
    """Start 86Box on vmdir with its window shown and an automation socket there.
    Returns (process, Automation, time the socket appeared, in seconds since the
    epoch: start-up is done, so the guest clock has been set; held, no emulated
    time has passed yet)."""
    vmdir = os.path.abspath(vmdir)
    # A UNIX socket path has at most 104 bytes on macOS and run folders are deeper
    # than that, so sockets live in a short folder of their own (BENCH_SOCKETS).
    os.makedirs(SOCKETS, mode=0o700, exist_ok=True)
    sock = os.path.join(SOCKETS, f'{os.getpid()}-{hashlib.sha1(vmdir.encode()).hexdigest()[:8]}.sock')
    if len(sock.encode()) > 103:
        raise RuntimeError(f'socket path over 103 bytes: {sock}; set BENCH_SOCKETS to a shorter folder')
    if os.path.exists(sock):
        os.unlink(sock)
    args = [binary, '--automation', f'unix:{sock}', '-P', vmdir, '-R', ROMS]
    if hold:
        args.append('--automation-hold')
    if seed is not None:
        args += ['--automation-seed', str(seed)]
    front = front_app()
    proc = subprocess.Popen(args, cwd=vmdir, stdout=open(os.path.join(vmdir, log), 'w'),
                            stderr=subprocess.STDOUT)
    for _ in range(200):
        if os.path.exists(sock):
            launched = time.time()
            break
        if proc.poll() is not None:
            raise RuntimeError(f'86Box exited at start-up: see {vmdir}/{log}')
        time.sleep(0.05)
    else:
        proc.kill()
        raise RuntimeError('no automation socket after 10 s')
    # Held, the guest has not run yet: hand the focus back before it does.
    give_focus_back(front, proc.pid)
    return proc, Automation(sock), launched


def front_app():
    """Bundle id of the app in front (lsappinfo: no permission needed), or None."""
    asn = subprocess.run(['lsappinfo', 'front'], capture_output=True, text=True).stdout.strip()
    r = subprocess.run(['lsappinfo', 'info', '-only', 'bundleid', asn], capture_output=True, text=True)
    m = re.search(r'bundleID="([^"]+)"', r.stdout)
    return m.group(1) if m else None


def front_pid():
    asn = subprocess.run(['lsappinfo', 'front'], capture_output=True, text=True).stdout.strip()
    r = subprocess.run(['lsappinfo', 'info', '-only', 'pid', asn], capture_output=True, text=True)
    m = re.search(r'pid\s*=\s*(\d+)', r.stdout)
    return int(m.group(1)) if m else None


def give_focus_back(bundle_id, pid, timeout=5):
    """86Box takes the keyboard focus when its window opens: keys typed elsewhere would
    then reach the guest (at power-on the BIOS stops on a keyboard error). Wait for
    86Box (pid) to come to the front, then bring back the app that was there."""
    if not bundle_id or ' 86box' in bundle_id.lower():
        return
    t = time.time()
    while time.time() - t < timeout:
        if front_pid() == pid:
            break
        time.sleep(0.1)
    subprocess.run(['open', '-b', bundle_id], capture_output=True)


# --- disk image ----------------------------------------------------------------

def partition(vhd):
    """mtools image spec for the first partition of a fixed VHD (raw data, then the footer)."""
    with open(vhd, 'rb') as f:
        mbr = f.read(512)
    if mbr[510:512] != b'\x55\xaa':
        raise ValueError(f'{vhd}: no MBR')
    lba = struct.unpack_from('<I', mbr, 446 + 8)[0]
    return f'{vhd}@@{lba * 512}'


def mtools(tool, img, *args, check=True):
    env = dict(os.environ, MTOOLS_SKIP_CHECK='1', MTOOLS_NO_VFAT='0')
    r = subprocess.run([tool, '-i', img, *args], env=env, capture_output=True, text=True)
    if check and r.returncode != 0:
        raise RuntimeError(f'{tool} {" ".join(args)}: {r.stderr.strip() or r.stdout.strip()}')
    return r


def exists(img, path):
    return mtools('mdir', img, '-b', path, check=False).returncode == 0


def put_text(img, text, dest):
    """Write a text file into the image with DOS line ends."""
    tmp = os.path.join(os.path.dirname(os.path.abspath(img.split('@@')[0])), f'.put-{os.path.basename(dest)}')
    with open(tmp, 'wb') as f:
        f.write(text.replace('\r\n', '\n').replace('\n', '\r\n').encode('cp1252'))
    try:
        mtools('mcopy', img, '-o', tmp, dest)
    finally:
        os.unlink(tmp)


def put_bytes(img, data, dest):
    tmp = os.path.join(os.path.dirname(os.path.abspath(img.split('@@')[0])), f'.put-{os.path.basename(dest)}')
    with open(tmp, 'wb') as f:
        f.write(data)
    try:
        mtools('mcopy', img, '-o', tmp, dest)
    finally:
        os.unlink(tmp)


def put_file(img, local, dest):
    with open(local, encoding='cp1252') as f:
        put_text(img, f.read(), dest)


def get_dir(img, src, local):
    """Copy a folder out of the image; False if it isn't there."""
    if not exists(img, src):
        return False
    os.makedirs(local, exist_ok=True)
    mtools('mcopy', img, '-s', '-n', src + '/*', local)
    return True


def get_file(img, src, local):
    mtools('mcopy', img, '-n', src, local)


def install_guest(img):
    """Copy the runner and its tests to C:\\BENCH and start it from the StartUp folder."""
    for d in ('::/BENCH', '::/BENCH/TESTS'):
        if not exists(img, d):
            mtools('mmd', img, d)
    put_file(img, os.path.join(GUEST, 'RUNNER.AU3'), '::/BENCH/RUNNER.AU3')
    for name in sorted(os.listdir(os.path.join(GUEST, 'TESTS'))):
        put_file(img, os.path.join(GUEST, 'TESTS', name), f'::/BENCH/TESTS/{name}')
    put_file(img, os.path.join(GUEST, 'BENCH.AU3'), f'{STARTUP}/BENCH.AU3')
    if os.path.exists(DEMO):
        with open(DEMO, 'rb') as f:
            put_bytes(img, f.read(), '::/Program Files/Sierra/Half-Life/valve/HLBENCH.DEM')


def guest_info():
    """Which guest scripts a run used: the suite's commit and a hash of guest/."""
    h = hashlib.sha256()
    for root, dirs, files in sorted(os.walk(GUEST)):
        dirs.sort()
        for name in sorted(files):
            p = os.path.join(root, name)
            h.update(os.path.relpath(p, GUEST).encode() + b'\0')
            with open(p, 'rb') as f:
                h.update(f.read())
    commit = subprocess.run(['git', '-C', HERE, 'describe', '--always', '--dirty', '--abbrev=12'],
                            capture_output=True, text=True).stdout.strip()
    return {'suite_commit': commit, 'guest_sha256': h.hexdigest()}


def job_ini(test, settle_s=20, poweroff=1, options=None):
    """JOB.INI text: [job] plus [section] key=value from options {'q3.demo': 'four'}."""
    lines = ['[job]', f'test={test}', f'settle_s={settle_s}', f'poweroff={poweroff}']
    sections = {}
    for k, v in (options or {}).items():
        sec, _, key = k.partition('.')
        sections.setdefault(sec, []).append(f'{key}={v}')
    for sec, kv in sections.items():
        lines += ['', f'[{sec}]', *kv]
    return '\n'.join(lines) + '\n'


def read_ini(path):
    out = {}
    if os.path.exists(path):
        for line in open(path, encoding='cp1252', errors='replace'):
            line = line.strip()
            if '=' in line and not line.startswith(('[', ';')):
                k, _, v = line.partition('=')
                out[k.strip()] = v.strip()
    return out


def read_steps(path):
    """STEPS.TXT -> [{'tick', 'clock', 'event', 'detail'}]"""
    steps = []
    if os.path.exists(path):
        for line in open(path, encoding='cp1252', errors='replace'):
            parts = line.rstrip('\r\n').split('\t')
            if len(parts) >= 3:
                steps.append({'tick': int(parts[0]) if parts[0].lstrip('-').isdigit() else None,
                              'clock': parts[1], 'event': parts[2],
                              'detail': parts[3] if len(parts) > 3 else ''})
    return steps


# --- VM folder -------------------------------------------------------------------

def window_place(w=800, h=600):
    """Where the 86Box window opens: 'x, y, w, h' in screen points (86Box's
    remembered position, so its code is not involved). BENCH_WINDOW='x,y' sets it;
    by default the top right corner of the desktop, below the menu bar."""
    env = os.environ.get('BENCH_WINDOW')
    if env:
        x, y = (int(v) for v in env.split(','))
        return f'{x}, {y}, {w}, {h}'
    r = subprocess.run(['osascript', '-e', 'tell application "Finder" to get bounds of window of desktop'],
                       capture_output=True, text=True)
    try:
        width = int(r.stdout.split(',')[2])
    except (IndexError, ValueError):
        width = 1920
    return f'{max(0, width - w)}, 30, {w}, {h}'


def render_cfg(dest, cpu_speed=450000000, cpu_multi='4.5', softfloat=False):
    # BENCH_TEMPLATE: another machine's settings, such as another video card
    with open(os.environ.get('BENCH_TEMPLATE', os.path.join(HERE, '86box.cfg.template'))) as f:
        text = f.read()
    text = text.replace('@CPU_SPEED@', str(cpu_speed)).replace('@CPU_MULTI@', str(cpu_multi))
    if softfloat:  # 86Box's softfloat x87 instead of the recompiler's host-double one
        text = text.replace('fpu_type = internal\n', 'fpu_type = internal\nfpu_softfloat = 1\n')
    text = text.replace('@WINDOW@', window_place())
    with open(dest, 'w') as f:
        f.write(text)


def clone_vm(src_dir, dest_dir):
    """APFS clone of a VM folder's disk and NVRAM (instant, no space), made writable."""
    os.makedirs(os.path.join(dest_dir, 'nvr'), exist_ok=True)
    subprocess.run(['cp', '-c', os.path.join(src_dir, 'hd1.vhd'), os.path.join(dest_dir, 'hd1.vhd')], check=True)
    os.chmod(os.path.join(dest_dir, 'hd1.vhd'), 0o644)
    for n in os.listdir(os.path.join(src_dir, 'nvr')):
        shutil.copyfile(os.path.join(src_dir, 'nvr', n), os.path.join(dest_dir, 'nvr', n))


def sha256(path, bufsize=8 << 20):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        while chunk := f.read(bufsize):
            h.update(chunk)
    return h.hexdigest()


def build_info(binary):
    """The source commit of an 86Box build, from its CMake cache."""
    d = os.path.dirname(os.path.abspath(binary))
    while d != '/' and not os.path.exists(os.path.join(d, 'CMakeCache.txt')):
        d = os.path.dirname(d)
    info = {'binary': os.path.abspath(binary), 'name': os.path.basename(d)}
    cache = os.path.join(d, 'CMakeCache.txt')
    if os.path.exists(cache):
        for line in open(cache):
            if line.startswith('CMAKE_HOME_DIRECTORY:'):
                src = line.split('=', 1)[1].strip()
                info['source'] = src
                r = subprocess.run(['git', '-C', src, 'describe', '--always', '--dirty', '--abbrev=12'],
                                   capture_output=True, text=True)
                info['commit'] = r.stdout.strip()
            elif line.startswith('CMAKE_BUILD_TYPE:'):
                info['build_type'] = line.split('=', 1)[1].strip()
    return info


def host_info():
    def sh(*a):
        return subprocess.run(a, capture_output=True, text=True).stdout.strip()
    return {'cpu': sh('sysctl', '-n', 'machdep.cpu.brand_string'), 'macos': sh('sw_vers', '-productVersion'),
            'macos_build': sh('sw_vers', '-buildVersion')}


def resolve_binary(name_or_path):
    """The name of a build -> <builds>/<name>/src/86Box.app/Contents/MacOS/86Box; else a path."""
    if os.path.sep in name_or_path or os.path.exists(name_or_path):
        return os.path.abspath(name_or_path)
    return os.path.join(BUILDS, name_or_path, 'src/86Box.app/Contents/MacOS/86Box')
