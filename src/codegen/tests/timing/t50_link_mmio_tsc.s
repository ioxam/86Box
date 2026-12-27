# A device register whose read brings the TSC up to date, read from blocks
# that call no C but through the load routine.
.code32
.text
start:
 mov $301,%ecx
1: mov 0x600000,%edx
 add %edx,%ebx
 jmp 2f
2: mov $3,%edx
3: add %edx,%ebx
 dec %edx
 jnz 3b
 dec %ecx
 jnz 1b
 mov %ebx,0x200000
 xor %eax,%eax
 out %al,$0xf0
 hlt
