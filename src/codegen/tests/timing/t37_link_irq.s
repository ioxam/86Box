# A periodic timer raises an interrupt (vector 0x20) every 1500 TSC cycles
# (the harness sets it for "irq" cases). Loops that wait for it: one block
# looping on itself, one turning IF off and on inside the block, two blocks
# linking to each other, and one reading the PIT (update_tsc() inside the
# block, which can run the timer there).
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
 sti
P1: cmpl $20,0x200300
 jb P1
P2: cli
 nop
 sti
 cmpl $40,0x200300
 jb P2
P3: jmp P3b
P3b: cmpl $60,0x200300
 jb P3
P4: in $0x40,%al
 cmpl $80,0x200300
 jb P4
 cli
 # Where the interrupts came in differs from the interpreter's: clear the
 # frames they left and the count
 mov $0x17ff00,%edi
 mov $64,%ecx
 xor %eax,%eax
 rep stosl
 movl $0,0x200300
 out %al,$0xf0
 hlt
H: incl 0x200300
 iret
