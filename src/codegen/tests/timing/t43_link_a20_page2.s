# As t42, without paging: A20 (port E2h) turned off and on moves the block's
# second page between 300000h and 200000h; its first page has bit 20 clear.
.code32
.text
start:
 mov $(F - start + 0x100000),%esi
 mov $0x2ff000,%edi
 mov $(Fe - F),%ecx
 rep movsb
 mov $(S1 - start + 0x100000),%esi
 mov $0x300000,%edi
 mov $(S1e - S1),%ecx
 rep movsb
 mov $(S2 - start + 0x100000),%esi
 mov $0x200000,%edi
 mov $(S2e - S2),%ecx
 rep movsb
 mov $0x280000,%esp
 xor %ebx,%ebx
 xor %ebp,%ebp
 mov $1,%eax
 mov $0x2ff000,%edx
 jmp *%edx
 .org 0x400
F: mov $40,%edi
1: mov $12,%ecx
 jmp 2f                     # into the block whose call is linked
2: call P
 dec %ecx
 jnz 2b
 xor $1,%al
 out %al,$0xe2
 jmp 3f
3: dec %edi
 jnz 1b
 mov $1,%al
 out %al,$0xe2
 mov %ebx,0x240000
 mov %ebp,0x240004
 xor %eax,%eax
 out %al,$0xf0
 hlt
 .org 0x400 + 0xfe0
P: add %ecx,%ebp
 .org 0x400 + 0xffb, 0x90
 add $0x01010101,%ebp        # its last byte is the second page's first
Fe:
S1: .byte 1
 add $1,%ebx
 ret
S1e:
S2: .byte 1
 add $2,%ebx
 ret
S2e:
