# Blocks that leave by jumps to fixed places, in the page they start in and
# in the next one, of different lengths, while a timer raises an interrupt
# every 1500 TSC cycles: it comes due in every one of them, with IF set and,
# in part of the rounds, clear, where it has to wait for the STI.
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
 xor %eax,%eax
 xor %ebx,%ebx
 mov $3,%edx
 mov $9001,%ecx
 sti
A: add %ecx,%eax
 rol $3,%eax
 jmp C
B: imul %edx,%eax
 xor %ecx,%eax
 jmp D
E: test $0x40,%ecx
 jz 1f
 cli
 lea 1(%eax),%eax
 jmp F
F: imul $7,%eax,%eax
 imul $5,%eax,%eax
 jmp G
G: sti
 nop
1: dec %ecx
 jnz A
 cli
 mov %eax,0x200000
 # Where the interrupts came in differs from the interpreter's
 mov $0x17ff00,%edi
 mov $64,%ecx
 xor %eax,%eax
 rep stosl
 movl $0,0x200300
 out %al,$0xf0
 hlt
 .org 0x1000
C: add $5,%eax
 push %eax
 pop %ebp
 jmp B
D: xor %ebp,%eax
 jmp E
 .org 0x2000
H: incl 0x200300
 iret
