# Jumps to a fixed place in a page mapped to one of two physical copies: the
# mapping flipped with INVLPG, with a CR3 load, and with neither, where the
# old translation goes on being used.
.code32
.text
start:
 movl $0xe901c083,0x310000   # ADD EAX, 1 / JMP BACK
 movl $(BACK - start + 0x100000 - 0x300008),0x310004
 movl $0xe907c083,0x311000   # ADD EAX, 7 / JMP BACK
 movl $(BACK - start + 0x100000 - 0x300008),0x311004
 movl $0x310007,0x200f20
 movl $0x311007,0x200f24
 xor %eax,%eax
 xor %ebx,%ebx
 mov $90,%edi
1: mov 0x200f20(,%ebx,4),%edx
 mov %edx,0x21c00
 test $1,%edi
 jz 2f
 invlpg 0x300000
2: test $4,%edi
 jz 3f
 mov %cr3,%edx
 mov %edx,%cr3
3: xor $1,%ebx
 mov $12,%ecx
4: .byte 0xe9                # JMP 300000h
 .long 0x300000 - 0x100000 - (. - start + 4)
BACK: dec %ecx
 jnz 4b
 rol $1,%eax
 dec %edi
 jnz 1b
 mov %eax,0x200000
 xor %eax,%eax
 out %al,$0xf0
 hlt
