# More blocks than the block cache holds, so that linked blocks are freed and
# their numbers reused, with the block that links to them kept in use.
.code32
.text
start:
 mov $0x500000,%edi
 mov $0xc3c3c3c3,%eax
 mov $20000,%ecx
 rep stosl
 movl $0xc301c083,0x400000   # ADD EAX, 1 / RET
 xor %eax,%eax
 xor %ebx,%ebx
 mov $1,%edi
0: mov $12,%ebp
1: mov $0x400000,%esi
 call G
 dec %ebp
 jnz 1b
 mov $70000,%ebp
2: lea 0x4fffff(%ebp),%esi
 call G
 dec %ebp
 jnz 2b
 dec %edi
 jz 0b
 mov %eax,0x200000
 xor %eax,%eax
 out %al,$0xf0
 hlt
G: inc %ebx
 jmp *%esi
