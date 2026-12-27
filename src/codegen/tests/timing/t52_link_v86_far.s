# Far jumps and segment loads in V86 mode, which compiled code makes itself:
# two code segments with other bases, and two selectors in each data segment.
.code32
.text
start:
 mov $(V - start + 0x100000),%esi
 mov $0x10000,%edi
 mov $(Ve - V),%ecx
 rep movsb
 movl $0x180000,0x3004       # TSS at 0x3000: ESP0, SS0
 movl $0x10,0x3008
 movw $104,0x3066
 movl $0x30000067,0x1028     # 0x28: 32-bit TSS, base 0x3000, limit 103
 movl $0x00008900,0x102c
 mov $0x28,%ax
 ltr %ax
 mov $(H80 - start + 0x100000),%eax
 mov %ax,0x2400
 movw $0x08,0x2402
 movw $0xee00,0x2404         # DPL 3 interrupt gate
 shr $16,%eax
 mov %ax,0x2406
 movw $0x7ff,0x200f00
 movl $0x2000,0x200f02
 lidt 0x200f00
 xor %eax,%eax
 xor %edx,%edx
 mov $301,%ecx
 pushl $0
 pushl $0
 pushl $0x2000
 pushl $0x2000
 pushl $0x3000
 pushl $0xf000
 pushl $0x23002              # VM, IOPL 3
 pushl $0x1000
 pushl $0
 iret
H80: mov $0x10,%bx
 mov %bx,%ds
 mov %bx,%es
 mov %eax,0x200000
 mov %edx,0x200004
 xor %eax,%eax
 out %al,$0xf0
 hlt
.code16
V: mov $0x2000,%bx
 mov %bx,%ds
 mov %bx,%es
 add %cx,0x10
 add 0x10,%ax
 .byte 0xea                  # JMP FAR 0FFFh:W + 10h
 .word W - V + 0x10, 0x0fff
W: mov $0x2001,%bx
 mov %bx,%ds
 mov %bx,%es
 add %cx,0x10
 add 0x10,%dx
 mov %cs,%bx
 add %bx,%dx
 .byte 0xea                  # JMP FAR 1000h:X
 .word X - V, 0x1000
X: dec %cx
 jnz V
 int $0x80
Ve:
