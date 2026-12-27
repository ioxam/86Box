# Loops of linked blocks that wait for an interrupt another thread raises
# (port EAh). How long they wait is not the same from run to run.
.code32
.text
start:
 mov $(H - start + 0x100000),%eax
 mov %ax,0x2100
 movw $0x08,0x2102
 movw $0x8e00,0x2104
 shr $16,%eax
 mov %ax,0x2106
 movw $0x7ff,0x200f00
 movl $0x2000,0x200f02
 lidt 0x200f00
 movl $0,0x200300
 mov $1,%ebx
 sti
0: mov $3000,%ecx
1: dec %ecx
 jnz 1b
 out %al,$0xea
2: jmp 3f
3: cmp %ebx,0x200300
 jb 2b
 inc %ebx
 cmp $20,%ebx
 jbe 0b
 cli
 mov $0x17ff00,%edi
 mov $64,%ecx
 xor %eax,%eax
 rep stosl
 out %al,$0xf0
 hlt
H: incl 0x200300
 iret
