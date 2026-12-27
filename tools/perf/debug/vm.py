"""vm.py: used by the scripts here: a throw-away copy of a machine, and 86Box running on it with its automation socket.
86Box must be built with -D AUTOMATION=ON (../hosts/build-mac.sh and build-linux.sh do). Without ../hosts/config.sh (on the
second computer, say) set BENCH_ROMS to the ROM folder."""
import ctypes
import hashlib
import os
import re
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
MAC = sys.platform == 'darwin'
if os.path.exists(f'{HERE}/../hosts/config.sh') or 'PERF_CONFIG' in os.environ:
    sys.path.insert(0, f'{HERE}/../hosts')
    import config                                           # noqa: F401  puts the settings into os.environ
sys.path.insert(0, f'{HERE}/../win98suite')
import w98

WORK = os.environ.get('PERF_WORK', os.path.abspath(f'{HERE}/../..'))
RUNS = os.environ.get('PERF_RUNS', f'{WORK}/runs')
SANITIZER = re.compile(r'(ERROR: AddressSanitizer|WARNING: ThreadSanitizer|SUMMARY: \w+Sanitizer|[^\s:]+:\d+:\d+: runtime error)[^\n]*')


def binary(name):
    """The name of a build in $PERF_BUILDS, or a path, as the path of the program."""
    if os.sep in name:
        return os.path.abspath(name)
    return os.path.join(os.environ.get('PERF_BUILDS', f'{WORK}/build'), name,
                        'src/86Box.app/Contents/MacOS/86Box' if MAC else 'src/86Box')


def copy(machine, to):
    """Copies a machine's settings, NVRAM and disk images to a new folder; the original is only read. Only images inside the
    machine's folder: 86Box would write to any other one itself, so such a machine is refused."""
    text = open(f'{machine}/86box.cfg').read()
    images = []
    for key, value in re.findall(r'^(\w+_(?:fn|image_path))\s*=\s*(.+?)\s*$', text, re.M):
        if key.startswith('cdrom') or key.endswith('_rom_fn'):
            continue
        if os.path.isabs(value) or '..' in value.split('/') or ':' in value:
            sys.exit(f'{machine}/86box.cfg: {key} = {value} is outside the machine\'s folder, so it cannot be copied')
        images.append(value)
    os.makedirs(to)
    with open(f'{to}/86box.cfg', 'w') as f:
        f.write(text)
    if os.path.isdir(f'{machine}/nvr'):
        os.makedirs(f'{to}/nvr')
        for n in os.listdir(f'{machine}/nvr'):
            shutil.copyfile(f'{machine}/nvr/{n}', f'{to}/nvr/{n}')
    for n in images:
        os.makedirs(os.path.dirname(f'{to}/{n}'), exist_ok=True)
        subprocess.run(['cp', *(['-c'] if MAC else ['--sparse=always', '--reflink=auto']), f'{machine}/{n}', f'{to}/{n}'], check=True)
        os.chmod(f'{to}/{n}', 0o644)
    return to


def setting(folder, section, key, value):
    """Changes one line of a copy's settings."""
    path = f'{folder}/86box.cfg'
    text = re.sub(rf'^{key}\s*=.*\n', '', open(path).read(), flags=re.M)
    head = f'[{section}]\n'
    text = text.replace(head, f'{head}{key} = {value}\n', 1) if head in text else f'{head}{key} = {value}\n\n{text}'
    with open(path, 'w') as f:
        f.write(text)


def allow_debugger():
    """Linux lets a debugger attach to its own children only (ptrace_scope 1): the started program allows any."""
    if not MAC:
        ctypes.CDLL(None).prctl(0x59616d61, ctypes.c_ulong(2 ** 64 - 1), 0, 0, 0)   # PR_SET_PTRACER, PR_SET_PTRACER_ANY


def start(program, folder, answer_s=60, seed=None):
    """Starts 86Box held (no emulated time passes until 'release' or 'step'). Returns (process, automation socket); a command
    that gets no answer within answer_s seconds raises TimeoutError or socket.timeout."""
    sockets = os.environ.get('BENCH_SOCKETS', f'{WORK}/sock')
    os.makedirs(sockets, mode=0o700, exist_ok=True)
    path = f'{sockets}/{os.getpid()}-{hashlib.sha1(folder.encode()).hexdigest()[:8]}'
    if len(path.encode()) > 103:
        sys.exit(f'{path} is too long for a socket: set BENCH_SOCKETS to a shorter folder')
    if os.path.exists(path):
        os.unlink(path)
    front = w98.front_app() if MAC else None
    env = dict(os.environ, ASAN_OPTIONS=os.environ.get('ASAN_OPTIONS', 'detect_leaks=0:abort_on_error=1'))
    if not MAC:
        env = {'QT_QPA_PLATFORM': 'xcb', 'ALSOFT_DRIVERS': 'null', **env}
    p = subprocess.Popen([program, '--automation', f'unix:{path}', '--automation-hold', '-P', folder, '-R', w98.ROMS,
                          *(['--automation-seed', str(seed)] if seed is not None else [])],
                         cwd=folder, env=env, stdin=subprocess.DEVNULL, stdout=open(f'{folder}/86box.log', 'a'),
                         stderr=subprocess.STDOUT, preexec_fn=allow_debugger)
    until = time.time() + 60
    while not os.path.exists(path):
        if p.poll() is not None or time.time() > until:
            stop(p)
            log = open(f'{folder}/86box.log', errors='replace').read().strip()
            sys.exit(f'86Box did not start, or was built without AUTOMATION: {program}\n{log[-600:]}')
        time.sleep(0.05)
    if front:
        w98.give_focus_back(front, p.pid)
    return p, w98.Automation(path, timeout=answer_s)


def stop(p):
    """Ends a program that start() started, whatever state it is in."""
    if p.poll() is None:
        p.kill()
    p.wait()


def reports(folder):
    """What a sanitizer wrote into the log, at most one line per kind."""
    return sorted({m[0][:200] for m in SANITIZER.finditer(open(f'{folder}/86box.log', errors='replace').read())})
