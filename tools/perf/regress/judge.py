"""judge.py: compares the measured values of 2 to 5 builds and writes the report. No machine needed; tests in test_judge.py

A measurement is a dict: program, mode, unit, host, build, round, value (higher is better), and if known instr (million host
instructions of the emulation thread per emulated second), mark (what the guest did, must be the same in all builds), other (load
by other programs, % of a core), bad (why it does not count: 'disturbed ...', 'failed ...')."""
import collections
import math
import statistics

LIMIT = 3.0                                      # a loss of this many % is a loss
SMALL = 1.0                                      # below this nothing is said, even if it is above the noise
INSTR = 0.5                                      # so many % more host instructions = look closer
# Units with a rule of their own: (loss that counts, step that is worth a word)
LIMITS = {'% of real speed': (1.0, 0.3), '% of the time with music': (0.1, 0.02)}
NO_LIMIT, NORMAL, WIDE = 'no limit', '100%', 'counted'
TWO_GROUPS = 'the runs fall into two groups'
# The wide set: unit -> (difference in % worth a word, of what)
PER_INSTR, PER_CYCLE, PER_CPU = 'emulated s per 1000 M host instructions', 'emulated s per 1000 M processor cycles', 'emulated s per s of processor time'
COUNTED = {PER_INSTR: (INSTR, 'host instructions'), PER_CYCLE: (5.0, 'processor time')}
# Student's t for 95%, by degrees of freedom
T95 = [0, 12.71, 4.30, 3.18, 2.78, 2.57, 2.45, 2.36, 2.31, 2.26, 2.23, 2.20, 2.18, 2.16, 2.14, 2.13, 2.12, 2.11, 2.10, 2.09, 2.09]
SLOWER, FASTER, SAME, UNSURE = 'slower', 'faster', 'no difference seen', 'not sure'


def t95(df):
    return T95[df] if df < len(T95) else 2.0


def scatter(groups):
    """Relative scatter of single runs, from all builds together: (standard deviation in %, degrees of freedom)"""
    squares, df = 0.0, 0
    for values in groups:
        if len(values) > 1:
            middle = statistics.mean(values)
            squares += sum((100 * (v / middle - 1)) ** 2 for v in values)
            df += len(values) - 1
    return (math.sqrt(squares / df), df) if df else (None, 0)


def far_run(values):
    """The one run that lies far from all others, or None"""
    if len(values) < 3:
        return None
    middle = statistics.median(values)
    far = max(values, key=lambda v: abs(v - middle))
    rest = list(values)
    rest.remove(far)
    inner = 100 * (max(rest) / min(rest) - 1)
    away = 100 * min(abs(far / r - 1) for r in rest)
    return far if away > LIMIT and away > 4 * inner else None


def two_groups(groups):
    """True if the runs fall into two groups with nothing between them and one and the same build has runs in both"""
    values = sorted(v for g in groups for v in g)
    if len(values) < 4:
        return False
    gap, at = max((values[i + 1] / values[i] - 1, i) for i in range(len(values) - 1))
    low, high = values[:at + 1], values[at + 1:]
    if min(len(low), len(high)) < 2 or 100 * gap <= LIMIT or gap < 2 * max(low[-1] / low[0] - 1, high[-1] / high[0] - 1):
        return False
    both = sum(any(v <= low[-1] for v in g) and any(v > low[-1] for v in g) for g in groups)
    return both >= 2 or (both == 1 and any(sum(v <= low[-1] for v in g) >= 2 and sum(v > low[-1] for v in g) >= 2 for g in groups))


def without_rounds(groups, rounds):
    """The same runs without what a whole round had in common (a PC that is 5% slower in round 2 for all builds): (groups,
    degrees of freedom), or None if not every build has every round. groups: {build: values}, rounds: {build: their rounds}"""
    names = [b for b in groups if groups[b]]
    every = [set(rounds.get(b, ())) for b in names]
    if len(names) < 2 or len(set(map(frozenset, every))) != 1 or len(every[0]) < 2 or any(len(rounds[b]) != len(every[0]) for b in names):
        return None
    share = {}
    for r in every[0]:
        share[r] = statistics.median([groups[b][rounds[b].index(r)] / statistics.mean(groups[b]) for b in names])
    return {b: [v / share[r] for v, r in zip(groups[b], rounds[b])] for b in names}, (len(names) - 1) * (len(every[0]) - 1)


