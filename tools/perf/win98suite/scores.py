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


PARSERS = {}


def main():
    run_dir = sys.argv[1]
    with open(os.path.join(run_dir, 'run.json')) as f:
        run = json.load(f)
    texts, results = read(run_dir, run['steps'])
    print(json.dumps({'ocr': texts, 'results': results}, indent=1))


if __name__ == '__main__':
    main()
