"""sort_samples.py: sorts profile samples by test, thread and kind of work, and prints the table; read-mac.py and read-linux.py use it"""
import bisect
import collections
import re

# The names of the recompiler's shared routines (name-routines.patch), then those of 86Box's functions: the first match counts.
SHARED = [('jumps between blocks', r'^link_'), ('memory routines', r'^mem_(load|store)'), ('exits, faults', r'exit|gpf|ss_'),
          ('other shared routines', r'.')]
GROUPS = [
    ('screen drawing', r'overlay_draw|render_\d+bpp|svga_do_render|svga_poll|memtoscreen|svga_render|banshee_vsync|voodoo_callback|hwcursor|_line|565_to|yuv'),
    ('sound', r'emu8k|sound_|opl|cqm|CQM|sb_|pollsb|ac97|audio'),
    ('timers, devices', r'timer_|pit|kbc|rtc|ide_|dma|disk|hdd|usb|network|nvr|pic_|acpi'),
    ('Voodoo/VGA access', r'banshee_|voodoo_|svga_|_tlv'),
    ('address translation', r'mmutranslate|get_phys|lookup|resolve'),
    ('memory access in C', r'(read|write)mem|mem_|rep_run|memmove|memcpy'),
    ('compiling, code upkeep', r'codegen_|block_|invalidate|chunk_lists|flush|uop_|ropn|rop[A-Z]|host_arm64|icache'),
    ('segments, interrupts', r'loadseg|loadcs|pmode|x86_int|dynarec_call|PUSH_|jit_flags|flags_rebuild|[CNZV]F_SET|limit'),
    ('interpreted instructions', r'^op[A-Z0-9]|exec386_dynarec_int|prefetch|fetch|x87_|extF80|atan|sin|cos|tan|pow|exp2|log'),
    ('main loop', r'exec386_dynarec'),
]
NOTHING = 'no call stack'                        # macOS gives none for some samples
ROWS = ['guest blocks', *(name for name, _ in SHARED), 'other generated', *(name for name, _ in GROUPS), 'other', NOTHING]
OURS = re.compile('automation|png|deflate')      # the screen recorder of the test itself: left out
CPU = 'main_thread'                              # 86Box's name for the thread that runs the guest


