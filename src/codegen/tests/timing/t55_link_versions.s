# A block whose code is rewritten back and forth between a jump out and two
# NOPs before another jump out, so that its earlier compiled versions are
# kept and put back: each leaves through its first exit to another place.
.code32
.text
start:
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
 mov $60,%edi
1: mov $12,%ecx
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
 mov %eax,0x200000
 xor %eax,%eax
 out %al,$0xf0
 hlt
