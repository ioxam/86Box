"""Prime95 on the Windows 98 snapshot: boot, then explore or run.
Usage: python3 -I p95.py <86Box binary> <tag> [--softfloat] [--explore]"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import winbench as wb

def boot(binary, softfloat):
    vm = wb.VM(binary, softfloat=softfloat)
    vm.cmd('step 80000'); vm.press('esc'); vm.cmd('step 10000')
    vm.press('esc'); vm.cmd('step 10000')
    return vm

if __name__ == '__main__':
    binary, tag = sys.argv[1], sys.argv[2]
    vm = boot(binary, '--softfloat' in sys.argv)
    try:
        vm.shot(f'{tag}-desk')
        print('desktop shot', flush=True)
    finally:
        vm.quit()