class Map:
    """The file written by a build with name-routines.patch: where the generated code is and what the shared routines are called."""

    def __init__(self, file):
        self.start = self.end = self.blocks = 0
        try:
            lines = [line.split() for line in open(file)]
        except FileNotFoundError:
            print(f'no {file}: a build without name-routines.patch? All generated code is shown as one', flush=True)
            return
        _, _, number, size = lines[0]
        self.start = int(lines[0][0], 16)
        self.end = self.start + int(number) * int(size)
        self.routines = sorted((int(address, 16), name) for address, name in lines[1:])
        self.addresses = [address for address, _ in self.routines]
        # The routines are made first; the first piece of memory after the last one begins the guest's code.
        self.blocks = ((self.addresses[-1] - self.start) // int(size) + 1) * int(size) + self.start

    def name(self, address):
        if not self.start <= address < self.end:
            return 'other generated'
        if address >= self.blocks:
            return 'guest blocks'
        name = self.routines[bisect.bisect(self.addresses, address) - 1][1]
        return name if name.startswith('link_') else name.split('[')[0]


def windows(run):
    """{test: [begin, end, guest seconds]} of a run.json, begin and end in seconds of real time after the guest was let go."""
    def real(ms):
        before = (0.0, 0)
        for wall, emulated, _ in run['trace']:
            if emulated >= ms:
                return before[0] + (0 if emulated == before[1] else (wall - before[0]) * (ms - before[1]) / (emulated - before[1]))
            before = (wall, emulated)
        return before[0]
    times = {}
    for step in run['steps']:
        if step['event'] in ('begin', 'end') and step['emulated_ms'] is not None:
            times.setdefault(step['detail'].split()[0], {})[step['event']] = step['emulated_ms']
    return {k: [real(v['begin']), real(v['end']), (v['end'] - v['begin']) / 1000] for k, v in times.items() if len(v) == 2}


class Sorter:
    def __init__(self, tests, code):
        self.tests, self.code = tests, code
        self.out = {k: {'guest_s': v[2], 'real_s': v[1] - v[0], 'recorder': 0, 'counted': None, 'samples': 0, **{
            c: collections.Counter() for c in ('threads', 'slow', 'groups', 'functions', 'routines')},
            'by_thread': collections.defaultdict(collections.Counter)} for k, v in tests.items()}

    def at(self, second):
        """The numbers of the test that was running then, or None."""
        return next((self.out[k] for k, (begin, end, _) in self.tests.items() if begin <= second <= end), None)

    def add(self, test, thread, cycles, path, address, generated):
        """One sample: path has the function names, the innermost first."""
        name = 'generated' if generated else path[0]
        if thread == CPU and not generated and any(OURS.search(f) for f in path):
            test['recorder'] += cycles
            return
        test['threads'][thread] += cycles
        test['by_thread'][thread][name] += cycles
        if thread != CPU:
            return
        test['samples'] += 1
        if generated:
            routine = self.code.name(address)
            group = routine if routine in ROWS else next(g for g, r in SHARED if re.search(r, routine))
            test['routines'][routine] += cycles
        else:
            group = NOTHING if name == NOTHING else next((g for f in path for g, r in GROUPS if re.search(r, f)), 'other')
            test['functions'][name] += cycles
        test['groups'][group] += cycles


def table(tests, functions=40, routines=14):
    """Prints {test: numbers}: one column per test, shares of the CPU thread's cycles."""
    tests = {k: v for k, v in tests.items() if v['samples']}
    if not tests:
        raise SystemExit('no samples inside a test')
    total = {k: v['threads'][CPU] for k, v in tests.items()}

    def row(title, value):
        print(f'{title[:26]:26} ' + ' '.join(f'{value(k, v):>11}' for k, v in tests.items()))

    def million(cycles, v):
        return '-' if cycles is None else f'{cycles / 1e6 / v["guest_s"]:.0f}'
    row('', lambda k, v: k[-11:])
    row('speed, %', lambda k, v: f'{100 * v["guest_s"] / v["real_s"]:.0f}')
    row('samples, CPU thread', lambda k, v: v['samples'])
    row('Mcycles per guest second', lambda k, v: million(total[k], v))
    row('the same, second count', lambda k, v: million(v['counted'], v))
    row('left out: our recorder', lambda k, v: f'{100 * v["recorder"] / total[k]:.1f}%')
    print('--- share of the CPU thread\'s cycles, all rows together 100%')
    for group in ROWS:
        row(group, lambda k, v: f'{100 * v["groups"].get(group, 0) / total[k]:.1f}%')
    for kind, title, number in (('routines', 'shared routines', routines), ('functions', 'functions of 86Box', functions)):
        print(f'--- {title}, the largest')
        largest = collections.Counter()
        for k, v in tests.items():
            for name, cycles in v[kind].items():
                if name not in ROWS:
                    largest[name] = max(largest[name], cycles / total[k])
        for name, _ in largest.most_common(number):
            row(name, lambda k, v: f'{100 * v[kind].get(name, 0) / total[k]:.1f}%')
    print("--- threads: cycles in % of the CPU thread's [their largest functions in % of the thread]; S = part on slower cores")
    for k, v in tests.items():
        for thread, cycles in sorted(v['threads'].items(), key=lambda x: -x[1])[:7]:
            if cycles > 0.004 * total[k]:
                top = sorted(v['by_thread'][thread].items(), key=lambda x: -x[1])[:3]
                slow = f' S {100 * v["slow"][thread] / cycles:.0f}%' if v['slow'].get(thread) else ''
                print(f'  {k}: {thread} {100 * cycles / total[k]:.0f}%{slow} [' + ', '.join(f'{f[:30]} {100 * c / cycles:.0f}' for f, c in top) + ']')
