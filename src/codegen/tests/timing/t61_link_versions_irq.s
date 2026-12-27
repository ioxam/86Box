# t55_link_versions with a timer interrupt every 1500 TSC cycles: one taken
# right after a kept version's exit must not make the exit a link to the
# handler.
.code32
.text
start:
 mov $(H - start + 0x100000),%eax
 mov %ax,0x2100
 movw $0x08,0x2102
 movw $0x8e00,0x2104
 shr $16,%eax
 mov %ax,0x2106
 movw $0x7ff,0x200f00
 movl $0x2000,0x200f02
 lidt 0x200f00
 movl $0x909006eb,0x400000   # JMP 400008h, or NOP / NOP
 movl $0x90900aeb,0x400004   # JMP 400010h
 movl $0x9001c083,0x400008   # ADD EAX, 1
 movl $0x9090c390,0x40000c   # RET
 movl $0x9007c083,0x400010   # ADD EAX, 7
 movl $0xc390,0x400014       # RET
 movl $0x909006eb,0x200100
 movl $0x90909090,0x200104
 xor %eax,%eax
 xor %ebx,%ebx
 mov $0x400000,%esi
 mov $3000,%edi
 sti
1: mov $7,%ecx
 jmp 2f
2: call *%esi
 dec %ecx
 jnz 2b
 xor $1,%ebx
 mov 0x200100(,%ebx,4),%edx
 mov %edx,(%esi)
 rol $1,%eax
 dec %edi
 jnz 1b
 cli
 mov %eax,0x200000
 mov $0x17ff00,%edi
 mov $64,%ecx
 xor %eax,%eax
 rep stosl
 movl $0,0x200300
 out %al,$0xf0
 hlt
H: incl 0x200300
 iret