def pair(a, b, spread, df, floor=0.0, limits=(LIMIT, SMALL), absolute=False):
    """Compares the runs of an earlier build a with those of a later one b: (change in %, noise in %, verdict, reason)"""
    if not a or not b:
        return None, None, UNSURE, 'no run'
    limit, small = limits
    old, new = statistics.median(a), statistics.median(b)
    change = new - old if absolute else 100 * (new / old - 1)
    if min(len(a), len(b)) < 2 or not df:
        return change, None, UNSURE, 'one run only'
    noise = max(t95(df) * spread * math.sqrt(1 / len(a) + 1 / len(b)), floor)
    k = int(min(len(a), len(b)) >= 5)            # with five runs and more one stray run of each may lie among the others
    low, high = sorted(a), sorted(b)
    apart = high[-1 - k] < low[k] or high[k] > low[-1 - k]
    if change <= -limit and -change > noise and apart:
        return change, noise, SLOWER, ''
    if change >= small and change > noise and apart:
        return change, noise, FASTER, ''
    if noise >= limit:
        return change, noise, UNSURE, 'the runs differ too much among themselves'
    if change <= -limit:
        return change, noise, UNSURE, 'a loss, but the runs overlap'
    if change <= -small and -change > noise:
        return change, noise, UNSURE, 'small loss, above the noise'
    return change, noise, SAME, ''


def signed(x):
    return f'{x:+.1f}%'


def row(builds, groups, floor=0.0, unit='', wanted=0, weak='', instr=None, marks=None, confirmed=None, rounds=None,
        absent=None, uncalibrated=''):
    """One line of the report. builds: names, oldest first; groups: {build: values}; wanted: runs that were planned;
    weak: why this mode can't give a verdict; instr: {build: million instructions}; confirmed: see confirm();
    absent: {build: why it has no run}; uncalibrated: what the calibration of the day could not show for this program"""
    absolute = unit in LIMITS
    limits = LIMITS.get(unit, (LIMIT, SMALL))
    have = [b for b in builds if groups.get(b)]
    lists = [groups[b] for b in have]
    spread, df = scatter(lists)
    notes, reasons = [], []
    if absolute and df:                          # these are % already: the scatter counts in points
        spread = math.sqrt(sum((v - statistics.mean(g)) ** 2 for g in lists for v in g) / df)
    level = groups
    other = None if absolute or not rounds else without_rounds({b: groups[b] for b in have}, rounds)
    if other:                                    # used only where whole rounds differ, for it costs degrees of freedom
        s2, _ = scatter(other[0].values())
        s2 *= math.sqrt(df / other[1])
        if t95(other[1]) * s2 < 0.6 * t95(df) * spread:
            level, spread, df = other[0], s2, other[1]
            lists = [level[b] for b in have]
            notes.append('whole rounds differ, taken out')
    grouped = not absolute and two_groups(lists)
    if grouped:
        reasons.append(TWO_GROUPS)
    for b in builds:
        n = len(groups.get(b, ()))
        if not n:
            reasons.append(f'no run of {b}' + (f' ({absent[b]})' if (absent or {}).get(b) else ''))
        elif n < wanted:
            notes.append(f'{b}: {n} of {wanted} runs')
    results = {(a, b): pair(level[a], level[b], spread, df, floor, limits, absolute)
               for i, a in enumerate(have) for b in have[i + 1:]}
    for b in have:
        far = None if absolute or grouped else far_run(level[b])
        if far:
            decided = all(r[2] in (SLOWER, FASTER) for k, r in results.items() if b in k)
            (notes if decided else reasons).append(f'one run of {b} is far off ({signed(100 * (far / statistics.median(level[b]) - 1))})')
    losses = [k for k, r in results.items() if r[2] == SLOWER]
    # Of all pairs with a loss only the shortest: from which build to which
    at = {b: i for i, b in enumerate(have)}
    losses = [k for k in losses if not any(o != k and at[o[0]] >= at[k[0]] and at[o[1]] <= at[k[1]] for o in losses)]
    steps = list(zip(have, have[1:]))
    ends = [(have[0], have[-1])] if len(have) > 1 else []
    noise = max((r[1] for r in results.values() if r[1] is not None), default=None)
    if not results:
        verdict = UNSURE
    elif losses:
        verdict = SLOWER
        notes[:0] = [f'{a} to {b} {signed(results[a, b][0]) if not absolute else format(results[a, b][0], "+.2f") + " points"}' for a, b in losses]
        for k in losses:
            state = (confirmed or {}).get(k)
            if state is None:
                notes.append('not confirmed yet')
            elif state[0] == SLOWER:
                notes.append(f'confirmed with the code at {state[2]} positions')
            else:
                verdict = UNSURE
                notes.append(f'not confirmed: {state[1]}')
    else:
        unsure = [k for k in dict.fromkeys(steps + ends) if results[k][2] == UNSURE]
        faster = [k for k in dict.fromkeys(ends + steps) if results[k][2] == FASTER]
        if reasons or unsure:
            verdict = UNSURE
            for a, b in unsure:
                c, _, _, why = results[a, b]
                text = f'{a} to {b}: {why}'
                if why.startswith(('small', 'a loss')):
                    text += f' ({signed(c)})' if not absolute else f' ({c:+.2f} points)'
                reasons.append(text)
        elif faster:
            verdict = FASTER
        else:
            verdict = SAME
    if weak and verdict in (SLOWER, FASTER):
        verdict = UNSURE
        reasons.append(weak)
    if uncalibrated:                             # a loss found in spite of that is one; "no difference" is worth nothing
        reasons.append('calibration: ' + uncalibrated)
        if verdict == SAME:
            verdict = UNSURE
    seen = set()
    short = []
    for r in reasons:                            # the same reason for several pairs is said once
        key = r.split(': ', 1)[-1] if 'differ too much' in r or 'one run only' in r else r
        if key not in seen:
            seen.add(key)
            short.append(key)
    if instr:
        for a, b in steps:
            if instr.get(a) and instr.get(b):
                more = 100 * (instr[b] / instr[a] - 1)
                if more > INSTR:
                    notes.append(f'look closer: {signed(more)} host instructions from {a} to {b}')
    if marks and len({str(marks[b]) for b in have if marks.get(b) is not None}) > 1:
        notes.append('the guest itself did not do the same in all builds')
    changes = [results[k][0] for k in steps]
    return {'values': {b: statistics.median(groups[b]) for b in have}, 'runs': {b: len(groups[b]) for b in have}, 'steps': changes,
            'total': results[ends[0]][0] if ends else None, 'noise': noise, 'verdict': verdict, 'why': short + notes,
            'absolute': absolute, 'losses': losses}


