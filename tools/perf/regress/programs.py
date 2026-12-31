"""programs.py: what is run. A "run" is one start of 86Box and may hold several programs; every "part" is a line of the report.

Part of a DOS run: ask = the name of the program in the disk's menu (make_disks.py), None = the DOS prompt (must be the last part).
from = ms after its start at which the measured piece begins, win = its length in emulated ms, 0 = to the end of the program.
count = frames in that piece (the game's own number); addr = its frame counter in memory; result = a text the program prints.
Without any of them the speed is emulated seconds per real second. paced = pieces at 100% speed afterwards, ms.
rounds = at most so many rounds (runs at normal speed take their time)."""

# Board, CPU, card. Clocks are fixed here and not looked up: 86Box's table grew between the builds (Am5x86), and then "the
# fastest of the family" is not the same machine. A clock the board does not allow is replaced silently by 86Box; guest.py stops then.
CLOCK = {
    'i386dx': (33333333, 1), 'i486dx2': (66666666, 2), 'am5x86': (133333333, 4.0), 'cx5x86': (133333333, 4.0), 'cx486dx2': (80000000, 2.0),
    'pentium_p5': (66666666, 1), 'pentium_p54c': (200000000, 3.0), 'pentium_p55c': (233333333, 3.5), 'k5_ssa5': (100000000, 1.5),
    'k5_5k86': (133333333, 2.0), 'winchip': (240000000, 4.0), 'winchip2': (240000000, 4.0), 'k6_m6': (233333333, 3.5), 'k6_2': (400000000, 6.0),
    'k6_2p': (400000000, 6.0), 'cx6x86': (150000000, 2.0), 'cx6x86mx': (187500000, 2.5), 'mii': (300000000, 3.0), 'pentiumpro': (200000000, 3.0),
    'pentium2_klamath': (300000000, 4.5), 'pentium2_deschutes': (450000000, 4.5), 'celeron_mendocino': (533333333, 8.0), 'c3_samuel': (800000000, 6.0),
}
P2 = dict(machine='p3bf', cpu='pentium2_deschutes', card='voodoo3_3500_agp')
I386 = dict(machine='acc386', cpu='i386dx', card='vga', old=True)
I486 = dict(machine='vli486sv2g', cpu='i486dx2', card='vga', old=True)
ALL, PCS, TWO = ('mac', 'linux', 'win'), ('linux', 'win'), ('mac', 'linux')

DOOM = {'name': 'Doom, timedemo', 'ask': 'DOOMBENCH', 'from': 4900, 'win': 0, 'count': 2134}
QUAKE = {'name': 'Quake, timedemo', 'ask': 'QTIME', 'from': 3000, 'win': 6000, 'result': 'fps'}
PROMPT = {'name': 'DOS prompt', 'ask': None, 'from': 3000, 'win': 15000, 'paced': 8000}
MUSIC = {'name': 'Doom with music and sound', 'ask': 'DOOMOPL', 'from': 15000, 'win': 0, 'paced': 12000, 'gaps': True}


def on(part, pc, **more):
    return {**part, 'name': f'{part["name"]}, {pc}', **more}


