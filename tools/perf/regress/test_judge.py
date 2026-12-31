#!/usr/bin/env python3
"""test_judge.py: tests of the judging part with made-up results and with stored runs; no machine needed"""
import json
import os
import random
import unittest

import judge
from judge import FASTER, NO_LIMIT, SAME, SLOWER, UNSURE, WIDE

HERE = os.path.dirname(os.path.abspath(__file__))
HOSTS = {'mac': 'Apple M6 (macOS 27)', 'linux': 'Ryzen 9 9950X3D (Ubuntu 26.04)', 'win': 'Threadripper 3970X (Win11)'}
B = ['before', 'dec27', 'now', 'fixes']
GOOD = {h: {'passed': True, 'floor': {}, 'why': [], 'programs': dict.fromkeys(('Doom', 'Quake', 'Keen 4', '7-Zip', 'Unreal'), '')} for h in HOSTS}


def runs(speeds, program='Doom', host='mac', rounds=3, noise=0.004, seed=1, **more):
    """speeds: {build: speed}; every run gets chance noise of this relative size"""
    r = random.Random(f'{seed}{program}{host}')
    return [{'program': program, 'mode': NO_LIMIT, 'unit': 'frames/s', 'host': host, 'build': b, 'round': n, 'value': v * r.gauss(1, noise), **more}
            for n in range(1, rounds + 1) for b, v in speeds.items()]


def table(rows, builds=B, **how):
    how.setdefault('calibrated', GOOD)
    text, lines = judge.report(builds, rows, HOSTS, how.pop('wanted', 3), **how)
    return text, {(l[0], l[3]): l[4] for l in lines}