def counted(builds, groups, unit='', absent=None):
    """A line of the wide set: counted once or twice, never a verdict on speed. Values: work per million instructions."""
    limit, what = COUNTED.get(unit, (5.0, 'real time'))
    have = [b for b in builds if groups.get(b)]
    mid = {b: statistics.median(groups[b]) for b in have}
    why = [f'no run of {b}' + (f' ({absent[b]})' if (absent or {}).get(b) else '') for b in builds if b not in have]
    steps = [100 * (mid[b] / mid[a] - 1) for a, b in zip(have, have[1:])]
    more = [(a, b, 100 * (mid[a] / mid[b] - 1)) for a, b in zip(have, have[1:]) if abs(mid[b] / mid[a] - 1) * 100 > limit]
    for a, b, m in more:
        why.append(f'{signed(m)} {what} from {a} to {b}' + (', time it' if m > 0 else ''))
    total = 100 * (mid[have[-1]] / mid[have[0]] - 1) if len(have) > 1 else None
    own = [100 * (max(g) / min(g) - 1) for g in groups.values() if len(g) > 1]
    return {'values': mid, 'runs': {b: len(groups[b]) for b in have}, 'steps': steps, 'total': total, 'noise': max(own, default=None),
            'verdict': UNSURE if why else SAME, 'why': why, 'absolute': False, 'losses': []}


def confirm(old, new, unit=''):
    """old, new: one list of runs for each position of the code. A loss counts if every position of the new build is slower than
    every position of the old one, or with four positions and more if it is larger than what they scatter by chance.
    Returns (verdict, reason, number of positions)."""
    absolute, limit = unit in LIMITS, LIMITS.get(unit, (LIMIT, 0))[0]
    text = (lambda c: f'{c:+.2f} points') if absolute else signed
    a, b = [statistics.median(v) for v in old if v], [statistics.median(v) for v in new if v]
    n = min(len(a), len(b))
    if n < 2:
        return UNSURE, 'only one position of the code measured', n
    middle = statistics.mean(a)
    change = statistics.mean(b) - middle if absolute else 100 * (statistics.mean(b) / middle - 1)
    if change > -limit:
        return UNSURE, f'over {n} positions of the code the change is {text(change)}', n
    if max(b) < min(a):
        return SLOWER, text(change), n
    if n >= 4:
        df = len(a) + len(b) - 2
        spread = math.sqrt(sum((v - statistics.mean(g)) ** 2 for g in (a, b) for v in g) / df) * (1 if absolute else 100 / middle)
        if -change > t95(df) * spread * math.sqrt(1 / len(a) + 1 / len(b)):
            return SLOWER, text(change), n
    if absolute:
        return UNSURE, f'{text(change)}, but not at every position of the code', n
    return UNSURE, f'the position of the code alone moves the speed by {100 * (max(a + b) / min(a + b) - 1):.0f}%', n


def calibration(rows, bound, required=()):
    """rows: measurements of the builds same1, same2 (one file) and slow (made slower on purpose) of one host and day.
    bound: programs whose speed hangs on the emulation thread; only there the slow build has to be found. required: programs that
    must have runs. Judged program by program: {'passed', 'why': what is wrong with the host as a whole,
    'programs': {program: '' or what could not be shown}, 'floor': {program: %}, 'slow': {program: % found for the slow build}}"""
    groups = collections.defaultdict(lambda: collections.defaultdict(list))
    for r in rows:
        if not r.get('bad') and r['mode'] == NO_LIMIT:
            groups[r['program']][r['build']].append(r['value'])
    floor, slow, programs, why, differ = {}, {}, {}, [], []
    for program in dict.fromkeys([*required, *groups]):
        g = groups[program]
        lists = [g[b] for b in ('same1', 'same2', 'slow')]
        if min(map(len, lists)) < 2:
            programs[program] = 'too few runs'
            why.append(f'{program}: too few runs')
            continue
        spread, df = scatter(lists)
        reasons = []
        if two_groups(lists):
            reasons.append('two groups of values')
        c, noise, _, _ = pair(g['same1'], g['same2'], spread, df)
        floor[program] = abs(c)
        if abs(c) > noise and abs(c) >= SMALL:
            reasons.append(f'the same build under two names differs by {signed(c)}')
            differ.append((abs(c), program))
        c, noise, _, _ = pair(g['same1'] + g['same2'], g['slow'], spread, df)
        slow[program] = c
        if program in bound and (-c <= noise or c > -LIMIT / 2):
            reasons.append(f'the build made slower on purpose was not found ({signed(c)}, noise {noise:.1f}%)')
        programs[program] = ', '.join(reasons)
    asked = [p for p in slow if p in bound]
    found = [p for p in asked if 'not found' not in programs[p]]
    if not groups:
        why.append('no runs')
    elif len(found) * 2 <= len(asked) or not found:
        why.append(f'the build made slower on purpose was found in only {len(found)} of {len(asked)} programs')
    if len(differ) * 4 > len(slow) or max(differ, default=(0, ''))[0] >= LIMIT:      # one small one in many programs can be chance
        why.append(f'the same build under two names differs in {len(differ)} of {len(slow)} programs, by up to {max(differ)[0]:.1f}% ({max(differ)[1]})')
    return {'passed': not why, 'why': why, 'programs': programs, 'floor': floor, 'slow': slow}


def number(x):
    return f'{x:.0f}' if x >= 1000 else f'{x:.1f}' if x >= 100 else f'{x:.2f}' if x >= 1 else f'{x:.4f}'