# The Windows PC takes two to three times as long: there full leaves out what the others show as well, or only counts it in wide.
# music is not run there: gaps are only found on the Mac, and the load at 100% speed is measured with the DOS prompt of p2.
# --- timed runs: id -> (kind, sets -> hosts, what it needs, parts). bound: the emulation thread alone limits it, so the build
# that is slower on purpose must be found here
RUNS = {
    'p2': dict(kind='dos', quick=ALL, full=ALL, bound=True, **P2, parts=[on(DOOM, 'Pentium II'), on(QUAKE, 'Pentium II'), on(PROMPT, 'Pentium II')]),
    'p55': dict(kind='dos', full=ALL, bound=True, machine='p55t2p4', cpu='pentium_p55c', card='voodoo3_3k_pci', parts=[
        on(DOOM, 'Pentium MMX'), on(QUAKE, 'Pentium MMX'), on(PROMPT, 'Pentium MMX')]),
    'k55': dict(kind='dos', full=ALL, bound=True, machine='p55t2p4', cpu='pentium_p55c', card='voodoo3_3k_pci', parts=[
        {'name': 'Keen 4, story text, Pentium MMX', 'ask': 'KEEN4', 'keys': [[5000, '0x39']], 'from': 40000, 'win': 10000}]),
    '386': dict(kind='dos', quick=ALL, full=ALL, bound=True, **I386, parts=[on(DOOM, '386', **{'from': 12000, 'win': 30000, 'count': 0})]),
    'emm386': dict(kind='dos', disk='emm', quick=ALL, full=ALL, bound=True, **I386, parts=[on(PROMPT, '386 with EMM386', win=30000, paced=0)]),
    'heretic': dict(kind='dos', full=TWO, wide=('win',), bound=True, **P2, parts=[
        {'name': 'Heretic, demos 1 to 3, Pentium II', 'ask': 'HER1', 'from': 4400, 'win': 0, 'count': 2739},
        {'name': 'Heretic, demos 1 to 3, Pentium II', 'ask': 'HER2', 'from': 4400, 'win': 0, 'count': 2245},
        {'name': 'Heretic, demos 1 to 3, Pentium II', 'ask': 'HER3', 'from': 4400, 'win': 0, 'count': 1330}]),
    'duke': dict(kind='dos', full=TWO, wide=('win',), bound=True, **P2, parts=[
        {'name': 'Duke Nukem 3D, ScreenMode 2, Pentium II', 'ask': 'DUKE2', 'from': 37500, 'win': 20000, 'addr': 0x3e9994}]),
    'duke0': dict(kind='dos', full=TWO, wide=('win',), bound=True, **P2, parts=[
        {'name': 'Duke Nukem 3D, ScreenMode 0, Pentium II', 'ask': 'DUKE0', 'from': 37500, 'win': 20000, 'addr': 0x3e9994}]),
    'keen': dict(kind='dos', full=ALL, bound=True, **P2, parts=[
        {'name': 'Keen 4, story text, Pentium II', 'ask': 'KEEN4', 'keys': [[5000, '0x39']], 'from': 80000, 'win': 20000}]),
    'bstone': dict(kind='dos', full=TWO, wide=('win',), bound=True, **P2, parts=[
        {'name': 'Blake Stone, demo, Pentium II', 'ask': 'BSTONE', 'from': 45000, 'win': 30000}]),
    '486': dict(kind='dos', full=TWO, bound=True, **I486, parts=[on(DOOM, '486', **{'from': 8000, 'win': 40000, 'count': 0})]),
    'basic': dict(kind='basic', full=TWO, wide=('win',), bound=True, machine='ibmat', cpu='286', clock=(8000000, 1), card='cga', parts=[
        {'name': 'BASIC, sines on the screen, 286', 'win': 60000}]),
    'music': dict(kind='dos', full=TWO, normal=True, **P2, parts=[on(MUSIC, 'Pentium II')]),
    # Windows 98 on the Pentium II 450 with a Voodoo3. disk: tests as win98suite/run.py takes them
    'w98quick': dict(kind='w98', quick=ALL, disk='rq', tests='7zip:light,q3', parts=['7zip', 'q3']),
    'w98cpu': dict(kind='w98', full=ALL, disk='rcpu', tests='7zip:light,cinebench:light,winbench:light', parts=['7zip', 'cinebench', 'winbench']),
    'w98games': dict(kind='w98', full=ALL, disk='rgames', tests='q3,unreal:light,halflife,media:light', options={'media.play': 'video'},
                     parts=['q3', 'unreal', 'halflife', 'video']),
    'w98dm': dict(kind='w98', full=TWO, wide=('win',), disk='r3dm', tests='3dmark2000', options={'3dmark2000.tests': 'game1,cpu'}, parts=['3dmark']),
    'w98soft': dict(kind='w98', full=TWO, wide=('win',), disk='rcb', tests='cinebench:light', softfloat=True, parts=['cinebench']),
    'w98music': dict(kind='w98', full=TWO, normal=True, rounds=2, disk='rmus', tests='cinebench:light', options={'bgaudio.wav': '1'}, parts=['cinebench'], gaps=True),
}
W98 = {                                          # part -> lines of the report: name, unit
    '7zip': [('7-Zip', 'MIPS')], 'cinebench': [('Cinebench 2000', 'points')], 'winbench': [('WinBench 99, business graphics', 'WinMarks')],
    'q3': [('Quake III', 'frames/s')], 'unreal': [('Unreal', 'frames/s')], 'halflife': [('Half-Life, software renderer', 'frames/s')],
    'video': [('Video in Media Player', 'emulated s/s')],
    '3dmark': [(f'3DMark2000, helicopter, {k} detail', 'frames/s') for k in ('low', 'medium', 'high')] + [('3DMark2000, CPU test', 'CPU 3DMarks')],
}
# Programs that Voodoo threads or the picture limit, not the emulation thread alone
NOT_BOUND = {'Quake III', 'Unreal', 'Video in Media Player'} | {n for n, _ in W98['3dmark']}