class MadeUp(unittest.TestCase):
    def test_equal_builds(self):
        wrong = 0
        for seed in range(300):
            _, t = table(runs(dict.fromkeys(B, 100), seed=seed))
            wrong += t['Doom', 'mac']['verdict'] in (SLOWER, FASTER)
            self.assertNotEqual(t['Doom', 'mac']['verdict'], SLOWER)
        self.assertLess(wrong, 9)                # differences over 1% by chance alone: under 3% of 300

    def test_one_program_slower(self):
        rows = runs({'before': 100, 'dec27': 100, 'now': 96.2, 'fixes': 96.2})
        for p in ('Quake', 'Keen 4', '7-Zip'):
            rows += runs(dict.fromkeys(B, 60), p)
        text, t = table(rows)
        self.assertEqual(t['Doom', 'mac']['verdict'], SLOWER)
        self.assertEqual(t['Doom', 'mac']['losses'], [('dec27', 'now')])
        self.assertIn('dec27 to now -', t['Doom', 'mac']['why'][0])
        self.assertTrue(all(t[p, 'mac']['verdict'] == SAME for p in ('Quake', 'Keen 4', '7-Zip')))
        self.assertIn('1 slower', text)
        self.assertIn('not confirmed yet', text)

    def test_exactly_three_percent_is_never_called_equal(self):
        for seed in range(200):
            _, t = table(runs({'before': 100, 'dec27': 97.0}, seed=seed), B[:2])
            self.assertIn(t['Doom', 'mac']['verdict'], (SLOWER, UNSURE))

    def test_everything_slower(self):
        rows = [r for p in ('Doom', 'Quake', '7-Zip', 'Unreal') for r in runs({'before': 100, 'dec27': 100, 'now': 100, 'fixes': 96}, p)]
        _, t = table(rows)
        for x in t.values():
            self.assertEqual((x['verdict'], x['losses']), (SLOWER, [('now', 'fixes')]))

    def test_loss_after_a_gain_is_seen(self):
        _, t = table(runs({'before': 100, 'dec27': 140, 'now': 133, 'fixes': 133}))
        x = t['Doom', 'mac']
        self.assertEqual((x['verdict'], x['losses']), (SLOWER, [('dec27', 'now')]))
        self.assertGreater(x['total'], 30)

    def test_slow_creep_is_seen(self):
        _, t = table(runs({'before': 100, 'dec27': 98.6, 'now': 97.2, 'fixes': 95.8}, noise=0.002))
        self.assertEqual(t['Doom', 'mac']['verdict'], SLOWER)

    def test_one_outlier(self):
        rows = runs(dict.fromkeys(B, 100))
        [r for r in rows if r['build'] == 'now'][1]['value'] = 88
        x = table(rows)[1]['Doom', 'mac']
        self.assertEqual(x['verdict'], UNSURE)
        self.assertTrue(any('one run of now is far off (-1' in w for w in x['why']), x['why'])

    def test_two_groups(self):
        rows = [dict(r, value=v) for r, v in zip(runs(dict.fromkeys(B[:2], 100)), (100, 94, 93.8, 100.2, 100.1, 93.9))]
        x = table(rows, B[:2])[1]['Doom', 'mac']
        self.assertEqual(x['verdict'], UNSURE)
        self.assertIn('the runs fall into two groups', x['why'])

    def test_missing_run(self):
        rows = [r for r in runs(dict.fromkeys(B, 100)) if (r['build'], r['round']) != ('now', 2)]
        x = table(rows)[1]['Doom', 'mac']
        self.assertEqual(x['verdict'], SAME)
        self.assertIn('now: 2 of 3 runs', x['why'])
        x = table([r for r in rows if r['build'] != 'fixes'])[1]['Doom', 'mac']
        self.assertEqual(x['verdict'], UNSURE)
        self.assertIn('no run of fixes', x['why'])

    def test_program_without_any_run_is_in_the_table(self):
        text, t = table(runs(dict.fromkeys(B, 100)), planned={('Unreal', 'frames/s', NO_LIMIT, 'win'): {'before': 'Unreal did not end'}})
        self.assertEqual(t['Unreal', 'win']['verdict'], UNSURE)
        self.assertIn('no run of before (Unreal did not end)', text)

    def test_disturbed_run(self):
        rows = runs(dict.fromkeys(B, 100))
        rows[2].update(value=70, bad='disturbed by other programs (80% of a core)')
        text, t = table(rows)
        self.assertEqual(t['Doom', 'mac']['verdict'], SAME)
        self.assertIn('1 measurements not counted, disturbed', text)

    def test_whole_round_slower(self):
        rows = [dict(r, value=r['value'] * (0.93 if r['round'] == 2 else 1)) for r in runs({'before': 100, 'dec27': 100, 'now': 95, 'fixes': 95})]
        x = table(rows)[1]['Doom', 'mac']
        self.assertEqual((x['verdict'], x['losses']), (SLOWER, [('dec27', 'now')]))
        for seed in range(200):
            rows = [dict(r, value=r['value'] * (0.93 if r['round'] == 2 else 1)) for r in runs(dict.fromkeys(B, 100), seed=seed)]
            self.assertNotEqual(table(rows)[1]['Doom', 'mac']['verdict'], SLOWER)

    def test_more_instructions_at_the_same_speed(self):
        rows = [dict(r, instr=5000 if r['build'] in B[:2] else 5100) for r in runs(dict.fromkeys(B, 100))]
        x = table(rows)[1]['Doom', 'mac']
        self.assertEqual(x['verdict'], SAME)
        self.assertIn('look closer: +2.0% host instructions from dec27 to now', x['why'])

    def test_gain_here_loss_there(self):
        text, t = table(runs({'before': 100, 'dec27': 100, 'now': 106, 'fixes': 106}) + runs({'before': 100, 'dec27': 100, 'now': 95, 'fixes': 95}, host='linux'))
        self.assertEqual((t['Doom', 'mac']['verdict'], t['Doom', 'linux']['verdict']), (FASTER, SLOWER))
        self.assertIn('faster on Apple M6 (macOS 27)', t['Doom', 'linux']['why'])

    def test_noisy_program_gives_no_verdict(self):
        x = table(runs(dict.fromkeys(B, 100), noise=0.04))[1]['Doom', 'mac']
        self.assertEqual(x['verdict'], UNSURE)

    def test_noise_of_the_calibration_counts(self):
        rows = runs({'before': 100, 'dec27': 96}, noise=0.001)
        self.assertEqual(table(rows, B[:2])[1]['Doom', 'mac']['verdict'], SLOWER)
        c = {'mac': {'passed': True, 'floor': {'Doom': 4.5}, 'why': []}}
        self.assertEqual(table(rows, B[:2], calibrated=c)[1]['Doom', 'mac']['verdict'], UNSURE)

    def test_one_stray_run_among_six_does_not_hide_a_loss(self):
        def rows(stray):
            r = runs({'before': 100, 'dec27': 95}, rounds=6, noise=0.003)
            r[1]['value'] = stray
            return r
        self.assertEqual(table(rows(99.8), B[:2], wanted=6)[1]['Doom', 'mac']['verdict'], SLOWER)
        three = [r for r in rows(99.8) if r['round'] < 4]
        self.assertNotEqual(table(three, B[:2])[1]['Doom', 'mac']['verdict'], SLOWER)

    def test_failed_later_is_said(self):
        rows = [dict(r, failed=r['build'] == 'now') for r in runs(dict.fromkeys(B, 100))]
        self.assertIn('3 of these runs failed after this piece', table(rows)[1]['Doom', 'mac']['why'])

    def test_one_run_each(self):
        self.assertEqual(table(runs({'before': 100, 'dec27': 50}, rounds=1), B[:2])[1]['Doom', 'mac']['verdict'], UNSURE)

    def test_load_on_the_m6_is_no_verdict(self):
        rows = [dict(r, mode='100%') for r in runs({'before': 100, 'dec27': 80})]
        x = table(rows, B[:2], weak={('mac', '100%', 'frames/s'): 'the M6 changes its clock'})[1]['Doom', 'mac']
        self.assertEqual(x['verdict'], UNSURE)

    def test_gaps_in_the_music(self):
        unit = '% of the time with music'
        rows = [{'program': 'Music', 'mode': '100%', 'unit': unit, 'host': 'mac', 'build': b, 'round': n, 'value': v}
                for b, v in (('before', 100.0), ('dec27', 98.9)) for n in (1, 2, 3)]
        self.assertEqual(table(rows, B[:2])[1]['Music', 'mac']['verdict'], SLOWER)
        rows = [dict(r, value=100.0) for r in rows]
        self.assertEqual(table(rows, B[:2])[1]['Music', 'mac']['verdict'], SAME)

    def test_guest_did_something_else(self):
        rows = [dict(r, mark=336 if r['build'] == 'before' else 340) for r in runs(dict.fromkeys(B, 100))]
        self.assertIn('the guest itself did not do the same in all builds', table(rows)[1]['Doom', 'mac']['why'])

    def test_wide(self):
        def rows(now):
            return [dict(r, mode=WIDE, unit='emulated s per 1000 M host instructions') for r in runs({'before': 1, 'dec27': 1, 'now': now, 'fixes': now}, noise=0, rounds=1)]
        self.assertEqual(table(rows(1.003))[1]['Doom', 'mac']['verdict'], SAME)
        x = table(rows(1 / 1.02))[1]['Doom', 'mac']
        self.assertEqual((x['verdict'], x['why']), (UNSURE, ['+2.0% host instructions from dec27 to now, time it']))

    def test_no_calibration_is_said_first(self):
        text, _ = table(runs(dict.fromkeys(B, 100)), calibrated={})
        self.assertTrue(text.startswith('**Apple M6 (macOS 27): NO CALIBRATION'))
        text, _ = table(runs(dict.fromkeys(B, 100)), calibrated={'mac': {'passed': False, 'floor': {}, 'why': ['Doom: x']}})
        self.assertTrue(text.startswith('**Apple M6 (macOS 27): CALIBRATION NOT PASSED. Doom: x'))
        self.assertFalse(table(runs(dict.fromkeys(B, 100)))[0].startswith('**'))

    def test_one_table(self):
        text, _ = table(runs(dict.fromkeys(B, 100)) + runs(dict.fromkeys(B, 50), 'Quake', 'linux'))
        self.assertEqual(sum(l.startswith('|---') for l in text.splitlines()), 1)
        widths = {l.count('|') for l in text.splitlines() if l.startswith('|')}
        self.assertEqual(widths, {4 + 4 + 3 + 1})


