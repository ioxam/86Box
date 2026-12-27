# A block that runs on into a second page, called many times from one place
# in its own first page, so that the call stays linked; then its second page
# is mapped to another copy and the old translation dropped, by
# INVLPG and by a CR3 load.
# Nothing else changes in between. The first page's own translation stays.
.code32
.text
start:
 mov $(F - start + 0x100000),%esi
 mov $0x42f000,%edi
 mov $(Fe - F),%ecx
 rep movsb
 mov $(S1 - start + 0x100000),%esi
 mov $0x440000,%edi
 mov $(S1e - S1),%ecx
 rep movsb
 mov $(S2 - start + 0x100000),%esi
 mov $0x441000,%edi
 mov $(S2e - S2),%ecx
 rep movsb
 movl $0x440003,0x240f00     # PTE values for 0x430000
 movl $0x441003,0x240f04
 movl $0x440003,0x220c0
 invlpg 0x430000
 xor %eax,%eax
 xor %ebp,%ebp
 xor %ebx,%ebx
 mov $0x42f000,%edx
 jmp *%edx
 .org 0x400
F:
M1: mov $40,%edi             # INVLPG
1: mov $12,%ecx
 jmp 2f                     # into the block whose call is linked
2: call P
 dec %ecx
 jnz 2b
 xor $1,%ebx
 mov 0x240f00(,%ebx,4),%edx
 mov %edx,0x220c0
 invlpg 0x430000
 jmp 3f
3: dec %edi
 jnz 1b
 mov %eax,0x240000
M2: mov $40,%edi             # CR3
1: mov $12,%ecx
 jmp 2f                     # into the block whose call is linked
2: call P
 dec %ecx
 jnz 2b
 xor $1,%ebx
 mov 0x240f00(,%ebx,4),%edx
 mov %edx,0x220c0
 mov %cr3,%edx
 mov %edx,%cr3
 jmp 3f
3: dec %edi
 jnz 1b
 mov %eax,0x240004
 xor %eax,%eax
 out %al,$0xf0
 hlt
 .org 0x400 + 0xfe0
P: add %ecx,%ebp
 add %ebp,0x240010
 .org 0x400 + 0xffb, 0x90
 add $0x01010101,%ebp        # its last byte is the second page's first
Fe:
# At 0x430000
S1: .byte 1
 add $1,%eax
 ret
S1e:
S2: .byte 1
 add $2,%eax
 ret
S2e:
