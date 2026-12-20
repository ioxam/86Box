"""Self time per function for one thread of a macOS `sample` report.

Usage: python3 -I sampleself.py <sample.txt> <thread-name-substring> [top]

A frame's self time is its sample count minus its direct children's. Frames
with no symbol inside no image ('???') are JIT-generated code.
"""
import collections, re, sys

LINE = re.compile(r'^([\s+!:|]*?)(\d+) (.*)$')


def frame_name(rest):
    rest = rest.strip()
    if rest.startswith('???'):
        return '[JIT code]'
    m = re.match(r'(.*?)\s+\(in ([^)]*)\)', rest)
    if not m:
        return rest[:80]
    name, lib = m.group(1), m.group(2)
    name = re.sub(r'\s+\+\s+\d+.*$', '', name)
    return f'{name}  [{lib}]'


def main():
    path, want = sys.argv[1], sys.argv[2]
    top = int(sys.argv[3]) if len(sys.argv) > 3 else 40
    lines = open(path, errors='replace').read().splitlines()
    start = next(i for i, l in enumerate(lines) if re.match(r'\s+\d+ Thread_', l) and want in l)
    nodes = []  # (depth, count, name)
    for l in lines[start + 1:]:
        if re.match(r'^\s{4}\d+ Thread_', l) or not l.strip() or l.startswith('Total number'):
            break
        m = LINE.match(l)
        if not m:
            continue
        nodes.append((len(m.group(1)), int(m.group(2)), frame_name(m.group(3))))
    total = int(re.match(r'\s+(\d+)', lines[start]).group(1))
    self_t = collections.Counter()
    for i, (d, n, name) in enumerate(nodes):
        child = 0
        for d2, n2, _ in nodes[i + 1:]:
            if d2 <= d:
                break
            # a direct child is the first deeper level met
            if d2 == min(x for x, _, _ in nodes[i + 1:i + 2]):
                child += n2
        self_t[name] += n - child
    idle = sum(v for k, v in self_t.items()
               if re.search(r'semwait|cvwait|nanosleep|mach_msg|__select|poll|ulock_wait|workq', k))
    print(f'{lines[start].strip()}  total {total} samples, waiting {idle} ({100 * idle / total:.1f}%)')
    busy = total - idle
    for name, v in self_t.most_common():
        if re.search(r'semwait|cvwait|nanosleep|mach_msg|__select|poll|ulock_wait|workq', name):
            continue
        if top <= 0:
            break
        top -= 1
        print(f'{v:6d}  {100 * v / busy:5.1f}% of busy  {name}')


if __name__ == '__main__':
    main()
