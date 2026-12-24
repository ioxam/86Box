"""Scores read from the screen, for programs that only show them (Cinebench 2000,
3DMark2000, Final Reality).

The guest test brackets the time its score screen is up with two steps,
"show <name>" and "hide <name>", and keeps it up for at least two frame
intervals. After the run, the frames 86Box recorded in that window (named by
emulated ms) are read with ocr.swift, and PARSERS[name] turns the text into
results. run.json keeps the text, so a parser can be fixed and rerun on old runs.

    python3 scores.py <run folder>     # re-read a run's show windows and print them
"""
import json
import os
import re
import subprocess
import sys

import w98

TOOL = os.path.join(w98.WORKSPACE, 'build', 'tools', 'ocr')
SOURCE = os.path.join(w98.HERE, 'ocr.swift')


def tool():
    """Path of the OCR program, built from ocr.swift when missing or older."""
    if not os.path.exists(TOOL) or os.path.getmtime(TOOL) < os.path.getmtime(SOURCE):
        os.makedirs(os.path.dirname(TOOL), exist_ok=True)
        subprocess.run(['swiftc', '-O', '-o', TOOL, SOURCE], check=True)
    return TOOL


def ocr(images):
    if not images:
        return []
    r = subprocess.run([tool(), *images], capture_output=True, text=True, check=True)
    return [json.loads(line) for line in r.stdout.splitlines() if line.strip()]


def frames(run_dir):
    """[(emulated ms, path)] of the recorded frames, oldest first."""
    d = os.path.join(run_dir, 'frames')
    out = []
    for name in os.listdir(d) if os.path.isdir(d) else []:
        m = re.fullmatch(r'(\d+)\.png', name)
        if m:
            out.append((int(m.group(1)), os.path.join(d, name)))
    return sorted(out)


def windows(steps):
    """{name: (show ms, hide ms)} from the guest's show/hide steps."""
    shown, out = {}, {}
    for s in steps:
        if s['event'] == 'show' and s.get('emulated_ms') is not None:
            shown[s['detail']] = s['emulated_ms']
        elif s['event'] == 'hide' and s['detail'] in shown and s.get('emulated_ms') is not None:
            out[s['detail']] = (shown.pop(s['detail']), s['emulated_ms'])
    return out


# The guest clock maps to emulated time to about a second: stay clear of the edges.
MARGIN_MS = 1500


def read(run_dir, steps):
    """OCR the last frame inside each show window. Returns ({name: {'frame', 'lines'}},
    {result key: value})."""
    texts, results = {}, {}
    fr = frames(run_dir)
    for name, (a, b) in windows(steps).items():
        inside = [p for ms, p in fr if a + MARGIN_MS <= ms <= b - MARGIN_MS]
        if not inside:
            # An error only where the score depends on it; otherwise the screen
            # is for whoever reads the run.
            if name in PARSERS:
                results[f'{name}_error'] = 'no frame inside the show window'
            continue
        # The last frame in the window: the screen as the guest left it, fully drawn.
        best = ocr(inside[-1:])[0]
        lines = [l['text'] for l in best.get('lines', [])]
        texts[name] = {'frame': os.path.relpath(best['image'], run_dir), 'lines': lines}
        parser = PARSERS.get(name)
        if parser:
            try:
                results.update(parser(lines))
            except Exception as e:  # a parser bug must not lose the run
                results[f'{name}_error'] = f'parser: {e}'
    return texts, results


def number_after(lines, label, pattern=r'([\d.,]+)'):
    """The first number after label on its line, or on the next line."""
    for i, l in enumerate(lines):
        if label.lower() in l.lower():
            rest = l[l.lower().index(label.lower()) + len(label):]
            for cand in (rest, lines[i + 1] if i + 1 < len(lines) else ''):
                m = re.search(pattern, cand)
                if m:
                    return m.group(1).replace(',', '')
    return None


def chris(name):
    """Chris's 3D benchmark: "That is 52.3 frames per second"."""
    def parse(lines):
        text = ' '.join(lines)
        m = re.search(r'That is\s+([\d.]+)\s+frames', text)
        return {f'{name}_fps': m.group(1)} if m else {f'{name}_error': 'no "That is <n> frames" on screen'}
    return parse


PARSERS = {
    'dos_chris': chris('dos_chris'),
    'dos_chris640': chris('dos_chris640'),
}


# --- result files ------------------------------------------------------------
# Reports a test copies into RESULTS are parsed here, on the host, where text is
# easier to take apart than in AutoIt: FILE_PARSERS[file name] -> {result: value}.

def slug(text):
    return re.sub(r'[^a-z0-9]+', '_', text.lower()).strip('_')


