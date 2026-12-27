# A loop at CPL 3 that calls into CPL 0 through an interrupt gate each
# iteration: links made on both sides of every change of CPL.
.code32
.text
start:
 movl $0x180000,0x3004       # TSS at 0x3000: ESP0, SS0
 movl $0x10,0x3008
 movw $104,0x3066
 movl $0x30000067,0x1028     # 0x28: 32-bit TSS, base 0x3000, limit 103
 movl $0x00008900,0x102c
 mov $0x28,%ax
 ltr %ax
 mov $(H80 - start + 0x100000),%eax
 mov %ax,0x2400
 movw $0x08,0x2402
 movw $0xee00,0x2404         # DPL 3 interrupt gate
 shr $16,%eax
 mov %ax,0x2406
 mov $(H81 - start + 0x100000),%eax
 mov %ax,0x2408
 movw $0x08,0x240a
 movw $0xee00,0x240c
 shr $16,%eax
 mov %ax,0x240e
 movw $0x7ff,0x200f00
 movl $0x2000,0x200f02
 lidt 0x200f00
 push $0x23
 push $0x170000
 pushf
 push $0x1b
 push $(R3 - start + 0x100000)
 iret
R3: mov $0x23,%ax
 mov %ax,%ds
 mov %ax,%es
 mov $201,%ecx
1: add %ecx,0x200100
 int $0x80
 dec %ecx
 jnz 1b
 int $0x81
H80: addl $1,0x200104
 mov $5,%edx
2: add %edx,0x200108
 dec %edx
 jnz 2b
 iret
H81: mov $0x10,%ax
 mov %ax,%ds
 mov %ax,%es
 xor %eax,%eax
 out %al,$0xf0
 hlt
