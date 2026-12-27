# The rounding mode changed by FLDCW in a block that leaves by a link to one
# that rounds.
.code32
.text
start:
 fninit
 movw $0x037f,0x200100       # nearest, down, up, to zero
 movw $0x077f,0x200102
 movw $0x0b7f,0x200104
 movw $0x0f7f,0x200106
 movl $0x40200000,0x200110   # 2.5
 mov $301,%ecx
 xor %ebx,%ebx
 xor %eax,%eax
1: mov %ecx,%ebx
 shr $2,%ebx
 and $3,%ebx
 fldcw 0x200100(,%ebx,2)
 jmp 2f
2: flds 0x200110
 fistpl 0x200120
 add 0x200120,%eax
 rol $1,%eax
 jmp 3f
3: dec %ecx
 jnz 1b
 mov %eax,0x200000
 xor %eax,%eax
 out %al,$0xf0
 hlt
