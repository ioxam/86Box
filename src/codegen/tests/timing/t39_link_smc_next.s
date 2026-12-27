# Each iteration patches the immediate of the block it then jumps to: in
# another page, and in the same page.
.code32
.text
start:
 xor %eax,%eax
 mov $301,%ecx
A: mov %ecx,(B + 1 - start + 0x100000)
 jmp B
C: mov %ecx,(D + 1 - start + 0x100000)
 jmp D
D: .byte 0x05
 .long 0
 dec %ecx
 jnz C
 mov %eax,0x200000
 xor %eax,%eax
 out %al,$0xf0
 hlt
 .org 0x1000
B: .byte 0x05                # ADD EAX, imm32
 .long 0
 dec %ecx
 jnz A
 mov $301,%ecx
 jmp C
