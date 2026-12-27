# Loops of tiny blocks: one instruction looping on itself, two blocks in two
# pages, a call and return each iteration, three blocks in a ring.
.code32
.text
start:
 mov $5001,%ecx
L1: dec %ecx
 jnz L1
 mov $3001,%ecx
L2: add %ecx,%eax
 jmp M
L3: mov $3001,%ecx
L4: call F
 dec %ecx
 jnz L4
 mov $3001,%ecx
L5: add %ecx,%ebx
 jmp L7
L6: xor %ecx,%edx
 dec %ecx
 jnz L5
 jmp L8
L7: adc %ebx,%edx
 jmp L6
L8: mov %eax,0x200000
 xor %eax,%eax
 out %al,$0xf0
 hlt
F: add %ecx,%esi
 ret
 .org 0x1000
M: dec %ecx
 jnz L2
 jmp L3