class Calibration(unittest.TestCase):
    def cal(self, one, two, slow, **how):
        return judge.calibration(runs({'same1': one, 'same2': two, 'slow': slow}, **how), {'Doom'})

    def test_passed(self):
        failed = sum(not self.cal(100, 100, 96.6, seed=s)['passed'] for s in range(300))
        self.assertLess(failed, 30)

    def test_same_build_differs(self):
        c = self.cal(100, 95, 92)
        self.assertFalse(c['passed'])
        self.assertIn('under two names', c['why'][0])

    def test_slow_build_not_found(self):
        self.assertFalse(self.cal(100, 100, 100)['passed'])
        self.assertFalse(self.cal(100, 100, 96.6, noise=0.05)['passed'])

    def test_no_runs(self):
        self.assertFalse(judge.calibration([], {'Doom'})['passed'])

    def test_missing_program(self):
        rows = runs({'same1': 100, 'same2': 100, 'slow': 96.6}) + [dict(r, bad='disturbed') for r in runs({'same1': 9, 'same2': 9, 'slow': 9}, '7-Zip')]
        c = judge.calibration(rows, {'Doom', '7-Zip'}, ['Doom', 'Quake', '7-Zip'])
        self.assertFalse(c['passed'])
        self.assertEqual(c['why'], ['Quake: too few runs', '7-Zip: too few runs'])

    def test_same_build_differs_in_either_direction(self):
        for two in (97.5, 102.5):
            wrong = sum('under two names' in self.cal(100, two, 95, noise=0.003, seed=s)['programs']['Doom'] for s in range(200))
            self.assertGreater(wrong, 190, two)
        wrong = sum('under two names' in self.cal(100, 100, 96.6, noise=0.003, seed=s)['programs']['Doom'] for s in range(200))
        self.assertLess(wrong, 5)

    def test_one_noisy_program_is_named_and_does_not_fail_the_host(self):
        rows = [r for p in ('Doom', 'Quake', '7-Zip', 'DOS prompt') for r in runs({'same1': 100, 'same2': 100, 'slow': 96.6}, p, noise=0.002)]
        rows += [dict(r, value=v) for r, v in zip(runs({'same1': 1, 'same2': 1, 'slow': 1}, 'Keen 4'), (100, 99, 98, 95, 96, 93, 104, 102, 100))]
        c = judge.calibration(rows, {'Doom', 'Quake', '7-Zip', 'DOS prompt', 'Keen 4'})
        self.assertTrue(c['passed'], c['why'])
        self.assertIn('was not found', c['programs']['Keen 4'])
        self.assertEqual(c['programs']['Doom'], '')
        quiet = [r for p in ('Doom', 'Keen 4', 'Duke') for r in runs(dict.fromkeys(B, 100), p, noise=0.002)]
        text, t = table(quiet, calibrated={'mac': c})
        self.assertEqual((t['Doom', 'mac']['verdict'], t['Keen 4', 'mac']['verdict']), (SAME, UNSURE))
        self.assertIn('"no difference seen" could not be shown today for Keen 4', text)
        self.assertIn('not in the calibration: Duke.', text)
        loss = runs({'before': 100, 'dec27': 100, 'now': 90, 'fixes': 90}, 'Keen 4', noise=0.002)
        self.assertEqual(table(loss, calibrated={'mac': c})[1]['Keen 4', 'mac']['verdict'], SLOWER)

    def test_slow_build_found_in_too_few_programs(self):
        rows = [r for p, slow in (('Doom', 96.6), ('Quake', 100), ('7-Zip', 100)) for r in runs({'same1': 100, 'same2': 100, 'slow': slow}, p)]
        c = judge.calibration(rows, {'Doom', 'Quake', '7-Zip'})
        self.assertFalse(c['passed'])
        self.assertIn('found in only 1 of 3 programs', c['why'][0])

    def test_program_not_bound_by_the_thread_need_not_be_found(self):
        rows = runs({'same1': 100, 'same2': 100, 'slow': 96.6}) + runs({'same1': 70, 'same2': 70, 'slow': 70}, 'Unreal')
        self.assertTrue(judge.calibration(rows, {'Doom'})['passed'])


