# Segment loads in a loop that links back to itself, each load flipping a
# segment between a flat and a non-flat (or null, or 16-bit stack)
# descriptor: the status the next block was compiled for changes in compiled
# code (the segment load cache), with no C in between.
.code32
.text
start:
 # GDT entries after the harness's 0x00..0x30 (GDT at 0x1000)
 movl $0x0000ffff,0x1038     # 0x38: data, base 0x210000, 4 GB, 32-bit
 movl $0x00cf9221,0x103c
 movl $0x0000ffff,0x1040     # 0x40: data, base 0, 64 KB, 16-bit (stack)
 movl $0x00009200,0x1044
 movl $0x0000ffff,0x1048     # 0x48: data, base 0x220000, 4 GB, 32-bit
 movl $0x00cf9222,0x104c
 movw $0x4f,0x200f00
 movl $0x1000,0x200f02
 lgdt 0x200f00
 movl $0x00380010,0x200f10   # DS: 0x10, 0x38
 movl $0x00000010,0x200f14   # ES: 0x10, null
 movl $0x00400010,0x200f18   # SS: 0x10, 0x40
 movl $0x00480010,0x200f1c   # FS: 0x10, 0x48
 xor %ebx,%ebx
 mov $301,%ecx
L1: mov %ss:0x200f10(,%ebx,2),%ds
 add %ecx,0x200100
 xor $1,%ebx
 dec %ecx
 jnz L1
 mov $0x10,%ax
 mov %ax,%ds
 mov $301,%ecx
L2: mov %ss:0x200f14(,%ebx,2),%es
 test %ebx,%ebx
 jnz 1f
 add %ecx,%es:0x200104
1: xor $1,%ebx
 dec %ecx
 jnz L2
 mov $0x10,%ax
 mov %ax,%es
 mov $301,%ecx
L3: mov %cs:0x200f18(,%ebx,2),%ss
 push %ecx
 pop %edx
 add %edx,0x200108
 xor $1,%ebx
 dec %ecx
 jnz L3
 mov $0x10,%ax
 mov %ax,%ss
 mov $301,%ecx
L4: mov %ss:0x200f1c(,%ebx,2),%fs
 add %ecx,%fs:0x200110
 xor $1,%ebx
 dec %ecx
 jnz L4
 mov $0x10,%ax
 mov %ax,%fs
 # DS and FS flipped in two blocks that link to each other
 mov $301,%ecx
L5: mov %ss:0x200f10(,%ebx,2),%ds
 jmp L6
L6: add %ecx,0x200114
 mov %ss:0x200f1c(,%ebx,2),%fs
 add %ecx,%fs:0x200118
 xor $1,%ebx
 dec %ecx
 jnz L5
 mov $0x10,%ax
 mov %ax,%ds
 mov %ax,%fs
 xor %eax,%eax
 out %al,$0xf0
 hlt
