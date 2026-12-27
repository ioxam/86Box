# A block called many times from one place, so that the call stays linked,
# then changed under it: a mapping with other code and nothing to run code
# from enabled over it and disabled again (port E3h, and E6h from another
# thread), a device's write (E4h), a write followed by mem_invalidate_range()
# (E5h), and the processor's own stores, aligned and not.
.code32
.text
start:
 movl $0x9001c083,0x400000   # ADD EAX, 1 / NOP / NOP / NOP / RET
 movl $0xc39090,0x400004
 movl $0x9007c083,0x401000   # what the mapping reads as: ADD EAX, 7
 movl $0xc39090,0x401004
 xor %eax,%eax
 xor %ebx,%ebx
 mov $0x400000,%esi
.macro PHASE a, b=nop, c=nop, d=nop
 mov $40,%edi
1: mov $12,%ecx
 jmp 2f                     # into the block whose call is linked
2: call *%esi
 dec %ecx
 jnz 2b
 xor $1,%ebx
 mov %eax,%edx
 \a
 \b
 \c
 \d
 mov %edx,%eax
 dec %edi
 jnz 1b
 mov %eax,(0x200000 + 4 * phase)
 .set phase,phase+1
.endm
 .set phase,0
 PHASE "mov %bl,%al", "out %al,$0xe3"
 PHASE "mov %bl,%al", "out %al,$0xe6"
 PHASE "lea 1(%ebx),%eax", "out %al,$0xe4"
 PHASE "lea 1(%ebx),%eax", "out %al,$0xe5"
 PHASE "mov %ebx,%ebp", "shl $16,%ebp", "add $0x9001c083,%ebp", "mov %ebp,0x400000"
 PHASE "lea 1(%ebx),%ebp", "or $0x90909000,%ebp", "mov %ebp,0x400002"
 xor %eax,%eax
 out %al,$0xf0
 hlt
