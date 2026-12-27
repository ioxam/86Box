# A block that runs on into a second page, called many times from one place
# in its own first page, so that the call stays linked; then its second page
# is mapped to another copy and the old translation dropped, by
# eviction from the read lookup only.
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
M3: mov $20,%edi             # eviction: 300 other pages read
1: mov $12,%ecx
 jmp 2f                     # into the block whose call is linked
2: call P
 dec %ecx
 jnz 2b
 cmp $10,%edi                # the same mapping until everything is compiled
 ja 4f
 xor $1,%ebx
4:
 mov 0x240f00(,%ebx,4),%edx
 mov %edx,0x220c0
 mov $300,%ecx
 mov $0x500000,%esi
3: add (%esi),%ebp
 add $0x1000,%esi
 dec %ecx
 jnz 3b
 dec %edi
 jnz 1b
 mov %eax,0x240008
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
