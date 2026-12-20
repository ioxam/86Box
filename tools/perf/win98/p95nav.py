import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import p95
def k(vm, c, ms=300):
    vm.cmd(f'key down {c:#x}'); vm.cmd(f'key up {c:#x}'); vm.cmd(f'step {ms}')
def alt(vm, c, ms=1500):
    vm.cmd(f'key down 0x38 {c:#x}'); vm.cmd(f'key up {c:#x} 0x38'); vm.cmd(f'step {ms}')
def open_prime95(binary, softfloat):
    vm = p95.boot(binary, softfloat)
    vm.cmd('key down 0x1d 0x01'); vm.cmd('key up 0x01 0x1d'); vm.cmd('step 2000')
    k(vm, 0x19, 3000); k(vm, 0x19, 1000); k(vm, 0x14d, 2000)
    k(vm, 0x150); k(vm, 0x150); k(vm, 0x1c, 20000)
    return vm
