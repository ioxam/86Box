"""config.py: reads the settings (config.sh) for the Python tools. After import, os.environ has them, and
config.PERF_WORK and the like work too. From another folder: sys.path.insert(0, <tools/perf/hosts>); import config"""
import os
import subprocess
import sys

HOSTS = os.path.dirname(os.path.abspath(__file__))
_r = subprocess.run(['bash', '-c', '. "$1/load.sh" && env', 'config', HOSTS], stdout=subprocess.PIPE, text=True)
if _r.returncode:
    sys.exit(_r.returncode)
for _l in _r.stdout.splitlines():
    _k, _, _v = _l.partition('=')
    if _k.startswith(('PERF_', 'BENCH_')):
        os.environ[_k] = globals()[_k] = _v


def linux(command, **how):
    """Runs a command on the second computer, in its work folder."""
    how.setdefault('stdin', subprocess.DEVNULL)
    return subprocess.run(['ssh', '-o', 'BatchMode=yes', '-o', 'ServerAliveInterval=15', PERF_LINUX,
                           f'cd {PERF_LINUX_DIR} && {command}'], **how)
