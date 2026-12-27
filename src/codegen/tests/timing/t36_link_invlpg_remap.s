# A linear code page mapped to one of two physical copies that differ in an
# immediate, the mapping flipped each iteration and flushed with INVLPG or a
# CR3 load before the call into it; a loop that remaps its own page; and a
# loop that turns paging off and on (CR0.PG).
.code32
.text
start:
 mov $(R1 - start + 0x100000),%esi
 mov $0x310000,%edi
 mov $(R1e - R1),%ecx
 rep movsb
 mov $(R2 - start + 0x100000),%esi
 mov $0x311000,%edi
 mov $(R2e - R2),%ecx
 rep movsb
 mov $(S1 - start + 0x100000),%esi
 mov $0x312000,%edi
 mov $(S1e - S1),%ecx
 rep movsb
 mov $(S2 - start + 0x100000),%esi
 mov $0x313000,%edi
 mov $(S2e - S2),%ecx
 rep movsb
 movl $0x310007,0x200f20     # PTE values for 0x300000
 movl $0x311007,0x200f24
 movl $0x313007,0x200f28     # and for 0x302000, the other copy first
 movl $0x312007,0x200f2c
 xor %eax,%eax
 xor %ebx,%ebx
 mov $0x300000,%esi
 mov $301,%ecx
M1: mov 0x200f20(,%ebx,4),%edx
 mov %edx,0x21c00
 invlpg 0x300000
 call *%esi
 xor $1,%ebx
 dec %ecx
 jnz M1
 mov $301,%ecx
M2: mov 0x200f20(,%ebx,4),%edx
 mov %edx,0x21c00
 mov %cr3,%edx
 mov %edx,%cr3
 call *%esi
 xor $1,%ebx
 dec %ecx
 jnz M2
 movl $0x312007,0x21c08
 invlpg 0x302000
 xor %ebx,%ebx
 mov $301,%ecx
 mov $0x302000,%esi
 call *%esi
 mov %eax,0x200000
 mov $101,%ecx
M4: mov %cr0,%edx
 and $0x7fffffff,%edx
 mov %edx,%cr0
 add 0x200000,%eax
 or $0x80000000,%edx
 mov %edx,%cr0
 add %ecx,0x200004
 dec %ecx
 jnz M4
 mov %eax,0x200008
 xor %eax,%eax
 out %al,$0xf0
 hlt
# Called at 0x300000
R1: mov $3,%edx
1: add $1,%eax
 dec %edx
 jnz 1b
 ret
R1e:
R2: mov $3,%edx
1: add $2,%eax
 dec %edx
 jnz 1b
 ret
R2e:
# At 0x302000: remaps its own page to the other copy, which differs only
# before the INVLPG
S1: add $1,%eax
 mov 0x200f28(,%ebx,4),%edx
 mov %edx,0x21c08
 invlpg 0x302000
 xor $1,%ebx
 dec %ecx
 jnz S1
 ret
S1e:
S2: add $2,%eax
 mov 0x200f28(,%ebx,4),%edx
 mov %edx,0x21c08
 invlpg 0x302000
 xor $1,%ebx
 dec %ecx
 jnz S2
 ret
S2e:
