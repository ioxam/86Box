#!/usr/bin/env python3
"""test_regress.py: tests of the command with a made-up host: a small git repository, a "build" that only copies a number, and a
"run" that prints results with that speed. No 86Box, no other computer. Works in tmp/fake."""
import json
import os
import shutil
import subprocess
import sys
import time
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
FAKE = f'{HERE}/tmp/fake'
GUEST = '''
import base64, hashlib, json, os, random, sys, time
job = json.loads(base64.b64decode(sys.argv[1]))
speed, merge = [float(x) for x in open(job['binary']).read().split()[:2]]
work = 1 / speed                                 # host instructions
here = os.path.dirname(os.path.abspath(sys.argv[0]))
sha = lambda *files: hashlib.sha1(b''.join(open(f, 'rb').read() for f in files)).hexdigest()[:12]
pad = job['binary'].partition('-p')[2]
if pad.strip('0123456789') == '' and pad:
    speed *= {'55': 0.99, '967': 1.02}[pad]
if job['env'].get('REGRESS_SLOW'):
    speed /= 1 + int(job['env']['REGRESS_SLOW']) / 1000
count = os.path.join(os.path.dirname(sys.argv[0]), 'count')
n = int(open(count).read()) if os.path.exists(count) else 0
open(count, 'w').write(str(n + 1))
plan = os.path.join(os.path.dirname(sys.argv[0]), 'plan')
plan = json.load(open(plan)) if os.path.exists(plan) else {}
r = random.Random(n)
if str(n) in plan and plan[str(n)] == 'crash':
    sys.exit('Segmentation fault')
state = {'state': 'done', 'guest': sha(here + '/guest.py', here + '/base.cfg'), 'binary': sha(job['binary']), 'exit': 0, 'killed': False}
#CHANGE
parts = []
for p in job['parts']:
    for paced in ([False] if p['win'] or not p.get('paced') else []) + ([True] if p.get('paced') else []):
        x = speed * r.gauss(1, 0.003)
        parts.append({'name': p['name'], 'mode': '100%' if paced else 'no limit', 'real_s': 10 if paced else 10 / x, 'emu_ms': 10000, 'all_s': 10 / x, 'thread_s': 10 / x,
                      'instructions': int(1e11 * work), 'other': 80 if plan.get(str(n)) == 'busy' else 2, 'top': 'cc'})
        if not paced:
            parts[-1].update({'count': p.get('count') or 300} if p.get('count') or p.get('addr') else {'score': 50} if p.get('result') else {})
        if p.get('gaps'):
            parts[-1]['sound'] = {'gaps': 0, 'gap_s': 0, 'longest_ms': 0, 'seconds': 10}
#PARTS
print('noise before\\nRESULT ' + json.dumps({**state, 'parts': parts, 'total_s': 1}))
'''


def read(path):
    with open(path) as f:
        return f.read()


def write(path, text):
    with open(path, 'w') as f:
        f.write(text)


def sh(*command, folder=FAKE, **how):
    return subprocess.run(command, cwd=folder, capture_output=True, text=True, **how)


def regress(*command):
    r = sh(sys.executable, f'{FAKE}/regress', *command)
    return r.stdout + r.stderr