def parse_sandra(text):
    """SiSoft Sandra 2001 report: this machine's line in each module's Benchmark
    Results ("Current Processor, Chipset:  Dhrystone ALU 1090 MIPS") and the lines
    of its Breakdown sections ("Buffered Read:  7 MB/s")."""
    out, module, section = {}, '', ''
    this = ('Current Processor', 'Current Memory System', 'This Drive', 'This Adapter', 'Current ')
    for line in text.splitlines():
        m = re.match(r'<<< (.+?) >>>', line.strip())
        if m:
            module, section = slug(m.group(1).replace('Benchmark', '')), ''
            continue
        m = re.match(r'< (.+?) >', line.strip())
        if m:
            section = m.group(1)
            continue
        m = re.match(r'\s+(.+?):\s{2,}(.+?)\s*$', line)
        if not m or not module:
            continue
        label, value = m.group(1), m.group(2)
        if section == 'Benchmark Results' and label.startswith(this):
            v = re.match(r"(.+?)\s+([\d.]+)(?:\s+\S+)?$", value)
            if v:
                out[f'sandra_{module}_{slug(v.group(1))}'] = v.group(2)
        elif 'Breakdown' in section:
            v = re.match(r'([\d.]+)\s*([A-Za-z/]+)', value)
            if v:
                out[f'sandra_{module}_{slug(section.replace("Results Breakdown", "").replace("Breakdown", ""))}_{slug(label)}'] = v.group(1)
    return out


# Final Reality's Benchmark results tabs: after "Compare to:" each number comes as
# a pair, this system's then the compared one's ("n/a" with none chosen). Their
# order on each tab (checked against the Pentium 150 baseline: R marks = raw speed
# over the baseline's):
FR_TABS = {
    'tab1': ['fr_score', 'fr_3d', 'fr_2d', 'fr_bus'],
    'tab2': ['fr_pixel25_kpolys', 'fr_fill_mpixels', 'fr_city_fps', 'fr_robots_fps',
             None, None, None, None, None, 'fr_visual_pct'],
    'tab3': ['fr_blur_fps', 'fr_chaos_fps'],
    'tab4': ['fr_transfer2d_mbytes', 'fr_transfer3d_mbytes'],
}


def parse_fr(text):
    out = {}
    for line in text.splitlines():
        tab, _, rest = line.partition('\t')
        if tab not in FR_TABS or 'Compare to:' not in rest:
            continue
        cells = [c.strip() for c in rest.split('Compare to:', 1)[1].split('|')]
        values = [c for c in cells if c == 'n/a' or re.fullmatch(r'[\d.]+', c)]
        mine = values[0::2]
        for key, v in zip(FR_TABS[tab], mine):
            if key and v != 'n/a':
                out[key] = v
    return out


def parse_winbench(text):
    """WinBench 99 text exports: every line of the WEIGHTED SUITE and TEST tables
    ("Business Graphics WinMark 99   744  Unknown  1,2", "GDI Playback/HE/FrontPage 98
    135 ..."), as winbench_<name>. A failed test has no number and is left out."""
    out, table = {}, False
    for line in text.splitlines():
        head = line.strip()
        if head.startswith(('WEIGHTED SUITE', 'TEST ')):
            table = True
            continue
        if head in ('END', 'NOTES'):
            table = False
            continue
        if not table or not head:
            continue
        m = re.match(r'(.+?)\s{2,}([\d,]+(?:\.\d+)?)\s', line + ' ')
        if m:
            name = m.group(1).replace('GDI Playback/', '').replace('Processor/', '')
            out[f'winbench_{slug(name)}'] = m.group(2).replace(',', '')
    return out


def parse_7zip(text):
    """7-Zip's benchmark: "Avr: <usage> <R/U> <rating> | <usage> <R/U> <rating>" (compressing |
    decompressing) and "Tot: <usage> <R/U> <rating>", in MIPS."""
    out = {}
    m = re.search(r'Avr:\s+(\d+)\s+(\d+)\s+(\d+)[\s|]+(\d+)\s+(\d+)\s+(\d+)', text)
    if m:
        out['7zip_compress_mips'], out['7zip_decompress_mips'] = m.group(3), m.group(6)
    m = re.search(r'Tot:\s+(\d+)\s+(\d+)\s+(\d+)', text)
    if m:
        out['7zip_mips'] = m.group(3)
    else:
        out['7zip_error'] = 'no Tot line in 7ZIP.TXT'
    return out


FILE_PARSERS = {
    '7ZIP.TXT': parse_7zip,
    'SANDRA.TXT': parse_sandra,
    'FR.TXT': parse_fr,
    'WINBENCH.TXT': parse_winbench,
}


def parse_files(results_dir):
    out = {}
    for name, parser in FILE_PARSERS.items():
        path = os.path.join(results_dir, name)
        if os.path.exists(path):
            with open(path, encoding='cp1252', errors='replace') as f:
                try:
                    out.update(parser(f.read()))
                except Exception as e:  # a parser bug must not lose the run
                    out[f'{slug(name)}_error'] = f'parser: {e}'
    return out


def main():
    run_dir = sys.argv[1]
    with open(os.path.join(run_dir, 'run.json')) as f:
        run = json.load(f)
    texts, results = read(run_dir, run['steps'])
    print(json.dumps({'ocr': texts, 'results': results}, indent=1))


if __name__ == '__main__':
    main()
