#!/usr/bin/env python3
"""Build the golden image from an installed Windows 98 VM folder.

    golden.py <source VM folder> <new golden folder> --bin <build or path of 86Box>

1. APFS-clones the source disk and NVRAM (the source is never changed).
2. Copies the runner to C:\\BENCH, starts it from the StartUp folder, and writes
   a 'prep' job (guest/TESTS/PREP.AU3).
3. Boots the clone held, unpaced, with the window shown, until Windows powers off.
4. Checks the result offline: the runner's results, the registry hives and
   MSDOS.SYS; removes the job's leftovers.
5. Stores hd1.vhd, nvr/ and manifest.json (SHA-256s, source, commit), read-only.
"""
import argparse
import datetime
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time

import creg
import w98

RUN_KEYS = ['ScanRegistry', 'TaskMonitor', '3dfx Tools', '3dfx Task Manager', 'WinampAgent']


def boot(binary, vmdir, timeout_ms):
    os.makedirs(os.path.join(vmdir, 'shots'), exist_ok=True)
    proc, a, _ = w98.start_86box(binary, vmdir, hold=True)
    ms = 0
    try:
        while ms < timeout_ms:
            ms = a.cmd('step 5000')['ms']
            if ms % 30000 == 0:
                a.cmd(f'screenshot {vmdir}/shots/{ms // 1000:04d}s.png')
        a.cmd(f'screenshot {vmdir}/shots/timeout.png')
        a.cmd('release')
        a.cmd('quit')
        raise SystemExit(f'Windows did not power off within {timeout_ms // 1000} emulated s: see {vmdir}/shots')
    except EOFError:
        pass
    finally:
        a.close()
    proc.wait(timeout=60)
    return ms