class Stored(unittest.TestCase):
    """Runs of 27 and 28 December 2026 (stored_runs.json): S34, with and without; what they show was found by hand then"""

    def judged(self, old, new, host, rounds=(1, 2, 3)):
        names = {'without': old, 'with': new}
        with open(os.path.join(HERE, 'stored_runs.json')) as f:
            stored = json.load(f)
        rows = [r for r in stored if r['host'] == host and r['round'] in rounds]
        rows = [dict(r, build=b) for b, s in names.items() for r in rows if r['build'] == s]
        return {p: x for (p, _), x in table(rows, ['without', 'with'])[1].items()}

    def test_gain(self):
        for host in HOSTS:
            t = self.judged('without', 'with', host)
            for p in ('DOOM', 'DUKEC 0', 'DUKEC 1'):
                self.assertEqual(t[p]['verdict'], FASTER, (host, p, t[p]))
            for p in ('DUKE1 0', 'DUKE1 1', 'HER1', 'HER2', 'HER3', 'KEEN4 0'):
                self.assertNotEqual(t[p]['verdict'], SLOWER, (host, p, t[p]))
            # A real loss of that trial on the Windows PC, seen again in a second series (-4.5% in both of its rounds)
            self.assertEqual(t['KEEN4 1']['verdict'], SLOWER if host == 'win' else SAME)

    def test_the_other_way_round_it_is_a_loss(self):
        for host in HOSTS:
            t = self.judged('with', 'without', host)
            for p in ('DOOM', 'DUKEC 0', 'DUKEC 1'):
                self.assertEqual(t[p]['verdict'], SLOWER, (host, p, t[p]))
            for p in ('DUKE1 0', 'DUKE1 1', 'HER1', 'HER2', 'HER3', 'KEEN4 0', 'KEEN4 1'):
                self.assertNotEqual(t[p]['verdict'], SLOWER, (host, p, t[p]))

    def test_two_builds_of_the_same_speed(self):
        for host in ('mac', 'linux'):
            for p, x in self.judged('with', 'with2', host).items():
                self.assertNotEqual(x['verdict'], SLOWER, (host, p, x))

    def test_a_run_disturbed_by_others(self):    # round 6 on the Mac: programs were compiled beside it
        t = self.judged('with', 'with2', 'mac', (1, 2, 3, 6))
        self.assertNotEqual(t['KEEN4 1']['verdict'], SAME)


