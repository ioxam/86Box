# The link epoch made to wrap (port E7h) with a call linked at the epoch it
# starts again at, before and after a device's write to the block called.
.code32
.text
start:
 movl $0x9001c083,0x400000   # ADD EAX, 1 / NOP / NOP / NOP / RET
 movl $0xc39090,0x400004
 xor %eax,%eax
 xor %ebx,%ebx
 mov $0x400000,%esi
 mov $40,%edi
0: mov $12,%ecx              # until the call is linked again
 jmp 2f
2: call *%esi
 dec %ecx
 jnz 2b
 test $1,%bh
 jnz 3f
 mov $1,%bh
 out %al,$0xe7               # the epoch is 1, and is recorded at 1
 jmp 0b
3: xor %bh,%bh
 xor $1,%bl
 mov %eax,%edx
 mov $0xc0,%al               # ADD EAX or SUB EAX
 test %bl,%bl
 jz 4f
 mov $0xe8,%al
4: out %al,$0xe8
 out %al,$0xe7               # and 1 again, the block written
 mov %edx,%eax
 dec %edi
 jnz 0b
 mov %eax,0x200000
 xor %eax,%eax
 out %al,$0xf0
 hlt