def check(img, work):
    """Offline checks of what the prep job changed. Returns a list of problems."""
    bad = []
    res = os.path.join(work, 'prep-results')
    if not w98.get_dir(img, '::/BENCH/RESULTS', res):
        return ['no C:\\BENCH\\RESULTS: the runner did not run']
    result = w98.read_ini(os.path.join(res, 'RESULT.INI'))
    if result.get('prep') != 'done':
        bad.append(f'prep result: {result}')
    for k, v in result.items():
        if k.endswith('error'):
            bad.append(f'{k}={v}')

    hives = os.path.join(work, 'hives')
    os.makedirs(hives, exist_ok=True)
    w98.get_file(img, '::/WINDOWS/SYSTEM.DAT', os.path.join(hives, 'SYSTEM.DAT'))
    w98.get_file(img, '::/WINDOWS/USER.DAT', os.path.join(hives, 'USER.DAT'))
    sysk = creg.read(os.path.join(hives, 'SYSTEM.DAT'))
    usrk = creg.read(os.path.join(hives, 'USER.DAT'))
    run = 'Software\\Microsoft\\Windows\\CurrentVersion\\Run'
    for name in RUN_KEYS:
        if creg.value(sysk, run, name) is not None:
            bad.append(f'Run\\{name} still there')
    if creg.value(sysk, run + 'Services', 'SchedulingAgent') is not None:
        bad.append('RunServices\\SchedulingAgent still there')
    if creg.value(usrk, '.DEFAULT\\Control Panel\\PowerCfg', 'CurrentPowerPolicy') != '3':
        bad.append('power scheme is not 3 (Always On)')
    # Scheme 3 must be the original 80 bytes with only the six timeouts set to 0.
    pkey = '.DEFAULT\\Control Panel\\PowerCfg\\PowerPolicies\\3'
    pol = creg.value(usrk, pkey, 'Policies')
    before = creg.value(creg.read(os.path.join(work, 'hives-before', 'USER.DAT')), pkey, 'Policies')
    want = bytearray(before or b'')
    for o in (28, 32, 56, 60, 64, 68):
        want[o:o + 4] = bytes(4)
    if not before or len(before) != 80 or pol != bytes(want):
        bad.append(f'power scheme 3 is not the original with zero timeouts:\n    before {before.hex() if before else before}'
                   f'\n    after  {pol.hex() if isinstance(pol, bytes) else pol}')
    if creg.value(usrk, '.DEFAULT\\Control Panel\\Desktop', 'ScreenSaveActive') != '0':
        bad.append('screen saver still active')
    wb = creg.value(sysk, 'System\\CurrentControlSet\\Control\\FileSystem', 'DriveWriteBehind')
    if wb not in (0, bytes(4)):
        bad.append(f'DriveWriteBehind={wb!r}')
    msdos = w98.mtools('mtype', img, '::/MSDOS.SYS').stdout
    if 'AutoScan=0' not in msdos.replace(' ', ''):
        bad.append('MSDOS.SYS AutoScan is not 0')
    return bad


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('source')
    ap.add_argument('out')
    ap.add_argument('--bin', required=True, help='name of a build, or the path of 86Box')
    ap.add_argument('--timeout-s', type=int, default=600, help='emulated seconds for the prep boot')
    args = ap.parse_args()
    args.out = os.path.abspath(args.out)

    binary = w98.resolve_binary(args.bin)
    if os.path.exists(args.out):
        sys.exit(f'{args.out} exists: golden images are never rebuilt in place')
    work = os.path.join(args.out, 'work')
    os.makedirs(work)
    print('cloning', args.source)
    w98.clone_vm(args.source, work)
    w98.render_cfg(os.path.join(work, '86box.cfg'))
    vhd = os.path.join(work, 'hd1.vhd')
    img = w98.partition(vhd)
    w98.install_guest(img)
    w98.put_text(img, w98.job_ini('prep', settle_s=15), '::/BENCH/JOB.INI')
    hb = os.path.join(work, 'hives-before')
    os.makedirs(hb)
    w98.get_file(img, '::/WINDOWS/USER.DAT', os.path.join(hb, 'USER.DAT'))
    w98.get_file(img, '::/WINDOWS/SYSTEM.DAT', os.path.join(hb, 'SYSTEM.DAT'))

    print('prep boot with', binary)
    t = time.time()
    ms = boot(binary, work, args.timeout_s * 1000)
    print(f'powered off after about {ms / 1000:.0f} emulated s ({time.time() - t:.0f} s wall)')

    bad = check(img, work)
    for line in w98.read_steps(os.path.join(work, 'prep-results', 'STEPS.TXT')):
        print('  guest:', line['event'], line['detail'])
    if bad:
        print('\nPROBLEMS:\n  ' + '\n  '.join(bad))
        sys.exit(f'golden image NOT made; the clone is in {work}')

    # Leave no trace of the prep job; the image boots to an idle desktop.
    w98.mtools('mdeltree', img, '::/BENCH/RESULTS')
    w98.mtools('mdel', img, '::/BENCH/JOB.DONE', check=False)

    os.rename(vhd, os.path.join(args.out, 'hd1.vhd'))
    shutil.move(os.path.join(work, 'nvr'), os.path.join(args.out, 'nvr'))
    shutil.copy(os.path.join(work, '86box.cfg'), os.path.join(args.out, '86box.cfg'))
    print('hashing')
    manifest = {
        'made': datetime.datetime.now().astimezone().isoformat(timespec='seconds'),
        'source': os.path.abspath(args.source),
        'source_sha256': w98.sha256(os.path.join(args.source, 'hd1.vhd')),
        'sha256': w98.sha256(os.path.join(args.out, 'hd1.vhd')),
        'nvr': {n: w98.sha256(os.path.join(args.out, 'nvr', n)) for n in sorted(os.listdir(os.path.join(args.out, 'nvr')))},
        'prep_build': w98.build_info(binary),
        'suite_commit': subprocess.run(['git', '-C', w98.HERE, 'describe', '--always', '--dirty', '--abbrev=12'],
                                       capture_output=True, text=True).stdout.strip(),
        'host': w98.host_info(),
    }
    with open(os.path.join(args.out, 'manifest.json'), 'w') as f:
        json.dump(manifest, f, indent=2)
    for p in ['hd1.vhd', 'manifest.json', '86box.cfg'] + [os.path.join('nvr', n) for n in manifest['nvr']]:
        os.chmod(os.path.join(args.out, p), 0o444)
    print(f'golden image: {args.out}  sha256 {manifest["sha256"][:16]}')


if __name__ == '__main__':
    main()
