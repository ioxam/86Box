# A block called many times from one place, so that the call stays linked,
# freed under it by nothing but its page getting other byte masks (port E9h):
# no byte is written, no mapping changes and no block is compiled before the
# next link. The first 20 rounds change nothing, so that the block with the OUT
# is compiled: one being recorded would be dropped and set up again each time.
.code32
.text
start:
 movl $0x9001c083,0x400000   # ADD EAX, 1 / NOP / NOP / NOP / RET
 movl $0xc39090,0x400004
 xor %eax,%eax
 xor %ebx,%ebx
 mov $0x400000,%esi
 mov $40,%edi
1: mov $12,%ecx
 jmp 2f                     # into the block whose call is linked
2: call *%esi
 dec %ecx
 jnz 2b
 mov %eax,%edx
 cmp $21,%edi               # EBX + 1 in the last 20 rounds
 adc $0,%ebx
 mov %bl,%al
 and $1,%al
 out %al,$0xe9
 mov %edx,%eax
 dec %edi
 jnz 1b
 mov %eax,0x200000
 xor %eax,%eax
 out %al,$0xf0
 hlt
