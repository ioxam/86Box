# Pull .text out of boot.o (ELF32) and write a 1.44 MB floppy image with it as the boot sector.
import struct, sys
obj, out = sys.argv[1], sys.argv[2]
d = open(obj, 'rb').read()
shoff, = struct.unpack_from('<I', d, 0x20)
shentsize, shnum, shstrndx = struct.unpack_from('<HHH', d, 0x2e)
secs = [struct.unpack_from('<IIIIIIIIII', d, shoff + i * shentsize) for i in range(shnum)]
strtab = secs[shstrndx]
name = lambda s: d[strtab[4] + s[0]:].split(b'\0', 1)[0]
names = [name(s) for s in secs]
assert b'.rel.text' not in names, 'boot sector needs relocations'
t = secs[names.index(b'.text')]
code = d[t[4]:t[4] + t[5]]
assert len(code) == 512 and code[510:] == b'\x55\xaa', len(code)
open(out, 'wb').write(code + bytes(1474560 - 512))
print('boot sector', len(code), 'bytes ->', out)