# --- wide: one processor of every group and the other cards; only counted
BOARDS = {
    'i386dx': 'acc386', 'i486dx2': 'vli486sv2g', 'am5x86': 'vli486sv2g', 'cx5x86': 'atc1762', 'cx486dx2': 'atc1762', 'pentium_p5': 'p5mp3',
    'pentium_p54c': 'p55t2p4', 'pentium_p55c': 'p55t2p4', 'k5_ssa5': 'p55t2p4', 'k5_5k86': 'p55t2p4', 'winchip': 'p55t2p4', 'winchip2': 'p55t2p4',
    'k6_m6': 'p55t2p4', 'k6_2': 'p55t2p4', 'k6_2p': 'p55t2p4', 'cx6x86': 'p55t2p4', 'cx6x86mx': 'p55t2p4', 'mii': '5ax', 'pentiumpro': 'ap440fx',
    'pentium2_klamath': 'p3bf', 'pentium2_deschutes': 'p3bf', 'celeron_mendocino': 'cubx', 'c3_samuel': 'cubx',
}
OLD = {'i386dx', 'i486dx2', 'am5x86', 'cx5x86', 'cx486dx2', 'pentium_p5'}   # ISA VGA, XTIDE, one IDE channel
SLOW = {'i386dx'}                                # Quake does not get anywhere on it
WIDE_WIN = {'i386dx', 'i486dx2', 'am5x86', 'pentium_p55c', 'k6_2', 'cx6x86mx', 'winchip2', 'pentium2_deschutes'}   # one after another there
for cpu, board in BOARDS.items():
    more = dict(kind='dos', wide=ALL if cpu in WIDE_WIN else TWO, machine=board, cpu=cpu, old=cpu in OLD,
                card='vga' if cpu in OLD else 'voodoo3_3500_agp' if board == 'p3bf' else 'voodoo3_3k_pci')
    # On the Windows PC 6 s of a 486 are 0.4 s of real time; a 386 is slow enough
    long = cpu in OLD and cpu not in SLOW
    prompt = on(PROMPT, cpu, win=20000 if long else 5000, paced=0)
    if cpu not in OLD:
        RUNS[f'c-{cpu}'] = dict(parts=[on(DOOM, cpu, count=0), on(QUAKE, cpu, result=''), prompt], **more)
        continue
    # The demos would take minutes there: a piece of each, in a run of its own
    RUNS[f'c-{cpu}'] = dict(parts=[on(DOOM, cpu, **{'from': 12000, 'win': 40000 if long else 6000, 'count': 0})], **more)
    RUNS[f'p-{cpu}'] = dict(parts=[prompt], **more)
    if cpu not in SLOW:
        RUNS[f'q-{cpu}'] = dict(parts=[on(QUAKE, cpu, **{'from': 40000, 'win': 30000, 'result': ''})], **more)
for card, name in (('s3_trio64_pci', 'S3 Trio64'), ('cl_gd5446_migrated_pci', 'Cirrus GD5446'), ('mach64gx_pci', 'Mach64 GX')):
    RUNS[f'v-{card.split("_")[0]}'] = dict(kind='dos', wide=ALL, machine='p55t2p4', cpu='pentium_p55c', card=card,
                                           parts=[on(DOOM, name, count=0), on(PROMPT, name, win=5000, paced=0)])
    RUNS[f'k-{card.split("_")[0]}'] = dict(kind='dos', wide=TWO, machine='p55t2p4', cpu='pentium_p55c', card=card,
                                           parts=[{'name': f'Keen 4, story text, {name}', 'ask': 'KEEN4', 'keys': [[5000, '0x39']], 'from': 80000, 'win': 6000}])
for g, name, driver, mode in (('voodoo1', 'Voodoo 1', '3dfxogl', 3), ('voodoo2', 'Voodoo 2', '3dfxvgl', 4), ('voodoo2sli', 'two linked Voodoo 2', '3dfxvgl', 6)):
    RUNS[f'w98{g}'] = dict(kind='w98', wide=TWO, disk=f'r{g}', golden=f'win98-{g}', tests='winbench:light,q3,unreal:light', parts=['winbench', 'q3', 'unreal'], alone=True,
                           options={'q3.args': f'+set r_glDriver {driver} +set r_mode {mode}'},
                           tag=f', {name} and S3 ViRGE')


def chosen(which, host):
    """The runs of a set on a host, in order"""
    return [k for k, r in RUNS.items() if host in r.get(which, ())]