def report(builds, rows, hosts, wanted=0, titles=None, calibrated=None, weak=None, confirmed=None, planned=None):
    """The report as Markdown text. hosts: {key: name}; titles: {build: heading}; calibrated: {host: result of calibration() or None};
    weak: {(host, mode, unit): reason}; confirmed: {(program, unit, mode, host): {(a, b): confirm()}}; planned: lines (program, unit, mode,
    host) that must be there, as a dict with {build: why it has no run}; wanted: planned runs a build, or {(program, host): runs}"""
    titles, calibrated, weak, confirmed = titles or {}, calibrated or {}, weak or {}, confirmed or {}
    planned = planned or {}
    table = collections.OrderedDict((k, []) for k in planned)
    for r in rows:
        table.setdefault((r['program'], r['unit'], r['mode'], r['host']), []).append(r)
    lines, bad, uncalibrated = [], collections.Counter(), collections.defaultdict(list)
    for key, rs in table.items():
        program, unit, mode, host = key
        good = collections.defaultdict(list)
        ins, marks, rounds, failed = collections.defaultdict(list), {}, collections.defaultdict(list), 0
        for r in rs:
            if r.get('bad'):
                bad[host, r['bad'].split()[0].rstrip(':')] += 1
                continue
            good[r['build']].append(r['value'])
            rounds[r['build']].append(r['round'])
            failed += bool(r.get('failed'))
            if r.get('instr'):
                ins[r['build']].append(r['instr'])
            marks.setdefault(r['build'], r.get('mark'))
        if mode == WIDE:
            x = counted(builds, good, unit, planned.get(key))
        else:
            c, timed = calibrated.get(host) or {}, mode == NO_LIMIT
            if timed and c and program not in c.get('programs', {}):
                uncalibrated[host].append(program)
            x = row(builds, good, c.get('floor', {}).get(program, 0.0) if timed else 0.0, unit, wanted.get((program, host), 0) if isinstance(wanted, dict) else wanted,
                    weak.get((host, mode, unit), ''), {b: statistics.median(v) for b, v in ins.items()}, marks, confirmed.get(key), rounds,
                    planned.get(key), c.get('programs', {}).get(program, '') if timed else '')
        if failed:
            x['why'].append(f'{failed} of these runs failed after this piece')
        lines.append((program, unit, mode, host, x))
    for program, unit, mode, host, x in lines:   # one host up, another down
        if x['verdict'] == SLOWER:
            up = [hosts[h] for p, u, m, h, y in lines if (p, u, m) == (program, unit, mode) and h != host and y['verdict'] == FASTER]
            if up:
                x['why'].append('faster on ' + ', '.join(up))
    order = {SLOWER: 0, UNSURE: 1, FASTER: 2, SAME: 3}
    lines.sort(key=lambda l: (l[2] == WIDE, order[l[4]['verdict']]))
    out = []
    for h in dict.fromkeys(l[3] for l in lines):
        c = calibrated.get(h)
        if not c:
            out.append(f'**{hosts[h]}: NO CALIBRATION of this day. The verdicts below are not proven.**')
        elif not c['passed']:
            out.append(f'**{hosts[h]}: CALIBRATION NOT PASSED. {"; ".join(c["why"])}**')
        if c and (open_ones := [f'{p} ({why})' for p, why in c.get('programs', {}).items() if why and why != 'too few runs']):
            out.append(f'**{hosts[h]}: "no difference seen" could not be shown today for {"; ".join(open_ones)}.**')
        if uncalibrated[h]:
            out.append(f'{hosts[h]}: not in the calibration: {", ".join(dict.fromkeys(uncalibrated[h]))}. Their noise is that of their own runs only.')
    timed = [l for l in lines if l[2] != WIDE]
    say = lambda v: sum(l[4]['verdict'] == v for l in timed)
    if timed:
        out.append(f'{len(timed)} timed lines: {say(SLOWER)} slower, {say(FASTER)} faster, {say(SAME)} no difference seen, {say(UNSURE)} not sure.')
    if len(lines) > len(timed):
        out.append(f'{len(lines) - len(timed)} counted lines (no verdict on speed): {sum(l[4]["verdict"] == UNSURE for l in lines if l[2] == WIDE)} to look at.')
    for (h, why), n in sorted(bad.items()):
        out.append(f'{hosts[h]}: {n} measurements not counted, {why}.')
    heads = ['Program', 'Unit', 'Speed mode', 'Host', *[titles.get(b, b) for b in builds], 'Change', 'Noise', 'Verdict']
    out += ['', '| ' + ' | '.join(heads) + ' |', '|' + '---|' * len(heads)]
    for program, unit, mode, host, x in lines:
        point = (lambda c: f'{c:+.2f}') if x['absolute'] else signed
        change = ', '.join(point(c) for c in x['steps'])
        if len(x['steps']) > 1:
            change += f'; in all {point(x["total"])}'
        noise = '-' if x['noise'] is None else f'{x["noise"]:.2f}' if x['absolute'] else f'{x["noise"]:.1f}%'
        verdict = x['verdict'] + (': ' + '; '.join(x['why']) if x['why'] else '')
        out.append('| ' + ' | '.join([program, unit, mode, hosts[host], *[number(x['values'][b]) if b in x['values'] else '-' for b in builds],
                                      change or '-', noise, verdict]) + ' |')
    out += ['', 'Higher is better. Change: from each build to the next. Noise: a difference up to this size can be chance (95%). '
            f'"slower" needs a loss of at least {LIMIT:.0f}% that is larger than the noise, with no run of the one build among those of the other (with five runs and more one of each may).']
    return '\n'.join(out) + '\n', lines