class OtherLoad(unittest.TestCase):
    """guest.others(): programs that begin and end between two readings are only in the total"""

    def test_short_programs(self):
        import guest
        before = {(0, 'all'): 1000.0, (7, '86Box'): 50.0, (8, 'WindowServer'): 90.0, (9, 'cc'): 1.0}
        after = {(0, 'all'): 1020.0, (7, '86Box'): 59.0, (8, 'WindowServer'): 91.0, (9, 'cc'): 1.5}
        mac = guest.MAC
        self.addCleanup(lambda: setattr(guest, 'MAC', mac))
        for guest.MAC, seen in ((False, 100), (True, 80)):       # 20 s in all, less 9 of 86Box (with ended threads) and 1 of the window server; Mac: less 2 for the kernel
            load, top = guest.others(before, after, 8.0, 10, 7)
            self.assertAlmostEqual(load, seen)
            self.assertEqual(top, 'cc')
        after[0, 'all'] = 1012.0                 # a quiet Mac: only its kernel and half a second of a program
        self.assertAlmostEqual(guest.others(before, after, 8.0, 10, 7)[0], 5)

    def test_the_total_is_read(self):
        import guest
        self.assertIn((0, 'all'), guest.programs_time())


class Confirm(unittest.TestCase):
    def test_real_loss(self):
        self.assertEqual(judge.confirm([[100, 101, 100], [102, 102], [99, 99]], [[94, 95], [96, 96], [93, 93]])[0], SLOWER)

    def test_only_the_position(self):
        v, why, n = judge.confirm([[100], [92], [104]], [[95], [103], [93]])
        self.assertEqual((v, n), (UNSURE, 3))
        v, why, n = judge.confirm([[100], [92], [104]], [[95], [89], [93]])
        self.assertEqual(v, UNSURE)
        self.assertIn('position of the code alone', why)

    def test_more_positions_can_decide_it(self):
        old, new = [[100], [97], [102], [101], [99]], [[94], [97.5], [93], [95], [92]]
        self.assertEqual(judge.confirm(old[:3], new[:3])[0], UNSURE)
        self.assertEqual(judge.confirm(old, new)[0], SLOWER)
        self.assertEqual(judge.confirm(old, [[96], [101], [92], [104], [91]])[0], UNSURE)

    def test_units_with_limits_of_their_own(self):
        unit = '% of the time with music'
        self.assertEqual(judge.confirm([[100], [100]], [[99.8], [99.7]], unit)[0], SLOWER)
        self.assertEqual(judge.confirm([[100], [100]], [[99.95], [99.96]], unit)[0], UNSURE)

    def test_result_counts_only_for_its_own_line(self):
        rows = runs({'before': 100, 'dec27': 90}, noise=0.001) + [dict(r, mode='100%') for r in runs({'before': 100, 'dec27': 90}, noise=0.001)]
        state = {('before', 'dec27'): judge.confirm([[100], [100]], [[100], [100]])}
        _, lines = judge.report(B[:2], rows, HOSTS, 3, calibrated=GOOD, confirmed={('Doom', 'frames/s', NO_LIMIT, 'mac'): state})
        self.assertEqual({l[2]: l[4]['verdict'] for l in lines}, {NO_LIMIT: UNSURE, '100%': SLOWER})

    def test_in_the_report(self):
        rows = runs({'before': 100, 'dec27': 95}, noise=0.001)
        for state, verdict in ((judge.confirm([[100], [101]], [[95], [96]]), SLOWER), (judge.confirm([[100], [94]], [[95], [101]]), UNSURE)):
            _, t = table(rows, B[:2], confirmed={('Doom', 'frames/s', NO_LIMIT, 'mac'): {('before', 'dec27'): state}})
            self.assertEqual(t['Doom', 'mac']['verdict'], verdict)


if __name__ == '__main__':
    unittest.main()
