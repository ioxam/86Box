# A block that runs on into a second page, called many times from one place
# in its own first page, so that the call stays linked; then its second page
# is mapped to another copy and the old translation dropped, by an
# entry to ring 3 only (the page is supervisor's).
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
 movl $0x440003,0x240f00     # PTE values for 0x430000, supervisor
 movl $0x441003,0x240f04
 movl $0x440003,0x220c0
 invlpg 0x430000
 movl $0x180000,0x3004       # TSS at 0x3000: ESP0, SS0
 movl $0x10,0x3008
 movw $104,0x3066
 movl $0x30000067,0x1028     # 0x28: 32-bit TSS, base 0x3000, limit 103
 movl $0x00008900,0x102c
 mov $0x28,%ax
 ltr %ax
 mov $(H80 - F + 0x42f000),%eax
 mov %ax,0x2400
 movw $0x08,0x2402
 movw $0xee00,0x2404         # DPL 3 interrupt gate
 shr $16,%eax
 mov %ax,0x2406
 movw $0x7ff,0x240f10
 movl $0x2000,0x240f12
 lidt 0x240f10
 xor %eax,%eax
 xor %ebp,%ebp
 xor %ebx,%ebx
 mov $0x42f000,%edx
 jmp *%edx
 .org 0x400
F:
M4: mov $40,%edi             # ring 3 and back
1: mov $12,%ecx
 jmp 2f                     # into the block whose call is linked
2: call P
 dec %ecx
 jnz 2b
 xor $1,%ebx
 mov 0x240f00(,%ebx,4),%edx
 mov %edx,0x220c0
 push $0x23
 push $0x170000
 pushf
 push $0x1b
 push $(R3 - F + 0x42f000)
 iret
R3: int $0x80
H80: add $20,%esp
 mov $0x10,%dx
 mov %dx,%ds
 mov %dx,%es
 jmp 3f
3: dec %edi
 jnz 1b
 mov %eax,0x24000c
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
