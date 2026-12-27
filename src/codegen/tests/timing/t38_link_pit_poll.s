# PIT reads in loops of one and of two blocks: update_tsc() moves the TSC
# inside the block, so the link must leave the rest of the TSC arithmetic to
# the C loop.
.code32
.text
start:
 mov $2001,%ecx
P1: in $0x40,%al
 dec %ecx
 jnz P1
 mov $2001,%ecx
P2: in $0x40,%al
 jmp P3
P3: add %ecx,%ebx
 dec %ecx
 jnz P2
 xor %eax,%eax
 out %al,$0xf0
 hlt
