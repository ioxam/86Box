#!/usr/bin/env python3
"""stacks.py <process id> [--out folder] [--vars tsc,cycles_main]: what is a hung program doing?

Writes the stack of every thread to <folder>/stacks-<id>.txt and prints how busy each thread is and where it is most of the
time. macOS: with sample, which needs no rights for your own programs. Linux: with gdb; it may only attach if the program
allows it, as the ones watchdog.py and find-hang.py start directly do (not what a script started by them starts), or as root.
The program goes on afterwards.
--vars (Linux only) reads global integer variables of the program twice, about 3 seconds apart (name:4 for a 32-bit one): if
86Box's tsc does not change, the emulated time stands still. On macOS a debugger would ask for the password on the screen."""
import argparse
import collections
import os
import re
import subprocess
import sys
import time

MAC = sys.platform == 'darwin'


def output(*command):
    try:
        r = subprocess.run(command, capture_output=True, text=True, errors='replace', stdin=subprocess.DEVNULL, timeout=60)
    except (subprocess.TimeoutExpired, FileNotFoundError) as e:
        return f'{command[0]}: {"no result after 60 s" if isinstance(e, subprocess.TimeoutExpired) else "not installed"}'
    return r.stdout + r.stderr


def variables(pid, names):
    names = [n if ':' in n else f'{n}:8' for n in names]
    text = output('gdb', '-p', str(pid), '-batch', '-nx', *[
        x for n, _, size in (n.partition(':') for n in names)
        for x in ('-ex', f'output *({"int" if size == "4" else "long"}*)&{n}', '-ex', 'echo \\n')])
    values = re.findall(r'^(-?\d+)$', text, re.M)
    return dict(zip(names, map(int, values))) if len(values) == len(names) else {'cannot read': text.strip()[-300:]}


def mac_threads(text):
    """(samples, thread, function on top of the stack most often) from the call graph that sample writes."""
    threads, nodes = [], []

    def finish():
        if not threads or not nodes:
            return
        own = collections.Counter()
        for i, (depth, count, name) in enumerate(nodes):
            children = 0
            for d, c, _ in nodes[i + 1:]:
                if d <= depth:
                    break
                if d == nodes[i + 1][0]:
                    children += c
            own[name] += count - children
        threads[-1].append(own.most_common(1)[0])
    for line in text.partition('Call graph:')[2].partition('Total number in stack')[0].splitlines():
        m = re.match(r'([\s+!:|]*)(\d+) (.*)', line)
        if not m:
            continue
        t = re.match(r'Thread_\w+(?::? *(.*))?', m[3])
        if t:
            finish()
            threads.append([int(m[2]), (t[1] or m[3]).strip()])
            nodes = []
        else:
            nodes.append((len(m[1]), int(m[2]), re.sub(r'\s+\(in .*|\s+\+ .*', '', m[3].strip())))
    finish()
    return [t for t in threads if len(t) == 3]


def linux_seconds(pid):
    r = {}
    for t in os.listdir(f'/proc/{pid}/task'):
        s = open(f'/proc/{pid}/task/{t}/stat').read()
        f = s[s.rindex(')') + 2:].split()
        r[t] = (s[s.index('(') + 1:s.rindex(')')], (int(f[11]) + int(f[12])) / os.sysconf('SC_CLK_TCK'))
    return r


def save(pid, folder='.', names=()):
    """Writes the stacks and returns a summary."""
    os.makedirs(folder, exist_ok=True)
    path, lines = f'{folder}/stacks-{pid}.txt', []
    before = variables(pid, names) if names and not MAC else None
    if MAC:
        said = output('sample', str(pid), '3', '-mayDie', '-file', path)
        text = open(path, errors='replace').read() if os.path.exists(path) else ''
        for count, thread, (top, n) in mac_threads(text):
            lines.append(f'  {thread[:40]:40s} {100 * n / max(count, 1):4.0f}% of the time in {top[:70]}')
        if not lines:
            lines.append(f'  no stacks: {said.strip()[-200:]} (is macOS showing a question on the screen?)')
    else:
        a = linux_seconds(pid)
        time.sleep(3)
        b = linux_seconds(pid)
        text = output('gdb', '-p', str(pid), '-batch', '-nx', '-ex', 'set pagination off', '-ex', 'thread apply all backtrace 40')
        with open(path, 'w') as f:
            f.write(text)
        top = dict(re.findall(r'\(LWP (\d+)\)[^\n]*\n#0 +(?:0x[0-9a-f]+ in )?([^\n(]*)', text))
        for t, (name, s) in sorted(b.items(), key=lambda x: -(x[1][1] - a.get(x[0], x[1])[1])):
            lines.append(f'  {name:16s} {100 * (s - a.get(t, (0, s))[1]) / 3:4.0f}% busy, now in {top.get(t, "?").strip()[:70]}')
        if not top:
            lines.append(f'  no stacks: {text.strip()[-200:]} (may gdb attach? see the top of stacks.py)')
    if before:
        lines.append(f'  variables {before}, 3 s later {variables(pid, names)}')
    return '\n'.join([f'process {pid}: stacks in {path}', *lines])


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('pid', type=int)
    p.add_argument('--out', help='default: $PERF_RUNS/stacks-<date>')
    p.add_argument('--vars', default='')
    a = p.parse_args()
    if not a.out:
        import vm
        a.out = f'{vm.RUNS}/stacks-{time.strftime("%Y%m%d-%H%M%S")}'
    print(save(a.pid, a.out, [v for v in a.vars.split(',') if v]))