class Fake(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        shutil.rmtree(FAKE, ignore_errors=True)
        os.makedirs(FAKE + '/repo/src/mem')
        os.makedirs(FAKE + '/repo/src/sound')
        for f in ('regress', 'judge.py', 'programs.py', 'slow-on-purpose.patch', 'sound-gaps.patch', 'base.cfg'):
            shutil.copy(f'{HERE}/{f}', FAKE)
        with open(FAKE + '/guest.py', 'w') as f:
            f.write(GUEST)
        real = dict(l.split(' = ', 1) for l in read(f'{HERE}/config.ini').splitlines() if ' = ' in l)['repo'].strip()
        for f in ('src/86box.c', 'src/sound/snd_backend_openal.c', 'src/mem/mmu_2386.c'):
            with open(f'{FAKE}/repo/{f}', 'w') as g:
                g.write(sh('git', '-C', real, 'show', f'f251cb90e:{f}').stdout)
        env = {**os.environ, **{f'GIT_{w}_{k}': 'x@localhost' for w in ('AUTHOR', 'COMMITTER') for k in ('NAME', 'EMAIL')}}

        def git(*a):
            r = sh('git', *a, folder=FAKE + '/repo', env=env)
            assert not r.returncode, r.stderr
            return r.stdout.strip()
        git('init', '-q', '-b', 'master')
        cls.commits = []
        for i in range(13):                      # merge 8 makes everything 5% slower
            with open(FAKE + '/repo/speed', 'w') as f:
                f.write(f'{1.0 if i < 8 else 0.95}\n{i}\n')
            git('add', '.')
            git('commit', '-q', '-m', f'merge {i}')
            cls.commits.append(git('rev-parse', 'HEAD'))
        git('checkout', '-q', '-b', 'topic', cls.commits[0])
        with open(FAKE + '/repo/other', 'w') as f:
            f.write('x')
        git('add', '.')
        git('commit', '-q', '-m', 'topic')
        with open(FAKE + '/repo/speed', 'w') as f:
            f.write('7\n')
        git('commit', '-q', '-a', '-m', 'conflict')
        git('branch', 'clash')
        git('reset', '-q', '--hard', 'HEAD~1')
        cls.pick = git('rev-parse', 'HEAD')
        git('checkout', '-q', '-b', 'with-pick', cls.commits[4])
        git('merge', '-q', '--no-ff', '-m', 'the pick comes in', cls.pick)
        git('checkout', '-q', 'master')
        with open(FAKE + '/builds.tsv', 'w') as f:
            f.write(f'# test\nold\told one\t{cls.commits[2]}\t\nnew\tnew one\t{cls.commits[12]}\ttopic\nbad\tbad one\t{cls.commits[12]}\tclash\n')
        with open(FAKE + '/config.ini', 'w') as f:
            f.write(f'[all]\nrepo = {FAKE}/repo\n[mac]\ntitle = Test host\nlock = env\nheavy =\nlanes = 2\nwork = {FAKE}\nrun = python3 {{work}}/guest.py {{job}}\n'
                    f'binary = {FAKE}/build/{{build}}/speed\nroms = x\nsockets = x\n'
                    f'build = env regress=1 sh -c "mkdir -p {FAKE}/build/{{build}} && cp {{source}}/speed {FAKE}/build/{{build}}/ && echo rc=0"\n')
        # the lock gets <who> <command>: a small stand-in for the lock script
        with open(FAKE + '/lock.sh', 'w') as f:
            f.write('#!/bin/sh\nshift\nexec "$@"\n')
        os.chmod(FAKE + '/lock.sh', 0o755)
        text = read(FAKE + '/config.ini').replace('lock = env', f'lock = {FAKE}/lock.sh')
        with open(FAKE + '/config.ini', 'w') as f:
            f.write(text)
        out = regress('prepare', 'old', 'new', 'bad')
        assert 'NO SOURCE' in out and "failed: {'bad'}" in out, out

    def guest(self, change='', parts=''):
        """The made-up guest with a fault planted in it: change = before the pieces are made, parts = after"""
        with open(FAKE + '/guest.py', 'w') as f:
            f.write(GUEST.replace('#CHANGE', change).replace('#PARTS', parts))

    def file(self, path, old, new):
        """Changes a file of the test until the test is over"""
        text = read(path)
        self.assertIn(old, text)
        self.addCleanup(lambda: write(path, text))
        write(path, text.replace(old, new))

    def setUp(self):
        self.guest()
        self.plan()

    def plan(self, **what):
        with open(FAKE + '/plan', 'w') as f:
            json.dump({k[1:]: v for k, v in what.items()}, f)
        if os.path.exists(FAKE + '/count'):
            os.unlink(FAKE + '/count')

    def test_1_calibration_and_run(self):
        self.plan()
        self.assertIn('calibration passed', regress('calibrate', 'new', '--only', 'p2,386'))
        out = regress('run', 'quick', 'old', 'new', '--only', 'p2,386', '--name', 'one')
        self.assertNotIn('NO CALIBRATION', out)
        self.assertRegex(out, r'slower: old to new -[45]\.\d%; not confirmed yet; look closer: \+5')

    def test_2_goes_on(self):
        self.plan()
        self.assertIn('0 runs to do', regress('run', 'quick', 'old', 'new', '--only', 'p2,386', '--name', 'one'))
        os.unlink(f'{FAKE}/out/one/mac/p2/old-r2.json')
        self.assertIn('1 runs to do', regress('run', 'quick', 'old', 'new', '--only', 'p2,386', '--name', 'one'))
        self.assertIn('4 runs to do', regress('run', 'quick', 'old', 'new', '--only', 'p2,386', '--name', 'one', '--rounds', '4'))
        self.assertIn('exists with other builds', regress('run', 'quick', 'new', 'old', '--name', 'one'))

    def test_3_failed_and_disturbed(self):
        self.plan(n1='crash', n2='busy', n4='crash', n5='crash')
        out = regress('run', 'quick', 'old', 'new', '--only', '386', '--name', 'two')
        self.assertIn('Segmentation fault', out)
        self.assertIn('disturbed by other programs (80% of a core, most by cc)', out)
        self.assertIn('Missing results:\n- Test host, 386, new, round 2: Doom, timedemo, 386: no answer (code 1): Segmentation fault', out)
        self.assertRegex(out, r': 2 of 3 runs')
        self.assertIn('5 of 6 runs done', regress('status', 'two'))

    def test_4_confirm(self):
        self.plan()
        out = regress('confirm', 'one')
        self.assertIn('confirmed with the code at 3 positions', out)
        self.assertIn('.rept 967', read(f'{FAKE}/src/new-p967/src/mem/mmu_2386.c'))
        self.assertIn('REGRESS_SLOW', read(f'{FAKE}/src/new-p967/src/86box.c'))

    def test_5_find(self):
        self.plan()
        out = regress('find', 'old', self.commits[12], '--program', 'p2', '--host', 'mac')
        self.assertIn('Found:', out)
        self.assertIn('merge 8', out.split('Found:')[1])
        self.assertNotIn('merge 7', out.split('Found:')[1])

    def test_6_wide(self):
        self.plan()
        out = regress('run', 'wide', 'old', 'new', '--only', 'c-k6_2,c-cx6x86,v-cl', '--name', 'w')
        self.assertIn('emulated s per 1000 M host instructions | counted', out)
        self.assertIn('time it', out)

    def test_a_wrong_build(self):
        """builds.tsv gets another commit and prepare is forgotten"""
        self.file(FAKE + '/builds.tsv', self.commits[12] + '\ttopic', self.commits[3] + '\ttopic')
        for command in (('run', 'quick', 'old', 'new', '--only', '386', '--name', 'wrong'), ('calibrate', 'new', '--name', 'cal-wrong')):
            self.assertIn('not built as builds.tsv says now: new on mac. First: ./regress prepare new', regress(*command))
        self.assertFalse(os.path.exists(FAKE + '/out/wrong'))

    def test_b_built_again(self):
        go = ('run', 'quick', 'old', 'new', '--only', '386', '--name', 'again')
        self.assertIn('- new: ', regress(*go))
        self.file(FAKE + '/builds.tsv', self.commits[12] + '\ttopic', self.commits[3] + '\ttopic')
        regress('prepare', 'new')
        self.assertIn('must not be mixed', regress(*go, '--rounds', '6'))
        self.assertFalse(os.path.exists(FAKE + '/out/again/mac/386/new-r4.json'))
        self.doCleanups()
        regress('prepare', 'new')
        self.assertIn('6 runs to do', regress(*go, '--rounds', '6'))
        with open(FAKE + '/build/rg-new/speed', 'a') as f:      # built again by hand: only the checksum tells
            f.write('other\n')
        out = regress(*go, '--rounds', '7')
        self.assertIn('STOPPED: Test host: new was built again since this session began', out)
        self.assertFalse(os.path.exists(FAKE + '/out/again/mac/386/new-r7.json'))
        os.unlink(FAKE + '/out/builds/mac/rg-new.json')
        regress('prepare', 'new')

    def test_c_old_guest_there(self):
        self.guest("state['guest'] = 'old'")
        out = regress('run', 'quick', 'old', 'new', '--only', 'p2,386', '--name', 'oldguest')
        self.assertIn('First: python3 make_disks.py send mac scripts', out)
        self.assertEqual(out.count('STOPPED:'), 2)               # once when it happens, once at the end; no further run

    def test_d_program_that_never_runs(self):
        self.guest("job['parts'] = [p for p in job['parts'] if 'Quake' not in p['name']]; state.update(state='failed', error='Quake did not end')")
        out = regress('run', 'quick', 'old', 'new', '--only', 'p2', '--name', 'dead')
        self.assertRegex(out, r'\| Quake, timedemo, Pentium II \| frames/s \| no limit \| Test host \| - \| - \|.*no run of old \(Quake did not end\)')
        self.assertRegex(out, r'\| Doom, timedemo, Pentium II .*6 of these runs failed after this piece')
        self.assertIn('0 of 6 runs done, 6 with something missing', regress('status', 'dead'))

    def test_e_one_of_three_demos_is_missing(self):
        self.guest('speed = 1', "speeds = {'HER1': 3.2, 'HER2': 2.2, 'HER3': 3.9}\n"
                   "for p, q in zip(parts, job['parts']):\n    p['real_s'] /= speeds[q['ask']]\n"
                   "if 'rg-new' in job['binary']:\n    parts.pop()\n    state.update(state='failed', error='HER3 did not end')")
        out = regress('run', 'full', 'old', 'new', '--only', 'heretic', '--name', 'her')
        self.assertNotIn('slower: ', out)
        self.assertIn('no run of new (incomplete: only 2 of 3 pieces)', out)

    def test_f_only_adds(self):
        go = ('run', 'full', 'old', 'new', '--name', 'add', '--only')
        self.assertNotIn('Keen', regress(*go, '386,emm386'))
        out = regress(*go, 'keen', '--rounds', '4')
        self.assertIn('8 runs to do', out)
        for p in ('Keen 4, story text', 'Doom, timedemo, 386', 'DOS prompt, 386 with EMM386'):
            self.assertIn('| ' + p, out)
        self.assertNotIn('of 4 runs', out)
        self.file(FAKE + '/programs.py', "TWO = ('mac', 'linux', 'win'), ('linux', 'win'), ('mac', 'linux')", "TWO = ('mac', 'linux', 'win'), ('linux', 'win'), ('linux',)")
        self.assertIn('0 runs to do', regress('run', 'wide', 'old', 'new', '--name', 'nodisk', '--only', 'w98voodoo1'))

    def test_g_noisy_program_gets_more_rounds(self):
        self.guest("speed *= random.Random(n * 7).choice((0.97, 1, 1.03)) if len(job['parts']) == 1 else 1")
        out = regress('run', 'quick', 'old', 'new', '--only', 'p2,386', '--name', 'noisy')
        self.assertIn('more rounds for 386\n', out)
        self.assertTrue(os.path.exists(FAKE + '/out/noisy/mac/386/new-r6.json'))
        self.assertFalse(os.path.exists(FAKE + '/out/noisy/mac/p2/new-r4.json'))

    def test_h_how_it_ended_and_what_is_kept(self):
        import base64
        self.guest("state.update(killed=True, exit=-9)\nif n == 0:\n    state.update(state='failed', error='x', kept={'86box.log': '%s'})" % base64.b64encode(b'the log').decode())
        out = regress('run', 'quick', 'old', 'new', '--only', '386', '--name', 'ends')
        self.assertIn('86Box did not end properly:\n- Test host, 386, new: had to be killed, 3 times\n- Test host, 386, old: had to be killed, 4 times', out)
        self.assertEqual(read(FAKE + '/out/ends/failed/mac-386-old-r1-1/86box.log'), 'the log')
        self.assertNotIn('kept', read(FAKE + '/out/ends/mac/386/old-r1.json'))

    def test_i_a_computer_that_does_not_answer(self):
        self.file(FAKE + '/regress', 'GRACE = 60', 'GRACE = 1')
        self.file(FAKE + '/regress', "1500 if kind == 'w98' else 600", '1')
        self.guest('time.sleep(30)')
        begun = time.time()
        out = regress('run', 'quick', 'old', 'new', '--only', '386', '--name', 'frozen', '--rounds', '1')
        self.assertIn('no answer from the computer, given up', out)
        self.assertLess(time.time() - begun, 20)

    def test_j_confirm_at_normal_speed(self):
        """10% more processor time at 100% speed, the same speed without limit: neither result may stand for the other"""
        self.file(FAKE + '/regress', "[h for h in CONFIG.sections() if h != 'all']", "['linux']")
        self.file(FAKE + '/config.ini', '[mac]', '[linux]')
        shutil.copytree(FAKE + '/out/builds/mac', FAKE + '/out/builds/linux')
        self.guest('speed = work = 1', "for p in parts:\n    if p['mode'] == '100%' and 'rg-new' in job['binary']:\n        p['all_s'] *= 1.1")
        out = regress('run', 'quick', 'old', 'new', '--only', 'p2', '--name', 'load')
        self.assertRegex(out, r'DOS prompt, Pentium II \| emulated s per s of processor time \|.*slower: old to new -\S+; not confirmed yet')
        out = regress('confirm', 'load')
        self.assertRegex(out, r'DOS prompt, Pentium II \| emulated s per s of processor time \|.*slower: .*; confirmed with the code at 3 positions')
        self.assertRegex(out, r'DOS prompt, Pentium II \| emulated s/s \|.*no difference seen')

    def test_k_find_with_two_causes(self):
        """Merge 4 adds 1% instructions at the same speed, merge 8 takes 5% of the speed at the same instructions; only Quake loses"""
        self.guest('work = 1.01 if merge >= 4 else 1\nslow, speed = speed, 1', "for p in parts:\n    if 'Quake' in p['name']:\n        p['real_s'] /= slow")
        shutil.rmtree(FAKE + '/out', ignore_errors=True)
        out = regress('find', 'old', self.commits[12], '--program', 'p2', '--host', 'mac')
        self.assertIn('Found: Quake, timedemo, Pentium II', out)
        self.assertIn('merge 8', out.split('Found:')[1])
        self.assertNotIn('merge 4', out.split('Found:')[1])
        self.assertIn('This step alone: -', out)

    def test_l_find_with_a_loss_in_two_places(self):
        self.guest("speed = 1 - 0.03 * (merge >= 5) - 0.03 * (merge >= 10)")
        shutil.rmtree(FAKE + '/out', ignore_errors=True)
        out = regress('find', 'old', self.commits[12], '--program', '386', '--host', 'mac')
        self.assertNotIn('\nFound', out)
        self.assertIn('NOT certain', out)

    def test_m_find_without_a_loss(self):
        self.guest('speed = 1')
        shutil.rmtree(FAKE + '/out', ignore_errors=True)
        self.assertIn('the two ends show no certain loss', regress('find', 'old', self.commits[12], '--program', '386', '--host', 'mac'))

    def test_n_picks_of_a_build_go_into_the_merges_after_it(self):
        """As with "before": its commit needs a pick, which is part of master two merges later"""
        repo = FAKE + '/repo'
        pick = self.pick
        self.file(FAKE + '/builds.tsv', '# test\n', f'# test\nfirst\tfirst one\t{self.commits[2]}\tcherry:{pick}\n')
        code = 'import importlib.machinery as m, importlib.util as u, json, sys\nl = m.SourceFileLoader("r", "regress"); r = u.module_from_spec(u.spec_from_loader("r", l)); l.exec_module(r)\n'
        for i, has in ((1, []), (2, ['cherry:' + pick]), (3, ['cherry:' + pick]), (4, ['cherry:' + pick])):
            out = sh(sys.executable, '-c', code + f'print(json.dumps(r.recipe("m-{self.commits[i][:9]}")[0]))')
            self.assertEqual(json.loads(out.stdout or out.stderr), has, i)
        merged = sh('git', '-C', repo, 'rev-parse', 'with-pick').stdout.strip()
        out = sh(sys.executable, '-c', code + f'print(json.dumps(r.recipe("m-{merged[:9]}")[0]))')
        self.assertEqual(json.loads(out.stdout or out.stderr), [])


class Lines(unittest.TestCase):
    """What a run must give (expected) and what its results give (measurements) are the same lines, for every run and host"""

    def test_all(self):
        import importlib.machinery
        import importlib.util
        loader = importlib.machinery.SourceFileLoader('regress', f'{HERE}/regress')
        r = importlib.util.module_from_spec(importlib.util.spec_from_loader('regress', loader))
        loader.exec_module(r)
        full = {'real_s': 5, 'emu_ms': 10000, 'all_s': 6, 'thread_s': 5, 'other': 1}
        for run, spec in r.programs.RUNS.items():
            for host in ('mac', 'linux', 'win'):
                for wide in (False, True):
                    if spec['kind'] == 'w98':
                        parts = [{**full, 'name': n + r.suffix(spec), 'mode': '100%' if spec.get('normal') else 'no limit', 'value': 5, 'unit': u} for p in spec['parts'] for n, u in r.programs.W98[p]]
                    else:
                        parts = [{**full, 'name': p['name'], 'mode': m, 'cycles' if host == 'win' else 'instructions': 5, 'count': 3 if p.get('count') or p.get('addr') else 0, **({'score': 9.0} if p.get('result') else {})}
                                 for p in spec['parts'] for m, there in (('no limit', p['win'] or not p.get('paced')), ('100%', p.get('paced'))) if there]
                    if host == 'mac' and spec.get('gaps', any(isinstance(p, dict) and p.get('gaps') for p in spec['parts'])):
                        parts[-1]['sound'] = {'gaps': 1, 'gap_s': 0.1, 'longest_ms': 100, 'seconds': 5}
                    want = r.expected(run, host, wide)
                    got = r.measurements({'run': run, 'host': host, 'state': 'done', 'parts': parts}, wide)
                    self.assertEqual([(m['program'], m['mode'], m['unit']) for m in got], list(want), (run, host, wide))
                    self.assertFalse([m for m in got if 'bad' in m])


if __name__ == '__main__':
    unittest.main()
