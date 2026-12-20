"""Boot, start one 3DMark 99 benchmark, wait for the end (Windows' light grey
desktop back for two 10 s checks), print wall time for the run and the emulated time it took.
Usage: python3 -I run3d.py <86Box binary> <tag> [fixed_ms]
With fixed_ms, time exactly that much emulated time from the start instead."""
import hashlib, json, struct, sys, os, time, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from winbench import VM, DATA
binary, tag = sys.argv[1], sys.argv[2]
fixed = int(sys.argv[3]) if len(sys.argv) > 3 else 0
def brightness(path):
    """Mean of R, G and B over the screenshot (PNG, 8-bit RGB/RGBA)."""
    d = open(path, 'rb').read(); i = 8; idat = b''
    while i < len(d):
        n, = struct.unpack('>I', d[i:i + 4]); t = d[i + 4:i + 8]; c = d[i + 8:i + 8 + n]; i += 12 + n
        if t == b'IHDR': w, h, _, ct = struct.unpack('>IIBB', c[:10])
        if t == b'IDAT': idat += c
    raw = zlib.decompress(idat); bpp = 3 if ct == 2 else 4; stride = w * bpp; prev = bytearray(stride); p = 0; tot = 0
    for _ in range(h):
        f = raw[p]; line = bytearray(raw[p + 1:p + 1 + stride]); p += 1 + stride
        for x in range(stride):
            a = line[x - bpp] if x >= bpp else 0; b = prev[x]; cc = prev[x - bpp] if x >= bpp else 0
            if f == 1: line[x] = (line[x] + a) & 255
            elif f == 2: line[x] = (line[x] + b) & 255
            elif f == 3: line[x] = (line[x] + ((a + b) >> 1)) & 255
            elif f == 4:
                pa, pb, pc = abs(b - cc), abs(a - cc), abs(a + b - 2 * cc)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else (b if pb <= pc else cc))) & 255
        tot += sum(v for k, v in enumerate(line) if k % bpp < 3); prev = line
    return tot / (w * h * 3)

vm = VM(binary)
try:
    vm.cmd('step 80000'); vm.press('esc'); vm.cmd('step 10000'); vm.press('esc'); vm.cmd('step 10000')
    vm.press('3'); vm.press('enter'); vm.cmd('step 30000')     # 3DMark, welcome dialog
    vm.press('enter'); vm.cmd('step 8000')                     # New 3DMark Benchmark
    vm.combo('alt', 'r'); vm.cmd('step 1500'); vm.press('enter')  # Run > Benchmark
    t0 = time.perf_counter(); ms0 = vm.cmd('status')['ms']
    if fixed:
        vm.cmd(f'step {fixed}')
    else:
        # The tests draw on dark screens; Windows comes back, light grey,
        # with the score dialog when the run is over.
        vm.cmd('step 60000'); bright = 0
        while True:
            vm.cmd('step 10000'); vm.shot(f'{tag}-now')
            bright = bright + 1 if brightness(os.path.join(DATA, 'shots', f'{tag}-now.png')) > 140 else 0
            if bright >= 2 or vm.cmd('status')['ms'] - ms0 > 1800000:
                break
    wall = time.perf_counter() - t0; emu = vm.cmd('status')['ms'] - ms0
    vm.shot(f'{tag}-score')
    print(json.dumps({'test': '3dmark99', 'tag': tag, 'emulated_ms': emu, 'wall_s': round(wall, 2),
                      'speed_x_realtime': round(emu / 1000 / wall, 3)}))
finally:
    vm.quit()
